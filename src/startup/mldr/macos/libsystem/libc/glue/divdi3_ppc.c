// SPDX-License-Identifier: GPL-3.0-only
// 64-bit integer division and remainder helpers for 32-bit PowerPC (GCC libgcc calls these from lldiv, printf, strtod).
#if defined(__ppc__) || defined(__powerpc__)

typedef unsigned long long u64;
typedef long long s64;

static u64 udivmod64(u64 n, u64 d, u64 *rem)
{
	if (d == 0) __builtin_trap();
	if (n < d) {
		if (rem) *rem = n;
		return 0;
	}
	u64 q = 0;
	int shift = __builtin_clzll(d) - __builtin_clzll(n);
	d <<= shift;
	for (; shift >= 0; shift--) {
		q <<= 1;
		if (n >= d) {
			n -= d;
			q |= 1;
		}
		d >>= 1;
	}
	if (rem) *rem = n;
	return q;
}

u64 __udivdi3(u64 n, u64 d) { return udivmod64(n, d, 0); }

u64 __umoddi3(u64 n, u64 d)
{
	u64 r;
	udivmod64(n, d, &r);
	return r;
}

s64 __divdi3(s64 n, s64 d)
{
	u64 un = n < 0 ? 0ull - (u64)n : (u64)n;
	u64 ud = d < 0 ? 0ull - (u64)d : (u64)d;
	u64 q = udivmod64(un, ud, 0);
	return ((n < 0) ^ (d < 0)) ? (s64)(0ull - q) : (s64)q;
}

s64 __moddi3(s64 n, s64 d)
{
	u64 un = n < 0 ? 0ull - (u64)n : (u64)n;
	u64 ud = d < 0 ? 0ull - (u64)d : (u64)d;
	u64 r;
	udivmod64(un, ud, &r);
	return n < 0 ? (s64)(0ull - r) : (s64)r;
}

#endif
