/* SPDX-License-Identifier: GPL-3.0-only */
/* A dylib whose initialiser takes a while (default), waits for a byte on descriptor 100 (-DJOIN) or tells descriptor 100 when it starts and ends (-DTELL). */
struct ts { long sec, nsec; };
extern int nanosleep(const struct ts *, struct ts *);
extern long read(int, void *, unsigned long);
extern long write(int, const void *, unsigned long);
int ctor_done;
static void run(void) __attribute__((constructor));
static void run(void)
{
#ifdef JOIN
	char b;
	read(100, &b, 1);
#elif defined(TELL)
	struct ts t = { 0, 300000000 };
	write(100, "s", 1);
	nanosleep(&t, 0);
	write(100, "e", 1);
#else
	struct ts t = { 0, 300000000 };
	nanosleep(&t, 0);
#endif
	ctor_done = 1;
}
