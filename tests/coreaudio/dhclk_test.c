// SPDX-License-Identifier: GPL-3.0-only
// Tests of DHClock.h (src/CoreAudio/CoreAudio/darlinghost/): the table of dhclk_cases.h, made at run time by dhclk_gen.py with exact fractions, and a
// few cases whose answer is known by hand. One line per check: "ok   name" or "FAIL name: got X, want Y". Exits 1 if one failed.
// Host program, no Darling needed: dhclk.sh builds and runs it.
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "DHClock.h"

static int bad, ran;
#define CHECK(name, got, want) do { long long g_ = (long long)(got), w_ = (long long)(want); ran++; \
	if (g_ == w_) printf("ok   %s\n", name); else { bad++; printf("FAIL %s: got %lld, want %lld\n", name, g_, w_); } } while (0)

static int setg(dhclk_t *c, uint64_t t, uint64_t f, uint64_t k, uint32_t r, uint32_t n, uint32_t d, uint32_t gn, uint32_t gd)
{
	return dhclk_set(c, (uint32_t)t, t >> 32, (uint32_t)f, f >> 32, (uint32_t)k, k >> 32, r, n, d, gn, gd);
}

static int set(dhclk_t *c, uint64_t t, uint64_t f, uint64_t k, uint32_t r, uint32_t n, uint32_t d)
{
	return setg(c, t, f, k, r, n, d, 0, 0);
}

static int readg(dhclk_t *c, uint64_t t, uint64_t f, uint64_t k, uint32_t r, uint32_t n, uint32_t d, uint32_t gn, uint32_t gd, int off, uint64_t now)
{
	return dhclk_read(c, (uint32_t)t, t >> 32, (uint32_t)f, f >> 32, (uint32_t)k, k >> 32, r, n, d, gn, gd, off, now);
}

static const struct {
	uint64_t t, f, k; uint32_t r, n, d, gn, gd; uint64_t h; int64_t s; uint64_t w;
	int valid; int64_t sample; int sample_rc; uint64_t host; int host_rc; int64_t next; int next_rc;
} cases[] = {
#include "dhclk_cases.h"
};

static void table(void)
{
	int fails = 0, n = (int)(sizeof cases / sizeof cases[0]);
	for (int i = 0; i < n; i++) {
		const typeof(cases[0]) *x = &cases[i];
		dhclk_t c; int64_t sv = 12345; uint64_t hv = 12345; int64_t nv = 12345;
		int ok = setg(&c, x->t, x->f, x->k, x->r, x->n, x->d, x->gn, x->gd) == 0;
		int good = ok == x->valid;
		if (good && ok) {
			int sr = dhclk_sample_at(&c, x->h, &sv), hr = dhclk_host_of(&c, x->s, &hv), nr = dhclk_next_sample(&c, x->w, &nv);
			good = sr == x->sample_rc && sv == x->sample && hr == x->host_rc && hv == x->host && nr == x->next_rc && nv == x->next;
		}
		if (!good && fails++ < 10)
			printf("FAIL table row %d: T=%" PRIu64 " F=%" PRIu64 " K=%" PRIu64 " R=%u n=%u d=%u h=%" PRIu64 " s=%" PRId64 "\n",
				i, x->t, x->f, x->k, x->r, x->n, x->d, x->h, x->s);
	}
	ran++;
	if (fails) { bad++; printf("FAIL table: %d of %d rows differ from the exact values\n", fails, n); }
	else printf("ok   table: %d rows equal the exact values\n", n);
}

static void known(void)
{
	dhclk_t c; int64_t s; uint64_t h; int rc;
	// 48 kHz, timebase 1/1 (offscreen): one second is 48000 frames, one frame 20833.33 ns
	CHECK("set 48000 1/1", set(&c, 1000000000, 100, 40, 48000, 1, 1), 0);
	rc = dhclk_sample_at(&c, 2000000000, &s); CHECK("one second after", rc == 0 ? s : -1, 48100);
	rc = dhclk_sample_at(&c, 0, &s); CHECK("one second before", rc == 0 ? s : -1, 100 - 48000);
	rc = dhclk_sample_at(&c, 1000020833, &s); CHECK("just under a frame after", rc == 0 ? s : -1, 100);
	rc = dhclk_sample_at(&c, 1000020834, &s); CHECK("just over a frame after", rc == 0 ? s : -1, 101);
	rc = dhclk_sample_at(&c, 999979166, &s); CHECK("just under a frame before", rc == 0 ? s : -1, 98);
	rc = dhclk_host_of(&c, 101, &h); CHECK("host of the next frame rounds up", rc == 0 ? (long long)h : -1, 1000020834);
	rc = dhclk_host_of(&c, 100, &h); CHECK("host of the snapshot frame", rc == 0 ? (long long)h : -1, 1000000000);
	rc = dhclk_host_of(&c, 99, &h); CHECK("host of a frame before rounds toward the snapshot", rc == 0 ? (long long)h : -1, 999979167);
	// the macOS timebase 125/3 (41.67 ns a tick), 44.1 kHz: 24000000 ticks are one second
	CHECK("set 44100 125/3", set(&c, 24000000, 0, 0, 44100, 125, 3), 0);
	rc = dhclk_sample_at(&c, 48000000, &s); CHECK("125/3: 24e6 ticks are 44100 frames", rc == 0 ? s : -1, 44100);
	rc = dhclk_sample_at(&c, 24024000, &s); CHECK("125/3: 24000 ticks are 44.1 frames, down", rc == 0 ? s : -1, 44);
	rc = dhclk_sample_at(&c, 23976000, &s); CHECK("125/3: 24000 ticks before are -44.1 frames, down", rc == 0 ? s : -1, -45);
	rc = dhclk_host_of(&c, 6, &h); CHECK("125/3: host of frame 6, up", rc == 0 ? (long long)h : -1, 24003266);
	// 2^40 frames, host time 2^40 ns later at 384 kHz: the product needs more than 64 bits
	CHECK("set 2^40 frames", set(&c, 0, (uint64_t)1 << 40, 0, 384000, 1, 1), 0);
	rc = dhclk_sample_at(&c, (uint64_t)1 << 40, &s);
	CHECK("2^40 ns at 384 kHz", rc == 0 ? s : -1, ((int64_t)1 << 40) + 422212465);
	rc = dhclk_host_of(&c, ((int64_t)1 << 40) + 422212465, &h); CHECK("and back, up", rc == 0 ? (long long)h : -1, 1099511627605LL);
	// a half of 32 bits: ticks and frames above 2^32
	CHECK("set wide", set(&c, (uint64_t)5 << 32 | 7, (uint64_t)3 << 32 | 9, 0, 48000, 1, 1), 0);
	CHECK("ticks keep the high half", c.ticks == ((uint64_t)5 << 32 | 7), 1);
	CHECK("frames keep the high half", c.frames == ((uint64_t)3 << 32 | 9), 1);
	rc = dhclk_sample_at(&c, c.ticks, &s); CHECK("wide: sample at the snapshot", rc == 0 ? s : -1, (int64_t)c.frames);
	// hostile input
	CHECK("rate 0", set(&c, 1, 1, 1, 0, 1, 1), -1);
	CHECK("numer 0", set(&c, 1, 1, 1, 48000, 0, 1), -1);
	CHECK("denom 0", set(&c, 1, 1, 1, 48000, 1, 0), -1);
	CHECK("consumed above frames", set(&c, 1, 1, 2, 48000, 1, 1), -1);
	CHECK("frames above INT64_MAX", set(&c, 1, (uint64_t)1 << 63, 0, 48000, 1, 1), -1);
	// saturation, and next block
	CHECK("set fast", set(&c, 0, 0, 0, 8000, 0xffffffffu, 1), 0);
	rc = dhclk_sample_at(&c, UINT64_MAX, &s); CHECK("beyond int64 saturates", rc, 1);
	CHECK("saturated value", s, INT64_MAX);
	rc = dhclk_sample_at(&c, 0, &s); CHECK("at the snapshot", rc == 0 ? s : -1, 0);
	CHECK("set slow", set(&c, UINT64_MAX, INT64_MAX, 0, 1, 1, 0xffffffffu), 0);
	rc = dhclk_sample_at(&c, 0, &s); CHECK("far before, slow: exact", rc, 0);
	rc = dhclk_host_of(&c, 0, &h); CHECK("host of frame 0 is before zero: clamped", rc, 1);
	CHECK("clamped value", h, 0);
	CHECK("set next", set(&c, 0, 1000, 400, 48000, 1, 1), 0);
	rc = dhclk_next_sample(&c, 2048, &s); CHECK("next = written + silence", rc == 0 ? s : -1, 2048 + 600);
	rc = dhclk_next_sample(&c, UINT64_MAX, &s); CHECK("next saturates", rc, 1);
	{
		uint64_t last = 0;
		CHECK("mono first", dhclk_mono(&last, 100) == 100, 1);
		CHECK("mono back", dhclk_mono(&last, 90) == 100, 1);
		CHECK("mono forward", dhclk_mono(&last, 110) == 110, 1);
		CHECK("mono equal", dhclk_mono(&last, 110) == 110, 1);
	}
	// not started, first snapshot, offscreen
	rc = readg(&c, 0, 0, 0, 48000, 125, 3, 1, 1, 0, 5000); CHECK("not started: returns 1", rc, 1);
	CHECK("not started: anchor at now", c.ticks, 5000);
	rc = dhclk_sample_at(&c, 5000 + 1000000000, &s); CHECK("not started: one second on is one second of frames", rc == 0 ? s : -1, 48000);
	rc = dhclk_sample_at(&c, 5000, &s); CHECK("not started: frame 0 at now", rc == 0 ? s : -1, 0);
	rc = dhclk_next_sample(&c, 0, &s); CHECK("not started: next block is 0", rc == 0 ? s : -1, 0);
	rc = readg(&c, 1, 0, 0, 48000, 1, 1, 0, 0, 0, 5000); CHECK("first snapshot: returns 0", rc, 0);
	CHECK("first snapshot: its own time", c.ticks, 1);
	rc = readg(&c, 0, 0, 0, 48000, 1, 1, 0, 0, 1, 5000); CHECK("offscreen ticks 0: a snapshot", rc, 0);
	CHECK("offscreen ticks 0: stays 0", c.ticks, 0);
	rc = readg(&c, 0, 0, 0, 48000, 1, 1, 5, 1, 1, 5000); CHECK("offscreen ignores the guest timebase", rc == 0 && c.numer == 1 && c.denom == 1, 1);
	CHECK("not started, rate 0", readg(&c, 0, 0, 0, 0, 1, 1, 0, 0, 0, 5000), -1);
	CHECK("not started, timebase 0", readg(&c, 0, 0, 0, 48000, 0, 1, 0, 0, 0, 5000), -1);
	// a guest timebase of 1/1 (ns) on a provider of 125/3: 24000000 provider ticks are 1e9 ns
	CHECK("guest 1/1, provider 125/3", setg(&c, 24000000, 100, 0, 48000, 125, 3, 1, 1), 0);
	CHECK("T in guest ticks", c.ticks, 1000000000);
	rc = dhclk_sample_at(&c, 2000000000, &s); CHECK("guest ticks: one second on", rc == 0 ? s : -1, 48100);
	CHECK("guest 125/3, provider 1/1", setg(&c, 1000000000, 100, 0, 48000, 1, 1, 125, 3), 0);
	CHECK("T in ticks of 125/3", c.ticks, 24000000);
	rc = dhclk_sample_at(&c, 48000000, &s); CHECK("125/3 guest: 24e6 ticks later is one second", rc == 0 ? s : -1, 48100);
	CHECK("guest half 0 alone", setg(&c, 1, 1, 0, 48000, 1, 1, 1, 0), -1);
	CHECK("guest half 0 alone, other", setg(&c, 1, 1, 0, 48000, 1, 1, 0, 1), -1);
	CHECK("T large but fits in guest ticks", setg(&c, (uint64_t)1 << 58, 1, 0, 48000, 125, 3, 1, 1), 0);
	CHECK("T too large for 64 bits", setg(&c, UINT64_MAX, 1, 0, 48000, 0xffffffffu, 1, 1, 0xffffffffu), -1);
	CHECK("consumed above written", (set(&c, 1, 10, 5, 48000, 1, 1), dhclk_next_sample(&c, 4, &s)), -1);
	CHECK("consumed equal to written", (set(&c, 1, 10, 5, 48000, 1, 1), dhclk_next_sample(&c, 5, &s)), 0);
	{	// the anchor moves forward (A, B) and back (D): what the caller sees never goes back
		dhclk_t a, b, d, e; int64_t last = INT64_MIN, v1, v2, v3; uint64_t hl = 0;
		set(&a, 0, 0, 0, 48000, 1, 1); set(&b, 1000000000, 48001, 48001, 48000, 1, 1); set(&d, 1500000000, 71990, 71990, 48000, 1, 1); set(&e, 1400000000, 71990, 71990, 48000, 1, 1);
		dhclk_sample_at(&a, 1000000000, &v1); dhclk_sample_at(&b, 1500000000, &v2); dhclk_sample_at(&d, 1500000001, &v3);
		CHECK("anchor forward: raw values", v1 == 48000 && v2 == 72001, 1);
		CHECK("anchor back: raw value goes back", v3 < v2, 1);
		dhclk_mono_s(&last, v1); dhclk_mono_s(&last, v2);
		CHECK("anchor back: sample time held", dhclk_mono_s(&last, v3), v2);
		CHECK("anchor forward: sample time moves on", dhclk_mono_s(&last, v2 + 5), v2 + 5);
		uint64_t h1, h2;
		dhclk_host_of(&b, 72001, &h1); dhclk_host_of(&e, 72001, &h2);
		dhclk_mono(&hl, h1);
		CHECK("anchor back: host raw goes back", h2 < h1, 1);
		CHECK("anchor back: host time held", dhclk_mono(&hl, h2) == h1, 1);
	}
	// bounds of the result, the carry of the round-up, and a snapshot that is refused changing nothing
	CHECK("set top", set(&c, 0, INT64_MAX, 0, 1000000000u, 1, 1), 0);
	rc = dhclk_sample_at(&c, 1, &s); CHECK("one frame above INT64_MAX saturates: rc", rc, 1);
	CHECK("one frame above INT64_MAX saturates: value", s, INT64_MAX);
	rc = dhclk_sample_at(&c, 0, &s); CHECK("INT64_MAX exactly: rc", rc, 0);
	CHECK("INT64_MAX exactly: value", s, INT64_MAX);
	CHECK("set carry", set(&c, 16769767339735956014ull, 5, 0, 1100000000u, 1, 1), 0);
	s = 7; rc = dhclk_sample_at(&c, 0, &s); CHECK("round-up to 2^64 saturates: rc", rc, 1);
	CHECK("round-up to 2^64 saturates: value", s, INT64_MIN);
	CHECK("set bottom", set(&c, (uint64_t)1 << 63, 0, 0, 1000000000u, 1, 1), 0);
	rc = dhclk_sample_at(&c, 0, &s); CHECK("INT64_MIN exactly: rc", rc, 0);
	CHECK("INT64_MIN exactly: value", s, INT64_MIN);
	CHECK("set keep", set(&c, 11, 22, 3, 48000, 1, 1), 0);
	CHECK("refused: rate 0", set(&c, 99, 98, 0, 0, 1, 1), -1);
	CHECK("refused: consumed above frames", set(&c, 99, 98, 99, 48000, 1, 1), -1);
	CHECK("refused: T too large", setg(&c, UINT64_MAX, 98, 0, 48000, 0xffffffffu, 1, 1, 0xffffffffu), -1);
	CHECK("refused: changed nothing", c.ticks == 11 && c.frames == 22 && c.consumed == 3 && c.rate == 48000, 1);
	// a started snapshot with T = 2^32; a not started one ignores its frames and consumed, and keeps a wide now
	rc = readg(&c, (uint64_t)1 << 32, 0, 0, 48000, 1, 1, 0, 0, 0, 5000); CHECK("T = 2^32 is a started clock", rc, 0);
	CHECK("T = 2^32 is kept", c.ticks, (uint64_t)1 << 32);
	rc = readg(&c, 0, 100, 50, 48000, 1, 1, 0, 0, 0, 5000); CHECK("not started: returns 1", rc, 1);
	CHECK("not started: frames and consumed are 0", c.frames == 0 && c.consumed == 0, 1);
	rc = readg(&c, 0, 5, 9, 48000, 1, 1, 0, 0, 0, 5000); CHECK("not started: consumed above frames is not looked at", rc, 1);
	rc = readg(&c, 0, 0, 0, 48000, 1, 1, 0, 0, 0, ((uint64_t)1 << 33) + 5); CHECK("not started: now above 2^32", rc == 1 && c.ticks == ((uint64_t)1 << 33) + 5, 1);
	{
		int64_t last = 0;
		CHECK("sample mono above 2^32", dhclk_mono_s(&last, (int64_t)1 << 33), (int64_t)1 << 33);
	}
	{	// host times above 2^63, and above 2^32
		uint64_t last = 1;
		CHECK("mono above 2^32", dhclk_mono(&last, (uint64_t)1 << 33) == ((uint64_t)1 << 33), 1);
		CHECK("mono above 2^63", dhclk_mono(&last, ((uint64_t)1 << 63) + 5) == ((uint64_t)1 << 63) + 5, 1);
		CHECK("mono below it holds", dhclk_mono(&last, 5) == ((uint64_t)1 << 63) + 5, 1);
	}
	{
		dhclk_u128 q; uint64_t r = dhclk_div(dhclk_mul(UINT64_MAX, UINT64_MAX), UINT64_MAX, &q);
		CHECK("mul/div: (2^64-1)^2 / (2^64-1) high", q.hi, 0);
		CHECK("mul/div: low", q.lo == UINT64_MAX, 1);
		CHECK("mul/div: remainder", r, 0);
	}
}

int main(void)
{
	known();
	table();
	printf("%d checks, %d failed\n", ran, bad);
	return bad ? 1 : 0;
}
