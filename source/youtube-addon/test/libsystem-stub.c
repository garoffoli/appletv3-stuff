/* Stand-in for libSystem at link time only; the real one is used when the test runs. */
void *dlopen(const char *a, int b) { return 0; } char *dlerror(void) { return 0; } int printf(const char *f, ...) { return 0; }
void exit(int n) { for(;;); }
