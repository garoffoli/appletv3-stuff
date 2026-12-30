/* Newer emoji in the home screen and its apps: gives them the font in FONT instead of the system's own, which stays as it is.
 * Which calls to change was learnt from PoomSmart's EmojiFontManager (github.com/PoomSmart/EmojiFontManager). On the Apple TV
 * the system's font sits in Fonts/Core-UnHinted, and next to it a .ccf file with its character map, to be left out too.
 * Built like the add-ons in ../youtube-addon (build.sh). */
#include "runtime.h"
extern int snprintf(char *, unsigned long, const char *, ...), atoi(const char *), unlink(const char *), access(const char *, int);
extern char *fgets(char *, int, FILE *); extern void *dlopen(const char *, int);
extern void MSHookFunction(void *, void *, void **); extern const void *MSGetImageByName(const char *); extern void *MSFindSymbol(const void *, const char *);
extern void dispatch_after_f(unsigned long long, void *, void *, void (*)(void *)); extern unsigned long long dispatch_time(unsigned long long, long long);
extern struct dispatch_queue_s _dispatch_main_q;
#define FONT "/Library/Application Support/LegacyATV/AppleColorEmoji.ttf"
#define PARSER "/System/Library/PrivateFrameworks/FontServices.framework/libFontParser.dylib"
#define CF "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation"
/* PoomSmart's EmojiAttributes (GPL-3.0): the system's own list of what is an emoji, brought up to date */
#define ATTRIBUTES "/Library/MobileSubstrate/DynamicLibraries/EmojiPort/EmojiAttributes.dylib"
#define GUARD "/var/mobile/Library/Caches/LegacyEmoji.boot"
#define LOGFILE "/var/mobile/Library/Logs/LegacyEmoji.log"

static id ours, none;
static id (*fontsBefore)(id); static id (*extensionBefore)(id, id, id);
static int about(id s) { const char *c = utf8(s); return c && strstr(c, "AppleColorEmoji"); }
static id fonts(id path)                                        /* FPFontCreateFontsWithPath */
{
	id got;
	if(!about(path) || !(got = fontsBefore(ours))) return fontsBefore(path);
	{ static int told; if(!told) { told = 1; note(LOGFILE, "newer font in use\n"); } }
	return got;
}
static id extension(id allocator, id url, id ext)               /* CFURLCreateCopyAppendingPathExtension */
{
	if(url && ext && !strcmp(utf8(ext) ? utf8(ext) : "", "ccf") && about(MSG(url, "path"))) ext = none;
	return extensionBefore(allocator, url, ext);
}
static void survived(void *x) { unlink(GUARD); }
__attribute__((constructor)) static void start(void)
{
	/* If the home screen ended three times within 30 s of loading this, stay out of the way. */
	char b[16]; int boots = 0; FILE *f; void *a, *c; id pool;
	if((f = fopen(GUARD, "r"))) { if(fgets(b, sizeof b, f)) boots = atoi(b); fclose(f); }
	if(boots >= 3) return;
	unlink(LOGFILE);
	if(access(FONT, 4)) { note(LOGFILE, "no font in " FONT "\n"); return; }
	unlink(GUARD); snprintf(b, sizeof b, "%d\n", boots + 1); note(GUARD, b);
	pool = MSG(MSG(CLS("NSAutoreleasePool"), "alloc"), "init");
	ours = MSG(str(FONT), "retain"); none = MSG(str("none"), "retain");
	dlopen(PARSER, 1);
	a = MSFindSymbol(MSGetImageByName(PARSER), "_FPFontCreateFontsWithPath"); c = MSFindSymbol(MSGetImageByName(CF), "_CFURLCreateCopyAppendingPathExtension");
	if(a && c) { MSHookFunction(a, (void *)fonts, (void **)&fontsBefore); MSHookFunction(c, (void *)extension, (void **)&extensionBefore); note(LOGFILE, "loaded\n"); }
	else note(LOGFILE, "this system works differently: nothing changed\n");
	if(fontsBefore) note(LOGFILE, access(ATTRIBUTES, 4) ? "no EmojiAttributes: only emoji known to the system\n" : dlopen(ATTRIBUTES, 1) ? "EmojiAttributes loaded\n" : "EmojiAttributes does not load\n");
	dispatch_after_f(dispatch_time(0, 30000000000LL), &_dispatch_main_q, 0, survived);
	MSG(pool, "drain");
}