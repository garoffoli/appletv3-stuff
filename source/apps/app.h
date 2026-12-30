/* What the home screen apps here share: an appliance for Apple TV Software 7.x, loaded by beigelist inside AppleTV.app,
 * with one full-screen page. Plain C against the Objective-C runtime, built on the Apple TV with gcc 4.2 and no SDK
 * (../youtube-addon/build.sh). How BackRow wants its controllers and events was learnt from FRKit
 * (github.com/mcMineyC/FRKit). The app defines APP_FILE, APP_CLASS, APP_KEY, APP_NAME, APP_SELS, APP_IMPS and APP_TYPES
 * first, and the app... functions declared below. */
#include "runtime.h"

extern Class class_getSuperclass(Class);
extern void *malloc(unsigned long), *realloc(void *, unsigned long); extern void free(void *);
extern char *strchr(const char *, int), *strrchr(const char *, int), *strdup(const char *);
extern int snprintf(char *, unsigned long, const char *, ...), atoi(const char *), unlink(const char *), mkdir(const char *, unsigned short), strcasecmp(const char *, const char *);
extern int chmod(const char *, unsigned short), rename(const char *, const char *); extern unsigned long strtoul(const char *, char **, int); extern void *memset(void *, int, unsigned long), *memmove(void *, const void *, unsigned long);
extern char *fgets(char *, int, FILE *);
extern void objc_msgSend_stret(void *, id, SEL, ...);
static void *volatile sendStruct = (void *)objc_msgSend_stret;   /* for answers larger than 4 bytes */

#define LOGFILE "/var/mobile/Library/Logs/" APP_FILE ".log"
#define GUARD "/var/mobile/Library/Caches/" APP_FILE ".boot"

static id screen, root, host, repeat, appliance, info;
static int heldKey, heldFor;
static void appBuild(void), appOpened(void), appClosed(void), appBuried(void), appKey(id self, int k);
static int appRepeats(int k);                      /* does holding this key repeat it? */
static void logline(const char *a, const char *b)
{
	char t[700];
	snprintf(t, sizeof t, "%s%s\n", a, b ? b : "");
	note(LOGFILE, t);
}

/* ---- small UIKit helpers ---- */
static Rect rect(float x, float y, float w, float h) { Rect r; r.x = x; r.y = y; r.w = w; r.h = h; return r; }
static id white(float w, float a) { return CALL(id, (id, SEL, float, float))(CLS("UIColor"), S("colorWithWhite:alpha:"), w, a); }
static id view(const char *cls, Rect r)
{
	id v = CALL(id, (id, SEL, Rect))(MSG(CLS(cls), "alloc"), S("initWithFrame:"), r);
	MSG1(root, "addSubview:", v);
	return v;
}
static id label(Rect r, float size, float grey, int align)
{
	id l = view("UILabel", r);
	MSG1(l, "setFont:", CALL(id, (id, SEL, id, float))(CLS("UIFont"), S("fontWithName:size:"), str("HelveticaNeue-Light"), size));
	MSG1(l, "setTextColor:", white(grey, 1)); MSG1(l, "setBackgroundColor:", white(0, 0));
	CALL(void, (id, SEL, int))(l, S("setTextAlignment:"), align);
	return l;
}
static void text(id l, const char *c) { MSG1(l, "setText:", c ? str(c) : 0); }
static void hide(id v, int yes) { CALL(void, (id, SEL, signed char))(v, S("setHidden:"), yes); }

static id every(double seconds, const char *sel, int again)
{
	return CALL(id, (id, SEL, double, id, SEL, id, signed char))(CLS("NSTimer"), S("scheduledTimerWithTimeInterval:target:selector:userInfo:repeats:"), seconds, screen, S(sel), 0, again);
}

