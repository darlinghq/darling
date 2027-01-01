// SPDX-License-Identifier: GPL-3.0-only
// DHClock: the arithmetic of the libdarlinghost audio clock, and nothing else. Pure integers, no system header beyond stdint.h,
// usable from C and C++. It has no 128-bit type (i386 and 32-bit PowerPC guests have none): products are built from 32-bit limbs.
//
// A snapshot is what dh_audio_clock reports: at host time T (ticks of the provider's domain, timebase numer/denom ns per tick)
// the device played frame F at rate R. K is the ring read count at that moment, so F - K is the silence the device played. W is the
// number of frames the caller wrote. All values come from a peer and are checked once, in dhclk_set or dhclk_read.
// The caller's own host times (h, and the results) are in the guest's ticks, with the guest's timebase, which differs from the
// provider's when the guest is emulated. dhclk_set converts T once; below, T and numer/denom are the guest's.
//   sample at host h:  F + (h - T) * numer * R / (denom * 1e9)   rounded down (towards minus infinity)
//   host of sample s:  T + (s - F) * denom * 1e9 / (numer * R)   rounded up, so dhclk_sample_at(dhclk_host_of(s)) >= s
//   next block sample: W + (F - K)
// Results saturate to their type and return 1; bad input returns -1 and leaves the output alone; exact results return 0.
#ifndef DHCLOCK_H
#define DHCLOCK_H
#include <stdint.h>

typedef struct {
	uint64_t ticks, frames, consumed; /* ticks in guest ticks */
	uint32_t rate, numer, denom;      /* the guest's timebase */
} dhclk_t;

typedef struct { uint64_t hi, lo; } dhclk_u128;

static inline uint64_t dhclk_u64(uint32_t lo, uint32_t hi) { return (uint64_t)hi << 32 | lo; }

static inline dhclk_u128 dhclk_mul(uint64_t a, uint64_t b)
{
	uint64_t al = (uint32_t)a, ah = a >> 32, bl = (uint32_t)b, bh = b >> 32;
	uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, hh = ah * bh;
	uint64_t mid = (ll >> 32) + (uint32_t)lh + (uint32_t)hl; /* at most 3 * (2^32 - 1) */
	dhclk_u128 r = { hh + (lh >> 32) + (hl >> 32) + (mid >> 32), (mid << 32) | (uint32_t)ll };
	return r;
}

/* n / d for d != 0: the quotient in *q and the remainder as the result. Shift and subtract; a bit shifted out of the remainder counts. */
static inline uint64_t dhclk_div(dhclk_u128 n, uint64_t d, dhclk_u128 *q)
{
	uint64_t rem = 0;
	q->hi = q->lo = 0;
	for (int i = 127; i >= 0; i--) {
		uint64_t bit = i >= 64 ? (n.hi >> (i - 64)) & 1 : (n.lo >> i) & 1;
		uint64_t top = rem >> 63;
		rem = rem << 1 | bit;
		if (top || rem >= d) {
			rem -= d;
			if (i >= 64) q->hi |= (uint64_t)1 << (i - 64); else q->lo |= (uint64_t)1 << i;
		}
	}
	return rem;
}

/* Takes a snapshot from the fields of dh_audio_clock_t. gnumer and gdenom are the timebase of the guest's own host time; both 0 means
   the provider's (and an offscreen connection has no other). -1 if the rate or a timebase half is 0 (one guest half 0 alone too), if
   consumed is above frames, if frames is above INT64_MAX (no device plays 2^63 frames; the limit keeps every difference below in 64
   bits), or if T does not fit 64 bits in guest ticks. Converting T rounds down, so it is off by less than a guest tick. */
static inline int dhclk_set(dhclk_t *c, uint32_t ticks_lo, uint32_t ticks_hi, uint32_t frames_lo, uint32_t frames_hi,
	uint32_t consumed_lo, uint32_t consumed_hi, uint32_t rate, uint32_t numer, uint32_t denom, uint32_t gnumer, uint32_t gdenom)
{
	uint64_t t = dhclk_u64(ticks_lo, ticks_hi), f = dhclk_u64(frames_lo, frames_hi), k = dhclk_u64(consumed_lo, consumed_hi);
	if (!rate || !numer || !denom || k > f || f > (uint64_t)INT64_MAX || !gnumer != !gdenom) return -1;
	if (!gnumer) { gnumer = numer; gdenom = denom; }
	if (gnumer != numer || gdenom != denom) { /* ns = t * numer / denom, guest ticks = ns * gdenom / gnumer */
		dhclk_u128 q;
		dhclk_div(dhclk_mul(t, (uint64_t)numer * gdenom), (uint64_t)denom * gnumer, &q);
		if (q.hi) return -1;
		t = q.lo;
	}
	c->ticks = t;
	c->frames = f;
	c->consumed = k;
	c->rate = rate;
	c->numer = gnumer;
	c->denom = gdenom;
	return 0;
}

/* dhclk_set for a live read: 0 started, 1 not started, -1 bad. Not started: not offscreen and ticks 0, the provider has published
   nothing yet (the engine's first device callback has not run). Nothing else of such a snapshot is checked or kept (its frames and
   consumed are ignored, so a broken pair there is not an error) except the rate and timebase, and 1 is returned. The clock then
   starts at `now` (guest ticks) with frame 0 and nothing consumed, so stamps are near now and not near boot. Offscreen is never
   "not started" and takes no guest timebase. */
static inline int dhclk_read(dhclk_t *c, uint32_t ticks_lo, uint32_t ticks_hi, uint32_t frames_lo, uint32_t frames_hi,
	uint32_t consumed_lo, uint32_t consumed_hi, uint32_t rate, uint32_t numer, uint32_t denom, uint32_t gnumer, uint32_t gdenom,
	int offscreen, uint64_t now)
{
	if (offscreen) gnumer = gdenom = 0;
	if (offscreen || ticks_lo || ticks_hi)
		return dhclk_set(c, ticks_lo, ticks_hi, frames_lo, frames_hi, consumed_lo, consumed_hi, rate, numer, denom, gnumer, gdenom);
	if (dhclk_set(c, 0, 0, 0, 0, 0, 0, rate, numer, denom, gnumer, gdenom)) return -1;
	c->ticks = now;
	return 1;
}

/* mag * mul / div, rounded up if up is set; *sat is set, and UINT64_MAX returned, if it does not fit 64 bits. */
static inline uint64_t dhclk_scale(uint64_t mag, uint64_t mul, uint64_t div, int up, int *sat)
{
	dhclk_u128 q;
	uint64_t rem = dhclk_div(dhclk_mul(mag, mul), div, &q);
	if (up && rem && ++q.lo == 0) q.hi++;
	if (q.hi) { *sat = 1; return UINT64_MAX; }
	return q.lo;
}

/* Device frame at host time h, which may lie before the snapshot. */
static inline int dhclk_sample_at(const dhclk_t *c, uint64_t h, int64_t *out)
{
	int sat = 0;
	uint64_t num = (uint64_t)c->numer * c->rate, den = (uint64_t)c->denom * 1000000000u;
	int before = h < c->ticks;
	uint64_t q = dhclk_scale(before ? c->ticks - h : h - c->ticks, num, den, before, &sat);
	int64_t f = (int64_t)c->frames;
	if (before ? q > (uint64_t)f - (uint64_t)INT64_MIN : q > (uint64_t)INT64_MAX - (uint64_t)f) sat = 1;
	if (sat) { *out = before ? INT64_MIN : INT64_MAX; return 1; }
	*out = before ? (int64_t)((uint64_t)f - q) : (int64_t)((uint64_t)f + q);
	return 0;
}

/* Host time at which device frame s plays; 0 or UINT64_MAX if that lies outside the host clock. */
static inline int dhclk_host_of(const dhclk_t *c, int64_t s, uint64_t *out)
{
	int sat = 0;
	uint64_t f = c->frames, num = (uint64_t)c->denom * 1000000000u, den = (uint64_t)c->numer * c->rate;
	int before = s < (int64_t)f;
	uint64_t mag = before ? f - (uint64_t)s : (uint64_t)s - f; /* at most 2^64 - 1, as frames <= INT64_MAX */
	uint64_t q = dhclk_scale(mag, num, den, !before, &sat);
	if (before ? q > c->ticks : q > UINT64_MAX - c->ticks) sat = 1;
	if (sat) { *out = before ? 0 : UINT64_MAX; return 1; }
	*out = before ? c->ticks - q : c->ticks + q;
	return 0;
}

/* The sample time of the next block, when the caller has written `written` frames: the silence played so far moves it on. -1 if the
   provider has read more than was written, which it cannot have (read `written` after the snapshot, never before). */
static inline int dhclk_next_sample(const dhclk_t *c, uint64_t written, int64_t *out)
{
	uint64_t silence = c->frames - c->consumed;
	if (c->consumed > written) return -1;
	if (written > (uint64_t)INT64_MAX || silence > (uint64_t)INT64_MAX - written) { *out = INT64_MAX; return 1; }
	*out = (int64_t)(written + silence);
	return 0;
}

/* Times that never go back, across snapshots: a new snapshot moves the anchor, and extrapolating at the nominal rate from it can
   land a little before the last answer. *last is the largest value so far. Not thread safe: one thread owns a value, the IOProc
   thread of the stream (or the caller holds its own lock). Feed them only results with rc 0: a saturated dhclk_host_of (0 or
   UINT64_MAX) or dhclk_sample_at pins the value for good. */
static inline uint64_t dhclk_mono(uint64_t *last, uint64_t h)
{
	if (h > *last) *last = h;
	return *last;
}

static inline int64_t dhclk_mono_s(int64_t *last, int64_t v)
{
	if (v > *last) *last = v;
	return *last;
}
#endif
