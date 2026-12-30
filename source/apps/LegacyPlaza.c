/* LegacyPlaza: the vaporwave radio Nightwave Plaza (plaza.one) on the Apple TV 3 home screen. The stream is the one the
 * station's own iOS app uses (github.com/nightwaveplaza/app-ios, MIT licence, (c) 2026 Alexander Morozov); its logo is from
 * there too. The song's name comes inside the stream: the station's address for it (api.plaza.one), which also has the
 * covers, takes no encryption that this system knows. Unofficial: not made by the station.
 *
 * Remote: Play/Pause or Select stops and starts the radio, Menu leaves (and ends the music). */
#define APP_FILE "LegacyPlaza"
#define APP_CLASS "LATVPlaza"
#define APP_KEY "com.apple.frontrow.appliance.legacyplaza"
#define APP_NAME "Nightwave Plaza"
#define APP_SELS "latvTick:", "latvSong", "observeValueForKeyPath:ofObject:change:context:"
#define APP_IMPS (IMP)tick, (IMP)song, (IMP)tagged
#define APP_TYPES "v@:@", "v@:", "v@:@@@^v"
#include "app.h"

#define STREAM "https://radio.plaza.one/hls.m3u8"
#define LOGO "/Applications/AppleTV.app/Appliances/LegacyPlaza.frappliance/logo.png"

static id songTitle, artist, album, state, player, item, timer;
static int ticks, paused, waited, ready;

static void song(id self, SEL _cmd)    /* the tags that came last with the sound */
{
	static char last[300];
	id tags = MSG(item, "timedMetadata"); int i, n = tags ? CALL(int, (id, SEL))(tags, S("count")) : 0;
	for(i = 0; i < n; i++)
	{
		id tag = CALL(id, (id, SEL, unsigned))(tags, S("objectAtIndex:"), i), v = MSG(tag, "stringValue");
		const char *k = utf8(MSG(tag, "commonKey"));
		static int odd;
		if(!k && odd < 5) { odd++; logline("tag: ", utf8(MSG(tag, "description"))); }
		if(!k || !v) continue;
		if(!strcmp(k, "title")) { MSG1(songTitle, "setText:", v); if(strcmp(last, utf8(v))) { snprintf(last, sizeof last, "%s", utf8(v)); logline("song: ", last); } }
		else if(!strcmp(k, "artist")) MSG1(artist, "setText:", v);
		else if(!strcmp(k, "albumName")) MSG1(album, "setText:", v);
	}
}
static void tagged(id self, SEL _cmd, id path, id object, id change, void *context)   /* the player gives tags only to who asks */
{
	CALL(void, (id, SEL, SEL, id, signed char))(self, S("performSelectorOnMainThread:withObject:waitUntilDone:"), S("latvSong"), 0, 0);
}
static void stop(void)
{
	if(player) { CALL(void, (id, SEL, id, id))(item, S("removeObserver:forKeyPath:"), screen, str("timedMetadata")); MSG(player, "pause"); MSG(player, "release"); MSG(item, "release"); }
	player = item = 0; ready = 0;
}
static void go(void)                   /* a live stream: starting again means joining again */
{
	stop();
	item = MSG(MSG1(CLS("AVPlayerItem"), "playerItemWithURL:", MSG1(CLS("NSURL"), "URLWithString:", str(STREAM))), "retain");
	CALL(void, (id, SEL, id, id, unsigned, void *))(item, S("addObserver:forKeyPath:options:context:"), screen, str("timedMetadata"), 0, 0);
	player = MSG1(MSG(CLS("AVPlayer"), "alloc"), "initWithPlayerItem:", item);
	MSG(player, "play"); waited = 0; text(state, "Connessione...");
}
static void tick(id self, SEL _cmd, id t)
{
	char b[300]; int status = item ? CALL(int, (id, SEL))(item, S("status")) : 0;
	ticks++;
	if(paused) return;
	if(ticks % 20 == 1 && objc_getClass("BRBackgroundTaskManager")) MSG(CLS("BRBackgroundTaskManager"), "holdOffBackgroundTasks");
	if(status == 1 && !ready) { ready = 1; text(state, "In onda"); logline("ready", 0); }
	if(!ready && (status == 2 || ++waited > 25))
	{
		text(state, "La radio non risponde. Premi Play per riprovare."); paused = 1;
		logline("failed: ", status == 2 ? utf8(MSG(MSG(item, "error"), "description")) : "no answer in 25 s"); stop();
		return;
	}
	if(ready && ticks % 10 == 0)
	{
		typedef struct { long long value; int scale; unsigned flags; long long epoch; } Time;
		Time now = ((Time (*)(id, SEL))sendStruct)(item, S("currentTime"));
		id log = MSG(MSG(MSG(item, "accessLog"), "events"), "lastObject");
		snprintf(b, sizeof b, "after %d s: clock %d ms, stalls %d, %d kbit/s", ticks, now.scale ? (int)(now.value * 1000 / now.scale % 1000000) : -1,
			log ? CALL(int, (id, SEL))(log, S("numberOfStalls")) : 0, log ? (int)(CALL(double, (id, SEL))(log, S("indicatedBitrate")) / 1000) : 0);
		logline(b, 0);
	}
}

static void colour(id l, float r, float g, float b) { MSG1(l, "setTextColor:", CALL(id, (id, SEL, float, float, float, float))(CLS("UIColor"), S("colorWithRed:green:blue:alpha:"), r, g, b, 1)); }
static void appBuild(void)
{
	id head, cover;
	MSG1(root, "setBackgroundColor:", CALL(id, (id, SEL, float, float, float, float))(CLS("UIColor"), S("colorWithRed:green:blue:alpha:"), 0.07f, 0.04f, 0.16f, 1));
	cover = view("UIImageView", rect(180, 240, 600, 600));
	MSG1(cover, "setImage:", MSG1(CLS("UIImage"), "imageWithContentsOfFile:", str(LOGO))); CALL(void, (id, SEL, int))(cover, S("setContentMode:"), 1);
	head = label(rect(180, 110, 1100, 80), 54, 1, 0); text(head, "Nightwave Plaza"); colour(head, 1, 0.44f, 0.81f);
	songTitle = label(rect(860, 320, 880, 170), 60, 1, 0); CALL(void, (id, SEL, int))(songTitle, S("setNumberOfLines:"), 2);
	artist = label(rect(860, 500, 880, 110), 42, 0.85f, 0); CALL(void, (id, SEL, int))(artist, S("setNumberOfLines:"), 2); colour(artist, 0.45f, 0.86f, 0.95f);
	album = label(rect(860, 615, 880, 60), 34, 0.6f, 0);
	state = label(rect(860, 780, 880, 60), 34, 0.8f, 0);
}
static void appOpened(void)
{
	ticks = paused = 0; go();
	timer = every(1.0, "latvTick:", 1);
}
static void appClosed(void)
{
	if(timer) { MSG(timer, "invalidate"); timer = 0; }
	stop();
}
static void appBuried(void) {}
static int appRepeats(int k) { return 0; }
static void leave(id self);
static void appKey(id self, int k)
{
	if(k == 1) leave(self);
	else if(k == 5 || k > 7)
	{
		paused = !paused;
		if(paused) { stop(); text(state, "In pausa"); } else go();
	}
}
#include "app-end.h"
