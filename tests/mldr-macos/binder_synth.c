/* SPDX-License-Identifier: GPL-3.0-only */
/* Guest for the hand-built opcode streams (binder_mutate.py synth_bind / synth_rebase): checks
 * which slots of the dylib's rebased table and of its own bound table were written, and with what. */
extern long sys_write(long fd, const void *buf, long n);
extern void sys_exit(long code);
extern long sys_tbl[24]; /* dylib data, each slot starts as the unslid address of sys_write */
long synth_tbl[24];      /* zero until the synthesized bind stream fills some slots */

/* indices rebased in sys_tbl, and what synth_tbl[i] must hold relative to sys_write (0: untouched) */
static const char rebased[24] = { 1,1,0,1,1,0,1,0,1,0,1,0,1,1,0,0,0,0,0,0,0,0,0,0 };
static const char bound[24] = { 1,1,0,1,0,0,1,0,1,0,1,0,1,1,1,1,0,0,0,0,0,0,0,0 };

void start(void)
{
	long s = (long)sys_write;
	for (int i = 0; i < 24; i++) {
		long want = 0;
		if (bound[i]) want = i == 12 ? s + 5 : i == 13 ? s - 3 : i == 14 ? s - 200 : i == 15 ? (long)synth_tbl : s;
		if ((sys_tbl[i] == s) != rebased[i] || synth_tbl[i] != want) {
			char m[] = "synth BAD 00\n";
			m[10] = (char)('0' + i / 10); m[11] = (char)('0' + i % 10);
			sys_write(1, m, 13);
			sys_exit(1);
		}
	}
	sys_write(1, "synth ok\n", 9);
	sys_exit(0);
}
