/* The rest of app.h, included at the end of an app. */
/* ---- the screen ---- */
static IMP super_(id self, const char *sel) { return class_getMethodImplementation(class_getSuperclass(objc_getClass(APP_CLASS "Screen")), S(sel)); }/* BackRow's layers have their origin at the bottom; turn ours the right way up. */
static void fixFlip(void)
{
	id l = host ? MSG(host, "superlayer") : 0;
	int flipped = 0;
	if(!l) return;
	for(; l; l = MSG(l, "superlayer")) if(CALL(signed char, (id, SEL))(l, S("isGeometryFlipped"))) flipped = !flipped;
	CALL(void, (id, SEL, signed char))(host, S("setGeometryFlipped:"), flipped);
}
static id initScreen(id self, SEL _cmd)
{
	self = ((id (*)(id, SEL))super_(self, "init"))(self, _cmd);
	if(!self || root) return self;
	root = CALL(id, (id, SEL, Rect))(MSG(CLS("UIView"), "alloc"), S("initWithFrame:"), rect(0, 0, 1920, 1080));
	MSG1(root, "setBackgroundColor:", white(0.04f, 1));
	/* a plain layer in between: BackRow sends its own messages to views and to layers' delegates */
	host = MSG(MSG(CLS("CALayer"), "layer"), "retain");
	CALL(void, (id, SEL, Rect))(host, S("setFrame:"), rect(0, 0, 1920, 1080));
	MSG1(host, "addSublayer:", MSG(root, "layer"));
	appBuild();
	return self;
}
static void pushed(id self, SEL _cmd)
{
	id session = MSG(CLS("AVAudioSession"), "sharedInstance");
	((void (*)(id, SEL))super_(self, "wasPushed"))(self, _cmd);
	screen = self;
	MSG1(MSG(self, "layer"), "addSublayer:", host);
	fixFlip();
	CALL(signed char, (id, SEL, id, id *))(session, S("setCategory:error:"), str("AVAudioSessionCategoryPlayback"), 0);
	logline("opened", 0);
	appOpened();
}
static void stopRepeat(void) { if(repeat) { MSG(repeat, "invalidate"); repeat = 0; } heldKey = 0; }
static void popped(id self, SEL _cmd)
{
	stopRepeat(); appClosed();
	MSG(host, "removeFromSuperlayer"); screen = 0;
	((void (*)(id, SEL))super_(self, "wasPopped"))(self, _cmd);
}
static void buried(id self, SEL _cmd)
{
	stopRepeat(); appBuried();
	((void (*)(id, SEL))super_(self, "wasBuried"))(self, _cmd);
}
static void layout(id self, SEL _cmd) { ((void (*)(id, SEL))super_(self, "layoutSubcontrols"))(self, _cmd); if(self == screen) fixFlip(); }
static signed char no(id self, SEL _cmd) { return 0; }
static void leave(id self)
{
	id stack = MSG(self, "stack"), top;
	const char *c;
	MSG(stack, "popController");
	top = MSG(stack, "peekController");    /* beigelist's own page under ours is empty */
	c = top ? utf8(MSG(top, "description")) : 0;
	if(c && strstr(c, "BLApplianceController")) MSG(stack, "popController");
}
static void again(id self, SEL _cmd, id t)
{
	if(!heldKey || !appRepeats(heldKey) || heldFor > 60) { stopRepeat(); return; }
	if(++heldFor > 3) appKey(self, heldKey);
}
/* 1 Menu, 3 up, 4 down, 5 Select, 6 left, 7 right, 10, 15 and 16 play or pause */
static signed char event(id self, SEL _cmd, id e)
{
	int k = CALL(int, (id, SEL))(e, S("remoteAction")), v = CALL(int, (id, SEL))(e, S("value"));
	if(self != screen || !((k >= 1 && k <= 7 && k != 2) || k == 10 || k == 15 || k == 16)) return ((signed char (*)(id, SEL, id))super_(self, "brEventAction:"))(self, _cmd, e);
	stopRepeat();
	if(v != 1) return 1;                   /* releases are ours too, or Menu would also leave the page below */
	appKey(self, k);
	if(screen && appRepeats(k)) { heldKey = k; heldFor = 0; repeat = every(0.12, "latvAgain:", 1); }
	return 1;
}

/* ---- the appliance ---- */
static id infoKey(id self, SEL _cmd) { return str(APP_KEY); }
static id infoName(id self, SEL _cmd) { return str(APP_NAME); }
static id infoStrings(id self, SEL _cmd) { return str(APP_FILE); }   /* without one the home screen shows no name */
static id initAppliance(id self, SEL _cmd, id i)
{
	Class s = class_getSuperclass(objc_getClass(APP_CLASS "Appliance"));
	self = ((id (*)(id, SEL, id))class_getMethodImplementation(s, S("initWithApplianceInfo:")))(self, _cmd, i);
	if(!info) info = MSG(MSG(CLS(APP_CLASS "Info"), "alloc"), "init");
	return self;
}
static id initPlain(id self, SEL _cmd) { return initAppliance(self, S("initWithApplianceInfo:"), 0); }
static id applianceInfo(id self, SEL _cmd) { return info; }
static id categories(id self, SEL _cmd)
{
	id c = CALL(id, (id, SEL, id, id, float))(CLS("BRApplianceCategory"), S("categoryWithName:identifier:preferredOrder:"), str(APP_NAME), str(APP_KEY), 1.0f);
	return c ? MSG1(CLS("NSArray"), "arrayWithObject:", c) : MSG(CLS("NSArray"), "array");
}
static id alias(id self, SEL _cmd, id a) { return str(APP_KEY); }
static signed char yes2(id self, SEL _cmd, id a, id b) { return 1; }
static signed char no2(id self, SEL _cmd, id a, id b) { return 0; }
static void open_(id self, SEL _cmd, id x)
{
	id stack = MSG(MSG(CLS("BRApplicationStackManager"), "singleton"), "stack"), s;
	if(screen) return;
	s = MSG(MSG(CLS(APP_CLASS "Screen"), "alloc"), "init");
	MSG1(stack, "pushController:", s); MSG(s, "release");
}
static id controllerFor(id self, SEL _cmd, id ident, id args)
{
	/* beigelist shows what is returned under its own bar: an empty page there, ours over the whole screen */
	CALL(void, (id, SEL, SEL, id, double))(self, S("performSelector:withObject:afterDelay:"), S("latvOpen:"), 0, 0.0);
	return MSG(MSG(MSG(CLS("BRController"), "alloc"), "init"), "autorelease");
}
static void survived(id self, SEL _cmd, id x) { unlink(GUARD); }

static Class make(const char *name, const char *super, const char *const *sels, const IMP *imps, const char *const *types)
{
	Class s = objc_getClass(super), c = s ? objc_allocateClassPair(s, name, 0) : 0;
	for(; c && *sels; sels++, imps++, types++) class_addMethod(c, S(*sels), *imps, *types);
	if(c) objc_registerClassPair(c);
	return c;
}
static const char *const screenSels[] = {"init", "wasPushed", "wasPopped", "wasBuried", "layoutSubcontrols", "recreateOnReselect", "brEventAction:", "latvAgain:", APP_SELS, 0};
static const IMP screenImps[] = {(IMP)initScreen, (IMP)pushed, (IMP)popped, (IMP)buried, (IMP)layout, (IMP)no, (IMP)event, (IMP)again, APP_IMPS};
static const char *const screenTypes[] = {"@@:", "v@:", "v@:", "v@:", "v@:", "c@:", "c@:@", "v@:@", APP_TYPES};
static const char *const infoSels[] = {"key", "name", "localizedStringsFileName", 0};
static const IMP infoImps[] = {(IMP)infoKey, (IMP)infoName, (IMP)infoStrings};
static const char *const infoTypes[] = {"@@:", "@@:", "@@:"};
static const char *const appSels[] = {"init", "initWithApplianceInfo:", "applianceInfo", "applianceCategories", "identifierForContentAlias:", "handleObjectSelection:userInfo:", "handlePlay:userInfo:",
	"controllerForIdentifier:args:", "latvOpen:", "latvSurvived:", 0};
static const IMP appImps[] = {(IMP)initPlain, (IMP)initAppliance, (IMP)applianceInfo, (IMP)categories, (IMP)alias, (IMP)yes2, (IMP)no2, (IMP)controllerFor, (IMP)open_, (IMP)survived};
static const char *const appTypes[] = {"@@:", "@@:@", "@@:", "@@:", "@@:@", "c@:@@", "c@:@@", "@@:@@", "v@:@", "v@:@"};

__attribute__((constructor)) static void start(void)
{
	/* If the home screen ended three times within 30 s of loading this, stay out of the way. */
	char b[16]; int boots = 0;
	FILE *f;
	if(!objc_getClass("BRController") || !objc_getClass("BRBaseAppliance") || !objc_getClass("BRApplianceInfo")) return;
	if((f = fopen(GUARD, "r"))) { if(fgets(b, sizeof b, f)) boots = atoi(b); fclose(f); }
	if(boots >= 3) { logline("disabled after 3 failed starts; delete " GUARD, 0); return; }
	unlink(GUARD); snprintf(b, sizeof b, "%d\n", boots + 1); note(GUARD, b);
	unlink(LOGFILE);
	if(!make(APP_CLASS "Screen", "BRController", screenSels, screenImps, screenTypes) || !make(APP_CLASS "Info", "BRApplianceInfo", infoSels, infoImps, infoTypes)
		|| !make(APP_CLASS "Appliance", "BRBaseAppliance", appSels, appImps, appTypes)) { logline("classes: failed", 0); return; }
	appliance = MSG(MSG(CLS(APP_CLASS "Appliance"), "alloc"), "init");
	CALL(void, (id, SEL, SEL, id, double))(appliance, S("performSelector:withObject:afterDelay:"), S("latvSurvived:"), 0, 30.0);
	logline("loaded", 0);
#ifdef CAST
	startCast();
#endif
}