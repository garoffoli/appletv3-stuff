/* What is on the screen while something plays: progress bar, going back and on, subtitles, options. Part of LegacyIPTV.c. */
typedef struct { Time start, length; } Span;
typedef struct { double from, to; char *text; } Cue;
typedef struct { char name[70], lang[12]; int file, index; } Track;      /* file: from a .srt or .vtt, else inside the video */
#define PREFS "/var/mobile/Library/" APP_FILE ".prefs"
#define TRACKS 40
static id shade, ptitle, rail, buffered, fill, elapsed, left, note_, subtitle, panel, panelBar, optName[4], optValue[4], quick, textGroup, audioGroup;
static Cue *cues; static int cueCount, cueNow;
static Track tracks[TRACKS]; static int trackCount, trackAt, audioCount, audioAt;
static int options, optionAt, optionKind[4], optionCount, delay, bigness = 1;       /* delay in half seconds */
static double target = -1, lastNow; static int targetAge, settling, stuck;
static char wanted[12];                                                   /* the subtitle language chosen last */
extern double strtod(const char *, char **);
extern void *dlsym(void *, const char *);

static double secondsOf(Time t) { return (t.flags & 1) && !(t.flags & 28) && t.scale ? (double)t.value / t.scale : -1; }
/* Where it is and what can be reached. 1: a film with an end, 2: live with a stretch to go back in, 0: neither */
static int place3(double *from, double *to, double *now)
{
	id all, v; Span s; double d;
	if(!item || CALL(int, (id, SEL))(item, S("status")) != 1) return 0;
	*now = secondsOf(((Time (*)(id, SEL))sendStruct)(item, S("currentTime"))); d = secondsOf(((Time (*)(id, SEL))sendStruct)(item, S("duration")));
	if(d > 0) { *from = 0; *to = d; return 1; }
	all = MSG(item, "seekableTimeRanges"); v = MSG(all, "lastObject");
	if(!v) return 0;
	CALL(void, (id, SEL, void *))(v, S("getValue:"), &s);
	*from = secondsOf(s.start); *to = *from + secondsOf(s.length);
	return *from >= 0 && *to - *from > 90 ? 2 : 0;
}
static int canSkip(void) { double a, b, c; return place3(&a, &b, &c); }
static void stamp(char *t, unsigned long size, double s, const char *sign)
{
	int n = s < 0 ? 0 : (int)s;
	if(n >= 3600) snprintf(t, size, "%s%d:%02d:%02d", sign, n / 3600, n / 60 % 60, n % 60); else snprintf(t, size, "%s%d:%02d", sign, n / 60, n % 60);
}
static void frame(id v, Rect r) { CALL(void, (id, SEL, Rect))(v, S("setFrame:"), r); }
#define RAILX 120.0f
#define RAILW 1680.0f
#define RAILY 962.0f
static void drawBar(void)
{
	double from, to, now, at, end = -1; int kind = place3(&from, &to, &now), yes = mode == Playing && (shown || paused || options || target >= 0 || failed); char t[60]; id v; Span s;
	hide(shade, !yes); hide(ptitle, !yes); hide(note_, !yes);
	hide(rail, !yes || !kind); hide(fill, !yes || !kind); hide(buffered, !yes || !kind); hide(elapsed, !yes || !kind); hide(left, !yes || (!kind && failed));
	if(!yes) return;
	text(note_, failed ? 0 : paused ? "In pausa" : stuck > 6 ? "Caricamento..." : 0);
	if(!kind) { text(left, item && CALL(int, (id, SEL))(item, S("status")) == 1 ? "In diretta" : 0); return; }
	at = target >= 0 ? target : now; if(at < from) at = from; if(at > to) at = to;
	frame(fill, rect(RAILX, RAILY, (float)(RAILW * (at - from) / (to - from)), 10));
	if((v = MSG(MSG(item, "loadedTimeRanges"), "lastObject"))) { CALL(void, (id, SEL, void *))(v, S("getValue:"), &s); end = secondsOf(s.start) + secondsOf(s.length); }
	if(end < at) end = at; if(end > to) end = to;
	frame(buffered, rect(RAILX, RAILY, (float)(RAILW * (end - from) / (to - from)), 10));
	if(kind == 1) { stamp(t, sizeof t, at, ""); text(elapsed, t); stamp(t, sizeof t, to - at, "-"); text(left, t); }
	else
	{
		stamp(t, sizeof t, to - from, "-"); text(elapsed, t);
		if(to - at < 45) text(left, "In diretta"); else { stamp(t, sizeof t, to - at, "-"); text(left, t); }
	}
}

/* ---- going back and on ---- */
static void goTo(double s)
{
	Time t, near_; t.value = (long long)(s * 1000); t.scale = 1000; t.flags = 1; t.epoch = 0; near_ = t; near_.value = 1500;
	CALL(void, (id, SEL, Time, Time, Time))(player, S("seekToTime:toleranceBefore:toleranceAfter:"), t, near_, near_);
}
static void skip(int way)                /* 10 seconds, more the longer the key is held; goes there once the key rests */
{
	double from, to, now; int by = heldFor < 5 ? 10 : heldFor < 20 ? 20 : 60;
	int kind = place3(&from, &to, &now);
	if(!kind) return;
	if(target < 0) target = now;
	target += way * by; if(target < from) target = from; if(target > to - 3) target = to - 3;
	targetAge = 0; settling = 0; shown = 4; drawBar();
}

/* ---- subtitles ---- */
static void dropCues(void) { while(cueCount) free(cues[--cueCount].text); cueNow = -1; }
static void stopSubs(void)
{
	if(subConnection) { MSG(subConnection, "cancel"); MSG(subConnection, "release"); subConnection = 0; }
	if(subBytes) { MSG(subBytes, "release"); subBytes = 0; }
}
static double cueTime(const char *c)      /* 01:02:03,456 or 02:03.456 */
{
	double all = 0; char *e; int i;
	for(i = 0; i < 3; i++) { all = all * 60 + strtoul(c, &e, 10); if(*e != ':') break; c = e + 1; }
	if(*e == ',' || *e == '.') { double part = 0, unit = 0.1; for(e++; *e >= '0' && *e <= '9'; e++, unit /= 10) part += (*e - '0') * unit; all += part; }
	return all;
}
static void readCues(char *c)
{
	char *end, *w, *r, *arrow, *t = 0; int open = 0;
	dropCues();
	for(; c && *c; c = end)
	{
		end = strchr(c, '\n'); if(end) *end++ = 0;
		c = trim(c); if((r = strchr(c, '\r'))) *r = 0;
		if((arrow = strstr(c, "-->")) && cueCount < 20000)
		{
			char *to = arrow + 3; while(*to == ' ') to++;
			cues = realloc(cues, (cueCount + 1) * sizeof(Cue));
			cues[cueCount].from = cueTime(c); cues[cueCount].to = cueTime(to); cues[cueCount].text = t = strdup(""); cueCount++; open = 1;
		}
		else if(!*c) open = 0;
		else if(open)
		{
			unsigned long n = strlen(t), i = 0;
			for(w = r = c; *r; r++)                        /* without <i> and {\an8} */
			{
				if((*r == '<' && strchr(r, '>')) || (*r == '{' && r[1] == '\\' && strchr(r, '}'))) { r = strchr(r, *r == '<' ? '>' : '}'); continue; }
				*w++ = *r;
			}
			*w = 0;
			t = realloc(t, n + strlen(c) + 2); if(n) t[n++] = '\n'; for(; (t[n + i] = c[i]); i++) ;
			cues[cueCount - 1].text = t;
		}
	}
}
static void subData(id d)
{
	const unsigned char *b = CALL(const void *, (id, SEL))(d, S("bytes")); unsigned n = CALL(unsigned, (id, SEL))(d, S("length")); id s; char *c, t[40];
	int kind = n > 1 && ((b[0] == 0xff && b[1] == 0xfe) || (b[0] == 0xfe && b[1] == 0xff)) ? 10 : 4;       /* UTF-16 or UTF-8 */
	s = CALL(id, (id, SEL, id, int))(MSG(CLS("NSString"), "alloc"), S("initWithData:encoding:"), d, kind);
	if(!s) s = CALL(id, (id, SEL, id, int))(MSG(CLS("NSString"), "alloc"), S("initWithData:encoding:"), d, 12);   /* old files: Windows */
	if(!s) { logline("subtitles: unknown text", 0); return; }
	c = strdup(utf8(s)); MSG(s, "release"); readCues(c); free(c);
	snprintf(t, sizeof t, "%d", cueCount); logline("subtitles read: ", t);
	if(!cueCount) text(note_, "Sottotitoli non leggibili");
}
static const char *language(const char *code)
{
	static const char *const known[] = {"it", "Italiano", "ita", "Italiano", "en", "Inglese", "eng", "Inglese", "es", "Spagnolo", "spa", "Spagnolo", "fr", "Francese", "fre", "Francese", "fra", "Francese",
		"de", "Tedesco", "ger", "Tedesco", "deu", "Tedesco", "pt", "Portoghese", "por", "Portoghese", "ru", "Russo", "rus", "Russo", "pl", "Polacco", "nl", "Olandese", "ja", "Giapponese", "jpn", "Giapponese", "zh", "Cinese", "ko", "Coreano", "ar", "Arabo", 0};
	int i;
	for(i = 0; known[i]; i += 2) if(!strcasecmp(code, known[i])) return known[i + 1];
	return 0;
}
static void addTrack(const char *name, const char *lang, int file, int index)
{
	Track *t = &tracks[trackCount];
	if(trackCount == TRACKS) return;
	snprintf(t->name, sizeof t->name, "%s", name); snprintf(t->lang, sizeof t->lang, "%s", lang ? lang : ""); t->file = file; t->index = index; trackCount++;
}
static id constant(const char *name) { id *p = dlsym((void *)-2L, name); return p ? *p : 0; }
static id group(const char *kind) { id c = constant(kind); return c ? MSG(MSG1(MSG(item, "asset"), "mediaSelectionGroupForMediaCharacteristic:", c), "retain") : 0; }
static void dropGroups(void) { if(textGroup) MSG(textGroup, "release"); if(audioGroup) MSG(audioGroup, "release"); textGroup = audioGroup = 0; }
static int size(id list) { return list ? CALL(int, (id, SEL))(list, S("count")) : 0; }
static id nth(id list, int i) { return CALL(id, (id, SEL, unsigned))(list, S("objectAtIndex:"), i); }
static void useTrack(int i, int keep)
{
	Track *t = &tracks[i];
	trackAt = i; delay = 0; stopSubs(); dropCues(); hide(subtitle, 1);
	if(textGroup) CALL(void, (id, SEL, id, id))(item, S("selectMediaOption:inMediaSelectionGroup:"), i && !t->file ? nth(MSG(textGroup, "options"), t->index) : 0, textGroup);
	if(i && t->file)
	{
		id url = MSG1(CLS("NSURL"), "URLWithString:", str(t->file == 2 ? channels[channelAt].sub : subs[t->index].url));
		id q = CALL(id, (id, SEL, id, int, double))(CLS("NSURLRequest"), S("requestWithURL:cachePolicy:timeoutInterval:"), url, 1, 30.0);
		subBytes = MSG(MSG(CLS("NSMutableData"), "alloc"), "init");
		subConnection = CALL(id, (id, SEL, id, id))(MSG(CLS("NSURLConnection"), "alloc"), S("initWithRequest:delegate:"), q, screen);
	}
	logline("subtitles: ", t->name);
	if(keep) { snprintf(wanted, sizeof wanted, "%s", i ? t->lang : ""); unlink(PREFS); note(PREFS, wanted); }
}
static void findTracks(void)              /* once it can play */
{
	id list; int i, n; char t[60];
	trackCount = trackAt = audioCount = audioAt = 0; delay = 0;
	addTrack("No", "", 0, 0);
#ifdef FILES
	{
		const char *u = channels[channelAt].url, *file = strrchr(u, '/') + 1; char base[1000]; char *dot; unsigned long b; int films = 0;
		if(!strncmp(u, "file:", 5))
		{
			id folder = MSG(MSG(MSG1(CLS("NSURL"), "URLWithString:", str(u)), "path"), "stringByDeletingLastPathComponent");
			id all = CALL(id, (id, SEL, id, void *))(MSG(CLS("NSFileManager"), "defaultManager"), S("contentsOfDirectoryAtPath:error:"), folder, 0);
			empty(&subs, &subCount); n = size(all);
			for(i = 0; i < n; i++)
			{
				const char *c = utf8(nth(all, i)); char url[3000]; unsigned long k = file - u;
				if(playable(c)) films++;
				if(!isSubtitle(c) || k > 1500) continue;
				memcpy(url, u, k); encode(url + k, sizeof url - k, c); add(&subs, &subCount, c, url);
			}
		}
		else for(i = 0; i < channelCount; i++) films += channels[i].kind == Film;
		snprintf(base, sizeof base, "%s", utf8(MSG1(CLS("NSURL"), "URLWithString:", str(u)) ? MSG(MSG(MSG1(CLS("NSURL"), "URLWithString:", str(u)), "path"), "lastPathComponent") : str("")));
		if((dot = strrchr(base, '.'))) *dot = 0;
		b = strlen(base);
		for(i = 0; i < subCount; i++)
		{
			char rest[80] = ""; const char *known; char *d; int same = !strncmp(subs[i].name, base, b) && (subs[i].name[b] == '.' || subs[i].name[b] == '-' || subs[i].name[b] == '_' || subs[i].name[b] == ' ');
			if(!same && films != 1) continue;                      /* belongs to another film */
			snprintf(rest, sizeof rest, "%s", same ? subs[i].name + b + 1 : subs[i].name);
			if((d = strrchr(rest, '.'))) *d = 0; else rest[0] = 0;
			d = strrchr(rest, '.'); d = d ? d + 1 : rest; known = language(d);
			addTrack(known ? known : *rest ? rest : "Dal file", known ? d : "file", 1, i);
		}
	}
#endif
	if(channels[channelAt].sub) addTrack("Dal file", "file", 2, 0);
	dropGroups(); textGroup = group("AVMediaCharacteristicLegible"); list = textGroup ? MSG(textGroup, "options") : 0; n = size(list);
	for(i = 0; i < n; i++) { id o = nth(list, i); addTrack(utf8(MSG(o, "displayName")), utf8(MSG(MSG(o, "locale"), "localeIdentifier")), 0, i); }
	audioGroup = group("AVMediaCharacteristicAudible"); list = audioGroup ? MSG(audioGroup, "options") : 0; audioCount = size(list);
	{ id now = audioGroup ? MSG1(item, "selectedMediaOptionInMediaSelectionGroup:", audioGroup) : 0; for(i = 0; i < audioCount; i++) if(nth(list, i) == now) audioAt = i; }
	snprintf(t, sizeof t, "%d subtitles, %d audio", trackCount - 1, audioCount); logline(t, 0);
	for(i = 1; *wanted && i < trackCount; i++) if(!strncmp(tracks[i].lang, wanted, 2)) { useTrack(i, 0); return; }
	if(textGroup) useTrack(0, 0);
}
static void drawSubtitle(double now)
{
	static const float sizes[] = {42, 54, 68}; int i, at = -1; Size room = {1560, 400}, z; float y;
	if(!cueCount || trackAt == 0) { hide(subtitle, 1); return; }
	now -= delay * 0.5;
	for(i = 0; i < cueCount; i++) if(now >= cues[i].from && now < cues[i].to) at = i;
	if(at < 0) { hide(subtitle, 1); cueNow = -1; return; }
	if(at != cueNow)
	{
		MSG1(subtitle, "setFont:", CALL(id, (id, SEL, id, float))(CLS("UIFont"), S("fontWithName:size:"), str("HelveticaNeue"), sizes[bigness]));
		text(subtitle, cues[at].text);
		if(cueNow == -1) { static int told; if(told < 3) { told++; logline("shows: ", cues[at].text); } }
		cueNow = at;
	}
	z = ((Size (*)(id, SEL, Size))sendStruct)(subtitle, S("sizeThatFits:"), room);
	y = (options ? 780 - optionCount * 76 : shown || paused ? 840 : 1020) - z.h;
	frame(subtitle, rect((1920 - z.w) / 2 - 18, y - 6, z.w + 36, z.h + 12)); hide(subtitle, 0);
}

/* ---- options ---- */
enum { Subtitles, Audio, Delay, Bigness };
static void drawOptions(void)
{
	int i; char t[80]; static const char *const names[] = {"Sottotitoli", "Audio", "Ritardo sottotitoli", "Dimensione"}; static const char *const sizes[] = {"Piccoli", "Normali", "Grandi"};
	optionCount = 0; optionKind[optionCount++] = Subtitles;
	if(audioCount > 1) optionKind[optionCount++] = Audio;
	if(trackAt && tracks[trackAt].file) { optionKind[optionCount++] = Delay; optionKind[optionCount++] = Bigness; }
	if(optionAt >= optionCount) optionAt = 0;
	hide(panel, !options); hide(panelBar, !options);
	frame(panel, rect(960, 800 - optionCount * 76.0f, 840, optionCount * 76.0f + 24)); frame(panelBar, rect(972, 812 - (optionCount - optionAt) * 76.0f, 816, 76));
	for(i = 0; i < 4; i++)
	{
		int yes = options && i < optionCount;
		hide(optName[i], !yes); hide(optValue[i], !yes); if(!yes) continue;
		frame(optName[i], rect(1000, 812 - (optionCount - i) * 76.0f, 400, 76)); frame(optValue[i], rect(1330, 812 - (optionCount - i) * 76.0f, 430, 76));
		text(optName[i], names[optionKind[i]]);
		if(optionKind[i] == Subtitles) text(optValue[i], trackCount < 2 ? "Non disponibili" : tracks[trackAt].name);
		else if(optionKind[i] == Audio) text(optValue[i], utf8(MSG(nth(MSG(audioGroup, "options"), audioAt), "displayName")));
		else if(optionKind[i] == Delay) { snprintf(t, sizeof t, "%s%d,%d s", delay < 0 ? "-" : delay ? "+" : "", (delay < 0 ? -delay : delay) / 2, delay & 1 ? 5 : 0); text(optValue[i], t); }
		else text(optValue[i], sizes[bigness]);
	}
}
static void openOptions(void) { if(!item || CALL(int, (id, SEL))(item, S("status")) != 1) return; options = 1; optionAt = 0; drawOptions(); drawBar(); }
static void optionKey(int k)
{
	int by = k == 6 ? -1 : 1;
	if(k == 3 || k == 4) optionAt = (optionAt + (k == 3 ? -1 : 1) + optionCount) % optionCount;
	else if(k == 5 || k == 6 || k == 7) switch(optionKind[optionAt])
	{
		case Subtitles: if(trackCount > 1) useTrack((trackAt + by + trackCount) % trackCount, 1); break;
		case Audio: audioAt = (audioAt + by + audioCount) % audioCount;
			CALL(void, (id, SEL, id, id))(item, S("selectMediaOption:inMediaSelectionGroup:"), nth(MSG(audioGroup, "options"), audioAt), audioGroup); break;
		case Delay: delay += by; if(delay > 60) delay = 60; if(delay < -60) delay = -60; break;
		case Bigness: bigness = (bigness + by + 3) % 3; cueNow = -2; break;
	}
	else { options = 0; shown = 3; }
	drawOptions(); drawBar();
}

/* ---- together ---- */
static void fast(id self, SEL _cmd, id timer_)
{
	double from, to, now = -1; int status = item ? CALL(int, (id, SEL))(item, S("status")) : 0;
	if(mode != Playing || !item) return;
	if(status == 1) now = secondsOf(((Time (*)(id, SEL))sendStruct)(item, S("currentTime")));
	if(target >= 0)
	{
		if(settling) { if(!--settling) target = -1; }
		else if(++targetAge >= 2 && !heldKey) { goTo(target); settling = 4; }
		if(target >= 0) shown = 4;
	}
	stuck = !paused && !failed && status == 1 && now == lastNow ? stuck + 1 : 0; lastNow = now;
	/* AVPlayer stops by itself when the data runs out, and stays so */
	if(stuck > 3 && target < 0 && CALL(float, (id, SEL))(player, S("rate")) == 0 && (stuck % 20 == 0 || CALL(signed char, (id, SEL))(item, S("isPlaybackLikelyToKeepUp")))) { MSG(player, "play"); logline("goes on after a stall", 0); }
	if(stuck && stuck % 60 == 0 && target < 0 && now >= 0) { goTo(now); logline("asks for the data again", 0); }
	if(place3(&from, &to, &now) || now >= 0) drawSubtitle(target >= 0 ? -100000 : now);
	drawBar();
#ifdef CAST
	castFast(status, now);                    /* last: it may end the playing */
#endif
}
static id under(const char *cls, Rect r, float grey, float alpha) { id v = view(cls, r); MSG1(v, "setBackgroundColor:", white(grey, alpha)); return v; }
static void buildPlayer(void)
{
	int i; char b[14] = ""; FILE *f = fopen(PREFS, "r");
	if(f) { if(fgets(b, 12, f)) strcpy(wanted, trim(b)); fclose(f); }
	subtitle = label(rect(0, 0, 10, 10), 54, 1, 1); CALL(void, (id, SEL, int))(subtitle, S("setNumberOfLines:"), 0); MSG1(subtitle, "setBackgroundColor:", white(0, 0.55f));
	shade = under("UIView", rect(0, 860, 1920, 220), 0, 0.72f);
	ptitle = label(rect(RAILX, 876, 1250, 70), 42, 1, 0);
	note_ = label(rect(1300, 876, 500, 70), 36, 0.8f, 2);
	rail = under("UIView", rect(RAILX, RAILY, RAILW, 10), 1, 0.22f); buffered = under("UIView", rect(RAILX, RAILY, 0, 10), 1, 0.3f); fill = under("UIView", rect(RAILX, RAILY, 0, 10), 1, 1);
	elapsed = label(rect(RAILX, 984, 500, 50), 34, 0.85f, 0); left = label(rect(1300, 984, 500, 50), 34, 0.85f, 2);
	panel = under("UIView", rect(0, 0, 10, 10), 0.08f, 0.92f); panelBar = under("UIView", rect(0, 0, 10, 10), 1, 0.18f);
	for(i = 0; i < 4; i++) { optName[i] = label(rect(0, 0, 10, 10), 38, 0.8f, 0); optValue[i] = label(rect(0, 0, 10, 10), 38, 1, 2); }
	hide(subtitle, 1); drawBar(); drawOptions();
}
static void openPlayer(void)
{
	target = -1; settling = targetAge = stuck = options = delay = 0; trackCount = trackAt = audioCount = 0; dropGroups();
	text(ptitle, channels[channelAt].name); drawOptions(); drawBar();
}
static void closePlayer(void)
{
	if(quick) { MSG(quick, "invalidate"); quick = 0; }
	stopSubs(); dropCues(); dropGroups(); audioCount = 0; options = 0; target = -1; shown = 0; hide(subtitle, 1); drawOptions();
	paused = failed = 0; trackCount = trackAt = 0; mode = Channels; drawBar();
}
