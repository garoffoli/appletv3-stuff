/* latvshare: lets the Video app open files on network shares (SMB 2 and 3), through libsmb2 (LGPL 2.1).
 *
 * The system's player opens web addresses, not shares. This answers on 127.0.0.1:9092 only, so to this Apple TV alone:
 *   GET /<name>/                     the shares of a server, or of the one share named in the list
 *   GET /<name>/<share>/<folder>/    one line per entry: "D <name>" or "F <bytes> <name>", folders first
 *   GET /<name>/<share>/<file>       the file, also in parts (Range), as the player wants it
 * <name> is from SHARES, one "Name|server[:port][/share]|user|password" per line; user may be "DOMAIN\user", none is guest.
 * Errors: 401 refused by the server, 404 not there, 502 server does not answer, with the reason as text.
 * It never writes to a share and never logs names or passwords. */
#include "darwin.h"
#include "smb2/smb2.h"
#include "smb2/libsmb2.h"
#include "smb2/libsmb2-raw.h"
#include "smb2/libsmb2-dcerpc.h"
#include "smb2/libsmb2-dcerpc-srvsvc.h"

#define SHARES "/var/mobile/Library/LegacyVideo.shares"
#define PORT 9092
#define POOL 4
#define BLOCK (256 * 1024)

typedef struct { char server[200], only[200], user[200], domain[100], password[200]; } Server;
typedef struct { char key[420]; struct smb2_context *smb; time_t last; } Idle;
static Idle pool[POOL];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

static char *trim(char *c)
{
	char *e;
	while(*c == ' ' || *c == '\t') c++;
	for(e = c + strlen(c); e > c && (e[-1] == '\n' || e[-1] == '\r'); ) *--e = 0;
	return c;
}
static void copy(char *to, size_t size, const char *from) { snprintf(to, size, "%s", from ? from : ""); }
static int find(const char *name, Server *s)
{
	char line[1000], *c, *p[4], *q; int i, found = 0;
	FILE *f = fopen(SHARES, "r");
	while(f && !found && fgets(line, sizeof line, f))
	{
		c = trim(line);
		if(!*c || *c == '#') continue;
		for(i = 0; i < 4; i++) { p[i] = c; if(i < 3 && (c = strchr(c, '|'))) *c++ = 0; else c = ""; if(!c) c = ""; }
		if(strcmp(p[0], name)) continue;
		memset(s, 0, sizeof *s); found = 1;
		q = p[1]; if(!strncasecmp(q, "smb://", 6)) q += 6;
		while(*q == '\\' || *q == '/') q++;
		copy(s->server, sizeof s->server, q);
		for(q = s->server; *q && *q != '/' && *q != '\\'; q++) ;
		if(*q) { *q++ = 0; copy(s->only, sizeof s->only, q); for(q = s->only; *q; q++) if(*q == '/' || *q == '\\') { *q = 0; break; } }
		if((q = strchr(p[2], '\\'))) { *q = 0; copy(s->domain, sizeof s->domain, p[2]); p[2] = q + 1; }
		copy(s->user, sizeof s->user, p[2]); copy(s->password, sizeof s->password, p[3]);
	}
	if(f) fclose(f);
	return found;
}

/* ---- connections to servers, kept a while: the player opens many ---- */
static void drop(struct smb2_context *smb, int polite)
{
	if(!smb) return;
	if(polite) smb2_disconnect_share(smb);
	pthread_mutex_lock(&lock); smb2_destroy_context(smb); pthread_mutex_unlock(&lock);
}
/* libsmb2's own waiting can go on for ever after a refused password */
typedef struct { int done, status; } Joined;
static void joined(struct smb2_context *smb, int status, void *answer, void *mine) { Joined *j = mine; if(!j->done) { j->done = 1; j->status = status; } }
static int connectShare(struct smb2_context *smb, const char *server, const char *share, const char *user, Joined *j)
{
	time_t end = time(0) + 15; struct pollfd p; int r;
	j->done = 0; j->status = -ETIMEDOUT;
	if((r = smb2_connect_share_async(smb, server, share, user, joined, j)) < 0) return r;
	while(!j->done && time(0) < end)
	{
		p.fd = smb2_get_fd(smb); p.events = (short)smb2_which_events(smb); p.revents = 0;
		if(poll(&p, 1, 1000) < 0) return -EIO;
		if(getenv("DBG")) fprintf(stderr, "fd %d events %d got %d nt %x\n", p.fd, p.events, p.revents, smb2_get_nterror(smb));
		if(p.revents && smb2_service(smb, p.revents) < 0) return j->done && j->status ? j->status : -EIO;
	}
	return j->status;
}
static struct smb2_context *join(const Server *s, const char *share, const char *user, const char *password, int *status, char *why, size_t size)
{
	struct smb2_context *smb; Joined j;
	uint32_t nt; int r;
	pthread_mutex_lock(&lock); smb = smb2_init_context(); pthread_mutex_unlock(&lock);
	if(!smb) { *status = 500; copy(why, size, "no memory"); return 0; }
	smb2_set_timeout(smb, 12);
	smb2_set_security_mode(smb, SMB2_NEGOTIATE_SIGNING_ENABLED);
	if(*s->domain) smb2_set_domain(smb, s->domain);
	if(password) { smb2_set_user(smb, user); smb2_set_password(smb, password); }
	if(!(r = connectShare(smb, s->server, share, password ? user : 0, &j))) return smb;
	nt = (uint32_t)smb2_get_nterror(smb);
	*status = r == -ECONNREFUSED && !nt ? 401 : nt == 0xC00000CC ? 404 : nt >> 30 == 3 || r == -EACCES || r == -EPERM ? 401 : 502;
	snprintf(why, size, "%s (%d, %x)", r == -ETIMEDOUT ? "no answer in time" : smb2_get_error(smb), r, nt);
	drop(smb, 0);
	return 0;
}
static struct smb2_context *get(const Server *s, const char *name, const char *share, int fresh, int *status, char *why, size_t size)
{
	struct smb2_context *smb = 0, *old[POOL]; char key[420]; int i, n = 0; time_t now = time(0);
	snprintf(key, sizeof key, "%s|%s|%s", name, share, s->user);
	pthread_mutex_lock(&lock);
	for(i = 0; i < POOL; i++) if(pool[i].smb)
	{
		if(now - pool[i].last > 60) { old[n++] = pool[i].smb; pool[i].smb = 0; }
		else if(!smb && !fresh && !strcmp(pool[i].key, key)) { smb = pool[i].smb; pool[i].smb = 0; }
	}
	pthread_mutex_unlock(&lock);
	while(n) drop(old[--n], 0);
	if(smb) return smb;
	if(*s->user) return join(s, share, s->user, s->password, status, why, size);
	smb = join(s, share, "guest", "", status, why, size);
	return smb || *status == 502 ? smb : join(s, share, 0, 0, status, why, size);
}
static void put(struct smb2_context *smb, const Server *s, const char *name, const char *share)
{
	int i;
	pthread_mutex_lock(&lock);
	for(i = 0; smb && i < POOL; i++) if(!pool[i].smb)
	{
		snprintf(pool[i].key, sizeof pool[i].key, "%s|%s|%s", name, share, s->user);
		pool[i].smb = smb; pool[i].last = time(0); smb = 0;
	}
	pthread_mutex_unlock(&lock);
	drop(smb, 1);
}

/* ---- answers ---- */
static int out(int fd, const char *b, size_t n)
{
	while(n) { ssize_t w = write(fd, b, n); if(w <= 0) return 0; b += w; n -= w; }
	return 1;
}
static void head(int fd, int status, const char *type, uint64_t length, const char *more)
{
	char b[500];
	snprintf(b, sizeof b, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %llu\r\nAccept-Ranges: bytes\r\nConnection: close\r\n%s\r\n", status,
		status < 300 ? "OK" : "Error", type, length, more);
	out(fd, b, strlen(b));
}
static void refuse(int fd, int status, const char *why) { head(fd, status, "text/plain; charset=utf-8", strlen(why), ""); out(fd, why, strlen(why)); }

typedef struct { char *name; uint64_t size; int folder; } Entry;
typedef struct { Entry *e; int n, room; } List;
static void add(List *l, const char *name, uint64_t size, int folder)
{
	if(!name || *name == '.' || *name == '$' || !strcmp(name, "System Volume Information") || strchr(name, '\n')) return;
	if(l->n == l->room) { Entry *e = realloc(l->e, (l->room + 200) * sizeof(Entry)); if(!e) return; l->e = e; l->room += 200; }
	l->e[l->n].name = strdup(name); l->e[l->n].size = size; l->e[l->n].folder = folder; if(l->e[l->n].name) l->n++;
}
static int order(const void *a, const void *b)
{
	const Entry *x = a, *y = b;
	return x->folder != y->folder ? y->folder - x->folder : strcasecmp(x->name, y->name);
}
static void sendList(int fd, List *l)
{
	size_t n = 1, at = 0; int i; char *b;
	qsort(l->e, l->n, sizeof(Entry), order);
	for(i = 0; i < l->n; i++) n += strlen(l->e[i].name) + 30;
	if((b = malloc(n)))
	{
		for(i = 0; i < l->n; i++) at += l->e[i].folder ? sprintf(b + at, "D %s\n", l->e[i].name) : sprintf(b + at, "F %llu %s\n", l->e[i].size, l->e[i].name);
		head(fd, 200, "text/plain; charset=utf-8", at, ""); out(fd, b, at); free(b);
	}
	for(i = 0; i < l->n; i++) free(l->e[i].name);
	free(l->e);
}

/* An answer that is waited for. The library is given a small block that points to it, cleared when the wait is given up:
 * it may still call back while the connection is taken down. */
typedef struct { int done, status; void *got; } Wait;
static int waitFor(struct smb2_context *smb, Wait *w)
{
	struct pollfd p; time_t end = time(0) + 15;
	while(!w->done && time(0) < end)
	{
		p.fd = smb2_get_fd(smb); p.events = (short)smb2_which_events(smb); p.revents = 0;
		if(poll(&p, 1, 1000) < 0) break;
		if(p.revents && smb2_service(smb, p.revents) < 0) break;
	}
	return w->done;
}
static void gotShares(struct smb2_context *smb, int status, void *answer, void *mine)
{
	Wait *w = *(Wait **)mine; struct srvsvc_NetrShareEnum_rep *r = answer; uint32_t i;
	free(mine);
	if(!w) return;
	w->done = 1; w->status = status;
	if(status || !r) return;
	if(r->ses.ShareInfo.Level1.Buffer) for(i = 0; i < r->ses.ShareInfo.Level1.EntriesRead; i++)
	{
		struct srvsvc_SHARE_INFO_1 *one = &r->ses.ShareInfo.Level1.Buffer->share_info_1[i];
		if((one->type & 3) == SHARE_TYPE_DISKTREE && !(one->type & SHARE_TYPE_HIDDEN) && one->netname.utf8 && *one->netname.utf8 && one->netname.utf8[strlen(one->netname.utf8) - 1] != '$') add(w->got, one->netname.utf8, 0, 1);
	}
	smb2_free_data(smb, r);
}
static int shares(struct smb2_context *smb, List *l)
{
	Wait w = {0, 0, 0}, **h = malloc(sizeof *h);
	if(!h) return -1;
	w.got = l; *h = &w;
	if(smb2_share_enum_async(smb, SHARE_INFO_1, gotShares, h)) return -1;
	if(!waitFor(smb, &w)) { *h = 0; return -1; }
	return w.status;
}
/* smb2_opendir() of libsmb2 6.0.0 reads its answer after freeing it when the folder cannot be opened */
static void gotFolder(struct smb2_context *smb, int status, void *answer, void *mine) { Wait *w = *(Wait **)mine; if(w) { w->done = 1; w->status = status; w->got = answer; } }
static struct smb2dir *openFolder(struct smb2_context *smb, const char *path)
{
	Wait w = {0, 0, 0}, **h = malloc(sizeof *h);      /* the library frees h with the folder */
	if(!h) return 0;
	*h = &w;
	if(smb2_opendir_async(smb, path, gotFolder, h)) return 0;
	if(!waitFor(smb, &w)) { *h = 0; return 0; }
	return w.status ? 0 : w.got;
}
static const char *kind(const char *name)
{
	const char *d = strrchr(name, '.');
	if(!d) return "application/octet-stream";
	if(!strcasecmp(d, ".mp4") || !strcasecmp(d, ".m4v")) return "video/mp4";
	if(!strcasecmp(d, ".mov")) return "video/quicktime";
	if(!strcasecmp(d, ".mp3")) return "audio/mpeg";
	if(!strcasecmp(d, ".m4a")) return "audio/mp4";
	if(!strcasecmp(d, ".aac")) return "audio/aac";
	if(!strcasecmp(d, ".wav")) return "audio/wav";
	if(!strcasecmp(d, ".aif") || !strcasecmp(d, ".aiff")) return "audio/aiff";
	return !strcasecmp(d, ".srt") || !strcasecmp(d, ".vtt") ? "text/plain" : "application/octet-stream";
}
static int wrong(struct smb2_context *smb, char *why, size_t size)      /* the status for what just failed */
{
	uint32_t nt = (uint32_t)smb2_get_nterror(smb);
	snprintf(why, size, "%s (%x)", smb2_get_error(smb), nt);
	return nt == 0xC0000022 ? 401 : nt == 0xC0000034 || nt == 0xC000003A || nt == 0xC000000F ? 404 : 502;
}
/* 1 answered, 0 the kept connection was dead: worth another try with a new one */
static int file(int fd, struct smb2_context *smb, const char *path, int body, const char *range, int *status, char *why, size_t size)
{
	struct smb2_stat_64 st; struct smb2fh *f; uint64_t from = 0, to; char more[120] = "", *b; uint32_t most = smb2_get_max_read_size(smb); int part = 0, r;
	if(!(f = smb2_open(smb, path, O_RDONLY))) { *status = wrong(smb, why, size); return 0; }
	if(smb2_fstat(smb, f, &st) < 0) { *status = wrong(smb, why, size); return 0; }
	to = st.smb2_size ? st.smb2_size - 1 : 0;
	if(range && !strncmp(range, "bytes=", 6) && st.smb2_size)
	{
		char *e; range += 6; part = 1;
		if(*range == '-') { uint64_t n = strtoull(range + 1, 0, 10); from = n < st.smb2_size ? st.smb2_size - n : 0; }
		else { from = strtoull(range, &e, 10); if(*e == '-' && isdigit(e[1])) { to = strtoull(e + 1, 0, 10); if(to >= st.smb2_size) to = st.smb2_size - 1; } }
		if(from > to) { smb2_close(smb, f); snprintf(more, sizeof more, "Content-Range: bytes */%llu\r\n", st.smb2_size); head(fd, 416, "text/plain", 0, more); return 1; }
		snprintf(more, sizeof more, "Content-Range: bytes %llu-%llu/%llu\r\n", from, to, st.smb2_size);
	}
	head(fd, part ? 206 : 200, kind(path), st.smb2_size ? to - from + 1 : 0, more);
	if(most > BLOCK || !most) most = BLOCK;
	b = body && st.smb2_size ? malloc(most) : 0;
	while(b && from <= to)
	{
		uint32_t n = to - from + 1 < most ? (uint32_t)(to - from + 1) : most;
		r = smb2_pread(smb, f, (uint8_t *)b, n, from);
		if(r <= 0) { fprintf(stderr, "read failed: %s\n", smb2_get_error(smb)); free(b); *status = -1; return 1; }
		if(!out(fd, b, r)) break;           /* the player has enough */
		from += r;
	}
	free(b); smb2_close(smb, f);
	return 1;
}
static int folder(int fd, struct smb2_context *smb, const char *path, int *status, char *why, size_t size)
{
	List l = {0, 0, 0}; struct smb2dir *d = openFolder(smb, path); struct smb2dirent *e;
	if(!d) { *status = wrong(smb, why, size); return 0; }
	while((e = smb2_readdir(smb, d))) add(&l, e->name, e->st.smb2_size, e->st.smb2_type == SMB2_TYPE_DIRECTORY);
	smb2_closedir(smb, d); sendList(fd, &l);
	return 1;
}

static int digit(int c) { return c >= '0' && c <= '9' ? c - '0' : (c |= 32) >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static void decode(char *c)
{
	char *w = c;
	for(; *c; c++) if(*c == '%' && digit(c[1]) >= 0 && digit(c[2]) >= 0) { *w++ = (char)(digit(c[1]) * 16 + digit(c[2])); c += 2; } else *w++ = *c;
	if(w != c) *w = 0;           /* a constant "" stays untouched */
}
static void answer(int fd)
{
	char q[6000], why[400] = "", *path, *end, *share, *rest, *range; size_t n = 0; ssize_t r; int body, status = 502, list, turn, ok; Server s; struct smb2_context *smb;
	struct timeval wait = {10, 0}, idle = {3600, 0}; int on = 1;
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait); setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &idle, sizeof idle); setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
	for(q[0] = 0; n < sizeof q - 1 && !strstr(q, "\r\n\r\n"); q[n] = 0) if((r = read(fd, q + n, sizeof q - 1 - n)) <= 0) return; else n += r;
	body = !strncmp(q, "GET ", 4);
	if(!body && strncmp(q, "HEAD ", 5)) { refuse(fd, 405, "GET only"); return; }
	path = strchr(q, ' ') + 1;
	if(*path != '/' || !(end = strchr(path, ' '))) { refuse(fd, 400, "bad request"); return; }
	*end = 0; range = strcasestr(end + 1, "\r\nRange:");
	if(range) { range += 8; while(*range == ' ') range++; if((end = strchr(range, '\r'))) *end = 0; }
	path++; list = !*path || path[strlen(path) - 1] == '/';
	if((share = strchr(path, '/'))) *share++ = 0; else share = "";
	if((rest = strchr(share, '/'))) *rest++ = 0; else rest = "";
	decode(path); decode(share); decode(rest);
	if(!find(path, &s)) { refuse(fd, 404, "no such server in the list"); return; }
	if(!*share && *s.only)
	{
		List l = {0, 0, 0}; add(&l, s.only, 0, 1); sendList(fd, &l); return;
	}
	n = strlen(rest); if(n && rest[n - 1] == '/') rest[n - 1] = 0;
	for(turn = 0; turn < 2; turn++)
	{
		if(!(smb = get(&s, path, *share ? share : "IPC$", turn, &status, why, sizeof why))) break;
		if(!*share)
		{
			List l = {0, 0, 0};
			ok = !shares(smb, &l);
			if(ok) sendList(fd, &l); else { status = 502; snprintf(why, sizeof why, "share list: %s", smb2_get_error(smb)); }
		}
		else ok = list ? folder(fd, smb, rest, &status, why, sizeof why) : file(fd, smb, rest, body, range, &status, why, sizeof why);
		if(ok && !*share) { drop(smb, 1); return; }          /* a list of shares needs a connection of its own */
		if(ok && status != -1) { put(smb, &s, path, *share ? share : "IPC$"); return; }
		if(ok) { drop(smb, 0); return; }
		drop(smb, 0);
		if(status == 401 || status == 404) break;
	}
	refuse(fd, status, why);
}
static void *serve(void *p) { int fd = (int)(long)p; answer(fd); shutdown(fd, SHUT_RDWR); close(fd); return 0; }
int main(void)
{
	struct sockaddr_in a; int on = 1, fd, s = socket(AF_INET, SOCK_STREAM, 0);
	signal(SIGPIPE, SIG_IGN);
	memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = htons(PORT); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
	if(bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 16)) { perror("latvshare"); return 1; }
	for(;;)
	{
		pthread_t t;
		if((fd = accept(s, 0, 0)) < 0) { usleep(100000); continue; }
		if(pthread_create(&t, 0, serve, (void *)(long)fd)) close(fd); else pthread_detach(t);
	}
}
