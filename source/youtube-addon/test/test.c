/* Loads YouTubeItalian.dylib after UIKit, as MobileSubstrate does, and checks what it does. */
#include "runtime.h"
extern void *dlopen(const char *, int); extern char *dlerror(void); extern int printf(const char *, ...); extern int fflush(void *);
extern void objc_msgSend_stret(void);   /* for methods that return a structure */
static void *volatile sendStruct = (void *)objc_msgSend_stret;
static int bad;
static void check(const char *what, const char *got, const char *want)
{
	int ok = got && !strcmp(got, want);
	if(!ok) bad++;
	printf("%s %s: %s\n", ok ? "ok  " : "FAIL", what, got ? got : "(null)"); fflush(0);
}
static id parse(const char *j)
{
	id d = CALL(id, (id, SEL, unsigned))(str(j), S("dataUsingEncoding:"), 4);
	return CALL(id, (id, SEL, id, unsigned, id *))(CLS("NSJSONSerialization"), S("JSONObjectWithData:options:error:"), d, 0, 0);
}
static const char *client(const char *j, const char *key)
{
	id d = CALL(id, (id, SEL, id, unsigned, id *))(CLS("NSJSONSerialization"), S("dataWithJSONObject:options:error:"), parse(j), 0, 0);
	id o = CALL(id, (id, SEL, id, unsigned, id *))(CLS("NSJSONSerialization"), S("JSONObjectWithData:options:error:"), d, 0, 0);
	return utf8(MSG1(o, "valueForKeyPath:", str(key)));
}
static const char *found(const char *text, const char *what)
{ return ((Range (*)(id, SEL, id))sendStruct)(str(text), S("rangeOfString:"), str(what)).location == 0x7fffffff ? "no" : "yes"; }
int main(int argc, char **argv)
{
	id l, a;
	if(!dlopen("/System/Library/Frameworks/UIKit.framework/UIKit", 2)) { printf("UIKit: %s\n", dlerror()); return 2; }
	MSG(MSG(CLS("NSAutoreleasePool"), "alloc"), "init");
	if(!dlopen(argv[1], 2)) { printf("add-on: %s\n", dlerror()); return 2; }
	printf("loaded\n"); fflush(0);
	l = MSG(MSG(CLS("UILabel"), "alloc"), "init");
#define T(en, it) MSG1(l, "setText:", str(en)); check(en, utf8(MSG(l, "text")), it)
	T("Settings", "Impostazioni"); T("by Rai", "di Rai"); T("EXPORT LOGS", "ESPORTA LOG"); T("Up next in 5", "Prossimo video tra 5"); T("Up next", "Prossimo video");
	T("Auto (720p)", "Automatica (720p)"); T("Una canzone", "Una canzone"); T("1080p", "1080p");
	T("Couldn't reach YouTube (HTTP 500). Select to try again.", "Impossibile raggiungere YouTube (HTTP 500). Premi Seleziona per riprovare.");
	T("New versions are installed after you close the app. This is FrontTube 1.0.", "Le nuove versioni si installano dopo la chiusura dell'app. Versione attuale: 1.0.");
	T("Quality", "Qualit\xc3\xa0");
	MSG1(l, "setText:", 0); printf("%s nil text\n", MSG(l, "text") && *utf8(MSG(l, "text")) ? "FAIL" : "ok  ");
	a = MSG1(MSG(CLS("NSAttributedString"), "alloc"), "initWithString:", str("Welcome!"));
	MSG1(l, "setAttributedText:", a); check("attributed", utf8(MSG(MSG(l, "attributedText"), "string")), "Ti diamo il benvenuto!");
	check("TV call language", client("{\"context\":{\"client\":{\"clientName\":\"TVHTML5\",\"hl\":\"en\",\"gl\":\"US\"}},\"query\":\"x\"}", "context.client.hl"), "it");
	check("TV call keeps the rest", client("{\"context\":{\"client\":{\"clientName\":\"TVHTML5\",\"hl\":\"en\"}},\"query\":\"x\"}", "query"), "x");
	check("home row", client("{\"context\":{\"client\":{\"clientName\":\"TVHTML5\",\"hl\":\"en\"}},\"query\":\"news\"}", "query"), "notizie di oggi");
	check("video call untouched", client("{\"context\":{\"client\":{\"clientName\":\"ANDROID\",\"hl\":\"en\"}}}", "context.client.hl"), "en");
	check("view count", found("1,2 Mln di visualizzazioni", "view"), "yes"); check("view count, English", found("1.2M views", "view"), "yes");
	check("live viewers", found("310 spettatori", "watching"), "yes"); check("age is no view count", found("3 giorni fa", "view"), "no");
	check("suggestions", utf8(MSG(CALL(id, (id, SEL, id, id))(CLS("NSURLQueryItem"), S("queryItemWithName:value:"), str("hl"), str("en")), "value")), "it");
	printf("%d failed\n", bad);
	return bad != 0;
}
