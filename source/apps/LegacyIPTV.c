/* LegacyIPTV and, built with FILES (LegacyVideo.c), LegacyVideo, and with CAST (LegacyCast.c), LegacyCast: apps for the Apple TV 3 home screen that list
 * things to watch and play them with the system's AVPlayer, so with its HTTPS and hardware H.264.
 * IPTV: M3U playlists from /var/mobile/Library/IPTV/playlists.txt, one "Name|address" per line.
 * Video: the .mp4, .m4v, .mov and music files in FOLDER and on network shares (../smb/share.c brings those), with the
 * place where each was left.
 * Cast: what a computer or phone on the home network sends (cast.h). player.h has what is on the screen while something plays.
 *
 * Remote. Lists: up/down, left/right a page, Select opens, Menu back. Playing: Play/Pause pauses, left/right go back or on
 * (hold for more), Select opens the options (subtitles, audio), Menu back; IPTV: up/down change channel. */
#ifdef FILES
#define APP_FILE "LegacyVideo"
#define APP_CLASS "LATVVideo"
#define APP_KEY "com.apple.frontrow.appliance.legacyvideo"
#define APP_NAME "Video"
#elif defined(CAST)
#define APP_FILE "LegacyCast"
#define APP_CLASS "LATVCast"
#define APP_KEY "com.apple.frontrow.appliance.legacycast"
#define APP_NAME "Cast"
#else
#define APP_FILE "LegacyIPTV"
#define APP_CLASS "LATVIPTV"
#define APP_KEY "com.apple.frontrow.appliance.legacyiptv"
#define APP_NAME "Internet TV"
#endif
#define APP_SELS "latvFast:", "textDidEndEditing:", "textDidChange:", "latvAsk", "latvTick:", "connection:didReceiveData:", "connectionDidFinishLoading:", "connection:didFailWithError:", "connection:didReceiveResponse:", "resourceLoader:shouldWaitForLoadingOfRequestedResource:"
#define APP_IMPS (IMP)fast, (IMP)typed, (IMP)typing, (IMP)askNext, (IMP)tick, (IMP)gotData, (IMP)gotAll, (IMP)gotError, (IMP)gotAnswer, (IMP)serve
#define APP_TYPES "v@:@", "v@:@", "v@:@", "v@:", "v@:@", "v@:@@", "v@:@", "v@:@@", "v@:@@", "c@:@@"
#include "app.h"

#define LISTS "/var/mobile/Library/IPTV/playlists.txt"
#define ANIME "/Library/Application Support/LegacyATV/anime.m3u"
#define DEFAULTS "# Una playlist M3U per riga: Nome|indirizzo\nItalia (canali gratuiti)|https://raw.githubusercontent.com/Free-TV/IPTV/master/playlists/playlist_italy.m3u8\nAnime|" ANIME "\n"
#define FOLDER "/var/mobile/Media/Film"
#define PLACES "/var/mobile/Library/LegacyVideo.plist"
#define SHARES "/var/mobile/Library/LegacyVideo.shares"
#define HELPER "http://127.0.0.1:9092/"
#define ROWS 11
#define ROWH 74.0f
#define TOP 196.0f

enum { Film, Folder, Local, Add, Remove };
typedef struct { char *name, *url, *sub; int kind; } Item;             /* sub: address of a subtitle file, or 0 */
typedef struct { long long value; int scale; unsigned flags; long long epoch; } Time;
typedef struct { float w, h; } Size;
static Item *lists, *channels, *subs;
static int listCount, channelCount, subCount, answered;                /* answered: the HTTP status */
enum { Lists, Channels, Playing } static mode;
static int listAt, channelAt, firstRow, waited, ticks, shown, paused, failed;
static id title, message, bar, number, rows[ROWS], data, connection, player, item, layer, timer;
static id master, base;                      /* master: a corrected playlist, base: the address it came from */
static int fixing;                           /* 0 not tried, 1 fetching the playlist, 2 done */
extern struct dispatch_queue_s _dispatch_main_q;
static void useFixed(void), backToList(void), draw(void), subData(id d), stopSubs(void);
static id subConnection, subBytes;
#ifdef CAST
static void castStopped(void), castFast(int status, double now), startCast(void); static int castIsPhoto(void);
#endif
/* ---- playlists ---- */
static void add(Item **to, int *n, const char *name, const char *url)
{
	*to = realloc(*to, (*n + 1) * sizeof(Item));
	(*to)[*n].name = strdup(name); (*to)[*n].url = strdup(url); (*to)[*n].sub = 0; (*to)[*n].kind = Film; (*n)++;
}
static void empty(Item **of, int *n)
{
	while(*n) { (*n)--; free((*of)[*n].name); free((*of)[*n].url); free((*of)[*n].sub); }
}
static char *trim(char *c)
{
	char *e;
	while(*c == ' ' || *c == '\t') c++;
	for(e = c + strlen(c); e > c && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t'); ) *--e = 0;
	return c;
}
static void readLists(void)
{
	char line[1200], *c, *p;
	FILE *f = fopen(LISTS, "r");
	if(!f) { mkdir("/var/mobile/Library/IPTV", 0755); note(LISTS, DEFAULTS); f = fopen(LISTS, "r"); }
	empty(&lists, &listCount);
	while(f && fgets(line, sizeof line, f))
	{
		c = trim(line);
		if(*c == '#' || !(p = strchr(c, '|'))) continue;
		*p = 0; add(&lists, &listCount, trim(c), trim(p + 1));
	}
	if(f) fclose(f);
}
#ifdef FILES
static int playable(const char *name)
{
	static const char *const kinds[] = {".mp4", ".m4v", ".mov", ".mp3", ".m4a", ".aac", ".wav", ".aif", ".aiff", 0};
	const char *dot = strrchr(name, '.'), *slash = strrchr(name, '/');
	int i;
	if(!dot || (slash ? slash[1] : name[0]) == '.') return 0;
	for(i = 0; kinds[i]; i++) if(!strcasecmp(dot, kinds[i])) return 1;
	return 0;
}
static void readFolder(void)
{
	id all = MSG1(MSG(CLS("NSFileManager"), "defaultManager"), "subpathsAtPath:", str(FOLDER));
	int i, n;
	all = CALL(id, (id, SEL, SEL))(all, S("sortedArrayUsingSelector:"), S("localizedCaseInsensitiveCompare:"));
	n = all ? CALL(int, (id, SEL))(all, S("count")) : 0;
	empty(&channels, &channelCount);
	for(i = 0; i < n; i++)
	{
		id one = CALL(id, (id, SEL, unsigned))(all, S("objectAtIndex:"), i);
		if(playable(utf8(one))) add(&channels, &channelCount, utf8(MSG(MSG(one, "lastPathComponent"), "stringByDeletingPathExtension")),
			utf8(MSG(MSG1(CLS("NSURL"), "fileURLWithPath:", MSG1(str(FOLDER), "stringByAppendingPathComponent:", one)), "absoluteString")));
	}
}
#endif
#ifdef FILES
static void encode(char *to, unsigned long size, const char *c)
{
	static const char hex[] = "0123456789ABCDEF"; char *end = to + size - 4;
	for(; *c && to < end; c++)
	{
		unsigned char b = *c;
		if((b >= '0' && b <= '9') || (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '-' || b == '_' || b == '.' || b == '~') *to++ = b;
		else { *to++ = '%'; *to++ = hex[b >> 4]; *to++ = hex[b & 15]; }
	}
	*to = 0;
}
static int isSubtitle(const char *name) { const char *d = strrchr(name, '.'); return d && *name != '.' && (!strcasecmp(d, ".srt") || !strcasecmp(d, ".vtt")); }
/* The first page: this Apple TV and the servers in SHARES, one "Name|server|user|password" per line. */
static void readServers(void)
{
	char line[1000], url[900], *c, *p;
	FILE *f = fopen(SHARES, "r");
	empty(&lists, &listCount);
	add(&lists, &listCount, "Su questa Apple TV", FOLDER); lists[0].kind = Local;
	while(f && fgets(line, sizeof line, f))
	{
		c = trim(line);
		if(*c == '#' || !(p = strchr(c, '|'))) continue;
		*p = 0; strcpy(url, HELPER); encode(url + strlen(url), 800, c); strcpy(url + strlen(url), "/");
		add(&lists, &listCount, c, url); lists[listCount - 1].kind = Folder;
	}
	if(f) fclose(f);
	add(&lists, &listCount, "Aggiungi un server SMB...", ""); lists[listCount - 1].kind = Add;
}
static void writeServers(const char *name, const char *newLine)     /* without the server of that name, with the new line */
{
	char line[1000]; unsigned long n = strlen(name);
	FILE *f = fopen(SHARES, "r"), *w;
	unlink(SHARES ".new"); w = fopen(SHARES ".new", "w"); if(!w) { if(f) fclose(f); return; }
	chmod(SHARES ".new", 0600);                                      /* it holds passwords */
	while(f && fgets(line, sizeof line, f)) if(strncmp(line, name, n) || line[n] != '|') fputs(line, w);
	if(f) fclose(f);
	if(newLine) fputs(newLine, w);
	fclose(w); rename(SHARES ".new", SHARES);
}
static struct { char *url, *name; int at; } levels[24];
static int depth;
static void offerRemove(void)
{
	char t[300];
	snprintf(t, sizeof t, "Rimuovi %s dall'elenco", lists[listAt].name);
	add(&channels, &channelCount, t, ""); channels[channelCount - 1].kind = Remove;
}
static void readListing(char *c)                                     /* what share.c answers: "D name" or "F bytes name" */
{
	const char *here = levels[depth - 1].url; char *end, *name, url[3000]; int other = 0; unsigned long n = strlen(here);
	empty(&channels, &channelCount); empty(&subs, &subCount);
	if(n > 1500) return;
	for(; c && *c; c = end)
	{
		end = strchr(c, '\n'); if(end) *end++ = 0;
		name = *c == 'D' ? c + 2 : strchr(c + 2, ' '); if(!name) continue;
		if(*c != 'D') name++;
		strcpy(url, here); encode(url + n, sizeof url - n - 2, name);
		if(*c == 'D') { strcpy(url + strlen(url), "/"); add(&channels, &channelCount, name, url); channels[channelCount - 1].kind = Folder; }
		else if(playable(name)) { add(&channels, &channelCount, name, url); *strrchr(channels[channelCount - 1].name, '.') = 0; }
		else if(isSubtitle(name)) add(&subs, &subCount, name, url);
		else other++;
	}
	text(message, channelCount ? 0 : other ? "Nessun file mp4, m4v, mov o musicale qui.\nPer mkv e avi serve Kodi." : "Cartella vuota.");
	if(depth == 1) offerRemove();
}
#endif
static void readChannels(char *c)
{
	char *end, *name = 0, *q, *p, *sub = 0;
	empty(&channels, &channelCount);
	for(; c && *c; c = end)
	{
		end = strchr(c, '\n'); if(end) *end++ = 0;
		c = trim(c);
		if(!strncmp(c, "#EXTINF", 7)) { q = strrchr(c, '"'); p = strchr(q ? q : c, ','); name = p ? trim(p + 1) : 0; }
		else if(!strncmp(c, "#EXTVLCOPT:sub-file=", 20)) sub = c + 20;       /* as VLC writes it */
		else if(*c && *c != '#' && strstr(c, "://") && channelCount < 5000)
		{
			add(&channels, &channelCount, name && *name ? name : c, c); name = 0;
			if(sub && strstr(sub, "://")) channels[channelCount - 1].sub = strdup(sub);
			sub = 0;
		}
	}
}

/* ---- drawing ---- */
static int count(void) { return mode == Lists ? listCount : channelCount; }
static int *at(void) { return mode == Lists ? &listAt : &channelAt; }
static void draw(void)
{
	char t[200];
	int i, n = count(), cur = *at();
	Item *of = mode == Lists ? lists : channels;
	if(mode == Playing) return;
	if(cur < firstRow) firstRow = cur;
	if(cur >= firstRow + ROWS) firstRow = cur - ROWS + 1;
#ifdef FILES
	text(title, mode == Lists ? APP_NAME : depth ? levels[depth - 1].name : lists[listAt].name);
#else
	text(title, mode == Lists || !listCount ? APP_NAME : lists[listAt].name);
#endif
	for(i = 0; i < ROWS; i++)
	{
		int k = firstRow + i;
		text(rows[i], k < n ? of[k].name : 0);
		MSG1(rows[i], "setTextColor:", white(k == cur ? 1 : 0.62f, 1));
	}
	hide(bar, !n);
	CALL(void, (id, SEL, Rect))(bar, S("setFrame:"), rect(100, TOP + (cur - firstRow) * ROWH, 1720, ROWH));
	snprintf(t, sizeof t, "%d di %d", cur + 1, n);
	text(number, n ? t : 0);
}
static void listVisible(int yes)
{
	int i;
	for(i = 0; i < ROWS; i++) hide(rows[i], !yes);
	hide(bar, !yes); hide(title, !yes); hide(number, !yes);
}

/* ---- loading a playlist ---- */
static void stopLoading(void)
{
	if(connection) { MSG(connection, "cancel"); MSG(connection, "release"); connection = 0; }
	if(data) { MSG(data, "release"); data = 0; }
}
static void loadFrom(const char *from)
{
	id url = MSG1(CLS("NSURL"), *from == '/' ? "fileURLWithPath:" : "URLWithString:", str(from)), q;
	stopLoading();
	empty(&channels, &channelCount); channelAt = firstRow = 0; mode = Channels; draw();
	text(message, url ? "Caricamento..." : "Indirizzo della playlist non valido.");
	if(!url) return;
	q = CALL(id, (id, SEL, id, int, double))(CLS("NSURLRequest"), S("requestWithURL:cachePolicy:timeoutInterval:"), url, 1, 50.0);
	data = MSG(MSG(CLS("NSMutableData"), "alloc"), "init");
	connection = CALL(id, (id, SEL, id, id))(MSG(CLS("NSURLConnection"), "alloc"), S("initWithRequest:delegate:"), q, screen);
}
#ifndef FILES
static void load(void) { loadFrom(lists[listAt].url); }
#else
static void enter(const char *url, const char *name)
{
	if(depth == 24) return;
	if(depth) levels[depth - 1].at = channelAt;
	levels[depth].url = strdup(url); levels[depth].name = strdup(name); levels[depth].at = 0; depth++;
	loadFrom(levels[depth - 1].url);
}
static int up(void)                                                  /* 0: that was the first folder */
{
	if(!depth) return 0;
	depth--; free(levels[depth].url); free(levels[depth].name);
	if(!depth) return 0;
	loadFrom(levels[depth - 1].url); channelAt = levels[depth - 1].at;
	return 1;
}
#endif
static void gotData(id self, SEL _cmd, id c, id d) { if(c == connection) MSG1(data, "appendData:", d); else if(c && c == subConnection) MSG1(subBytes, "appendData:", d); }
static void gotAnswer(id self, SEL _cmd, id c, id r)
{
	if(c != connection) return;
	answered = class_getInstanceMethod(object_getClass(r), S("statusCode")) ? CALL(int, (id, SEL))(r, S("statusCode")) : 200;
	if(mode == Playing) { if(base) MSG(base, "release"); base = MSG(MSG(r, "URL"), "retain"); } }

/* Some broadcasters label every picture quality H.264 level 4.2 (50 frames a second). This Apple TV takes level 4.0 at
 * most, so the player leaves them all out and plays only the sound. Make a playlist without the qualities that are too
 * much for it (over 720 lines at more than 30 frames) and with the label corrected on the others. */
static const char *absolute(const char *u) { return utf8(MSG(CALL(id, (id, SEL, id, id))(CLS("NSURL"), S("URLWithString:relativeToURL:"), str(u), base), "absoluteString")); }
static void fixMaster(char *c)
{
	id out = MSG(CLS("NSMutableString"), "string");
	char *end, *q, *e; const char *u; int drop = 0, video = 0, stream = 0;
	if(master) { MSG(master, "release"); master = 0; }
	if(!base || strncmp(c, "#EXTM3U", 7)) return;
	for(; c && *c; c = end)
	{
		end = strchr(c, '\n'); if(end) *end++ = 0;
		c = trim(c);
		if(!strncmp(c, "#EXT-X-I-FRAME", 14) || !*c) continue;
		if(!strncmp(c, "#EXT-X-STREAM-INF", 17))
		{
			char *r = strstr(c, "RESOLUTION="), *f = strstr(c, "FRAME-RATE="), *a = strstr(c, "avc1.");
			int lines = r && (r = strchr(r, 'x')) ? atoi(r + 1) : 0;
			stream = 1; drop = !a || (lines > 720 && f && atoi(f + 11) > 30);
			if(drop) continue;
			if(strlen(a) >= 11) memcpy(a + 9, "28", 2);
			video++;
		}
		else if(*c != '#') { if(drop) { drop = 0; continue; } if((u = absolute(c))) { MSG1(out, "appendString:", str(u)); MSG1(out, "appendString:", str("\n")); } continue; }
		else if((q = strstr(c, "URI=\"")) && (e = strchr(q + 5, '"')))
		{
			q += 5; *e = 0; u = absolute(q); *q = 0;
			MSG1(out, "appendString:", str(c)); if(u) MSG1(out, "appendString:", str(u)); MSG1(out, "appendString:", str("\"")); c = e + 1;
		}
		MSG1(out, "appendString:", str(c)); MSG1(out, "appendString:", str("\n"));
	}
	if(stream && video) master = MSG(CALL(id, (id, SEL, int))(out, S("dataUsingEncoding:"), 4), "retain");
	logline("playlist corrected: ", master ? "yes" : "nothing to correct");
}
/* The player asks for latv://... : hand it the corrected playlist. */
static signed char serve(id self, SEL _cmd, id loader, id r)
{
	id about = MSG(r, "contentInformationRequest"), want = MSG(r, "dataRequest");
	unsigned n;
	Range g;
	if(!master) return 0;
	n = CALL(unsigned, (id, SEL))(master, S("length"));
	if(about)
	{
		MSG1(about, "setContentType:", str("public.m3u-playlist"));
		CALL(void, (id, SEL, long long))(about, S("setContentLength:"), n);
	}
	if(want)
	{
		long long from = CALL(long long, (id, SEL))(want, S("requestedOffset")); int len = CALL(int, (id, SEL))(want, S("requestedLength"));
		g.location = from > n ? n : (unsigned)from; g.length = len < 0 || (unsigned)len > n - g.location ? n - g.location : (unsigned)len;
		MSG1(want, "respondWithData:", CALL(id, (id, SEL, Range))(master, S("subdataWithRange:"), g));
	}
	MSG(r, "finishLoading");
	return 1;
}
static void gotAll(id self, SEL _cmd, id c)
{
	unsigned n; char *b, t[80];
	if(c && c == subConnection) { id got = subBytes; MSG(subConnection, "release"); subConnection = subBytes = 0; subData(got); MSG(got, "release"); return; }
	if(c != connection) return;
	n = CALL(unsigned, (id, SEL))(data, S("length"));
	b = malloc(n + 1); memcpy(b, CALL(const void *, (id, SEL))(data, S("bytes")), n); b[n] = 0;
	if(mode == Playing) { stopLoading(); fixMaster(b); free(b); if(master) useFixed(); return; }
	stopLoading();
#ifdef FILES
	if(answered == 200) readListing(b);
	else
	{
		text(message, answered == 401 ? "Il server ha rifiutato il nome utente o la password." : answered == 404 ? "Cartella non trovata." : "Il server non risponde.\nControlla indirizzo e rete.");
		logline("folder failed: ", b);
		if(depth == 1) offerRemove();
	}
	free(b); if(channelAt >= channelCount) channelAt = channelCount ? channelCount - 1 : 0;
	draw(); return;
#endif
	readChannels(b); free(b);
	snprintf(t, sizeof t, ": %u bytes, %d channels", n, channelCount); logline(lists[listAt].name, t);
	text(message, channelCount ? 0 : "Nessun canale in questa playlist.");
	draw();
}
static void gotError(id self, SEL _cmd, id c, id e)
{
	char t[500];
	if(c && c == subConnection) { stopSubs(); logline("subtitles failed: ", utf8(MSG(e, "description"))); return; }
	if(c != connection) return;
	stopLoading();
	if(mode == Playing) return;
	snprintf(t, sizeof t, "Playlist non raggiungibile.\n%s", utf8(MSG(e, "localizedDescription"))); text(message, t);
	logline("playlist failed: ", utf8(MSG(e, "description")));
}

/* ---- playing ---- */
static int seconds(const char *what)       /* currentTime or duration of what plays; -1 not known */
{
	Time t;
	if(!item) return -1;
	t = ((Time (*)(id, SEL))sendStruct)(item, S(what));
	return (t.flags & 1) && !(t.flags & 28) && t.scale ? (int)(t.value / t.scale) : -1;
}
#ifdef FILES
static void place(int save)                /* keep where this file was left, or go on from there */
{
	id all = MSG1(CLS("NSMutableDictionary"), "dictionaryWithContentsOfFile:", str(PLACES)), key = str(channels[channelAt].url), was;
	int now = seconds("currentTime"), end = seconds("duration");
	if(save)
	{
		if(now < 0 || end < 0) return;
		if(!all) all = MSG(CLS("NSMutableDictionary"), "dictionary");
		if(now < 60 || now > end - 60) MSG1(all, "removeObjectForKey:", key);
		else CALL(void, (id, SEL, id, id))(all, S("setObject:forKey:"), CALL(id, (id, SEL, int))(CLS("NSNumber"), S("numberWithInt:"), now), key);
		CALL(signed char, (id, SEL, id, signed char))(all, S("writeToFile:atomically:"), str(PLACES), 1);
	}
	else if((was = MSG1(all, "objectForKey:", key)))
	{
		Time t; t.value = CALL(int, (id, SEL))(was, S("intValue")); t.scale = 1; t.flags = 1; t.epoch = 0;
		CALL(void, (id, SEL, Time))(player, S("seekToTime:"), t); logline("goes on from the saved place", 0);
	}
}
#endif
#include "player.h"
static void stopPlaying(void)
{
#ifdef FILES
	if(player && !failed) place(1);
#endif
	if(timer) { MSG(timer, "invalidate"); timer = 0; }
	closePlayer();
	if(fixing) { stopLoading(); fixing = 0; }
	if(player) { MSG(player, "pause"); MSG1(layer, "setPlayer:", 0); MSG(layer, "removeFromSuperlayer"); MSG(layer, "release"); MSG(player, "release"); MSG(item, "release"); }
	player = item = layer = 0;
#ifdef CAST
	castStopped();
#endif
}
static void play(void)
{
	id url = MSG1(CLS("NSURL"), "URLWithString:", str(channels[channelAt].url));
	stopPlaying();
	mode = Playing; waited = ticks = paused = failed = 0; shown = 6;
	listVisible(0); openPlayer(); text(message, "Connessione..."); logline("play ", channels[channelAt].name);
	if(!url) { text(message, "Indirizzo del canale non valido."); failed = 1; return; }
	item = MSG(MSG1(CLS("AVPlayerItem"), "playerItemWithURL:", url), "retain");
	player = MSG1(MSG(CLS("AVPlayer"), "alloc"), "initWithPlayerItem:", item);
	layer = MSG(MSG1(CLS("AVPlayerLayer"), "playerLayerWithPlayer:", player), "retain");
	CALL(void, (id, SEL, Rect))(layer, S("setFrame:"), rect(0, 0, 1920, 1080));
	CALL(void, (id, SEL, id, unsigned))(MSG(root, "layer"), S("insertSublayer:atIndex:"), layer, 0);
	CALL(void, (id, SEL, signed char))(player, S("setAppliesMediaSelectionCriteriaAutomatically:"), 0);
	MSG(player, "play");
	timer = every(1.0, "latvTick:", 1); quick = every(0.25, "latvFast:", 1);
}
static void fetchMaster(void)
{
	id url = MSG1(CLS("NSURL"), "URLWithString:", str(channels[channelAt].url));
	id q = CALL(id, (id, SEL, id, int, double))(CLS("NSURLRequest"), S("requestWithURL:cachePolicy:timeoutInterval:"), url, 1, 15.0);
	stopLoading(); fixing = 1;
	data = MSG(MSG(CLS("NSMutableData"), "alloc"), "init");
	connection = CALL(id, (id, SEL, id, id))(MSG(CLS("NSURLConnection"), "alloc"), S("initWithRequest:delegate:"), q, screen);
}
static void useFixed(void)
{
	id url = MSG1(CLS("NSURL"), "URLWithString:", str("latv://list/master.m3u8"));
	id asset = CALL(id, (id, SEL, id, id))(CLS("AVURLAsset"), S("URLAssetWithURL:options:"), url, 0);
	fixing = 2; waited = 0;
	CALL(void, (id, SEL, id, void *))(MSG(asset, "resourceLoader"), S("setDelegate:queue:"), screen, &_dispatch_main_q);
	MSG(item, "release"); item = MSG(MSG1(CLS("AVPlayerItem"), "playerItemWithAsset:", asset), "retain");
	MSG1(player, "replaceCurrentItemWithPlayerItem:", item); MSG(player, "play");
}
static float height(void)
{
	Size z = ((Size (*)(id, SEL))sendStruct)(item, S("presentationSize"));
	return z.h;
}
static void tick(id self, SEL _cmd, id t)
{
	char b[600];
	int status = item ? CALL(int, (id, SEL))(item, S("status")) : 0;
	if(mode != Playing) return;
	ticks++;
	if(!failed && !paused && ticks % 20 == 1)     /* no screen saver, no background downloads meanwhile */
	{
		id saver = objc_getClass("ATVScreenSaverManager") ? MSG(CLS("ATVScreenSaverManager"), "singleton") : 0;
		if(saver && class_getInstanceMethod(object_getClass(saver), S("_updateActivity:"))) MSG1(saver, "_updateActivity:", 0);
		if(objc_getClass("BRBackgroundTaskManager")) MSG(CLS("BRBackgroundTaskManager"), "holdOffBackgroundTasks");
	}
	if(failed) return;
#ifdef CAST
	if(castIsPhoto()) return;
#endif
	if(status == 2 || (status == 0 && ++waited > 25))
	{
		id e = status == 2 ? MSG(item, "error") : 0;
		failed = 1; drawBar();
		snprintf(b, sizeof b, APP_NAME ": non si apre su questa Apple TV.\n%s", e ? utf8(MSG(e, "localizedDescription")) : "Nessuna risposta."); text(message, b);
		logline("failed: ", e ? utf8(MSG(e, "description")) : "no answer in 25 s");
		return;
	}
	if(status == 1 && waited >= 0)
	{
		waited = -1; text(message, 0); logline("ready", 0);
#ifdef FILES
		place(0);
#endif
		findTracks();
	}
#ifdef FILES
	if(status == 1 && ticks > 3 && !paused && seconds("duration") > 0 && seconds("currentTime") >= seconds("duration") - 1) { logline("ended", 0); backToList(); return; }
#elif defined(CAST)
	if(status == 1 && !fixing && !paused && ticks == 4 && height() < 1 && strstr(channels[channelAt].url, ".m3u8")) fetchMaster();
#else
	if(status == 1 && !fixing && !paused && ticks == 4 && height() < 1) fetchMaster();
#endif
	if(status == 1 && ticks % 7 == 0)
	{

		id log = MSG(MSG(MSG(item, "accessLog"), "events"), "lastObject");
		Size z = ((Size (*)(id, SEL))sendStruct)(item, S("presentationSize"));
		Time now = ((Time (*)(id, SEL))sendStruct)(item, S("currentTime"));
		snprintf(b, sizeof b, "after %d s: picture %dx%d, on screen %d, clock %d ms, stalls %d, %d kbit/s", ticks, (int)z.w, (int)z.h,
			CALL(signed char, (id, SEL))(layer, S("isReadyForDisplay")), now.scale ? (int)(now.value * 1000 / now.scale % 1000000) : -1,
			log ? CALL(int, (id, SEL))(log, S("numberOfStalls")) : 0, log ? (int)(CALL(double, (id, SEL))(log, S("indicatedBitrate")) / 1000) : 0);
		logline(b, 0);
	}
	if(shown && !paused && !options && status == 1 && target < 0) shown--;
}
static void pauseOrGo(void)
{
	if(!player || failed) return;
	paused = !paused; MSG(player, paused ? "pause" : "play");
	shown = 4; drawBar();
}
static void backToList(void)
{
	stopPlaying(); mode = Channels; text(message, 0); listVisible(1); draw();
}

#ifdef CAST
#include "cast.h"
#endif

/* ---- what app.h asks for ---- */
static void appBuild(void)
{
	int i;
	bar = view("UIView", rect(100, TOP, 1720, ROWH)); MSG1(bar, "setBackgroundColor:", white(1, 0.16f));
	title = label(rect(120, 76, 1200, 84), 60, 1, 0);
	number = label(rect(1320, 96, 480, 54), 34, 0.55f, 2);
	for(i = 0; i < ROWS; i++) rows[i] = label(rect(130, TOP + i * ROWH, 1660, ROWH), 40, 0.62f, 0);
#ifdef CAST
	photo = view("UIImageView", rect(0, 0, 1920, 1080)); CALL(void, (id, SEL, int))(photo, S("setContentMode:"), 1); hide(photo, 1);   /* 1: whole picture */
#endif
	buildPlayer();
	message = label(rect(260, 400, 1400, 280), 42, 0.85f, 1);
	CALL(void, (id, SEL, int))(message, S("setNumberOfLines:"), 0);
}
static void appOpened(void)
{
	listVisible(1); text(message, 0); firstRow = 0;
#ifdef FILES
	mkdir(FOLDER, 0755);
	mode = Lists; readServers(); if(listAt >= listCount) listAt = 0;
	draw();
#elif defined(CAST)
	replacing = 1; castIdle(); replacing = 0;
	if(playWhenOpen) castStart();
#else
	mode = Lists; readLists();
	if(listAt >= listCount) listAt = 0;
	draw();
	if(!listCount) text(message, "Nessuna playlist.\nAggiungile in " LISTS);
	if(listCount == 1) load();
#endif
}
#ifdef FILES
static void openLocal(void)
{
	char t[40];
	mode = Channels; channelAt = firstRow = 0; readFolder(); draw();
	snprintf(t, sizeof t, "%d files", channelCount); logline(t, 0);
	text(message, channelCount ? 0 : "Nessun video.\nCopia file mp4, m4v o mov in\n" FOLDER);
}
#include "server.h"
#else
static void typed(id self, SEL _cmd, id f) {}
static void askNext(id self, SEL _cmd) {}
#endif
static void typing(id self, SEL _cmd, id f) {}
static void appClosed(void)
{
	if(mode == Playing) stopPlaying();
	stopLoading();
#ifdef FILES
	while(depth) { depth--; free(levels[depth].url); free(levels[depth].name); }
	mode = Lists;
#elif defined(CAST)
	mode = Lists; called = playWhenOpen = 0; generation++;
#endif
}
#ifdef CAST
static void appBuried(void) { if(mode == Playing) castIdle(); }
#else
static void appBuried(void) { if(mode == Playing) backToList(); }
#endif
static int appRepeats(int k)
{
	if(mode == Playing) return !options && (k == 6 || k == 7) && canSkip();
	return mode != Playing && (k == 3 || k == 4 || k == 6 || k == 7);
}
static void step(int by)
{
	int n = count(), *cur = at(), to = *cur + by;
	if(!n) return;
	*cur = to < 0 ? 0 : to >= n ? n - 1 : to;
	draw();
}
static void leave(id self);
static void appKey(id self, int k)
{
	int back = k == 3 || k == 6, move = k == 3 || k == 4 || k == 6 || k == 7;
	if(mode == Playing)
	{
		if(options) { optionKey(k); return; }
#ifdef CAST
		if(k == 1) { castIdle(); closeIfIdle((void *)(long)generation); }
#else
		if(k == 1) backToList();
#endif
		else if((k == 6 || k == 7) && !failed && canSkip()) skip(k == 6 ? -1 : 1);
		else if(k == 5) openOptions();
#ifdef FILES
		else if(k == 4) openOptions();
		else if(move) shown = 4;
#elif defined(CAST)
		else if(move) shown = 4;
#else
		else if(move) { if(channelCount) { channelAt = (channelAt + (back ? -1 : 1) + channelCount) % channelCount; play(); } }
#endif
		else pauseOrGo();
		return;
	}
	if(move) { step((back ? -1 : 1) * (k > 5 ? ROWS - 1 : 1)); return; }
#ifdef FILES
	if(k == 1)
	{
		stopLoading();
		if(mode == Lists) leave(self);
		else if(!up()) { mode = Lists; firstRow = 0; text(message, 0); readServers(); draw(); }
	}
	else if(count()) choose();
#elif defined(CAST)
	if(k == 1) { if(called) closeIfIdle((void *)(long)generation); else leave(self); }
#else
	if(k == 1)
	{
		if(mode == Channels && listCount > 1) { stopLoading(); mode = Lists; firstRow = 0; text(message, 0); draw(); }
		else leave(self);
	}
	else if(count()) { if(mode == Lists) load(); else play(); }
#endif
}
#include "app-end.h"
