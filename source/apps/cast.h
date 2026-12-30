/* Cast: makes the Apple TV a DLNA / UPnP media renderer, the kind of screen Windows lists under "Cast to Device" and
 * Android DLNA apps can send to. Part of LegacyIPTV.c, which plays what arrives.
 * One thread (serveCast) does the network: SSDP on UDP 1900, and descriptions, commands and events over HTTP on PORT.
 * Commands go to the main thread in order (run); the main thread reports back through `now_`, under `lock`.
 * Only addresses of the home network are answered. DLNA has no passwords: anybody on that network can send something. */
#define PORT 49494
#define IDFILE "/var/mobile/Library/LegacyCast.id"
#define ICONFILE "/Applications/AppleTV.app/Appliances/LegacyCast.frappliance/icon.png"
#define TYPE "urn:schemas-upnp-org:device:MediaRenderer:1"
#define SERVER "Darwin/14.0 UPnP/1.0 LegacyCast/1.0"
typedef __builtin_va_list Args;
typedef struct { unsigned char len, family; unsigned short port; unsigned addr; char zero[8]; } Address;
typedef struct { int fd; short events, revents; } Poll;
typedef struct { long sig; char opaque[40]; } Mutex;
typedef struct { char *s; unsigned long n, room; } Text;
extern int vsnprintf(char *, unsigned long, const char *, Args), fcntl(int, int, ...), close(int), gethostname(char *, unsigned long);
extern int socket(int, int, int), bind(int, const void *, unsigned), listen(int, int), accept(int, void *, unsigned *), connect(int, const void *, unsigned), poll(Poll *, unsigned, int);
extern int setsockopt(int, int, int, const void *, unsigned), getsockopt(int, int, int, void *, unsigned *), getsockname(int, void *, unsigned *);
extern long recv(int, void *, unsigned long, int), recvfrom(int, void *, unsigned long, int, void *, unsigned *), sendto(int, const void *, unsigned long, int, const void *, unsigned);
extern int pthread_create(void **, const void *, void *(*)(void *), void *), pthread_detach(void *), pthread_mutex_lock(Mutex *), pthread_mutex_unlock(Mutex *);
extern unsigned long fread(void *, unsigned long, unsigned long, FILE *); extern long time(long *); extern unsigned sleep(unsigned);
extern int strncasecmp(const char *, const char *, unsigned long);
extern void dispatch_async_f(void *, void *, void (*)(void *)), dispatch_after_f(unsigned long long, void *, void *, void (*)(void *)); extern unsigned long long dispatch_time(unsigned long long, long long);

enum { Empty, Stopped, Opening, Going, Paused };
static const char *const stateNames[] = {"NO_MEDIA_PRESENT", "STOPPED", "TRANSITIONING", "PLAYING", "PAUSED_PLAYBACK"};
enum { FilmKind, Music, Photo };
static Mutex mutex = {0x32AAABA7, ""};
static struct { char *uri, *meta; int state, error, volume, mute; double at, length; unsigned transport, sound; } now_ = {0, 0, Empty, 0, 100, 0, 0, 0, 1, 1};
static char uuid[40], friendly[80] = "Apple TV";
static void lock(void) { pthread_mutex_lock(&mutex); }
static void unlock(void) { pthread_mutex_unlock(&mutex); }

/* ---- text ---- */
static void room(Text *t, unsigned long more) { if(t->n + more + 1 > t->room) { t->room = (t->n + more + 1) * 2; t->s = realloc(t->s, t->room); } }
static void put(Text *t, const char *c) { unsigned long n = strlen(c); room(t, n); memcpy(t->s + t->n, c, n + 1); t->n += n; }
static void putf(Text *t, const char *how, ...)                 /* for short things */
{
	char b[1200]; Args a;
	__builtin_va_start(a, how); vsnprintf(b, sizeof b, how, a); __builtin_va_end(a); put(t, b);
}
static void putx(Text *t, const char *c)                         /* escaped for XML */
{
	char one[2] = {0, 0};
	for(; c && *c; c++) if(*c == '&') put(t, "&amp;"); else if(*c == '<') put(t, "&lt;"); else if(*c == '>') put(t, "&gt;"); else if(*c == '"') put(t, "&quot;"); else { one[0] = *c; put(t, one); }
}
static void unescape(char *c)
{
	char *w = c;
	while(*c)
	{
		if(*c != '&') { *w++ = *c++; continue; }
		if(!strncmp(c, "&amp;", 5)) { *w++ = '&'; c += 5; } else if(!strncmp(c, "&lt;", 4)) { *w++ = '<'; c += 4; } else if(!strncmp(c, "&gt;", 4)) { *w++ = '>'; c += 4; }
		else if(!strncmp(c, "&quot;", 6)) { *w++ = '"'; c += 6; } else if(!strncmp(c, "&apos;", 6)) { *w++ = '\''; c += 6; }
		else if(c[1] == '#')                                      /* always longer than what it becomes in UTF-8 */
		{
			char *e; unsigned long k = c[2] == 'x' ? strtoul(c + 3, &e, 16) : strtoul(c + 2, &e, 10);
			if(*e != ';') { *w++ = *c++; continue; }
			if((k < 32 && k != 9 && k != 10 && k != 13) || (k >= 0xd800 && k < 0xe000) || k == 0xfffe || k == 0xffff || k > 0x10ffff) { c = e + 1; continue; }   /* not allowed in XML */
			if(k < 0x80) *w++ = (char)k; else if(k < 0x800) { *w++ = (char)(0xc0 | k >> 6); *w++ = (char)(0x80 | (k & 63)); }
			else { if(k > 0xffff) { *w++ = (char)(0xf0 | k >> 18); *w++ = (char)(0x80 | (k >> 12 & 63)); } else *w++ = (char)(0xe0 | k >> 12);
				*w++ = (char)(0x80 | (k >> 6 & 63)); *w++ = (char)(0x80 | (k & 63)); }
			c = e + 1;
		}
		else *w++ = *c++;
	}
	*w = 0;
}
static int clean(const char *t)                                   /* UTF-8, without control characters? What comes in is sent out again */
{
	const unsigned char *c = (const unsigned char *)t; int n;
	for(; *c; c++)
	{
		if(*c < 0x80) { if(*c < 32 && *c != 9 && *c != 10 && *c != 13) return 0; continue; }
		n = *c >= 0xc2 && *c < 0xe0 ? 1 : *c >= 0xe0 && *c < 0xf0 ? 2 : *c >= 0xf0 && *c < 0xf5 ? 3 : 0; if(!n) return 0;
		if((*c == 0xe0 && c[1] < 0xa0) || (*c == 0xed && c[1] > 0x9f) || (*c == 0xf0 && c[1] < 0x90) || (*c == 0xf4 && c[1] > 0x8f) || (*c == 0xef && c[1] == 0xbf && c[2] > 0xbd)) return 0;
		while(n--) if((*++c & 0xc0) != 0x80) return 0;
	}
	return 1;
}
/* The text inside the first <name ...> or <x:name ...>, as a new string, or 0. */
static char *inside(const char *xml, const char *name)
{
	unsigned long n = strlen(name); const char *c = xml, *e; char *out;
	while(c && (c = strchr(c, '<')))
	{
		const char *t = c + 1, *q; c++;
		if(*t == '/' || *t == '?' || *t == '!') continue;
		for(q = t; *q && *q != ':' && *q != '>' && *q != ' ' && *q != '/'; q++) ;
		if(*q == ':') t = q + 1;
		if(strncmp(t, name, n) || !(t[n] == '>' || t[n] == ' ' || t[n] == '/' || t[n] == '\t' || t[n] == '\r' || t[n] == '\n')) continue;
		e = strchr(t, '>'); if(!e) return 0;
		if(e[-1] == '/') return strdup("");
		t = e + 1; e = strchr(t, '<');
		if(!e) return 0;
		out = malloc(e - t + 1); memcpy(out, t, e - t); out[e - t] = 0; unescape(out);
		return out;
	}
	return 0;
}
static void clock_(char *t, unsigned long size, double s) { int n = s > 0 ? (int)s : 0; snprintf(t, size, "%d:%02d:%02d", n / 3600, n / 60 % 60, n % 60); }

/* ---- main thread: doing what was asked ---- */
typedef struct { int what, kind; double x; char *uri, *title, *sub; } Order;
enum { Set, PlayIt, PauseIt, StopIt, SeekTo, Volume, Mute };
static char *castUri, *castTitle, *castSub; static int castKind, called, generation, replacing, playWhenOpen;   /* called: a sender opened the page */
static double startAt = -1; static float loud = 1; static signed char silent;
static id photo;
static int castIsPhoto(void) { return castKind == Photo; }
static void open_(id self, SEL _cmd, id x);
static void report(int state, int error)
{
	lock(); if(now_.state != state || now_.error != error) { now_.state = state; now_.error = error; now_.transport++; } if(state == Stopped) now_.at = 0; unlock();
}
static void applySound(void) { if(player) { CALL(void, (id, SEL, float))(player, S("setVolume:"), loud); CALL(void, (id, SEL, signed char))(player, S("setMuted:"), silent); } }
static void later(void (*what)(void *), int gen, double s) { dispatch_after_f(dispatch_time(0, (long long)(s * 1e9)), &_dispatch_main_q, (void *)(long)gen, what); }
static void closeIfIdle(void *gen)
{
	id stack;
	if((int)(long)gen != generation || !called || !screen || mode == Playing) return;
	stack = MSG(screen, "stack"); called = 0; if(MSG(stack, "peekController") == screen) MSG(stack, "popController");
}
static void castIdle(void)                                       /* nothing plays any more */
{
	char t[700];
	stopPlaying(); mode = Lists; listVisible(1); draw();
	snprintf(t, sizeof t, "Pronto a ricevere come \"%s\".\n\nWindows: tasto destro su un video, una canzone o una foto,\npoi Trasmetti nel dispositivo.\nAndroid: con un'app DLNA.", friendly);
	text(message, t);
}
static void castDone(void) { castIdle(); later(closeIfIdle, generation, 6); }   /* the next one of a list may follow */
typedef struct { int gen; char *uri; id image; } Picture;
static void showPicture(void *x)
{
	Picture *p = x;
	if(p->gen == generation && mode == Playing && castKind == Photo)
	{
		if(p->image) { MSG1(photo, "setImage:", p->image); hide(photo, 0); text(message, 0); logline("photo shown", 0); report(Going, 0); }
		else { text(message, "Foto non leggibile."); logline("photo failed", 0); failed = 1; report(Stopped, 1); }
	}
	if(p->image) MSG(p->image, "release");
	free(p->uri); free(p);
}
/* Fetches a photo and makes it small enough for the screen while reading: a camera's full picture would take 50 MB. */
static void *fetchPicture(void *x)
{
	Picture *p = x; id pool = MSG(MSG(CLS("NSAutoreleasePool"), "alloc"), "init"), url = MSG1(CLS("NSURL"), "URLWithString:", str(p->uri)), q, d = 0;
	void *(*source)(id, id) = dlsym((void *)-2L, "CGImageSourceCreateWithData"), *(*small)(void *, unsigned long, id) = dlsym((void *)-2L, "CGImageSourceCreateThumbnailAtIndex"); void (*drop)(void *) = dlsym((void *)-2L, "CFRelease");
	id always = constant("kCGImageSourceCreateThumbnailFromImageAlways"), turn = constant("kCGImageSourceCreateThumbnailWithTransform"), most = constant("kCGImageSourceThumbnailMaxPixelSize");
	if(url && source && small && always && turn && most)
	{
		q = CALL(id, (id, SEL, id, int, double))(CLS("NSURLRequest"), S("requestWithURL:cachePolicy:timeoutInterval:"), url, 1, 20.0);
		d = CALL(id, (id, SEL, id, id *, id *))(CLS("NSURLConnection"), S("sendSynchronousRequest:returningResponse:error:"), q, 0, 0);
	}
	if(d && CALL(unsigned, (id, SEL))(d, S("length")))
	{
		id yes = CALL(id, (id, SEL, signed char))(CLS("NSNumber"), S("numberWithBool:"), 1), how = MSG(CLS("NSMutableDictionary"), "dictionary"); void *s = source(d, 0), *image = 0;
		CALL(void, (id, SEL, id, id))(how, S("setObject:forKey:"), yes, always); CALL(void, (id, SEL, id, id))(how, S("setObject:forKey:"), yes, turn);
		CALL(void, (id, SEL, id, id))(how, S("setObject:forKey:"), CALL(id, (id, SEL, int))(CLS("NSNumber"), S("numberWithInt:"), 1920), most);
		if(s) { image = small(s, 0, how); drop(s); }
		if(image) { p->image = MSG(MSG1(CLS("UIImage"), "imageWithCGImage:", image), "retain"); drop(image); }
	}
	MSG(pool, "drain"); dispatch_async_f(&_dispatch_main_q, p, showPicture);
	return 0;
}
static void castStart(void)
{
	id saver = objc_getClass("ATVScreenSaverManager") ? MSG(CLS("ATVScreenSaverManager"), "singleton") : 0;
	if(!castUri) return;
	generation++;
	if(saver && class_getInstanceMethod(object_getClass(saver), S("_updateActivity:"))) MSG1(saver, "_updateActivity:", 0);
	if(!screen) { called = 1; playWhenOpen = 1; open_(appliance, 0, 0); return; }      /* appOpened goes on */
	playWhenOpen = 0;
	empty(&channels, &channelCount); channelAt = 0; add(&channels, &channelCount, castTitle, castUri); if(castSub) channels[0].sub = strdup(castSub);
	report(Opening, 0);
	if(castKind == Photo)
	{
		void *th; Picture *p;
		replacing = 1; stopPlaying(); replacing = 0;
		mode = Playing; paused = failed = 0; shown = ticks = 0; listVisible(0); text(message, 0);
		p = malloc(sizeof *p); p->gen = generation; p->uri = strdup(castUri); p->image = 0; logline("photo ", castTitle);
		if(pthread_create(&th, 0, fetchPicture, p)) { p->image = 0; showPicture(p); } else pthread_detach(th);
		timer = every(1.0, "latvTick:", 1);
		return;
	}
	replacing = 1; hide(photo, 1); MSG1(photo, "setImage:", 0); play(); replacing = 0;
	applySound(); if(failed) report(Stopped, 1);
}
static void castStopped(void) { hide(photo, 1); MSG1(photo, "setImage:", 0); if(!replacing) { startAt = -1; report(castUri ? Stopped : Empty, 0); } }
static void swap_(char **a, char *b) { free(*a); *a = b; }
static void run(void *x)
{
	Order *o = x; int same;
	switch(o->what)
	{
		case Set:
			swap_(&castUri, o->uri); swap_(&castTitle, o->title); swap_(&castSub, o->sub); castKind = o->kind; startAt = -1;
			if(mode == Playing && screen) castStart();
			break;
		case PlayIt:
			same = screen && mode == Playing && !failed && channelCount && castUri && !strcmp(channels[0].url, castUri);
			if(!same) castStart(); else if(paused) pauseOrGo();
			break;
		case PauseIt: if(mode == Playing && player && !paused) pauseOrGo(); break;
		case StopIt: playWhenOpen = 0; if(screen && mode == Playing) castDone(); break;
		case SeekTo:
			if(mode == Playing && item && CALL(int, (id, SEL))(item, S("status")) == 1) { target = o->x; targetAge = 2; settling = 0; shown = 4; }
			else startAt = o->x;
			break;
		case Volume: loud = (float)(o->x / 100); applySound(); break;
		case Mute: silent = o->x != 0; applySound(); break;
	}
	free(o);
}
static void order(int what, double x, char *uri, char *title, char *sub, int kind)
{
	Order *o = malloc(sizeof *o); o->what = what; o->x = x; o->uri = uri; o->title = title; o->sub = sub; o->kind = kind; dispatch_async_f(&_dispatch_main_q, o, run);
}
static void castFast(int status, double now)                     /* four times a second while something plays */
{
	double end;
	if(failed) { report(Stopped, 1); return; }
	if(status != 1) return;
	if(startAt >= 0) { target = startAt; targetAge = 2; settling = 0; startAt = -1; }
	end = secondsOf(((Time (*)(id, SEL))sendStruct)(item, S("duration")));
	lock(); now_.at = target >= 0 ? target : now; if(end > 0 && end != now_.length) { now_.length = end; now_.transport++; } unlock();
	report(paused ? Paused : stuck > 6 ? Opening : Going, 0);
	if(castKind == Music && !paused) shown = 3;
	if(end > 0 && now >= end - 0.3 && target < 0 && !paused) { logline("ended", 0); castDone(); }
}

/* ---- network thread: descriptions ---- */
/* name, then the arguments: < in, > out, each with the state variable it belongs to */
typedef struct { const char *name, *args; } Action;
#define ID "<InstanceID=A_ARG_TYPE_InstanceID "
static const Action transport[] = {
	{"SetAVTransportURI", ID "<CurrentURI=AVTransportURI <CurrentURIMetaData=AVTransportURIMetaData "},
	{"GetMediaInfo", ID ">NrTracks=NumberOfTracks >MediaDuration=CurrentMediaDuration >CurrentURI=AVTransportURI >CurrentURIMetaData=AVTransportURIMetaData >NextURI=NextAVTransportURI >NextURIMetaData=NextAVTransportURIMetaData >PlayMedium=PlaybackStorageMedium >RecordMedium=RecordStorageMedium >WriteStatus=RecordMediumWriteStatus "},
	{"GetTransportInfo", ID ">CurrentTransportState=TransportState >CurrentTransportStatus=TransportStatus >CurrentSpeed=TransportPlaySpeed "},
	{"GetPositionInfo", ID ">Track=CurrentTrack >TrackDuration=CurrentTrackDuration >TrackMetaData=CurrentTrackMetaData >TrackURI=CurrentTrackURI >RelTime=RelativeTimePosition >AbsTime=AbsoluteTimePosition >RelCount=RelativeCounterPosition >AbsCount=AbsoluteCounterPosition "},
	{"GetDeviceCapabilities", ID ">PlayMedia=PossiblePlaybackStorageMedia >RecMedia=PossibleRecordStorageMedia >RecQualityModes=PossibleRecordQualityModes "},
	{"GetTransportSettings", ID ">PlayMode=CurrentPlayMode >RecQualityMode=CurrentRecordQualityMode "},
	{"GetCurrentTransportActions", ID ">Actions=CurrentTransportActions "},
	{"Stop", ID}, {"Play", ID "<Speed=TransportPlaySpeed "}, {"Pause", ID}, {"Seek", ID "<Unit=A_ARG_TYPE_SeekMode <Target=A_ARG_TYPE_SeekTarget "}, {"Next", ID}, {"Previous", ID}, {0, 0}};
static const Action rendering[] = {
	{"ListPresets", ID ">CurrentPresetNameList=PresetNameList "}, {"SelectPreset", ID "<PresetName=A_ARG_TYPE_PresetName "},
	{"GetMute", ID "<Channel=A_ARG_TYPE_Channel >CurrentMute=Mute "}, {"SetMute", ID "<Channel=A_ARG_TYPE_Channel <DesiredMute=Mute "},
	{"GetVolume", ID "<Channel=A_ARG_TYPE_Channel >CurrentVolume=Volume "}, {"SetVolume", ID "<Channel=A_ARG_TYPE_Channel <DesiredVolume=Volume "}, {0, 0}};
static const Action manager[] = {
	{"GetProtocolInfo", ">Source=SourceProtocolInfo >Sink=SinkProtocolInfo "}, {"GetCurrentConnectionIDs", ">ConnectionIDs=CurrentConnectionIDs "},
	{"GetCurrentConnectionInfo", "<ConnectionID=A_ARG_TYPE_ConnectionID >RcsID=A_ARG_TYPE_RcsID >AVTransportID=A_ARG_TYPE_AVTransportID >ProtocolInfo=A_ARG_TYPE_ProtocolInfo >PeerConnectionManager=A_ARG_TYPE_ConnectionManager >PeerConnectionID=A_ARG_TYPE_ConnectionID >Direction=A_ARG_TYPE_Direction >Status=A_ARG_TYPE_ConnectionStatus "}, {0, 0}};
/* the state variables: name, "!" when evented, type, allowed values */
#define UI4 "ui4", 0
#define STR "string", 0
static const char *const transportVars[] = {
	"TransportState", "string", "STOPPED PLAYING PAUSED_PLAYBACK TRANSITIONING NO_MEDIA_PRESENT", "TransportStatus", "string", "OK ERROR_OCCURRED", "TransportPlaySpeed", "string", "1",
	"PlaybackStorageMedium", STR, "RecordStorageMedium", STR, "PossiblePlaybackStorageMedia", STR, "PossibleRecordStorageMedia", STR, "PossibleRecordQualityModes", STR, "RecordMediumWriteStatus", STR,
	"CurrentPlayMode", "string", "NORMAL", "CurrentRecordQualityMode", STR, "NumberOfTracks", UI4, "CurrentTrack", UI4, "CurrentTrackDuration", STR, "CurrentMediaDuration", STR, "CurrentTrackMetaData", STR, "CurrentTrackURI", STR,
	"AVTransportURI", STR, "AVTransportURIMetaData", STR, "NextAVTransportURI", STR, "NextAVTransportURIMetaData", STR, "RelativeTimePosition", STR, "AbsoluteTimePosition", STR, "RelativeCounterPosition", "i4", 0, "AbsoluteCounterPosition", "i4", 0,
	"CurrentTransportActions", STR, "!LastChange", STR, "A_ARG_TYPE_SeekMode", "string", "TRACK_NR REL_TIME ABS_TIME", "A_ARG_TYPE_SeekTarget", STR, "A_ARG_TYPE_InstanceID", UI4, 0};
static const char *const renderingVars[] = {"PresetNameList", STR, "!LastChange", STR, "Mute", "boolean", 0, "Volume", "ui2", "*", "A_ARG_TYPE_Channel", "string", "Master", "A_ARG_TYPE_InstanceID", UI4, "A_ARG_TYPE_PresetName", "string", "FactoryDefaults", 0};
static const char *const managerVars[] = {"!SourceProtocolInfo", STR, "!SinkProtocolInfo", STR, "!CurrentConnectionIDs", STR, "A_ARG_TYPE_ConnectionStatus", "string", "OK Unknown", "A_ARG_TYPE_ConnectionManager", STR,
	"A_ARG_TYPE_Direction", "string", "Input Output", "A_ARG_TYPE_ProtocolInfo", STR, "A_ARG_TYPE_ConnectionID", "i4", 0, "A_ARG_TYPE_AVTransportID", "i4", 0, "A_ARG_TYPE_RcsID", "i4", 0, 0};
static const struct { const char *path, *type, *id; const Action *actions; const char *const *vars; } services[3] = {
	{"avt", "urn:schemas-upnp-org:service:AVTransport:1", "urn:upnp-org:serviceId:AVTransport", transport, transportVars},
	{"rcs", "urn:schemas-upnp-org:service:RenderingControl:1", "urn:upnp-org:serviceId:RenderingControl", rendering, renderingVars},
	{"cms", "urn:schemas-upnp-org:service:ConnectionManager:1", "urn:upnp-org:serviceId:ConnectionManager", manager, managerVars}};
/* What the system reads. No DLNA profiles for films and music: Windows would convert to them, into a stream AVPlayer cannot take. */
static const char sink[] =
	"http-get:*:video/mp4:*,http-get:*:video/x-m4v:*,http-get:*:video/quicktime:*,http-get:*:application/vnd.apple.mpegurl:*,http-get:*:application/x-mpegurl:*,"
	"http-get:*:audio/mpeg:*,http-get:*:audio/mp4:*,http-get:*:audio/x-m4a:*,http-get:*:audio/wav:*,http-get:*:audio/x-wav:*,"
	"http-get:*:image/jpeg:DLNA.ORG_PN=JPEG_SM,http-get:*:image/jpeg:DLNA.ORG_PN=JPEG_MED,http-get:*:image/jpeg:DLNA.ORG_PN=JPEG_LRG,http-get:*:image/jpeg:*,http-get:*:image/png:DLNA.ORG_PN=PNG_LRG,http-get:*:image/png:*";

static void describeDevice(Text *t)
{
	int i;
	put(t, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<root xmlns=\"urn:schemas-upnp-org:device-1-0\" xmlns:dlna=\"urn:schemas-dlna-org:device-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><device><deviceType>" TYPE "</deviceType><friendlyName>"); putx(t, friendly);
	put(t, "</friendlyName><manufacturer>appletv3-stuff</manufacturer><modelDescription>DLNA receiver for the Apple TV 3</modelDescription><modelName>Cast for Apple TV 3</modelName><modelNumber>1.0</modelNumber>");
	putf(t, "<UDN>uuid:%s</UDN><dlna:X_DLNADOC>DMR-1.50</dlna:X_DLNADOC>", uuid);
	put(t, "<iconList><icon><mimetype>image/png</mimetype><width>120</width><height>120</height><depth>24</depth><url>/icon.png</url></icon></iconList><serviceList>");
	for(i = 0; i < 3; i++) putf(t, "<service><serviceType>%s</serviceType><serviceId>%s</serviceId><SCPDURL>/%s/scpd.xml</SCPDURL><controlURL>/%s/control</controlURL><eventSubURL>/%s/event</eventSubURL></service>",
		services[i].type, services[i].id, services[i].path, services[i].path, services[i].path);
	put(t, "</serviceList></device></root>");
}
static void describeService(Text *t, int which)
{
	const Action *a; const char *const *v;
	put(t, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<scpd xmlns=\"urn:schemas-upnp-org:service-1-0\"><specVersion><major>1</major><minor>0</minor></specVersion><actionList>");
	for(a = services[which].actions; a->name; a++)
	{
		const char *c = a->args;
		putf(t, "<action><name>%s</name><argumentList>", a->name);
		while(*c)
		{
			const char *eq = strchr(c, '='), *end = strchr(eq, ' ');
			putf(t, "<argument><name>%.*s</name><direction>%s</direction><relatedStateVariable>%.*s</relatedStateVariable></argument>", (int)(eq - c - 1), c + 1, *c == '<' ? "in" : "out", (int)(end - eq - 1), eq + 1);
			c = end + 1;
		}
		put(t, "</argumentList></action>");
	}
	put(t, "</actionList><serviceStateTable>");
	for(v = services[which].vars; *v; v += 3)
	{
		const char *c = v[2], *e; int evented = *v[0] == '!';
		putf(t, "<stateVariable sendEvents=\"%s\"><name>%s</name><dataType>%s</dataType>", evented ? "yes" : "no", v[0] + evented, v[1]);
		if(c && *c == '*') put(t, "<allowedValueRange><minimum>0</minimum><maximum>100</maximum><step>1</step></allowedValueRange>");
		else if(c) { put(t, "<allowedValueList>"); for(; *c; c = *e ? e + 1 : e) { e = strchr(c, ' '); if(!e) e = c + strlen(c); putf(t, "<allowedValue>%.*s</allowedValue>", (int)(e - c), c); } put(t, "</allowedValueList>"); }
		put(t, "</stateVariable>");
	}
	put(t, "</serviceStateTable></scpd>");
}

/* ---- commands ---- */
static void out(Text *t, const char *name, const char *value) { putf(t, "<%s>", name); putx(t, value); putf(t, "</%s>", name); }
static const char *possible(int state) { return state == Going ? "Pause,Stop,Seek" : state == Paused ? "Play,Stop,Seek" : state == Opening ? "Stop" : state == Stopped ? "Play,Stop,Seek" : ""; }
static int setUri(const char *body)                              /* 0, or the UPnP error */
{
	char *uri = inside(body, "CurrentURI"), *meta = inside(body, "CurrentURIMetaData"), *title_ = 0, *class = 0, *sub = 0; int kind = FilmKind;
	if(!uri || (*uri && strncasecmp(uri, "http://", 7) && strncasecmp(uri, "https://", 8)) || strlen(uri) > 4000) { free(uri); free(meta); return 716; }
	if(!*uri) { free(uri); free(meta); order(StopIt, 0, 0, 0, 0, 0); return 0; }
	if(!meta) meta = strdup("");
	title_ = inside(meta, "title"); class = inside(meta, "class"); sub = inside(meta, "CaptionInfoEx"); if(!sub) sub = inside(meta, "CaptionInfo");
	if(sub && strncasecmp(sub, "http", 4)) { free(sub); sub = 0; }
	if((class && strstr(class, "imageItem")) || (!class && strstr(meta, ":image/"))) kind = Photo; else if(class && strstr(class, "audioItem")) kind = Music;
	if(!class && !*meta) { const char *dot = strrchr(uri, '.'); if(dot && (!strncasecmp(dot, ".jpg", 4) || !strncasecmp(dot, ".jpeg", 5) || !strncasecmp(dot, ".png", 4))) kind = Photo; }
	if(title_ && strlen(title_) > 160) { int cut = 160; while(cut && (title_[cut] & 0xc0) == 0x80) cut--; title_[cut] = 0; }
	lock(); swap_(&now_.uri, strdup(uri)); swap_(&now_.meta, meta); now_.at = now_.length = 0; if(now_.state == Empty) now_.state = Stopped; now_.error = 0; now_.transport++; unlock();
	{ const char *end = strrchr(uri, '/'); logline("asked for ", end ? end : uri); }
	free(class); order(Set, 0, uri, title_ && *title_ ? title_ : strdup("Cast"), sub, kind);
	return 0;
}
static int act(int which, const char *name, const char *body, Text *t)
{
	char at[20], length[20], b[40], *c; int state, error, volume, mute;
	lock(); state = now_.state; error = now_.error; volume = now_.volume; mute = now_.mute; clock_(at, sizeof at, now_.at); clock_(length, sizeof length, now_.length); unlock();
	if(which == 0)
	{
		if(!strcmp(name, "SetAVTransportURI")) return setUri(body);
		if(!strcmp(name, "Play")) { if(state == Empty) return 701; if(state == Stopped) report(Opening, 0); order(PlayIt, 0, 0, 0, 0, 0); return 0; }
		if(!strcmp(name, "Pause")) { if(state != Going && state != Paused && state != Opening) return 701; order(PauseIt, 0, 0, 0, 0, 0); return 0; }
		if(!strcmp(name, "Stop")) { order(StopIt, 0, 0, 0, 0, 0); if(state != Empty) report(Stopped, 0); return 0; }
		if(!strcmp(name, "Next") || !strcmp(name, "Previous")) return 711;
		if(!strcmp(name, "Seek"))
		{
			char *unit = inside(body, "Unit"), *to = inside(body, "Target"); int bad = !unit || !to;
			if(!bad && (!strcmp(unit, "REL_TIME") || !strcmp(unit, "ABS_TIME"))) { double s = cueTime(to); lock(); if(now_.length > 1 && s > now_.length - 1) s = now_.length - 1; now_.at = s; unlock(); order(SeekTo, s, 0, 0, 0, 0); }
			else if(bad || strcmp(unit, "TRACK_NR")) bad = 1;
			free(unit); free(to); return bad ? 710 : 0;
		}
		if(!strcmp(name, "GetTransportInfo")) { out(t, "CurrentTransportState", stateNames[state]); out(t, "CurrentTransportStatus", error ? "ERROR_OCCURRED" : "OK"); out(t, "CurrentSpeed", "1"); return 0; }
		if(!strcmp(name, "GetPositionInfo"))
		{
			out(t, "Track", state == Empty ? "0" : "1"); out(t, "TrackDuration", length); lock(); out(t, "TrackMetaData", now_.meta); out(t, "TrackURI", now_.uri); unlock();
			out(t, "RelTime", at); out(t, "AbsTime", at); out(t, "RelCount", "2147483647"); out(t, "AbsCount", "2147483647"); return 0;
		}
		if(!strcmp(name, "GetMediaInfo"))
		{
			out(t, "NrTracks", state == Empty ? "0" : "1"); out(t, "MediaDuration", length); lock(); out(t, "CurrentURI", now_.uri); out(t, "CurrentURIMetaData", now_.meta); unlock();
			out(t, "NextURI", ""); out(t, "NextURIMetaData", ""); out(t, "PlayMedium", state == Empty ? "NONE" : "NETWORK"); out(t, "RecordMedium", "NOT_IMPLEMENTED"); out(t, "WriteStatus", "NOT_IMPLEMENTED"); return 0;
		}
		if(!strcmp(name, "GetDeviceCapabilities")) { out(t, "PlayMedia", "NETWORK,NONE"); out(t, "RecMedia", "NOT_IMPLEMENTED"); out(t, "RecQualityModes", "NOT_IMPLEMENTED"); return 0; }
		if(!strcmp(name, "GetTransportSettings")) { out(t, "PlayMode", "NORMAL"); out(t, "RecQualityMode", "NOT_IMPLEMENTED"); return 0; }
		if(!strcmp(name, "GetCurrentTransportActions")) { out(t, "Actions", possible(state)); return 0; }
	}
	else if(which == 1)
	{
		if(!strcmp(name, "ListPresets")) { out(t, "CurrentPresetNameList", "FactoryDefaults"); return 0; }
		if(!strcmp(name, "SelectPreset")) return 0;
		if(!strcmp(name, "GetMute")) { out(t, "CurrentMute", mute ? "1" : "0"); return 0; }
		if(!strcmp(name, "GetVolume")) { snprintf(b, sizeof b, "%d", volume); out(t, "CurrentVolume", b); return 0; }
		if(!strcmp(name, "SetVolume"))
		{
			if(!(c = inside(body, "DesiredVolume"))) return 402;
			volume = atoi(c); free(c); if(volume < 0) volume = 0; if(volume > 100) volume = 100;
			lock(); if(now_.volume != volume) { now_.volume = volume; now_.sound++; } unlock(); order(Volume, volume, 0, 0, 0, 0); return 0;
		}
		if(!strcmp(name, "SetMute"))
		{
			if(!(c = inside(body, "DesiredMute"))) return 402;
			mute = *c == '1' || !strcasecmp(c, "true") || !strcasecmp(c, "yes"); free(c);
			lock(); if(now_.mute != mute) { now_.mute = mute; now_.sound++; } unlock(); order(Mute, mute, 0, 0, 0, 0); return 0;
		}
	}
	else
	{
		if(!strcmp(name, "GetProtocolInfo")) { out(t, "Source", ""); out(t, "Sink", sink); return 0; }
		if(!strcmp(name, "GetCurrentConnectionIDs")) { out(t, "ConnectionIDs", "0"); return 0; }
		if(!strcmp(name, "GetCurrentConnectionInfo"))
		{
			out(t, "RcsID", "0"); out(t, "AVTransportID", "0"); out(t, "ProtocolInfo", ""); out(t, "PeerConnectionManager", ""); out(t, "PeerConnectionID", "-1"); out(t, "Direction", "Input"); out(t, "Status", "OK"); return 0;
		}
	}
	return 401;
}

/* ---- sockets ---- */
static unsigned short swap16(unsigned short v) { return (unsigned short)(v << 8 | v >> 8); }
static unsigned swap32(unsigned v) { return v << 24 | (v & 0xff00) << 8 | (v >> 8 & 0xff00) | v >> 24; }
static Address address(unsigned host, int port) { Address a; memset(&a, 0, sizeof a); a.len = sizeof a; a.family = 2; a.addr = swap32(host); a.port = swap16((unsigned short)port); return a; }
static void dotted(char *t, unsigned long size, unsigned net) { unsigned a = swap32(net); snprintf(t, size, "%u.%u.%u.%u", a >> 24, a >> 16 & 255, a >> 8 & 255, a & 255); }
static int atHome(unsigned net) { unsigned a = swap32(net); return a >> 24 == 10 || a >> 20 == 0xac1 || a >> 16 == 0xc0a8 || a >> 16 == 0xa9fe || a >> 24 == 127; }
static void patience(int s, int seconds_) { long t[2]; int on = 1; t[0] = seconds_; t[1] = 0; setsockopt(s, 0xffff, 0x1006, t, sizeof t); setsockopt(s, 0xffff, 0x1005, t, sizeof t); setsockopt(s, 0xffff, 0x1022, &on, sizeof on); fcntl(s, 2, 1); }
static int sendAll(int s, const char *c, unsigned long n) { while(n) { long k = sendto(s, c, n, 0, 0, 0); if(k <= 0) return 0; c += k; n -= k; } return 1; }
static int myAddress(char *t, unsigned long size, unsigned net)   /* ours, as seen from there */
{
	Address to = address(0, 9), me; unsigned n = sizeof me; int s = socket(2, 2, 0), ok;
	to.addr = net; if(s < 0) return 0;
	ok = !connect(s, &to, sizeof to) && !getsockname(s, &me, &n) && me.addr; close(s);
	if(ok) dotted(t, size, me.addr);
	return ok;
}
static void answer(int s, int code, const char *type, const char *extra, const char *body, unsigned long n)
{
	Text t = {0, 0, 0};
	putf(&t, "HTTP/1.1 %d %s\r\nServer: " SERVER "\r\nConnection: close\r\nContent-Length: %lu\r\n", code, code == 200 ? "OK" : code == 404 ? "Not Found" : code == 412 ? "Precondition Failed" : code == 500 ? "Internal Server Error" : "Error", n);
	if(type) putf(&t, "Content-Type: %s\r\n", type);
	if(extra) put(&t, extra);
	put(&t, "EXT:\r\n\r\n"); if(sendAll(s, t.s, t.n) && n) sendAll(s, body, n);
	free(t.s);
}

/* ---- events ---- */
typedef struct { int used, which; unsigned seq, seen, ip; int port; long until; char sid[64], path[300]; } Listener;
static Listener listeners[12]; static unsigned sidCount;
static void change(Text *t, int which)                          /* what LastChange says now */
{
	char b[20];
	lock();
	if(which == 0)
	{
		putf(t, "<Event xmlns=\"urn:schemas-upnp-org:metadata-1-0/AVT/\"><InstanceID val=\"0\"><TransportState val=\"%s\"/><TransportStatus val=\"%s\"/><TransportPlaySpeed val=\"1\"/><CurrentPlayMode val=\"NORMAL\"/><NumberOfTracks val=\"%d\"/><CurrentTrack val=\"%d\"/><CurrentTransportActions val=\"%s\"/>",
			stateNames[now_.state], now_.error ? "ERROR_OCCURRED" : "OK", now_.state != Empty, now_.state != Empty, possible(now_.state));
		clock_(b, sizeof b, now_.length); putf(t, "<CurrentTrackDuration val=\"%s\"/><CurrentMediaDuration val=\"%s\"/>", b, b);
		put(t, "<AVTransportURI val=\""); putx(t, now_.uri); put(t, "\"/><CurrentTrackURI val=\""); putx(t, now_.uri); put(t, "\"/><AVTransportURIMetaData val=\""); putx(t, now_.meta); put(t, "\"/><CurrentTrackMetaData val=\""); putx(t, now_.meta); put(t, "\"/></InstanceID></Event>");
	}
	else putf(t, "<Event xmlns=\"urn:schemas-upnp-org:metadata-1-0/RCS/\"><InstanceID val=\"0\"><Volume channel=\"Master\" val=\"%d\"/><Mute channel=\"Master\" val=\"%d\"/><PresetNameList val=\"FactoryDefaults\"/></InstanceID></Event>", now_.volume, now_.mute);
	unlock();
}
static int reach(unsigned ip, int port)
{
	Address a = address(0, port); Poll p; int s = socket(2, 1, 0), bad = 1; unsigned n = sizeof bad;
	if(s < 0) return -1;
	a.addr = ip; fcntl(s, 4, 4); connect(s, &a, sizeof a); p.fd = s; p.events = 4; p.revents = 0;
	if(poll(&p, 1, 1500) != 1 || getsockopt(s, 0xffff, 0x1007, &bad, &n) || bad) { close(s); return -1; }
	fcntl(s, 4, 0); patience(s, 2); return s;
}
static void tell(Listener *l)
{
	Text x = {0, 0, 0}, t = {0, 0, 0}; char ip[20], b[200]; int s, ok = 0;
	put(&t, "<?xml version=\"1.0\"?>\n<e:propertyset xmlns:e=\"urn:schemas-upnp-org:event-1-0\">");
	if(l->which == 2) putf(&t, "<e:property><SourceProtocolInfo></SourceProtocolInfo></e:property><e:property><CurrentConnectionIDs>0</CurrentConnectionIDs></e:property>"), put(&t, "<e:property><SinkProtocolInfo>"), put(&t, sink), put(&t, "</SinkProtocolInfo></e:property>");
	else { change(&x, l->which); put(&t, "<e:property><LastChange>"); putx(&t, x.s); put(&t, "</LastChange></e:property>"); x.n = 0; }
	put(&t, "</e:propertyset>");
	dotted(ip, sizeof ip, l->ip); room(&x, 0); x.s[0] = 0; x.n = 0;
	putf(&x, "NOTIFY %s HTTP/1.1\r\nHOST: %s:%d\r\nCONTENT-TYPE: text/xml; charset=\"utf-8\"\r\nNT: upnp:event\r\nNTS: upnp:propchange\r\nSID: %s\r\nSEQ: %u\r\nCONTENT-LENGTH: %lu\r\nConnection: close\r\n\r\n", l->path, ip, l->port, l->sid, l->seq, t.n);
	if((s = reach(l->ip, l->port)) >= 0) { ok = sendAll(s, x.s, x.n) && sendAll(s, t.s, t.n) && recv(s, b, sizeof b, 0) > 0; close(s); }
	free(x.s); free(t.s); l->seq = l->seq == 0xffffffffu ? 1 : l->seq + 1;
	if(!ok) { l->used = 0; logline("a sender went away: ", ip); }
}
static int tellAll(void)                                          /* how many listen */
{
	int i, n = 0; long t = time(0); unsigned v[3];
	lock(); v[0] = now_.transport; v[1] = now_.sound; v[2] = 1; unlock();
	for(i = 0; i < 12; i++)
	{
		Listener *l = &listeners[i];
		if(l->used && t > l->until) l->used = 0;
		if(l->used && l->seen != v[l->which]) { l->seen = v[l->which]; tell(l); }
		n += l->used;
	}
	return n;
}

/* ---- requests ---- */
static int header(const char *head, const char *name, char *to, unsigned long size)
{
	unsigned long n = strlen(name), i; const char *c = head;
	while((c = strchr(c, '\n')))
	{
		c++; if(strncasecmp(c, name, n) || c[n] != ':') continue;
		for(c += n + 1; *c == ' ' || *c == '\t'; c++) ;
		for(i = 0; c[i] && c[i] != '\r' && c[i] != '\n' && i < size - 1; i++) to[i] = c[i];
		to[i] = 0; return 1;
	}
	*to = 0; return 0;
}
static void subscribe(int s, int which, const char *head, unsigned peer, int end)
{
	char sid[80], from[500], extra[200]; Listener *l = 0; int i, old = header(head, "SID", sid, sizeof sid);
	if(old) { for(i = 0; i < 12; i++) if(listeners[i].used && !strcmp(listeners[i].sid, sid)) l = &listeners[i]; if(!l || l->ip != peer) { answer(s, 412, 0, 0, 0, 0); return; } }
	if(end) { if(l) l->used = 0; answer(s, l ? 200 : 412, 0, 0, 0, 0); return; }
	if(!old)
	{
		char *c, *e; unsigned ip = 0;
		header(head, "CALLBACK", from, sizeof from); c = strstr(from, "http://"); if(!c) { answer(s, 412, 0, 0, 0, 0); return; }
		for(c += 7, i = 0; i < 4; i++, c = e + 1) { unsigned long k = strtoul(c, &e, 10); if(e == c || k > 255 || (i < 3 && *e != '.')) break; ip = ip << 8 | (unsigned)k; if(i == 3) { i++; c = e; break; } }
		/* events go back to whoever asked, never to a third machine */
		if(i != 4 || swap32(ip) != peer) { answer(s, 412, 0, 0, 0, 0); return; }
		for(i = 0; i < 12 && listeners[i].used; i++) ;
		if(i == 12) for(i = 0, sidCount++; i < 11 && listeners[i].until > listeners[i + 1].until; i++) ;
		l = &listeners[i]; memset(l, 0, sizeof *l); l->ip = peer; l->which = which; l->port = 80;
		if(*c == ':') { l->port = (int)strtoul(c + 1, &e, 10); c = e; }
		for(i = 0; c[i] && c[i] != '>' && c[i] != ' ' && i < 298; i++) l->path[i] = c[i];
		l->path[i] = 0; if(l->path[0] != '/') strcpy(l->path, "/");
		snprintf(l->sid, sizeof l->sid, "uuid:%.23s-%04x%08lx", uuid, ++sidCount & 0xffff, (unsigned long)time(0)); l->used = 1;
	}
	l->until = time(0) + 1800; snprintf(extra, sizeof extra, "SID: %s\r\nTIMEOUT: Second-1800\r\n", l->sid);
	answer(s, 200, 0, extra, 0, 0);
}
static void request(int s, unsigned peer)
{
	unsigned long n = 0, most = 16384, need = 0; char *b = malloc(most + 1), *body = 0, *path, *e, h[300]; int i, which = -1; long began = time(0); Text t = {0, 0, 0}, x = {0, 0, 0};
	for(;;)
	{
		long k;
		if(n == most || time(0) - began > 8 || (k = recv(s, b + n, most - n, 0)) <= 0) goto end;
		n += k; b[n] = 0;
		if(!body && (e = strstr(b, "\r\n\r\n")))
		{
			unsigned long start = e + 4 - b;
			*e = 0; header(b, "Content-Length", h, sizeof h); need = strtoul(h, 0, 10); if(need > 131072) goto end;
			header(b, "Expect", h, sizeof h); if(!strncasecmp(h, "100", 3)) sendAll(s, "HTTP/1.1 100 Continue\r\n\r\n", 25);
			most = start + need; if(most < n) most = n; b = realloc(b, most + 1); body = b + start; need += start;
		}
		if(body && n >= need) break;
	}
	path = strchr(b, ' '); if(!path) goto end; *path++ = 0; if((e = strchr(path, ' '))) *e = ' ';
	for(i = 0; i < 3; i++) if(*path == '/' && !strncmp(path + 1, services[i].path, 3) && path[4] == '/') which = i;
	/* b now ends at the method; the headers go on from path */
	if(!strcmp(b, "GET") || !strcmp(b, "HEAD"))
	{
		int only = *b == 'H';
		if(!strncmp(path, "/device.xml", 11)) describeDevice(&t); else if(which >= 0 && !strncmp(path + 5, "scpd.xml", 8)) describeService(&t, which);
		else if(!strncmp(path, "/icon.png", 9)) { FILE *f = fopen(ICONFILE, "r"); if(f) { room(&t, 60000); t.n = fread(t.s, 1, 60000, f); fclose(f); } answer(s, t.n ? 200 : 404, "image/png", 0, t.s, only ? 0 : t.n); goto end; }
		if(t.n) answer(s, 200, "text/xml; charset=\"utf-8\"", 0, t.s, only ? 0 : t.n); else answer(s, 404, 0, 0, 0, 0);
	}
	else if(which >= 0 && (!strcmp(b, "SUBSCRIBE") || !strcmp(b, "UNSUBSCRIBE"))) subscribe(s, which, path, peer, *b == 'U');
	else if(which >= 0 && !strcmp(b, "POST"))
	{
		char *name; int bad;
		header(path, "SOAPACTION", h, sizeof h); name = strchr(h, '#'); if(!name) { answer(s, 412, 0, 0, 0, 0); goto end; }
		name++; if((e = strchr(name, '"'))) *e = 0;
		if(strncmp(name, "Get", 3)) { char ip[20]; dotted(ip, sizeof ip, peer); putf(&x, "%s from %s", name, ip); logline(x.s, 0); }
		bad = clean(name) && clean(body) ? act(which, name, body, &t) : 402; x.n = 0; room(&x, 0); x.s[0] = 0;
		put(&x, "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body>");
		if(bad) putf(&x, "<s:Fault><faultcode>s:Client</faultcode><faultstring>UPnPError</faultstring><detail><UPnPError xmlns=\"urn:schemas-upnp-org:control-1-0\"><errorCode>%d</errorCode><errorDescription>%s</errorDescription></UPnPError></detail></s:Fault>", bad, bad == 401 ? "Invalid Action" : bad == 402 ? "Invalid Args" : "Not possible now");
		else { putf(&x, "<u:%sResponse xmlns:u=\"%s\">", name, services[which].type); if(t.s) put(&x, t.s); putf(&x, "</u:%sResponse>", name); }
		put(&x, "</s:Body></s:Envelope>"); answer(s, bad ? 500 : 200, "text/xml; charset=\"utf-8\"", 0, x.s, x.n);
	}
	else answer(s, 404, 0, 0, 0, 0);
end:
	free(b); free(t.s); free(x.s);
}

/* ---- being found ---- */
#define GROUP 0xeffffffau                                         /* 239.255.255.250 */
static const char *kind(int i, char *t, unsigned long size)      /* the six names we are looked for by */
{
	if(i == 0) return "upnp:rootdevice"; if(i == 1) { snprintf(t, size, "uuid:%s", uuid); return t; } if(i == 2) return TYPE; return services[i - 3].type;
}
static void announce(int s, const Address *to, const char *wanted_)   /* wanted_: an answer to a search, else to everybody */
{
	char b[900], u[60], ip[20]; int i; unsigned long n = wanted_ ? strlen(wanted_) : 0;
	if(!myAddress(ip, sizeof ip, to->addr)) return;
	for(i = 0; i < 6; i++)
	{
		const char *k = kind(i, u, sizeof u); char usn[200];
		if(wanted_ && strcmp(wanted_, "ssdp:all") && (strlen(k) != n || strcasecmp(k, wanted_))) continue;
		if(i == 1) snprintf(usn, sizeof usn, "%s", k); else snprintf(usn, sizeof usn, "uuid:%s::%s", uuid, k);
		snprintf(b, sizeof b, "%sCACHE-CONTROL: max-age=1800\r\n%sLOCATION: http://%s:%d/device.xml\r\nSERVER: " SERVER "\r\n%s: %s\r\n%sUSN: %s\r\n\r\n", wanted_ ? "HTTP/1.1 200 OK\r\n" : "NOTIFY * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\n",
			wanted_ ? "EXT:\r\n" : "", ip, PORT, wanted_ ? "ST" : "NT", k, wanted_ ? "" : "NTS: ssdp:alive\r\n", usn);
		sendto(s, b, strlen(b), 0, to, sizeof *to);
	}
}
static void *serveCast(void *x)
{
	int on = 1, web = socket(2, 1, 0), find = socket(2, 2, 0), many = 0; Address any = address(0, PORT), all = address(GROUP, 1900); unsigned member[2]; unsigned char hops = 2; long joined = 0; Poll p[2]; char b[1600], h[200];
	patience(web, 3); patience(find, 3);
	setsockopt(web, 0xffff, 4, &on, sizeof on); setsockopt(find, 0xffff, 4, &on, sizeof on); setsockopt(find, 0xffff, 0x200, &on, sizeof on); setsockopt(find, 0, 10, &hops, 1);
	while(bind(web, &any, sizeof any)) sleep(5);
	listen(web, 16); any.port = swap16(1900); if(bind(find, &any, sizeof any)) logline("port 1900 is taken", 0);
	member[0] = swap32(GROUP); member[1] = 0; logline("ready to receive as ", friendly);
	for(;;)
	{
		long t = time(0);
		if(t - joined > 60 || t < joined)                        /* the network may have changed; say hello again too */
		{
			setsockopt(find, 0, 13, member, sizeof member); setsockopt(find, 0, 12, member, sizeof member);
			if((many++ % 5) == 0) announce(find, &all, 0);
			joined = t;
		}
		p[0].fd = web; p[1].fd = find; p[0].events = p[1].events = 1; p[0].revents = p[1].revents = 0;
		poll(p, 2, tellAll() ? 250 : 1000);
		if(p[1].revents & 1)
		{
			Address from; unsigned n = sizeof from; long k = recvfrom(find, b, sizeof b - 1, 0, &from, &n);
			if(k > 0 && atHome(from.addr)) { b[k] = 0; if(!strncmp(b, "M-SEARCH", 8) && header(b, "ST", h, sizeof h)) announce(find, &from, h); }
		}
		if(p[0].revents & 1)
		{
			Address from; unsigned n = sizeof from; int s = accept(web, &from, &n);
			if(s >= 0) { patience(s, 3); if(atHome(from.addr)) request(s, from.addr); close(s); }
		}
	}
	return 0;
}
static void startCast(void)
{
	void *th; FILE *f = fopen(IDFILE, "r"); id (*ask)(id) = dlsym((void *)-2L, "MGCopyAnswer"), n = ask ? ask(str("UserAssignedDeviceName")) : 0; const char *c = utf8(n);
	if(f) { if(!fgets(uuid, 37, f)) uuid[0] = 0; fclose(f); }
	if(strlen(uuid) != 36) { snprintf(uuid, sizeof uuid, "%s", utf8(MSG(MSG(CLS("NSUUID"), "UUID"), "UUIDString"))); unlink(IDFILE); note(IDFILE, uuid); }
	if(c && *c) snprintf(friendly, sizeof friendly, "%.70s", c);
	if(pthread_create(&th, 0, serveCast, 0)) logline("no thread", 0); else pthread_detach(th);
}
