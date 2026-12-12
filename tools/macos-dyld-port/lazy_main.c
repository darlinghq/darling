/* SPDX-License-Identifier: GPL-3.0-only */
/* Lazy calls into libSystem and a dylib: the binder must keep every argument register and patch each pointer once.
 * Prints "lazy ok". */
struct big { long v[5]; };
extern long write(int fd, const void *buf, unsigned long n);
extern void exit(int code);
extern long l_mix(long, long, long, long, long, long, long, long, double, double, double, double, double, double, double, double);
extern struct big l_big(long);
typedef signed char v16 __attribute__((vector_size(16)));
extern long l_vec(v16, v16, v16, v16, v16, v16, v16, v16);
extern unsigned long la_start[] __asm("section$start$__DATA$__la_symbol_ptr");
extern unsigned long la_end[] __asm("section$end$__DATA$__la_symbol_ptr");

static void say(const char *s) { unsigned long n = 0; while (s[n]) n++; write(1, s, n); }
static unsigned long snap[16];
static int changed(void)
{
	int n = 0;
	for (unsigned long *p = la_start; p < la_end; p++) n += *p != snap[p - la_start];
	return n;
}

int main(void)
{
	unsigned long cnt = (unsigned long)(la_end - la_start);
	if (cnt < 3 || cnt > 16) { say("lazy: unexpected lazy pointer count\n"); exit(2); }
	for (unsigned long i = 0; i < cnt; i++) snap[i] = la_start[i];
	long r = l_mix(1, 2, 3, 4, 5, 6, 7, 8, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0);
	if (r != 204 + 204) { say("lazy: l_mix lost an argument register\n"); exit(3); }
	if (changed() != 1) { say("lazy: the first call must patch exactly one pointer\n"); exit(4); }
	unsigned long patched[16];
	for (unsigned long i = 0; i < cnt; i++) patched[i] = la_start[i];
	r = l_mix(1, 2, 3, 4, 5, 6, 7, 8, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0);
	for (unsigned long i = 0; i < cnt; i++) if (patched[i] != la_start[i]) { say("lazy: a patched pointer moved again\n"); exit(5); }
	struct big b = l_big(10);
	if (b.v[0] != 10 || b.v[4] != 14) { say("lazy: the indirect result register was lost\n"); exit(6); }
	v16 v[8]; long want = 0;
	for (int k = 0; k < 8; k++) for (int i = 0; i < 16; i++) { v[k][i] = (signed char)(k * 16 + i + 1); want += (long)(k + 1) * (i + 1) * v[k][i]; }
	/* all of q0-q7 carry distinct upper halves: restoring any of them as a d register changes the sum */
	if (l_vec(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]) != want) { say("lazy: a 128-bit vector argument was truncated\n"); exit(8); }
	if (write(99, "x", 1) != -1) { say("lazy: write to a bad descriptor succeeded\n"); exit(7); }
	say("lazy ok\n");
	exit(0);
	return 0;
}
