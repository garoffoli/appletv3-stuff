/* LegacyFiles: a file manager for the whole disk of the Apple TV 3, on its home screen. ../files/latvfiles.c does the work, as
 * root, and refuses what would stop the Apple TV from starting; this page asks before it deletes, replaces or moves.
 *
 * Remote. Lists: up/down, left/right a page, Select opens (a file: what can be done with it), Play/Pause what can be done with
 * the selected item and in this folder, Menu back. While something is copied Menu stops it. */
#define APP_FILE "LegacyFiles"
#define APP_CLASS "LATVFiles"
#define APP_KEY "com.apple.frontrow.appliance.legacyfiles"
#define APP_NAME "File"
#define APP_SELS "textDidEndEditing:", "textDidChange:", "latvAsk"
#define APP_IMPS (IMP)typed, (IMP)typing, (IMP)askText
#define APP_TYPES "v@:@", "v@:@", "v@:"
#include "app.h"

extern int socket(int, int, int), connect(int, const void *, unsigned), shutdown(int, int), close(int), setsockopt(int, int, int, const void *, unsigned);
extern long read(int, void *, unsigned long), write(int, const void *, unsigned long); extern long long atoll(const char *);
extern struct dispatch_queue_s _dispatch_main_q; extern void *dispatch_get_global_queue(long, unsigned long), dispatch_async_f(void *, void *, void (*)(void *));

#define SOCKET "/var/run/latvfiles.sock"
#define HOME "/private/var/mobile/"
#define PATH 1024
#define ROWS 11
#define ROWH 74.0f
#define TOP 196.0f

/* kind of an item in a folder: as latvfiles says (D F S, small for links); of a choice: one of these */
enum { None, Open, View, Copy, Cut, Paste, Rename, Delete, Info, NewFolder, GoTo, Up, Yes, Both, Replace };
typedef struct { char *name, *value; int kind; } Item;
typedef struct Job { char q[4 * PATH], *out; int size, len; void (*done)(struct Job *); const char *end; } Job;   /* end: the last record */
static Item *files, *choices; static int fileCount, choiceCount;
enum { Folder, Choices, Lines } static mode;                         /* Lines: info or text, only to read */
static int fileAt, choiceAt, firstFile, firstChoice;
static struct { char path[PATH]; int at, first; } been[40]; static int depth;
static char here[PATH], selectNext[256], clip[PATH], ask_[4][PATH], asked[PATH]; static int cut, busy, canStop, stopped, jobFd = -1, question;
static const char *doing; static char heading[PATH + 40], saved[300];
static id title, message, bar, number, status, names[ROWS], values[ROWS], entry;
static void draw(void), openFolder(const char *path), reload(void), run(void);

static void empty(Item **of, int *n) { while(*n) { (*n)--; free((*of)[*n].name); free((*of)[*n].value); } }
static void add(Item **to, int *n, int kind, const char *name, const char *value)
{
	*to = realloc(*to, (*n + 1) * sizeof(Item));
	(*to)[*n].name = strdup(name); (*to)[*n].value = strdup(value ? value : ""); (*to)[*n].kind = kind; (*n)++;
}
static void choice(int kind, const char *name) { add(&choices, &choiceCount, kind, name, 0); }
static const char *size(long long n)
{
	static char t[40]; static const char *const unit[] = {"byte", "KB", "MB", "GB"}; double d = n; int i = 0;
	while(d >= 1000 && i < 3) { d /= 1000; i++; }
	if(i) snprintf(t, sizeof t, "%.1f %s", d, unit[i]); else snprintf(t, sizeof t, "%d byte", (int)n);
	return t;
}
static const char *last(const char *path) { const char *s = strrchr(path, '/'); return s && s[1] ? s + 1 : path; }
static int joined(char *to, const char *name) { return snprintf(to, PATH, "%s/%s", strcmp(here, "/") ? here : "", name) < PATH; }
static int ofSystem(const char *path) { return strncmp(path, HOME, strlen(HOME)) != 0; }
static void say(const char *t) { text(status, t); if(t && *t) logline("says: ", t); }
static void showClip(void)
{
	char t[400];
	if(!*clip) { text(status, "Play/Pausa: copia, sposta, rinomina, elimina..."); return; }
	snprintf(t, sizeof t, "Negli appunti, da %s: %.200s. Play/Pausa per incollare.", cut ? "spostare" : "copiare", last(clip)); text(status, t);
}

/* ---- asking latvfiles, away from the main thread ---- */
static void ended(void *x)
{
	Job *j = x; busy = 0; jobFd = -1; doing = 0; text(message, 0);
	if(*j->end == '!') logline("refused: ", j->end + 1);
	j->done(j); free(j->out); free(j);
}
static void moving(void *x)                                          /* how far it is */
{
	char *p = x, t[300], a[40]; long long n = atoll(p + 2), all; char *s = strchr(p + 2, ' '); all = s ? atoll(s + 1) : 0;
	if(busy && doing && !stopped)
	{
		if(all) { snprintf(a, sizeof a, "%s", size(n)); snprintf(t, sizeof t, "%s %d%%\n%s di %s\n\nMenu per annullare", doing, (int)(n * 100 / all), a, size(all)); }
		else snprintf(t, sizeof t, canStop ? "%s %d elementi\n\nMenu per annullare" : "%s %d elementi", doing, (int)n);
		text(message, t);
	}
	free(p);
}
static void work(void *x)
{
	static const char gone[] = "!Il servizio dei file non risponde"; struct { unsigned char len, family; char path[104]; } a;
	Job *j = x; char b[4096]; long r; int i, on = 1, room = 0, from = 0, fd = socket(1, 1, 0);
	memset(&a, 0, sizeof a); a.len = sizeof a; a.family = 1; strcpy(a.path, SOCKET);
	setsockopt(fd, 0xffff, 0x1022, &on, sizeof on);                  /* no signal when the other side is gone */
	j->end = gone; jobFd = fd;
	if(!connect(fd, &a, sizeof a) && write(fd, j->q, j->size) == j->size)
		while((r = read(fd, b, sizeof b)) > 0) for(i = 0; i < r; i++)
		{
			if(j->len + 1 >= room) { char *more = realloc(j->out, room = room * 2 + 8192); if(!more) { r = 0; break; } j->out = more; }
			j->out[j->len++] = b[i];
			if(b[i]) continue;
			if(!strncmp(j->out + from, "P ", 2)) { dispatch_async_f(&_dispatch_main_q, strdup(j->out + from), moving); j->len = from; } else from = j->len;
		}
	if(j->len && !j->out[j->len - 1])                                /* the last record says how it went */
	{
		for(i = j->len - 1; i && j->out[i - 1]; i--) ;
		if(strchr("=!?", j->out[i]) && j->out[i]) { j->end = j->out + i; j->len = i; }
	}
	if(j->end == gone && stopped) j->end = "!Annullato";
	jobFd = -1; close(fd);
	dispatch_async_f(&_dispatch_main_q, j, ended);
}
static void put(Job *j, const char *c) { int n = strlen(c) + 1; if(j->size + n < (int)sizeof j->q) { memcpy(j->q + j->size, c, n); j->size += n; } }
static void ask(const char *op, const char *a, const char *b, const char *c, void (*done)(Job *), const char *what, int stop)
{
	Job *j;
	if(busy) return;
	j = malloc(sizeof *j); memset(j, 0, sizeof *j);
	put(j, op); put(j, a); put(j, b); put(j, c); j->q[j->size++] = 4; j->done = done;
	busy = 1; stopped = 0; canStop = stop; doing = what;
	if(strcmp(op, "list")) { logline(op, 0); logline("  ", a); if(*b) logline("  ", b); }
	dispatch_async_f(dispatch_get_global_queue(0, 0), j, work);
}
static const char *next(Job *j, const char *c) { c += strlen(c) + 1; return c < j->out + j->len ? c : 0; }
static const char *first(Job *j) { return j->len ? j->out : 0; }

/* ---- folders ---- */
static void places(void)
{
	empty(&files, &fileCount); *here = 0; depth = 0; fileAt = firstFile = 0; mode = Folder;
	add(&files, &fileCount, 'D', "Tutto il disco", "/"); add(&files, &fileCount, 'D', "Film", "/var/mobile/Media/Film");
	add(&files, &fileCount, 'D', "Cartella utente", "/var/mobile"); add(&files, &fileCount, 'D', "Applicazioni", "/Applications");
	showClip(); draw();
}
static void listed(Job *j)
{
	const char *c = first(j); char t[80]; int i;
	if(*j->end != '=')
	{
		if(!*here) places(); else draw();
		say(j->end + 1);
		return;
	}
	mode = Folder; empty(&files, &fileCount); snprintf(here, sizeof here, "%s", c && *c == '@' ? c + 1 : asked);
	for(c = c ? next(j, c) : 0; c; c = next(j, c))                      /* D size time name */
	{
		char *n = strchr(c + 2, ' '); n = n ? strchr(n + 1, ' ') : 0; if(!n) continue;
		add(&files, &fileCount, *c, n + 1, *c == 'F' ? size(atoll(c + 2)) : *c == 'D' ? 0 : *c == 'S' ? "speciale" : *c == 'x' ? "collegamento interrotto" : "collegamento");
	}
	for(i = 0; *selectNext && i < fileCount; i++) if(!strcmp(files[i].name, selectNext)) fileAt = i;
	*selectNext = 0;
	if(fileAt >= fileCount) fileAt = fileCount ? fileCount - 1 : 0;
	text(message, fileCount ? 0 : "Cartella vuota.\n\nPlay/Pausa per incollare o creare una cartella.");
	snprintf(t, sizeof t, ": %d items", fileCount); logline(here, t);
	draw();
}
static void fetch(const char *path) { snprintf(asked, sizeof asked, "%s", path); ask("list", asked, "", "", listed, 0, 0); }
static void reload(void) { if(*here) fetch(here); else { mode = Folder; draw(); } }
static void enteredFolder(Job *j)
{
	char was[PATH]; int at = fileAt, top = firstFile, good = *j->end == '=';
	snprintf(was, sizeof was, "%s", here);
	if(good) { fileAt = firstFile = 0; showClip(); }
	listed(j);
	if(!good) return;
	if(depth == 40) { memmove(been, been + 1, sizeof been - sizeof been[0]); depth--; }
	strcpy(been[depth].path, was); been[depth].at = at; been[depth].first = top; depth++;
}
static void openFolder(const char *path) { snprintf(asked, sizeof asked, "%s", path); ask("list", asked, "", "", enteredFolder, 0, 0); }
static void back(void)
{
	int at, top;
	if(!depth) { places(); return; }
	depth--; at = been[depth].at; top = been[depth].first; showClip();
	if(!*been[depth].path) { places(); fileAt = at; draw(); return; }
	fileAt = at; firstFile = top; fetch(been[depth].path);
}

/* ---- drawing ---- */
static int count(void) { return mode == Folder ? fileCount : choiceCount; }
static void draw(void)
{
	char t[1400]; int i, n = count(), *cur = mode == Folder ? &fileAt : &choiceAt, *top = mode == Folder ? &firstFile : &firstChoice; Item *of = mode == Folder ? files : choices;
	if(mode == Lines) { if(*cur > n - ROWS) *cur = n - ROWS; if(*cur < 0) *cur = 0; *top = *cur; }      /* the page moves, no bar */
	if(*cur < *top) *top = *cur;
	if(*cur >= *top + ROWS) *top = *cur - ROWS + 1;
	text(title, mode != Folder ? heading : *here ? here : APP_NAME);
	for(i = 0; i < ROWS; i++)
	{
		int k = *top + i, wide = mode == Lines; const char *icon = "";
		if(k < n && mode == Folder) icon = of[k].kind == 'D' ? "\xF0\x9F\x93\x81  " : of[k].kind == 'F' ? "\xF0\x9F\x93\x84  " : of[k].kind == 'S' ? "\xE2\x9A\x99\xEF\xB8\x8F  " : "\xF0\x9F\x94\x97  ";
		if(k < n) snprintf(t, sizeof t, "%s%s", icon, of[k].name);
		CALL(void, (id, SEL, Rect))(names[i], S("setFrame:"), rect(130, TOP + i * ROWH, k < n && !*of[k].value ? 1660 : wide ? 560 : 1200, ROWH));
		CALL(void, (id, SEL, Rect))(values[i], S("setFrame:"), wide ? rect(700, TOP + i * ROWH, 1090, ROWH) : rect(1340, TOP + i * ROWH, 450, ROWH));
		text(names[i], k < n ? t : 0); text(values[i], k < n ? of[k].value : 0);
		MSG1(names[i], "setTextColor:", white(mode == Lines ? 0.9f : k == *cur ? 1 : 0.62f, 1));
	}
	hide(bar, !n || mode == Lines);
	CALL(void, (id, SEL, Rect))(bar, S("setFrame:"), rect(100, TOP + (*cur - *top) * ROWH, 1720, ROWH));
	if(mode == Lines) snprintf(t, sizeof t, "%d-%d di %d", *top + 1, *top + ROWS < n ? *top + ROWS : n, n); else snprintf(t, sizeof t, "%d di %d", *cur + 1, n);
	text(number, n > ROWS || (n && mode == Folder) ? t : 0);
}
static void page(int m, const char *t) { empty(&choices, &choiceCount); choiceAt = firstChoice = 0; mode = m; snprintf(heading, sizeof heading, "%s", t); text(message, 0); }
static void closePage(void) { mode = Folder; text(message, fileCount ? 0 : "Cartella vuota.\n\nPlay/Pausa per incollare o creare una cartella."); showClip(); draw(); }

/* ---- what can be done ---- */
static void want(const char *op, const char *a, const char *b, const char *c)
{
	snprintf(ask_[0], PATH, "%s", op); snprintf(ask_[1], PATH, "%s", a); snprintf(ask_[2], PATH, "%s", b); snprintf(ask_[3], PATH, "%s", c);
}
static void confirm(const char *t, const char *detail, const char *yes, int system)
{
	char b[900];
	page(Choices, t); choice(None, "No, torna indietro"); choice(Yes, yes);
	snprintf(b, sizeof b, "%s%s", detail, system ? "\n\n\xE2\x9A\xA0\xEF\xB8\x8F Fa parte del sistema: senza, l'Apple TV o un'app potrebbe non partire pi\xC3\xB9." : "");
	draw(); text(message, b);
}
static void finished(Job *j)
{
	char t[400];
	if(*j->end == '?')                                               /* that name is there already */
	{
		snprintf(t, sizeof t, "\"%.200s\" esiste gi\xC3\xA0 qui", last(ask_[1])); page(Choices, t);
		choice(None, "Annulla"); choice(Both, "Tieni entrambi"); if(!strcmp(j->end, "?file")) choice(Replace, "Sostituisci quello che c'\xC3\xA8 qui");
		draw(); return;
	}
	mode = Folder;
	if(*j->end == '!') say(j->end + 1);
	else
	{
		int o = *ask_[0] == 'm' && ask_[0][1] == 'o' ? 'v' : *ask_[0];
		snprintf(t, sizeof t, "%s: %.200s", o == 'c' ? "Copiato" : o == 'v' ? "Spostato" : o == 'r' ? "Rinominato" : o == 'd' ? "Eliminato" : "Creata la cartella", o == 'r' || o == 'm' ? ask_[2] : last(ask_[1]));
		if(o != 'd' && !*ask_[3]) snprintf(selectNext, sizeof selectNext, "%s", o == 'r' || o == 'm' ? ask_[2] : last(ask_[1]));
		if(o == 'v' || ((o == 'r' || o == 'd') && !strcmp(clip, ask_[1]))) *clip = 0;
		say(t);
	}
	reload();
}
static void run(void)
{
	int c = *ask_[0] == 'c', v = !strcmp(ask_[0], "move"), d = *ask_[0] == 'd';
	page(Choices, last(ask_[1])); draw(); text(message, d ? "Elimino..." : c ? "Copio..." : v ? "Sposto..." : 0);
	ask(ask_[0], ask_[1], ask_[2], ask_[3], finished, d ? "Elimino:" : c ? "Copio:" : v ? "Sposto:" : 0, c || v);
}
static void measured(Job *j)                                         /* before deleting: how much is it? */
{
	const char *c, *n = 0, *b = 0, *k = ""; char t[400], w[400];
	if(*j->end != '=') { closePage(); say(j->end + 1); return; }
	for(c = first(j); c; c = next(j, c)) { if(!strncmp(c, "Contiene\t", 9)) n = c + 9; if(!strncmp(c, "Dimensione\t", 11)) b = c + 11; if(!strncmp(c, "Tipo\t", 5)) k = c + 5; }
	snprintf(t, sizeof t, "Eliminare \"%.200s\"?", last(ask_[1]));
	if(!strcmp(k, "Collegamento")) snprintf(w, sizeof w, "Si elimina solo il collegamento, non quello a cui porta.");
	else snprintf(w, sizeof w, "%s%s%s\nNon c'\xC3\xA8 un cestino: non si pu\xC3\xB2 annullare.", n ? n : "", n ? ", " : "", b ? b : "");
	confirm(t, w, "Elimina per sempre", ofSystem(ask_[1]));
}
static void informed(Job *j)
{
	const char *c;
	if(*j->end != '=') { closePage(); say(j->end + 1); return; }
	page(Lines, last(asked));
	for(c = first(j); c; c = next(j, c)) { char b[1200], *v; snprintf(b, sizeof b, "%s", c); v = strchr(b, '\t'); if(v) *v++ = 0; add(&choices, &choiceCount, None, b, v); }
	text(status, 0); draw();
}
static void gotText(Job *j)
{
	const char *c; char b[120];
	if(*j->end != '=') { closePage(); say(j->end + 1); return; }
	page(Lines, last(asked));
	for(c = first(j); c; c = next(j, c))
	{
		if(*c++ != 'L') continue;
		do                                                               /* long lines go on in the next row */
		{
			int n = strlen(c); if(n > 88) for(n = 88; n > 80 && (c[n] & 0xC0) == 0x80; n--) ;
			memcpy(b, c, n); b[n] = 0; choice(None, b); c += n;
		} while(*c && choiceCount < 20000);
	}
	if(!choiceCount) text(message, "File vuoto.");
	text(status, "Su/gi\xC3\xB9 e sinistra/destra per scorrere, Menu per chiudere."); draw();
}
static void offer(void)
{
	char t[400]; Item *i = fileCount ? &files[fileAt] : 0; int dir = i && (i->kind == 'D' || i->kind == 'd');
	if(!*here) { page(Choices, APP_NAME); choice(GoTo, "Vai alla cartella..."); draw(); return; }
	page(Choices, i ? i->name : last(here));
	if(i)
	{
		if(dir) choice(Open, "Apri"); else if(i->kind == 'F' || i->kind == 'f') choice(View, "Leggi come testo");
		if(i->kind != 'S') { choice(Copy, "Copia"); choice(Cut, "Taglia"); }
		choice(Rename, "Rinomina..."); choice(Delete, "Elimina..."); choice(Info, "Informazioni");
	}
	if(*clip) { snprintf(t, sizeof t, "%s \"%.200s\" in questa cartella", cut ? "Sposta" : "Incolla", last(clip)); choice(Paste, t); }
	choice(NewFolder, "Nuova cartella..."); choice(GoTo, "Vai alla cartella..."); if(strcmp(here, "/")) choice(Up, "Cartella superiore");
	draw();
}
static void askSoon(int q) { question = q; CALL(void, (id, SEL, SEL, id, double))(screen, S("performSelector:withObject:afterDelay:"), S("latvAsk"), 0, 0.6); }
static void choose(void)
{
	char p[PATH], t[400]; int k = choices[choiceAt].kind; Item *i = fileCount && *here ? &files[fileAt] : 0;
	if(i && !joined(p, i->name)) { closePage(); say("Percorso troppo lungo"); return; }
	switch(k)
	{
		case Open: mode = Folder; openFolder(p); break;
		case View: snprintf(asked, sizeof asked, "%s", p); ask("read", p, "", "", gotText, 0, 0); break;
		case Copy: case Cut: strcpy(clip, p); cut = k == Cut; logline(cut ? "cut " : "copied ", clip); closePage(); break;
		case Paste:
			want(cut ? "move" : "copy", clip, here, "");
			if(cut && ofSystem(clip)) { snprintf(t, sizeof t, "Spostare \"%.200s\"?", last(clip)); snprintf(p, sizeof p, "Da %.400s", clip); confirm(t, p, "Sposta", 1); } else run();
			break;
		case Rename: strcpy(ask_[1], p); snprintf(saved, sizeof saved, "%s", i->name); askSoon(Rename); break;
		case Delete: want("delete", p, "", ""); page(Choices, i->name); draw(); text(message, "Conto gli elementi..."); ask("info", p, "", "", measured, "Conto:", 1); break;
		case Info: snprintf(asked, sizeof asked, "%s", p); page(Choices, i->name); draw(); text(message, "Conto gli elementi..."); ask("info", p, "", "", informed, "Conto:", 1); break;
		case NewFolder: *saved = 0; askSoon(NewFolder); break;
		case GoTo: askSoon(GoTo); break;
		case Up: { char *s; snprintf(p, sizeof p, "%s", here); s = strrchr(p, '/'); snprintf(selectNext, sizeof selectNext, "%s", s + 1); if(s == p) s[1] = 0; else *s = 0; openFolder(p); } break;
		case Yes: run(); break;
		case Both: strcpy(ask_[3], "both"); run(); break;
		case Replace: strcpy(ask_[3], "replace"); run(); break;
		default: closePage();
	}
}

/* ---- names typed on the system's own keyboard page ---- */
static void askText(id self, SEL _cmd)
{
	id stack = MSG(self, "stack"), e;
	if(!screen) return;
	e = CALL(id, (id, SEL, int))(MSG(CLS("BRTextEntryController"), "alloc"), S("initWithTextEntryStyle:"), 2);   /* letters, digits and symbols */
	CALL(void, (id, SEL, signed char))(e, S("setDisplayTextEntryHistory:"), 0);
	MSG1(e, "setTitle:", str(question == Rename ? "Rinomina" : question == NewFolder ? "Nuova cartella" : "Vai alla cartella"));
	MSG1(e, "setTextEntryTextFieldLabel:", str(question == GoTo ? "Percorso" : "Nome"));
	if(question != NewFolder && class_getInstanceMethod(object_getClass(e), S("setInitialTextEntryText:"))) MSG1(e, "setInitialTextEntryText:", str(question == Rename ? saved : *here ? here : "/"));
	MSG1(e, "setTextFieldDelegate:", self);
	entry = e; MSG1(stack, "pushController:", e); MSG(e, "release");
}
static void typing(id self, SEL _cmd, id f) {}
static void typed(id self, SEL _cmd, id field)
{
	id stack = MSG(self, "stack"); char t[PATH], n[400], old[PATH]; const char *c = utf8(MSG(field, "stringValue"));
	if(!entry) return;
	snprintf(t, sizeof t, "%s", c ? c : ""); entry = 0; MSG(stack, "popController");
	mode = Folder;
	if(!*t || (question == Rename && !strcmp(t, saved))) { closePage(); return; }
	if(question == GoTo) { if(*t != '/') { memmove(t + 1, t, strlen(t) < sizeof t - 1 ? strlen(t) + 1 : sizeof t - 1); t[sizeof t - 1] = 0; *t = '/'; } openFolder(t); return; }
	if(question == NewFolder) { want("mkdir", here, t, ""); run(); return; }
	strcpy(old, ask_[1]); want("rename", old, t, "");
	if(ofSystem(ask_[1])) { snprintf(n, sizeof n, "Rinominare \"%.200s\"?", saved); confirm(n, t, "Rinomina", 1); } else run();
}

/* ---- what app.h asks for ---- */
static void appBuild(void)
{
	int i;
	bar = view("UIView", rect(100, TOP, 1720, ROWH)); MSG1(bar, "setBackgroundColor:", white(1, 0.16f));
	title = label(rect(120, 84, 1380, 76), 50, 1, 0); CALL(void, (id, SEL, int))(title, S("setLineBreakMode:"), 3);          /* the end of a long path stays */
	number = label(rect(1500, 96, 300, 54), 34, 0.55f, 2);
	for(i = 0; i < ROWS; i++)
	{
		names[i] = label(rect(130, TOP + i * ROWH, 1200, ROWH), 40, 0.62f, 0); CALL(void, (id, SEL, int))(names[i], S("setLineBreakMode:"), 5);   /* cut in the middle */
		values[i] = label(rect(1340, TOP + i * ROWH, 450, ROWH), 34, 0.55f, 2); CALL(void, (id, SEL, int))(values[i], S("setLineBreakMode:"), 5);
	}
	message = label(rect(260, 400, 1400, 400), 42, 0.85f, 1); CALL(void, (id, SEL, int))(message, S("setNumberOfLines:"), 0);
	status = label(rect(120, 1012, 1680, 50), 32, 0.6f, 0);
}
static void appOpened(void) { if(!busy) places(); }                  /* busy: a copy went on meanwhile, its end shows the folder */
static void appClosed(void) {}
static void appBuried(void) {}
static int appRepeats(int k) { return !busy && (k == 3 || k == 4 || k == 6 || k == 7); }
static void leave(id self);
static void appKey(id self, int k)
{
	int n = count(), *cur = mode == Folder ? &fileAt : &choiceAt;
	if(busy)
	{
		int fd = jobFd;
		if(k == 1 && canStop && !stopped) { stopped = 1; text(message, "Annullo..."); if(fd >= 0) shutdown(fd, 1); }
		return;
	}
	if(k == 3 || k == 4 || k == 6 || k == 7)
	{
		*cur += (k == 3 || k == 6 ? -1 : 1) * (k > 5 ? ROWS - 1 : 1);
		if(*cur >= n) *cur = n - 1;
		if(*cur < 0) *cur = 0;
		draw(); return;
	}
	if(k == 1) { if(mode != Folder) closePage(); else if(!*here) leave(self); else back(); return; }
	if(mode == Lines) return;
	if(mode == Choices) { if(n) choose(); return; }
	if(k == 5 && n && (files[fileAt].kind == 'D' || files[fileAt].kind == 'd'))
	{
		char p[PATH];
		if(!*here) openFolder(files[fileAt].value); else if(joined(p, files[fileAt].name)) openFolder(p);
	}
	else offer();
}
#include "app-end.h"
