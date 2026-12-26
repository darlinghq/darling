/* SPDX-License-Identifier: GPL-3.0-only */
/* Test library: functions whose arguments and results use every register a lazy binder must preserve. */
struct big { long v[5]; };
long l_mix(long a, long b, long c, long d, long e, long f, long g, long h, double d0, double d1, double d2, double d3, double d4, double d5, double d6, double d7)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h +
	       (long)(d0 + 2 * d1 + 3 * d2 + 4 * d3 + 5 * d4 + 6 * d5 + 7 * d6 + 8 * d7);
}
struct big l_big(long x) { struct big r = { { x, x + 1, x + 2, x + 3, x + 4 } }; return r; }
typedef signed char v16 __attribute__((vector_size(16)));
long l_vec(v16 a0, v16 a1, v16 a2, v16 a3, v16 a4, v16 a5, v16 a6, v16 a7)
{
	v16 v[8] = { a0, a1, a2, a3, a4, a5, a6, a7 };
	long r = 0;
	for (int k = 0; k < 8; k++) for (int i = 0; i < 16; i++) r += (long)(k + 1) * (i + 1) * v[k][i];
	return r;
}
