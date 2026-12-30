/* YouTubeHome: loaded into the Apple TV home screen (lowtide). For the FrontTube tile only:
 *  - its own banner. The tile is an instance of Apple's COMPUTERSAppliance and FrontTube does not replace
 *    -topShelfController, so highlighting it showed the Home Sharing ("In casa") banner;
 *  - the name YouTube, under the icon and on the start screen. FrontTube's identifiers and files stay as they are,
 *    because its start and its updates rely on them.
 * Also the place of the tiles: the first row holds five "primary" ones, and FrontTube, being one, pushed Apple's Computers
 * out of it. YouTube is made an ordinary tile next to Prime Video, and Computers comes back by itself. Once a tile is moved with the remote the order is left alone for good (MOVED).
 * Remove this package if FrontTube ever ships its own banner. */
#include "runtime.h"

#define TILE "com.atv.frontrow.appliance.fronttube"
#define LOGO "/Library/Application Support/FrontTube/Assets/splash.png"
#define LOGFILE "/var/mobile/Library/FrontTube/addon-home.txt"
#define MOVED "/var/mobile/Library/FrontTube/tiles-moved-by-hand"

static id controller;     /* one, kept for as long as the home screen runs */
static id (*oldShelf)(id, SEL), (*oldName)(id, SEL);
static id (*oldCategory)(id, SEL, id, id, float);
static id (*oldAlert)(id, SEL, int, id, id, id);

static id renamed(id text)
{
	const char *c = utf8(text);
	if(c && !strcmp(c, "FrontTube")) return str("YouTube");
	if(c && !strcmp(c, "Starting...")) return str("Avvio in corso...");
	return text;
}

/* An empty Apple banner with the logo in it. */
static id banner(id self, SEL _cmd)
{
	id image = MSG1(CLS("UIImage"), "imageWithContentsOfFile:", str(LOGO));
	id shelf = MSG(MSG(CLS("BRTopShelfView"), "alloc"), "init");
	if(shelf && image && class_getInstanceMethod(objc_getClass("BRTopShelfView"), S("setCustomLogoControl:")))
	{
		Rect r = {0, 0, 900, 202};
		id holder = MSG(MSG(CLS("BRControl"), "alloc"), "init");
		id view = MSG1(MSG(CLS("UIImageView"), "alloc"), "initWithImage:", image);
		CALL(void, (id, SEL, Rect))(holder, S("setFrame:"), r);
		CALL(void, (id, SEL, Rect))(view, S("setFrame:"), r);
		CALL(void, (id, SEL, int))(view, S("setContentMode:"), 1);                  /* aspect fit */
		CALL(void, (id, SEL, unsigned))(view, S("setAutoresizingMask:"), 1 | 4 | 8 | 32);   /* stays centred */
		MSG1(holder, "addSubview:", view);
		MSG1(shelf, "setCustomLogoControl:", holder);
		CALL(void, (id, SEL, int))(shelf, S("setState:"), 1);   /* the logo; 0 is the Apple TV picture, 2 a row of covers */
		MSG(view, "release");
		MSG(holder, "release");
	}
	return MSG(shelf, "autorelease");
}
static void nothing(id self, SEL _cmd) {}

static id shelfController(id self, SEL _cmd)
{
	const char *c = utf8(MSG(MSG(self, "applianceInfo"), "description"));
	return c && strstr(c, TILE) ? controller : oldShelf(self, _cmd);
}
static id name(id self, SEL _cmd) { return renamed(oldName(self, _cmd)); }
static id category(id self, SEL _cmd, id title, id ident, float order) { return oldCategory(self, _cmd, renamed(title), ident, order); }
static id alert(id self, SEL _cmd, int type, id title, id first, id second)
{
	const char *c = utf8(title);
	if(c && !strcmp(c, "FrontTube")) { title = renamed(title); first = renamed(first); }
	return oldAlert(self, _cmd, type, title, first, second);
}

/* ---- the order of the tiles ---- */
static id (*oldArrange)(id, SEL, id);
static signed char (*oldMove)(id, SEL, long, long);
static id keyOf(id appliance) { return MSG(MSG(appliance, "applianceInfo"), "key"); }
static int find(id list, const char *key)
{
	int i, n = CALL(int, (id, SEL))(list, S("count"));
	for(i = 0; i < n; i++)
	{
		const char *c = utf8(keyOf(CALL(id, (id, SEL, unsigned))(list, S("objectAtIndex:"), i)));
		if(c && !strncmp(c, "merchant.", 9)) c += 9;      /* store apps, and beigelist's */
		if(c && !strcmp(c, key)) return i;
	}
	return -1;
}
/* These come first, in this order. The others depend on the country of the Apple ID and stay as they are; beigelist gives
 * the added apps in another order at every start. */
static const char *const order[] = {"com.apple.frontrow.appliance.legacyiptv", "com.apple.frontrow.appliance.legacyvideo", "com.apple.frontrow.appliance.legacycast", "com.apple.frontrow.appliance.jellyfintv", TILE, "com.amazon.appletv",
	"com.apple.frontrow.appliance.kodi", "com.apple.frontrow.appliance.legacyplaza", "com.atvbrowser.appliance", "com.apple.frontrow.appliance.legacyfiles", 0};
static void toPlace(id list, int from, int to)
{
	id one = MSG(CALL(id, (id, SEL, unsigned))(list, S("objectAtIndex:"), from), "retain");
	CALL(void, (id, SEL, unsigned))(list, S("removeObjectAtIndex:"), from);
	CALL(void, (id, SEL, id, unsigned))(list, S("insertObject:atIndex:"), one, to);
	MSG(one, "release");
}
static signed char (*oldPrimary)(id, SEL);
static signed char primary(id self, SEL _cmd)
{
	const char *c = utf8(MSG(self, "key"));
	return c && !strcmp(c, TILE) ? 0 : oldPrimary(self, _cmd);
}
static id arrange(id self, SEL _cmd, id all)
{
	static int told;
	int i, n;
	id list = oldArrange(self, _cmd, all); FILE *f = fopen(MOVED, "r");
	if(f) { fclose(f); return list; }
	if(!list || !CALL(signed char, (id, SEL, id))(list, S("isKindOfClass:"), CLS("NSArray"))) return list;
	list = MSG1(CLS("NSMutableArray"), "arrayWithArray:", list);
	n = CALL(int, (id, SEL))(list, S("count"));
	if(n > told)      /* the menu asks again as more tiles arrive */
	{
		for(i = 0; i < n; i++) { const char *c = utf8(keyOf(CALL(id, (id, SEL, unsigned))(list, S("objectAtIndex:"), i))); note(LOGFILE, i ? " " : "tiles: "); note(LOGFILE, c ? c : "?"); }
		note(LOGFILE, "\n"); told = n;
	}
	for(i = 0, n = 0; order[i]; i++) { int at = find(list, order[i]); if(at >= 0) toPlace(list, at, n++); }
	return list;
}
static signed char moved(id self, SEL _cmd, long from, long to)
{
	signed char r = oldMove(self, _cmd, from, to);
	FILE *f = r ? fopen(MOVED, "w") : 0;
	if(f) fclose(f);
	return r;
}

__attribute__((constructor)) static void start(void)
{
	Class computers = objc_getClass("COMPUTERSAppliance"), mine;
	if(!computers || !objc_getClass("BRTopShelfView") || !objc_getClass("BRControl")) { note(LOGFILE, "not the home screen: nothing changed\n"); return; }
	mine = objc_allocateClassPair(objc_getClass("NSObject"), "LATVYouTubeBanner", 0);
	if(!mine) return;
	class_addMethod(mine, S("topShelfView"), (IMP)banner, "@@:");
	class_addMethod(mine, S("mainMenuShelfView"), (IMP)banner, "@@:");
	class_addMethod(mine, S("refresh"), (IMP)nothing, "v@:");
	class_addMethod(mine, S("selectCategoryWithIdentifier:"), (IMP)nothing, "v@:@");
	objc_registerClassPair(mine);
	controller = MSG(MSG(mine, "alloc"), "init");
	oldShelf = (id (*)(id, SEL))hook(computers, "topShelfController", (IMP)shelfController);
	oldName = (id (*)(id, SEL))hook(objc_getClass("BRApplianceInfo"), "name", (IMP)name);
	oldCategory = (id (*)(id, SEL, id, id, float))hook(object_getClass(CLS("BRApplianceCategory")), "categoryWithName:identifier:preferredOrder:", (IMP)category);
	oldAlert = (id (*)(id, SEL, int, id, id, id))hook(object_getClass(CLS("BRAlertController")), "alertOfType:titled:primaryText:secondaryText:", (IMP)alert);
	oldPrimary = (signed char (*)(id, SEL))hook(objc_getClass("BRApplianceInfo"), "primaryAppliance", (IMP)primary);
	oldArrange = (id (*)(id, SEL, id))hook(objc_getClass("ATVMainMenuController"), "_arrangeAppliances:", (IMP)arrange);
	oldMove = (signed char (*)(id, SEL, long, long))hook(objc_getClass("ATVMainMenuButtonGrid"), "moveItemAtIndex:toIndex:", (IMP)moved);
	note(LOGFILE, !oldShelf ? "banner: no method\n" : !oldName || !oldCategory || !oldAlert ? "ready, name only in part\n" : "ready\n");
}
