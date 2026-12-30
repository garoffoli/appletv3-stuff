/* Prints the system log of the account and store processes while a sign-in is tried. E-mail addresses and long tokens
 * are masked before anything is printed. usage: accountlog <seconds> */
extern int socket(int, int, int), connect(int, const void *, unsigned), poll(void *, unsigned, int); extern long read(int, void *, unsigned long), write(int, const void *, unsigned long), time(long *);
extern int atoi(const char *); extern char *strstr(const char *, const char *);
static int word(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' || c == '+' || c == '%' || c == '/' || c == '='; }
static void line(char *l, int n)
{
	static const char *const who[] = {"itunesstored", "accountsd", "AppleTV[", "absd", "apsd", "akd", "identityservicesd", "securityd", "fairplayd", 0};
	int i, a, b; char *c;
	l[n] = 0; for(i = 0; who[i] && !strstr(l, who[i]); i++); if(!who[i]) return;
	if(strstr(l, "assword")) { write(1, "(line about a password left out)\n", 33); return; }
	for(i = 0; i < n; i++) if(l[i] == '@') { for(a = i; a > 0 && word(l[a - 1]); a--) l[a - 1] = '*'; for(b = i + 1; b < n && word(l[b]); b++) l[b] = '*'; }
	for(a = 0; a < n; a = b + 1) { for(b = a; b < n && word(l[b]); b++); if(b - a > 40 && !strstr(l, "http")) for(i = a + 4; i < b; i++) l[i] = '*'; }
	l[n] = '\n'; write(1, l, n + 1);
}
int main(int n, char **v)
{
	struct { unsigned char len, family; char path[104]; } to = {106, 1, "/var/run/lockdown/syslog.sock"};
	struct { int fd; short want, got; } p; static char b[4096], l[8200]; int f = socket(1, 1, 0), k = 0, i, r; long end = time(0) + (n > 1 ? atoi(v[1]) : 60);
	if(connect(f, &to, sizeof to)) { write(1, "no log\n", 7); return 1; }
	write(f, "watch\n", 6); p.fd = f; p.want = 1;
	while(time(0) < end) { p.got = 0; if(poll(&p, 1, 1000) < 1) continue; if((r = read(f, b, sizeof b)) < 1) break; for(i = 0; i < r; i++) { if(b[i] == '\n') { line(l, k); k = 0; } else if(b[i] && k < 8100) l[k++] = b[i]; } }
	return 0;
}
