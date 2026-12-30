/* latvfiles: does the file work of the File app (../apps/LegacyFiles.c), as root because the home screen runs as mobile.
 * Listens on a socket file only the home screen (mobile) and root can open; nothing reaches it from the network.
 * latvfiles with arguments asks the running one, for use over SSH: latvfiles list /var/mobile
 *
 * Request:  op \0 argument \0 argument \0 argument \0 \0-byte EOT (4)
 *   list D | info P | read P | mkdir D name | rename P name | delete P | copy P D how | move P D how     how: "", replace, both
 * Answer: records, each ended by \0. "P done total" while working; the last is "=" (done), "?file" or "?folder" (that name is
 * taken: ask again with how) or "!why". To stop a copy or a count, close the sending side: what was written is removed, then the answer comes.
 *
 * Never: follows links when it deletes or copies, crosses into another volume when it deletes, touches the folders at the
 * top of the disk, removes an original before its copy is complete, writes over a file before the new one is complete. */
#include "darwin.h"

#define SOCKET "/var/run/latvfiles.sock"
#define MOBILE 501
#define PATH 1024
#define BLOCK (256 * 1024)
#define SPARE (20LL << 20)                    /* left free on the volume */
struct sockaddr_un { uint8_t sun_len, sun_family; char sun_path[104]; };
struct stat { int st_dev; mode_t st_mode, st_nlink; uint64_t st_ino; uid_t st_uid; gid_t st_gid; int st_rdev; struct timespec st_atim, st_mtim, st_ctim, st_birthtim;
	off_t st_size, st_blocks; int st_blksize; unsigned st_flags, st_gen; int st_lspare; int64_t st_qspare[2]; };
struct statvfs { unsigned long f_bsize, f_frsize; unsigned f_blocks, f_bfree, f_bavail, f_files, f_ffree, f_favail; unsigned long f_fsid, f_flag, f_namemax; };
struct dirent { uint64_t d_ino, d_seekoff; uint16_t d_reclen, d_namlen; uint8_t d_type; char d_name[1024]; };
struct passwd { char *pw_name; }; struct group { char *gr_name; };
typedef struct DIR DIR;
extern int stat(const char *, struct stat *), lstat(const char *, struct stat *), fstat(int, struct stat *), statvfs(const char *, struct statvfs *), mkdir(const char *, mode_t), rmdir(const char *), rename(const char *, const char *),
	symlink(const char *, const char *), chown(const char *, uid_t, gid_t), lchown(const char *, uid_t, gid_t), utimes(const char *, const struct timeval *), closedir(DIR *), getpeereid(int, uid_t *, gid_t *),
	copyfile(const char *, const char *, void *, unsigned), fsync(int); extern ssize_t recv(int, void *, size_t, int);
extern ssize_t readlink(const char *, char *, size_t); extern DIR *opendir(const char *); extern struct dirent *readdir(DIR *); extern char *realpath(const char *, char *);
extern struct passwd *getpwuid(uid_t); extern struct group *getgrgid(gid_t); extern mode_t umask(mode_t); extern size_t strftime(char *, size_t, const char *, const struct tm *);
#define KIND(s) ((s).st_mode & 0170000)
#define DIRECTORY 0040000
#define REGULAR 0100000
#define LINK 0120000
#define COPYFILE_XATTR 4
#define COPYFILE_ACL 1

typedef struct { int fd, gone, stop, dev; long long done, total; int items; struct timeval last; char why[300]; } Job;

/* ---- answers ---- */
static int out(int fd, const char *b, size_t n) { while(n) { ssize_t r = write(fd, b, n); if(r < 0 && errno == EINTR) continue; if(r <= 0) return 0; b += r; n -= r; } return 1; }
static void say(Job *j, const char *how, ...)
{
	char t[2300]; va_list a; int n;
	va_start(a, how); n = vsnprintf(t, sizeof t, how, a); va_end(a);
	if(n >= (int)sizeof t) n = sizeof t - 1;
	if(!j->gone && !out(j->fd, t, n + 1)) j->gone = 1;
}
static int fail(Job *j, const char *what, const char *path)       /* keeps the first reason */
{
	int e = errno; const char *n = path ? strrchr(path, '/') : 0;
	if(!*j->why) snprintf(j->why, sizeof j->why, "%s%s%.120s: %s", what, path ? " " : "", n && n[1] ? n + 1 : path ? path : "", strerror(e));
	return 0;
}
static int refuse(Job *j, const char *why) { if(!*j->why) snprintf(j->why, sizeof j->why, "%s", why); return 0; }
static int halted(Job *j) { char b; if(!j->gone && !j->stop && !recv(j->fd, &b, 1, 0x82)) j->stop = 1; return j->gone || j->stop; }   /* 0x82: look, do not wait */
static void progress(Job *j)
{
	struct timeval t; gettimeofday(&t, 0);
	if((t.tv_sec - j->last.tv_sec) * 1000000LL + t.tv_usec - j->last.tv_usec < 250000) return;
	j->last = t; say(j, "P %lld %lld", j->done, j->total);
}

/* ---- names ---- */
static int goodName(const char *n) { return *n && !strchr(n, '/') && strcmp(n, ".") && strcmp(n, "..") && strlen(n) < 256; }
static int join(char *to, const char *dir, const char *name) { return snprintf(to, PATH, "%s/%s", strcmp(dir, "/") ? dir : "", name) < PATH; }
/* The item itself with its folder's true path: links on the way are followed, the item is not. */
static int place(Job *j, const char *path, char *to)
{
	char dir[PATH], real[PATH], *slash;
	if(*path != '/' || strlen(path) >= PATH) return refuse(j, "Percorso non valido");
	strcpy(dir, path); while(strlen(dir) > 1 && dir[strlen(dir) - 1] == '/') dir[strlen(dir) - 1] = 0;
	slash = strrchr(dir, '/');
	if(!slash[1]) return refuse(j, "Il disco stesso non si tocca");
	*slash = 0;
	if(!goodName(slash + 1)) return refuse(j, "Percorso non valido");
	if(!realpath(*dir ? dir : "/", real)) return fail(j, "Cartella non trovata", path);
	return join(to, real, slash + 1) ? 1 : refuse(j, "Percorso troppo lungo");
}
/* Without these the Apple TV does not start or loses everything: refused, whoever asks. */
static int movable(Job *j, const char *p)
{
	static const char *const fixed[] = {"/private/var/mobile", "/private/var/root", "/private/var/stash", "/private/var/stash/Applications", "/private/var/stash/Applications/AppleTV.app", "/System/Library", "/System/Library/Caches",
		"/System/Library/CoreServices", "/System/Library/Frameworks", "/System/Library/PrivateFrameworks", "/System/Library/LaunchDaemons", "/usr/lib", "/usr/libexec", "/usr/bin", "/usr/sbin", 0};
	struct stat s, up; char dir[PATH]; int i, top; char *slash;
	if(lstat(p, &s)) return fail(j, "Non trovato", p);
	strcpy(dir, p); slash = strrchr(dir, '/'); if(slash == dir) slash[1] = 0; else *slash = 0;
	top = !strcmp(dir, "/") || !strcmp(dir, "/private");
	if(top && KIND(s) != REGULAR) return refuse(j, "Cartella di base del sistema: non si può spostare, rinominare o eliminare");
	if(!stat(dir, &up) && up.st_dev != s.st_dev) return refuse(j, "È un disco, non una cartella");
	for(i = 0; fixed[i]; i++) if(!strcmp(p, fixed[i])) return refuse(j, "Senza questa cartella l'Apple TV non parte più: operazione rifiutata");
	return 1;
}

/* ---- folders ---- */
typedef struct { char **name; int n, room; } Names;
static int addName(Names *l, const char *c)
{
	char **more;
	if(l->n == l->room) { more = realloc(l->name, (l->room + 64) * 2 * sizeof *more); if(!more) return 0; l->name = more; l->room = (l->room + 64) * 2; }
	return (l->name[l->n] = strdup(c)) ? ++l->n : 0;
}
static void freeNames(Names *l) { while(l->n) free(l->name[--l->n]); free(l->name); l->name = 0; l->room = 0; }
static int names(Job *j, const char *path, Names *l)               /* all of them first: the folder changes meanwhile, and open folders are few */
{
	DIR *d = opendir(path); struct dirent *e; int ok = 1;
	memset(l, 0, sizeof *l);
	if(!d) return fail(j, "Non si apre", path);
	while(ok && (e = readdir(d))) if(strcmp(e->d_name, ".") && strcmp(e->d_name, "..")) ok = addName(l, e->d_name);
	closedir(d);
	if(!ok) { freeNames(l); return refuse(j, "Memoria esaurita"); }
	return 1;
}
static int byName(const void *a, const void *b)                    /* folders first, then by name; each is "D size time name" */
{
	const char *x = *(char *const *)a, *y = *(char *const *)b; int c, f = (*x | 32) == 'd', g = (*y | 32) == 'd', i;
	if(f != g) return g - f;
	for(i = 0; i < 3; i++) { x = strchr(x, ' ') + 1; y = strchr(y, ' ') + 1; }
	c = strcasecmp(x, y); return c ? c : strcmp(x, y);
}
/* D folder, F file, S something else; small letters: a link to that; x a link to nothing */
static int list(Job *j, const char *asked)
{
	char real[PATH], p[PATH], line[1400]; Names l, o = {0, 0, 0}; struct stat s, t; int i;
	if(*asked != '/') return refuse(j, "Percorso non valido");
	if(!realpath(asked, real)) return fail(j, "Non trovata", asked);
	if(!names(j, real, &l)) return 0;
	say(j, "@%s", real);
	for(i = 0; i < l.n; i++)
	{
		int k;
		if(!join(p, real, l.name[i]) || lstat(p, &s)) continue;
		if(KIND(s) == LINK) { k = stat(p, &t) ? 'x' : KIND(t) == DIRECTORY ? 'd' : KIND(t) == REGULAR ? 'f' : 's'; if(k == 'f') s.st_size = t.st_size; }
		else k = KIND(s) == DIRECTORY ? 'D' : KIND(s) == REGULAR ? 'F' : 'S';
		snprintf(line, sizeof line, "%c %lld %ld %s", k, (long long)s.st_size, s.st_mtim.tv_sec, l.name[i]);
		if(!addName(&o, line)) break;
	}
	qsort(o.name, o.n, sizeof *o.name, byName);
	for(i = 0; i < o.n; i++) say(j, "%s", o.name[i]);
	freeNames(&l); freeNames(&o);
	return 1;
}

/* ---- walking: p is one buffer that grows and shrinks ---- */
static int measure(Job *j, char *p, int strict)                    /* strict: for a copy, only what can be copied */
{
	struct stat s; Names l; size_t n = strlen(p); int i, ok = 1;
	if(halted(j)) return refuse(j, "Annullato");
	if(lstat(p, &s)) return fail(j, "Non trovato", p);
	j->items++;
	if(KIND(s) == REGULAR) j->total += s.st_size;
	if(strict && KIND(s) != REGULAR && KIND(s) != DIRECTORY && KIND(s) != LINK) { errno = ENOTSUP; return fail(j, "Non è un file normale:", p); }
	if(KIND(s) != DIRECTORY || s.st_dev != j->dev) { if(strict && s.st_dev != j->dev) return refuse(j, "Contiene un altro disco"); return 1; }
	{ struct timeval t; gettimeofday(&t, 0); if(!strict && t.tv_sec != j->last.tv_sec) { j->last = t; say(j, "P %d 0", j->items); } }
	if(!names(j, p, &l)) return 0;
	for(i = 0; ok && i < l.n; i++) { if(n + strlen(l.name[i]) + 2 > PATH) ok = refuse(j, "Percorso troppo lungo"); else { p[n] = '/'; strcpy(p + n + 1, l.name[i]); ok = measure(j, p, strict); } p[n] = 0; }
	freeNames(&l);
	return ok;
}
static int removeAll(Job *j, char *p)
{
	struct stat s; Names l; size_t n = strlen(p); int i, ok = 1;
	if(lstat(p, &s)) return fail(j, "Non trovato", p);
	if(s.st_dev != j->dev) return refuse(j, "Contiene un altro disco");
	if(KIND(s) != DIRECTORY) { if(unlink(p)) return fail(j, "Non si elimina", p); j->done++; progress(j); return 1; }
	if(!names(j, p, &l)) return 0;
	for(i = 0; ok && i < l.n; i++) { if(n + strlen(l.name[i]) + 2 > PATH) ok = refuse(j, "Percorso troppo lungo"); else { p[n] = '/'; strcpy(p + n + 1, l.name[i]); ok = removeAll(j, p); } p[n] = 0; }
	freeNames(&l);
	if(ok && rmdir(p)) return fail(j, "Non si elimina", p);
	if(ok) { j->done++; progress(j); }
	return ok;
}
static void dates(const char *p, const struct stat *s)
{
	struct timeval t[2]; t[0].tv_sec = s->st_atim.tv_sec; t[1].tv_sec = s->st_mtim.tv_sec; t[0].tv_usec = t[1].tv_usec = 0; utimes(p, t);
}
static int copyFile(Job *j, const char *from, const char *to, const struct stat *s)
{
	int f = open(from, O_RDONLY), t, ok = 1; ssize_t r = 0; long long had = 0; char *b;
	if(f < 0) return fail(j, "Non si legge", from);
	t = open(to, O_WRONLY | O_CREAT | O_EXCL, 0600);
	if(t < 0) { fail(j, "Non si scrive", to); close(f); return 0; }
	b = malloc(BLOCK); if(!b) ok = refuse(j, "Memoria esaurita");
	while(ok && (r = read(f, b, BLOCK)) > 0) { if(!out(t, b, r)) ok = fail(j, "Non si scrive", to); had += r; j->done += r; progress(j); if(halted(j)) ok = refuse(j, "Annullato"); }
	if(ok && r < 0) ok = fail(j, "Non si legge", from);
	if(ok && had != s->st_size) ok = refuse(j, "Il file è cambiato durante la copia");
	if(ok && fsync(t)) ok = fail(j, "Non si scrive", to);
	free(b); close(f); if(close(t) && ok) ok = fail(j, "Non si scrive", to);
	if(ok) { copyfile(from, to, 0, COPYFILE_XATTR | COPYFILE_ACL); if(chown(to, s->st_uid, s->st_gid) || chmod(to, s->st_mode & 07777)) ok = fail(j, "Permessi non copiati", to); dates(to, s); }
	return ok;
}
#ifdef TRIAL                                  /* a build for trying the refusals: says = where it would have gone ahead */
#define GO return 1
#else
#define GO
#endif
static int copyAll(Job *j, char *from, char *to)                   /* to does not exist yet */
{
	struct stat s; Names l; size_t n = strlen(from), m = strlen(to); int i, ok = 1; char *where; ssize_t r;
	if(halted(j)) return refuse(j, "Annullato");
	if(lstat(from, &s)) return fail(j, "Non trovato", from);
	if(KIND(s) == REGULAR) return copyFile(j, from, to, &s);
	if(KIND(s) == LINK)
	{
		if(!(where = malloc(PATH))) return refuse(j, "Memoria esaurita");           /* not on the stack: this function calls itself */
		if((r = readlink(from, where, PATH - 1)) < 0) ok = fail(j, "Non si legge", from);
		else { where[r] = 0; if(symlink(where, to)) ok = fail(j, "Non si scrive", to); else lchown(to, s.st_uid, s.st_gid); }
		free(where); return ok;
	}
	if(KIND(s) != DIRECTORY) { errno = ENOTSUP; return fail(j, "Non è un file normale:", from); }
	if(!names(j, from, &l)) return 0;
	if(mkdir(to, 0700)) { fail(j, "Non si crea", to); freeNames(&l); return 0; }
	for(i = 0; ok && i < l.n; i++)
	{
		size_t k = strlen(l.name[i]);
		if(n + k + 2 > PATH || m + k + 2 > PATH) ok = refuse(j, "Percorso troppo lungo");
		else { from[n] = to[m] = '/'; strcpy(from + n + 1, l.name[i]); strcpy(to + m + 1, l.name[i]); ok = copyAll(j, from, to); }
		from[n] = to[m] = 0;
	}
	freeNames(&l);
	if(ok) { copyfile(from, to, 0, COPYFILE_XATTR | COPYFILE_ACL); if(chown(to, s.st_uid, s.st_gid) || chmod(to, s.st_mode & 07777)) ok = fail(j, "Permessi non copiati", to); dates(to, &s); }
	return ok;
}

/* ---- the operations ---- */
static int transfer(Job *j, const char *asked, const char *dir, const char *how, int move)
{
	static int count; char from[PATH], in[PATH], to[PATH], part[PATH], name[256], work[PATH]; const char *dot; struct stat s, t, d; struct statvfs v; int i, ok, taken, whole, stem; Job r;
	if(!place(j, asked, from) || (move && !movable(j, from))) return 0;
	if(lstat(from, &s)) return fail(j, "Non trovato", asked);
	if(!realpath(dir, in)) return fail(j, "Cartella non trovata", dir);
	if(stat(in, &d) || KIND(d) != DIRECTORY) return refuse(j, "La destinazione non è una cartella");
	GO;
	i = strlen(from);
	if(KIND(s) == DIRECTORY && !strncmp(in, from, i) && (!in[i] || in[i] == '/')) return refuse(j, "Una cartella non può finire dentro se stessa");
	strcpy(name, strrchr(from, '/') + 1);
	if(!join(to, in, name)) return refuse(j, "Percorso troppo lungo");
	taken = !lstat(to, &t);
	if(taken && t.st_dev == s.st_dev && t.st_ino == s.st_ino && move) return refuse(j, "È già in questa cartella");
	if(taken && t.st_dev == s.st_dev && t.st_ino == s.st_ino) how = "both";                /* a copy beside the original */
	if(taken && !strcmp(how, "both"))
	{
		dot = KIND(s) == DIRECTORY ? 0 : strrchr(name, '.'); if(dot == name) dot = 0;
		stem = dot ? dot - name : (int)strlen(name); if(stem > 240) stem = 240;
		for(i = 2; taken && i < 1000; i++)
		{
			char other[300]; snprintf(other, sizeof other, "%.*s %d%s", stem, name, i, dot ? dot : "");
			if(strlen(other) > 255 || !join(to, in, other)) return refuse(j, "Nome troppo lungo");
			taken = !lstat(to, &t);
		}
		if(taken) return refuse(j, "Troppe copie con questo nome");
	}
	else if(taken && (strcmp(how, "replace") || KIND(t) == DIRECTORY || KIND(s) == DIRECTORY)) { say(j, KIND(t) == DIRECTORY || KIND(s) == DIRECTORY ? "?folder" : "?file"); return -1; }
	if(move && s.st_dev == d.st_dev) return rename(from, to) ? fail(j, "Non si sposta", from) : 1;
	j->dev = s.st_dev; strcpy(work, from); j->total = 0; j->items = 0;
	if(!measure(j, work, 1)) return 0;
	if(statvfs(in, &v)) return fail(j, "Spazio libero sconosciuto", in);
	if(j->total + SPARE > (long long)v.f_bavail * v.f_frsize) return refuse(j, "Spazio insufficiente sul disco di destinazione");
	whole = snprintf(part, sizeof part, "%s/.latvfiles-%d-%d", strcmp(in, "/") ? in : "", (int)getpid(), ++count);
	if(whole >= PATH) return refuse(j, "Percorso troppo lungo");
	strcpy(work, from); ok = copyAll(j, work, part);
	if(ok && halted(j)) ok = refuse(j, "Annullato");
	if(ok && !taken && !lstat(to, &t)) ok = refuse(j, "Nel frattempo e' comparso un file con lo stesso nome");
	if(ok && rename(part, to)) ok = fail(j, "Non si scrive", to);
	if(!ok) { if(!lstat(part, &t)) { memset(&r, 0, sizeof r); r.gone = 1; r.dev = t.st_dev; removeAll(&r, part); } return 0; }
	if(move) { strcpy(work, from); if(!removeAll(j, work)) { char why[300]; strcpy(why, j->why); snprintf(j->why, sizeof j->why, "Copiato, ma l'originale è rimasto. %.200s", why); return 0; } }
	return 1;
}
static const char *size(char *t, long long n)
{
	static const char *const unit[] = {"byte", "KB", "MB", "GB"}; double d = n; int i = 0;
	while(d >= 1000 && i < 3) { d /= 1000; i++; }
	if(i) snprintf(t, 40, "%.1f %s", d, unit[i]); else snprintf(t, 40, "%lld byte", n);
	return t;
}
static int info(Job *j, const char *asked)
{
	char p[PATH], work[PATH], t[80]; struct stat s; struct statvfs v; struct passwd *u; struct group *g; ssize_t r; int k; time_t when;
	if(!strcmp(asked, "/")) strcpy(p, "/"); else if(!place(j, asked, p)) return 0;
	if(lstat(p, &s)) return fail(j, "Non trovato", asked);
	k = KIND(s); j->dev = s.st_dev; strcpy(work, p[1] ? p : "");
	if(k == DIRECTORY && !p[1]) strcpy(work, "/.");
	if(!measure(j, work, 0) && halted(j)) return 0;
	say(j, "Percorso\t%s", p);
	say(j, "Tipo\t%s", k == DIRECTORY ? "Cartella" : k == REGULAR ? "File" : k == LINK ? "Collegamento" : "Speciale");
	if(k == LINK && (r = readlink(p, work, sizeof work - 1)) >= 0) { work[r] = 0; say(j, "Porta a\t%s", work); }
	say(j, "Dimensione\t%s", size(t, j->total));
	if(k == DIRECTORY) say(j, *j->why ? "Contiene\t%d elementi (non tutto leggibile)" : "Contiene\t%d elementi", j->items - 1);
	when = s.st_mtim.tv_sec; strftime(t, sizeof t, "%d/%m/%Y %H:%M", localtime(&when)); say(j, "Modificato\t%s", t);
	u = getpwuid(s.st_uid); g = getgrgid(s.st_gid);
	say(j, "Proprietario\t%s:%s", u ? u->pw_name : "?", g ? g->gr_name : "?"); say(j, "Permessi\t%04o", s.st_mode & 07777);
	if(!statvfs(p, &v)) say(j, "Spazio libero sul disco\t%s", size(t, (long long)v.f_bavail * v.f_frsize));
	*j->why = 0; return 1;
}
static int readText(Job *j, const char *path)                      /* the first 64 KB, a record per line */
{
	char *b, *c, *e; int f, bad = 0; ssize_t r, i; struct stat s;
	if(stat(path, &s)) return fail(j, "Non trovato", path);
	if(KIND(s) != REGULAR) return refuse(j, "Non è un file");
	if((f = open(path, O_RDONLY)) < 0) return fail(j, "Non si legge", path);
	b = malloc(65537); r = b ? read(f, b, 65536) : -1; close(f);
	if(r < 0) { free(b); return refuse(j, "Non si legge"); }
	b[r] = 0;
	for(i = 0; i < r; i++) if((unsigned char)b[i] < 32 && b[i] != '\n' && b[i] != '\r' && b[i] != '\t' && b[i] != 27) bad++;
	if(bad) { free(b); return refuse(j, "Questo file non è testo"); }
	for(c = b; c && *c; c = e)
	{
		if((e = strchr(c, '\n'))) *e++ = 0;
		for(i = 0; c[i]; i++) if(c[i] == '\r' || c[i] == 27 || c[i] == '\t') c[i] = ' ';
		say(j, "L%s", c);
	}
	if(s.st_size > r) say(j, "L[continua: mostrati i primi 64 KB di %lld]", (long long)s.st_size);
	free(b); return 1;
}
static int work(Job *j, char **a)
{
	char p[PATH], to[PATH]; struct stat s, t;
	if(!strcmp(a[0], "list")) return list(j, a[1]);
	if(!strcmp(a[0], "info")) return info(j, a[1]);
	if(!strcmp(a[0], "read")) return readText(j, a[1]);
	if(!strcmp(a[0], "copy") || !strcmp(a[0], "move")) return transfer(j, a[1], a[2], a[3], *a[0] == 'm');
	if(!strcmp(a[0], "mkdir"))
	{
		if(!goodName(a[2])) return refuse(j, "Nome non valido");
		if(!realpath(a[1], p) || stat(p, &s)) return fail(j, "Cartella non trovata", a[1]);
		if(!join(to, p, a[2])) return refuse(j, "Percorso troppo lungo");
		if(mkdir(to, 0755)) return fail(j, "Non si crea", to);
		chown(to, s.st_uid, s.st_gid); return 1;                       /* as the folder it is in */
	}
	if(!strcmp(a[0], "rename"))
	{
		if(!goodName(a[2])) return refuse(j, "Nome non valido");
		if(!place(j, a[1], p) || !movable(j, p)) return 0;
		GO;
		strcpy(to, p); strrchr(to, '/')[1] = 0;
		if(strlen(to) + strlen(a[2]) >= PATH) return refuse(j, "Percorso troppo lungo");
		strcat(to, a[2]);
		if(!strcmp(p, to)) return 1;
		if(!lstat(to, &t)) return refuse(j, "Esiste già un elemento con questo nome");
		return rename(p, to) ? fail(j, "Non si rinomina", p) : 1;
	}
	if(!strcmp(a[0], "delete"))
	{
		if(!place(j, a[1], p) || !movable(j, p) || lstat(p, &s)) return *j->why ? 0 : fail(j, "Non trovato", a[1]);
		GO;
		j->dev = s.st_dev; return removeAll(j, p);
	}
	return refuse(j, "Richiesta sconosciuta");
}
static void *serve(void *x)
{
	static char none[] = ""; char q[4 * PATH], *a[4] = {none, none, none, none}, *c; size_t n = 0; ssize_t r; int i, ok; Job j; uid_t u; gid_t g; struct timeval wait = {10, 0}; int on = 1;
	memset(&j, 0, sizeof j); j.fd = (int)(long)x;
	setsockopt(j.fd, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof wait); setsockopt(j.fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof on);
	if(getpeereid(j.fd, &u, &g) || (u && u != MOBILE)) { close(j.fd); return 0; }
	while(n < sizeof q && (!n || q[n - 1] != 4)) { if((r = read(j.fd, q + n, sizeof q - n)) <= 0) { close(j.fd); return 0; } n += r; }
	if(q[n - 1] == 4 && n > 1 && !q[n - 2])
	{
		for(i = 0, c = q; i < 4 && c < q + n - 1; i++, c += strlen(c) + 1) a[i] = c;
		ok = work(&j, a);
		if(!ok) { fprintf(stderr, "%s failed: %s\n", a[0], j.why); say(&j, "!%s", *j.why ? j.why : "Annullato"); } else if(ok > 0) say(&j, "=");
	}
	close(j.fd); return 0;
}
static int ask(int fd, int argc, char **argv)                      /* the command line */
{
	char b[4096]; ssize_t r, i; int k, last = 0, start = 1, bad = 1;
	for(k = 1; k < argc; k++) out(fd, argv[k], strlen(argv[k]) + 1);
	b[0] = 4; out(fd, b, 1);
	while((r = read(fd, b, sizeof b)) > 0)
	{
		for(i = 0; i < r; i++) { if(start) last = b[i]; start = !b[i]; if(start) { bad = last != '='; b[i] = '\n'; } }
		out(1, b, r);
	}
	return bad;
}
int main(int argc, char **argv)
{
	struct sockaddr_un a; int fd, s = socket(1, SOCK_STREAM, 0);
	memset(&a, 0, sizeof a); a.sun_len = sizeof a; a.sun_family = 1; strcpy(a.sun_path, SOCKET);
	signal(SIGPIPE, SIG_IGN);
	if(argc > 1) { if(connect(s, (struct sockaddr *)&a, sizeof a)) { perror("latvfiles"); return 1; } return ask(s, argc, argv); }
	unlink(SOCKET); umask(0177);
	if(bind(s, (struct sockaddr *)&a, sizeof a) || chown(SOCKET, MOBILE, MOBILE) || listen(s, 8)) { perror("latvfiles"); return 1; }
	umask(022);
	for(;;)
	{
		pthread_t t;
		if((fd = accept(s, 0, 0)) < 0) { usleep(100000); continue; }
		if(pthread_create(&t, 0, serve, (void *)(long)fd)) close(fd); else pthread_detach(t);
	}
}
