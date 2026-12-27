/* hp_call LIB SYMBOL i|p [NONNULL_ARG]: dlopen LIB, call SYMBOL with six zero arguments (argument NONNULL_ARG is 1), print the
   result: i for an int result (the upper half of the register is undefined), p for a pointer, v for none.
   No header: the host test tool declares what it uses. */
extern void *dlopen(const char *, int);
extern void *dlsym(void *, const char *);
extern long write(int, const void *, unsigned long);
static unsigned long slen(const char *s) { unsigned long n = 0; while (s[n]) n++; return n; }
static void out(int fd, const char *s) { write(fd, s, slen(s)); }
int main(int argc, char **argv) {
	if (argc < 4) return 2;
	void *h = dlopen(argv[1], 2);
	if (!h) { out(2, "hp_call: cannot load "); out(2, argv[1]); out(2, "\n"); return 3; }
	void *f = dlsym(h, argv[2]);
	if (!f) { out(2, "hp_call: no symbol "); out(2, argv[2]); out(2, "\n"); return 4; }
	long a[6] = {0, 0, 0, 0, 0, 0};
	if (argc > 4) a[argv[4][0] - '0'] = 1;
	unsigned long r = ((unsigned long (*)(long, long, long, long, long, long)) f)(a[0], a[1], a[2], a[3], a[4], a[5]);
	char buf[28]; int n = 0;
	if (argv[3][0] == 'i') r &= 0xffffffffL;
	if (argv[3][0] == 'v') r = 0;
	if (r == 0) buf[n++] = '0';
	char tmp[28]; int t = 0;
	while (r) { tmp[t++] = '0' + r % 10; r /= 10; }
	while (t) buf[n++] = tmp[--t];
	buf[n++] = '\n'; buf[n] = 0;
	out(1, buf);
	return 0;
}
