// SPDX-License-Identifier: GPL-3.0-only
// Clean-room 64-bit signed/unsigned integer division helpers for i386 freestanding libc.
#ifdef __i386__
unsigned long long __udivdi3(unsigned long long n, unsigned long long d)
{
	if (d == 0) __builtin_trap();
	unsigned long long q = 0, r = 0;
	for (int i = 63; i >= 0; i--) {
		r = (r << 1) | ((n >> i) & 1ull);
		if (r >= d) {
			r -= d;
			q |= 1ull << i;
		}
	}
	return q;
}

long long __divdi3(long long n, long long d)
{
	int neg = 0;
	unsigned long long un = (unsigned long long)n;
	unsigned long long ud = (unsigned long long)d;
	if (n < 0) {
		un = 0ull - un;
		neg ^= 1;
	}
	if (d < 0) {
		ud = 0ull - ud;
		neg ^= 1;
	}
	unsigned long long q = __udivdi3(un, ud);
	return (long long)(neg ? 0ull - q : q);
}
#endif
