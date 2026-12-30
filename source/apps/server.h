/* Adding a network share with the remote: address, user, password, on the system's own keyboard pages. Part of LegacyIPTV.c. */
static id entry; static int question; static char answers[3][200];
static void askNext(id self, SEL _cmd)
{
	static const char *const labels[] = {"Indirizzo", "Nome utente", "Password"};
	static const char *const help[] = {"Per esempio 192.168.1.10, oppure 192.168.1.10/Film per aprire una sola condivisione.",
		"Lascia vuoto se il server non chiede un utente. Con un dominio: DOMINIO\\utente.", "Resta su questa Apple TV."};
	id stack = MSG(self, "stack"), e;
	if(!screen) return;
	e = CALL(id, (id, SEL, int))(MSG(CLS("BRTextEntryController"), "alloc"), S("initWithTextEntryStyle:"), 2);   /* letters, digits and symbols */
	CALL(void, (id, SEL, signed char))(e, S("setDisplayTextEntryHistory:"), 0);
	MSG1(e, "setTitle:", str("Server SMB")); MSG1(e, "setTextEntryTextFieldLabel:", str(labels[question]));
	CALL(void, (id, SEL, id, id))(e, S("setFootnoteText:withAttributes:"), str(help[question]), 0);
	if(question == 2) CALL(void, (id, SEL, signed char))(e, S("setShowUserEnteredText:"), 0);
	MSG1(e, "setTextFieldDelegate:", self);
	entry = e; MSG1(stack, "pushController:", e); MSG(e, "release");
}
/* Not at once: the Select that opens the page would also press its first key. */
static void askSoon(void) { CALL(void, (id, SEL, SEL, id, double))(screen, S("performSelector:withObject:afterDelay:"), S("latvAsk"), 0, 0.6); }
static void typed(id self, SEL _cmd, id field)
{
	id stack = MSG(self, "stack"); char line[700], *c; const char *t = utf8(MSG(field, "stringValue"));
	if(!entry) return;
	snprintf(answers[question], sizeof answers[0], "%s", t ? t : "");
	entry = 0; MSG(stack, "popController");
	if(question < 2)
	{
		c = trim(answers[question]); memmove(answers[question], c, strlen(c) + 1);
		if(strchr(c, '|') || (!question && !*answers[0])) return;
		question++; if(question == 2 && !*answers[1]) answers[2][0] = 0;
		else { askSoon(); return; }
	}
	c = answers[0]; if(!strncmp(c, "smb://", 6)) c += 6;
	snprintf(line, sizeof line, "%s|%s|%s|%s\n", c, c, answers[1], answers[2]); writeServers(c, line);
	memset(line, 0, sizeof line); memset(answers[2], 0, sizeof answers[2]);
	readServers(); mode = Lists;
	for(listAt = listCount - 1; listAt > 0 && strcmp(lists[listAt].name, c); listAt--) ;
	draw(); logline("server added", 0);
	if(listAt) enter(lists[listAt].url, lists[listAt].name);
}
static void choose(void)
{
	Item *i = mode == Lists ? &lists[listAt] : &channels[channelAt]; static int sure;
	switch(i->kind)
	{
		case Film: play(); break;
		case Local: openLocal(); break;
		case Folder: enter(i->url, i->name); break;
		case Add: question = 0; askSoon(); break;
		case Remove:
			if(!strncmp(i->name, "Rimuovi", 7)) { free(i->name); i->name = strdup("Premi di nuovo per rimuovere il server"); draw(); sure = 1; break; }
			if(sure) { sure = 0; stopLoading(); writeServers(lists[listAt].name, 0); up(); mode = Lists; listAt = firstRow = 0; text(message, 0); readServers(); draw(); logline("server removed", 0); }
	}
}
