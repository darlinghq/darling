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

static int set(dhclk_t *c, uint64_t t, uint64_t f, uint64_t k, uint32_t r, uint32_t n, uint32_t d)
{
	return dhclk_set(c, (uint32_t)t, t >> 32, (uint32_t)f, f >> 32, (uint32_t)k, k >> 32, r, n, d);
}

static const struct {
	uint64_t t, f, k; uint32_t r, n, d; uint64_t h; int64_t s; uint64_t w;
	int valid; int64_t sample; int sample_rc; uint64_t host; int host_rc; int64_t next; int next_rc; int pad;
} cases[] = {
#include "dhclk_cases.h"
};

static void table(void)
{
	int fails = 0, n = (int)(sizeof cases / sizeof cases[0]);
	for (int i = 0; i < n; i++) {
		const typeof(cases[0]) *x = &cases[i];
		dhclk_t c; int64_t sv = 12345; uint64_t hv = 12345; int64_t nv = 12345;
		int ok = set(&c, x->t, x->f, x->k, x->r, x->n, x->d) == 0;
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
