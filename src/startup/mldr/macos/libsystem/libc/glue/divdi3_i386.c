// SPDX-License-Identifier: GPL-3.0-only
// The 64-bit helpers clang calls on i386: division and remainder, and the shifts it asks for at -Oz. Own code.
#ifdef __i386__
typedef unsigned long long u64;
typedef long long s64;

static u64 udivmod64(u64 n, u64 d, u64 *rem)
{
	if (d == 0) __builtin_trap();
	u64 q = 0, r = 0;
	for (int i = 63; i >= 0; i--) {
		u64 top = r >> 63; // a divisor above 2^63 lets the remainder pass 64 bits
		r = (r << 1) | ((n >> i) & 1ull);
		if (top || r >= d) {
			r -= d;
			q |= 1ull << i;
		}
	}
	*rem = r;
	return q;
}

u64 __udivdi3(u64 n, u64 d)
{
	u64 r;
	return udivmod64(n, d, &r);
}

u64 __umoddi3(u64 n, u64 d)
{
	u64 r;
	udivmod64(n, d, &r);
	return r;
}

s64 __divdi3(s64 n, s64 d)
{
	u64 q = __udivdi3(n < 0 ? 0ull - (u64)n : (u64)n, d < 0 ? 0ull - (u64)d : (u64)d);
	return (s64)((n < 0) != (d < 0) ? 0ull - q : q);
}

// the remainder takes the dividend's sign
s64 __moddi3(s64 n, s64 d)
{
	u64 r = __umoddi3(n < 0 ? 0ull - (u64)n : (u64)n, d < 0 ? 0ull - (u64)d : (u64)d);
	return (s64)(n < 0 ? 0ull - r : r);
}

union half { u64 all; struct { unsigned lo, hi; } w; };

u64 __ashldi3(u64 v, int n)
{
	union half x = { v };
	if (n >= 32) { x.w.hi = x.w.lo << (n - 32); x.w.lo = 0; }
	else if (n) { x.w.hi = (x.w.hi << n) | (x.w.lo >> (32 - n)); x.w.lo <<= n; }
	return x.all;
}

u64 __lshrdi3(u64 v, int n)
{
	union half x = { v };
	if (n >= 32) { x.w.lo = x.w.hi >> (n - 32); x.w.hi = 0; }
	else if (n) { x.w.lo = (x.w.lo >> n) | (x.w.hi << (32 - n)); x.w.hi >>= n; }
	return x.all;
}

s64 __ashrdi3(s64 v, int n)
{
	union half x = { (u64)v };
	int hi = (int)x.w.hi;
	if (n >= 32) { x.w.lo = (unsigned)(hi >> (n - 32)); x.w.hi = (unsigned)(hi >> 31); }
	else if (n) { x.w.lo = (x.w.lo >> n) | (x.w.hi << (32 - n)); x.w.hi = (unsigned)(hi >> n); }
	return (s64)x.all;
}
#endif
