/* YouTubeItalian: loaded into the FrontTube app. Does nothing unless the Apple TV's language is Italian.
 *  - the app's own English texts are translated where a label gets them;
 *  - YouTube's TV client is asked for Italian lists (hl=it, gl=IT) instead of English ones. Calls for the video streams
 *    are left as they are. The app recognises the view count by the English word, so that one search also accepts the
 *    Italian words. */
#include "runtime.h"
#include "italian.h"

#define LOGFILE "/var/mobile/Library/FrontTube/addon-app.txt"

static void (*oldText)(id, SEL, id), (*oldAttributed)(id, SEL, id);
static id (*oldJSON)(id, SEL, id, unsigned, id *), (*oldQuery)(id, SEL, id, id);
static Range (*oldRange)(id, SEL, id);
extern long time(long *);
static long started;

/* The Italian for a text, 0 when it has none. A % in the table stands for any text, kept as it is. */
static id italian(id text)
{
	const char *c = utf8(text);
	unsigned long n = c ? strlen(c) : 0, i;
	if(!n || n > 400) return 0;
	for(i = 0; i < sizeof(table) / sizeof(*table); i++)
	{
		const char *en = table[i].en, *it = table[i].it, *gap = strstr(en, "%"), *hole = strstr(it, "%");
		unsigned long before, after, kept, head;
		char out[1200];
		if(!gap) { if(!strcmp(c, en)) return str(it); continue; }
		before = gap - en; after = strlen(gap + 1);
		if(n < before + after || strncmp(c, en, before) || strcmp(c + n - after, gap + 1)) continue;
		if(!hole) return str(it);
		kept = n - before - after; head = hole - it;
		memcpy(out, it, head); memcpy(out + head, c + before, kept); strcpy(out + head + kept, hole + 1);
		return str(out);
	}
	return 0;
}

static void setText(id self, SEL _cmd, id text)
{
	id it = italian(text);
	oldText(self, _cmd, it ? it : text);
}
static void setAttributed(id self, SEL _cmd, id text)
{
	id it = text ? italian(MSG(text, "string")) : 0;
	if(it)
	{
		id attributes = CALL(id, (id, SEL, unsigned, Range *))(text, S("attributesAtIndex:effectiveRange:"), 0, 0);
		text = MSG(CALL(id, (id, SEL, id, id))(MSG(CLS("NSAttributedString"), "alloc"), S("initWithString:attributes:"), it, attributes), "autorelease");
	}
	oldAttributed(self, _cmd, text);
}

static int isDictionary(id o) { return o && CALL(signed char, (id, SEL, Class))(o, S("isKindOfClass:"), objc_getClass("NSDictionary")); }
static id get(id d, const char *key) { return isDictionary(d) ? MSG1(d, "objectForKey:", str(key)) : 0; }
static void set(id d, const char *key, id value) { CALL(void, (id, SEL, id, id))(d, S("setObject:forKey:"), value, str(key)); }

/* The signed-out home's rows are English searches. Changed only while the app starts, so what is typed never is. */
static id homeSearch(id query)
{
	static const char *const words[][2] = {{"viral videos this week", "video virali della settimana"}, {"music", "musica italiana"},
		{"gaming", "gaming ita"}, {"news", "notizie di oggi"}, {"sports highlights", "highlights sport"},
		{"comedy", "comici italiani"}, {"technology", "tecnologia"}};
	const char *c = query && time(0) - started < 20 ? utf8(MSG(query, "description")) : 0;
	unsigned i;
	for(i = 0; c && i < sizeof(words) / sizeof(*words); i++) if(!strcmp(c, words[i][0])) return str(words[i][1]);
	return 0;
}

static id json(id self, SEL _cmd, id object, unsigned options, id *error)
{
	id context = get(object, "context"), client = get(context, "client"), name = get(client, "clientName");
	if(name && MSG(name, "description") && !strcmp(utf8(MSG(name, "description")), "TVHTML5"))
	{
		id o = MSG(MSG(object, "mutableCopy"), "autorelease"), c = MSG(MSG(context, "mutableCopy"), "autorelease");
		id k = MSG(MSG(client, "mutableCopy"), "autorelease"), home;
		set(k, "hl", str("it")); set(k, "gl", str("IT"));
		set(c, "client", k); set(o, "context", c);
		home = homeSearch(get(object, "query"));
		if(home) set(o, "query", home);
		object = o;
	}
	return oldJSON(self, _cmd, object, options, error);
}

static id query(id self, SEL _cmd, id name, id value)   /* the search suggestions */
{
	const char *n = utf8(name);
	if(n && !strcmp(n, "hl")) value = str("it");
	if(n && !strcmp(n, "gl")) value = str("it");
	return oldQuery(self, _cmd, name, value);
}

static Range range(id self, SEL _cmd, id what)
{
	static const char *const view[] = {"visualizz", 0}, *const watching[] = {"guardando", "spettator", "in visione", 0};
	Range r = oldRange(self, _cmd, what);
	unsigned n;
	const char *c, *const *w;
	if(r.location != 0x7fffffff || !what) return r;
	n = CALL(unsigned, (id, SEL))(what, S("length"));
	if(n != 4 && n != 8) return r;
	c = utf8(what);
	w = !c ? 0 : !strcmp(c, "view") ? view : !strcmp(c, "watching") ? watching : 0;
	for(; w && *w && r.location == 0x7fffffff; w++) r = oldRange(self, _cmd, str(*w));
	return r;
}

__attribute__((constructor)) static void start(void)
{
	id pool; id languages; const char *first;
	started = time(0);
	pool = MSG(MSG(CLS("NSAutoreleasePool"), "alloc"), "init");
	languages = MSG(CLS("NSLocale"), "preferredLanguages");
	first = languages ? utf8(MSG(languages, "firstObject")) : 0;
	if(!first || strncmp(first, "it", 2)) note(LOGFILE, "the Apple TV is not in Italian: nothing changed\n");
	else
	{
		oldText = (void (*)(id, SEL, id))hook(objc_getClass("UILabel"), "setText:", (IMP)setText);
		oldAttributed = (void (*)(id, SEL, id))hook(objc_getClass("UILabel"), "setAttributedText:", (IMP)setAttributed);
		oldRange = (Range (*)(id, SEL, id))hook(objc_getClass("NSString"), "rangeOfString:", (IMP)range);
		oldQuery = (id (*)(id, SEL, id, id))hook(object_getClass(CLS("NSURLQueryItem")), "queryItemWithName:value:", (IMP)query);
		/* only with the view count's words known */
		if(oldRange) oldJSON = (id (*)(id, SEL, id, unsigned, id *))hook(object_getClass(CLS("NSJSONSerialization")), "dataWithJSONObject:options:error:", (IMP)json);
		note(LOGFILE, oldText && oldAttributed && oldRange && oldQuery && oldJSON ? "Italian ready\n" : "Italian only in part\n");
	}
	MSG(pool, "drain");
}
