// SPDX-License-Identifier: GPL-3.0-only
// Audio engine tests. Usage: audio_engine_test MODE...; modes: check, convert, offscreen, clock, hostile, wrap, life, device.
// One line per case: "ok   name", "FAIL name: got X, want Y" or "SKIP name: why". Exits 1 if a case failed. audio_engine.sh runs it.
// Nothing here plays sound: the device mode feeds digital silence only, and with DH_AENG_MUTE on top.
#include <math.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <mach/mach_time.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "dh_audio_engine_int.h"

static int bad, skipped;
static void check(const char *name, long long got, long long want) {
	if (got == want) printf("ok   %s\n", name); else { printf("FAIL %s: got %lld, want %lld\n", name, got, want); bad = 1; }
	fflush(stdout);
}
static void skip(const char *name, const char *why) { printf("SKIP %s: %s\n", name, why); skipped++; fflush(stdout); }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }

// A ring as the guest would map it: the words on their own lines, the data after them, unmapped pages around all of it.
typedef struct { uint8_t *base; size_t bytes; uint32_t *head, *tail; uint8_t *data; dh_ring prod; } mem;
static size_t page;
#define DEV_RING (4096u * 4u) /* frames: holds a device period and a block on this host */
static void mem_new(mem *m, uint32_t frames, uint32_t fb) {
	size_t data = (size_t)frames * fb, n = (256 + data + page - 1) / page * page;
	uint8_t *p = mmap(0, n + 2 * page, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (p == MAP_FAILED || mprotect(p + page, n, PROT_READ | PROT_WRITE)) { perror("mmap"); exit(2); }
	m->base = p; m->bytes = n + 2 * page;
	m->head = (uint32_t *)(p + page); m->tail = (uint32_t *)(p + page + 128); m->data = p + page + 256;
	if (256 + data < n) m->data = p + page + n - data; // the data ends at the guard page
	if ((uintptr_t)m->data < (uintptr_t)m->tail + 128) m->data = p + page + 256;
}
static void mem_free(mem *m) { munmap(m->base, m->bytes); }

static dh_audio_desc desc(uint32_t ch, uint32_t fmt, uint32_t ring) { return (dh_audio_desc){ .channels = ch, .format = fmt, .latency_us = 0, .ring_frames = ring }; }
static int32_t open_eng(mem *m, dh_audio_desc *d, uint32_t sink, uint32_t flags, dh_aeng **e) {
	uint32_t granted = dh_aeng_ring_frames(d->ring_frames), fb = d->channels * (d->format == DH_AFMT_S16LE || d->format == DH_AFMT_S16BE ? 2 : 4);
	int32_t r;
	mem_new(m, granted ? granted : 256, fb);
	dh_aeng_cfg cfg = { sink, flags, m->head, m->tail, m->data, (uint64_t)(granted ? granted : 256) * fb, 0, 0, 0 };
	if ((r = dh_aeng_create(d, &cfg, e)) == DH_OK)
		dh_ring_init(&m->prod, DH_RING_PRODUCER, m->head, m->tail, m->data, granted, fb);
	return r;
}
static void wait_done(int *flag) { for (int i = 0; i < 5000 && !__atomic_load_n(flag, __ATOMIC_SEQ_CST); i++) usleep(1000); }
static void on_flag(void *ctx) { __atomic_store_n((int *)ctx, 1, __ATOMIC_SEQ_CST); }
static int closed;
static void on_done(void *ctx) { (void)ctx; __atomic_store_n(&closed, 1, __ATOMIC_SEQ_CST); }
static void finish(dh_aeng *e, mem *m) {
	__atomic_store_n(&closed, 0, __ATOMIC_SEQ_CST);
	dh_aeng_close(e, on_done, 0);
	wait_done(&closed);
	mem_free(m);
}

static dh_aeng_cfg vary(dh_aeng_cfg c, const char *field, uint64_t v) {
	if (!strcmp(field, "sink")) c.sink = (uint32_t)v; else if (!strcmp(field, "flags")) c.flags = (uint32_t)v;
	else if (!strcmp(field, "head")) c.head = (const uint32_t *)(uintptr_t)v; else if (!strcmp(field, "tail")) c.tail = (uint32_t *)(uintptr_t)v;
	else if (!strcmp(field, "data")) c.data = (void *)(uintptr_t)v; else c.data_bytes = v;
	return c;
}
static void t_check(void) {
	dh_audio_desc d;
	struct { const char *name; dh_audio_desc d; int32_t want; } t[] = {
		{ "check: valid mono S16LE", desc(1, DH_AFMT_S16LE, 256), 0 },
		{ "check: valid stereo F32BE", desc(2, DH_AFMT_F32BE, 1u << 20), 0 },
		{ "check: valid odd ring size", desc(2, DH_AFMT_S16BE, 1000), 0 },
		{ "check: channels 0", desc(0, DH_AFMT_S16LE, 256), DH_E_INVAL },
		{ "check: channels 9", desc(9, DH_AFMT_S16LE, 256), DH_E_INVAL },
		{ "check: channels 3", desc(3, DH_AFMT_S16LE, 256), DH_E_UNSUPPORTED },
		{ "check: channels 8", desc(8, DH_AFMT_S16LE, 256), DH_E_UNSUPPORTED },
		{ "check: format 0", desc(2, 0, 256), DH_E_UNSUPPORTED },
		{ "check: format 5", desc(2, 5, 256), DH_E_UNSUPPORTED },
		{ "check: format max", desc(2, 0xffffffffu, 256), DH_E_UNSUPPORTED },
		{ "check: ring 255", desc(2, DH_AFMT_S16LE, 255), DH_E_INVAL },
		{ "check: ring 0", desc(2, DH_AFMT_S16LE, 0), DH_E_INVAL },
		{ "check: ring 2^20+1", desc(2, DH_AFMT_S16LE, (1u << 20) + 1), DH_E_INVAL },
		{ "check: ring max uint", desc(2, DH_AFMT_S16LE, 0xffffffffu), DH_E_INVAL },
	};
	for (size_t i = 0; i < sizeof t / sizeof *t; i++) check(t[i].name, dh_aeng_check(&t[i].d), t[i].want);
	d = desc(2, DH_AFMT_S16LE, 256); d.flags = 1; check("check: flags 1", dh_aeng_check(&d), DH_E_INVAL);
	d = desc(2, DH_AFMT_S16LE, 256); d.flags = 0x80000000u; check("check: flags high bit", dh_aeng_check(&d), DH_E_INVAL);
	d = desc(2, DH_AFMT_S16LE, 256); d.latency_us = 2000000; check("check: latency at the limit", dh_aeng_check(&d), 0);
	d.latency_us = 2000001; check("check: latency over the limit", dh_aeng_check(&d), DH_E_INVAL);
	check("check: null desc", dh_aeng_check(0), DH_E_INVAL);
	check("granted 256", dh_aeng_ring_frames(256), 256);
	check("granted 257", dh_aeng_ring_frames(257), 512);
	check("granted 2^20", dh_aeng_ring_frames(1u << 20), 1u << 20);
	check("granted 0", dh_aeng_ring_frames(0), 0);

	// create: the out fields, and every cfg field
	mem m; dh_aeng *e = 0;
	d = desc(2, DH_AFMT_S16LE, 1000); d.latency_us = 5000; d.rate_hz = 7; d.period_frames = 9;
	check("create: offscreen ok", open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e), 0);
	check("create: granted ring", d.ring_frames, 1024);
	check("create: rate", d.rate_hz, DH_AENG_OFFSCREEN_RATE);
	check("create: period", d.period_frames, DH_AENG_OFFSCREEN_PERIOD);
	check("create: latency is the target", d.latency_us, 5000);
	finish(e, &m);
	dh_aeng_cfg ok = { DH_AENG_OFFSCREEN, 0, m.head, m.tail, m.data, 1024 * 4, 0, 0, 0 };
	mem_new(&m, 1024, 4); ok.head = m.head; ok.tail = m.tail; ok.data = m.data;
	struct { const char *name; dh_aeng_cfg c; } cs[] = {
		{ "create: bad sink", vary(ok, "sink", 2) },
		{ "create: unknown flag", vary(ok, "flags", 2) },
		{ "create: mute is device only", vary(ok, "flags", DH_AENG_MUTE) },
		{ "create: null head", vary(ok, "head", 0) },
		{ "create: null tail", vary(ok, "tail", 0) },
		{ "create: null data", vary(ok, "data", 0) },
		{ "create: data one byte short", vary(ok, "data_bytes", 1024 * 4 - 1) },
		{ "create: device without space callback", vary(ok, "sink", DH_AENG_DEVICE) },
	};
	for (size_t i = 0; i < sizeof cs / sizeof *cs; i++) { d = desc(2, DH_AFMT_S16LE, 1000); e = (dh_aeng *)1; check(cs[i].name, dh_aeng_create(&d, &cs[i].c, &e), DH_E_INVAL); check("create: out stays NULL", e == 0, 1); }
	d = desc(2, DH_AFMT_S16LE, 1000); d.latency_us = 100000; // 4800 frames do not fit 1024
	check("create: target larger than the ring", dh_aeng_create(&d, &ok, &e), DH_E_INVAL);
	d = desc(1, DH_AFMT_S16LE, 256); d.latency_us = 5334; // 256 frames at 48 kHz: exactly the ring
	check("create: target equal to the ring is accepted", dh_aeng_create(&d, &ok, &e), 0);
	if (e) { int f = 0; dh_aeng_close(e, on_flag, &f); wait_done(&f); }
	d = desc(1, DH_AFMT_S16LE, 256); d.latency_us = 5355; // 257 frames
	check("create: target one frame over the ring", dh_aeng_create(&d, &ok, &e), DH_E_INVAL);
	d = desc(2, DH_AFMT_S16LE, 1000); d.flags = 1; check("create: flags", dh_aeng_create(&d, &ok, &e), DH_E_INVAL);
	check("create: null arguments", dh_aeng_create(0, &ok, &e) + dh_aeng_create(&d, 0, &e) + dh_aeng_create(&d, &ok, 0), 3 * DH_E_INVAL);
	mem_free(&m);
}

// The tone: a value for (frame, channel) that differs in every bit position over a run, with the extremes included.
static int16_t tone16(uint64_t n, uint32_t c) { return n % 7 == 0 ? INT16_MIN : n % 7 == 1 ? INT16_MAX : (int16_t)(n * 2654435761u + c * 40503u); }
static float tonef(uint64_t n, uint32_t c) { return n % 5 == 0 ? 1.0f : n % 5 == 1 ? -1.0f : (float)(int16_t)(n * 40503u + c * 7u) / 32768.0f * 0.999f; }
static size_t put_frame(uint8_t *p, uint32_t fmt, uint64_t n, uint32_t ch) {
	for (uint32_t c = 0; c < ch; c++) {
		if (fmt == DH_AFMT_S16LE || fmt == DH_AFMT_S16BE) { uint16_t v = (uint16_t)tone16(n, c); if (fmt == DH_AFMT_S16BE) v = __builtin_bswap16(v); memcpy(p + 2 * c, &v, 2); }
		else { float f = tonef(n, c); uint32_t v; memcpy(&v, &f, 4); if (fmt == DH_AFMT_F32BE) v = __builtin_bswap32(v); memcpy(p + 4 * c, &v, 4); }
	}
	return ch * (fmt == DH_AFMT_S16LE || fmt == DH_AFMT_S16BE ? 2 : 4);
}
static float want16(uint64_t n, uint32_t c) { return (float)tone16(n, c) / 32768.0f; }

static uint32_t push_tone(mem *m, uint32_t fmt, uint32_t ch, uint64_t from, uint32_t n) {
	uint8_t buf[512 * 8]; uint32_t done = 0, total = 0;
	while (n) {
		uint32_t k = n < 512 ? n : 512;
		for (uint32_t i = 0; i < k; i++) put_frame(buf + (size_t)i * ch * (fmt <= DH_AFMT_S16LE || fmt == DH_AFMT_S16BE ? 2 : 4), fmt, from + i, ch);
		if (dh_ring_push(&m->prod, buf, k, &done)) break;
		total += done; from += done; n -= done;
		if (done < k) break;
	}
	return total;
}

static void t_convert(void) {
	static const uint32_t fmts[] = { DH_AFMT_S16LE, DH_AFMT_S16BE, DH_AFMT_F32LE, DH_AFMT_F32BE };
	static const char *names[] = { "S16LE", "S16BE", "F32LE", "F32BE" };
	for (int f = 0; f < 4; f++)
		for (uint32_t ch = 1; ch <= 2; ch++) {
			char name[96]; mem m; dh_aeng *e; float out[1000 * 2]; uint32_t took = 0, exact = 0, n = 1000;
			dh_audio_desc d = desc(ch, fmts[f], 1024);
			snprintf(name, sizeof name, "convert: %s %uch opens", names[f], ch);
			check(name, open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e), 0);
			push_tone(&m, fmts[f], ch, 0, n);
			check("convert: pull", dh_aeng_pull(e, out, n, &took), 0);
			for (uint32_t i = 0; i < n * ch; i++) {
				float w = f < 2 ? want16(i / ch, i % ch) : tonef(i / ch, i % ch), g = out[i];
				exact += memcmp(&w, &g, 4) == 0;
			}
			snprintf(name, sizeof name, "convert: %s %uch bit-exact samples (%u frames)", names[f], ch, n);
			check(name, exact, n * ch);
			check("convert: all frames taken", took, n);
			finish(e, &m);
		}
	// A hostile float is not a sample: NaN plays as 0, infinities and huge values are clamped.
	{
		mem m; dh_aeng *e; float out[8], in[8] = { NAN, INFINITY, -INFINITY, 1e30f, -1e30f, 1.0f, -0.0f, 0.5f }; uint32_t took, done;
		dh_audio_desc d = desc(1, DH_AFMT_F32LE, 256);
		open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
		dh_ring_push(&m.prod, in, 8, &done);
		dh_aeng_pull(e, out, 8, &took);
		float want[8] = { 0, 1, -1, 1, -1, 1, -0.0f, 0.5f }; uint32_t same = 0;
		for (int i = 0; i < 8; i++) same += memcmp(&want[i], &out[i], 4) == 0;
		check("convert: NaN, inf and huge floats", same, 8);
		finish(e, &m);
	}
	// The sink's channels: dh_aeng_run with 2 output channels plays a mono stream on both.
	{
		mem m; dh_aeng *e; float out[16]; uint32_t done; dh_audio_desc d = desc(1, DH_AFMT_S16LE, 256);
		open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
		int16_t s[4] = { 1, -2, 300, -32768 };
		dh_ring_push(&m.prod, s, 4, &done);
		check("convert: run took 4", dh_aeng_run(e, out, 4, 2, 0, 0, 0), 4);
		uint32_t same = 0;
		for (int i = 0; i < 4; i++) same += out[2 * i] == (float)s[i] / 32768.0f && out[2 * i + 1] == out[2 * i];
		check("convert: mono on two channels", same, 4);
		finish(e, &m);
	}
}

static void t_offscreen(void) {
	mem m; dh_aeng *e; float out[1024 * 2]; uint32_t took; dh_aeng_clock c;
	dh_audio_desc d = desc(2, DH_AFMT_S16LE, 1024);
	open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
	check("underrun: empty pull takes 0", dh_aeng_pull(e, out, 300, &took) + (int)took, 0);
	uint32_t zero = 0; for (int i = 0; i < 600; i++) zero += out[i] == 0.0f;
	check("underrun: silence", zero, 600);
	dh_aeng_clock_get(e, &c);
	check("underrun: sample time goes on", c.frames, 300);
	check("underrun: consumed stays", c.consumed, 0);
	check("underrun: counted once", c.underruns, 1);
	push_tone(&m, DH_AFMT_S16LE, 2, 0, 100);
	dh_aeng_pull(e, out, 300, &took);
	check("underrun: partial pull takes what there is", took, 100);
	uint32_t ok = 0; for (int i = 0; i < 100; i++) ok += out[2 * i] == want16(i, 0) && out[2 * i + 1] == want16(i, 1);
	check("underrun: the frames come first", ok, 100);
	zero = 0; for (int i = 200; i < 600; i++) zero += out[i] == 0.0f;
	check("underrun: then silence", zero, 400);
	dh_aeng_clock_get(e, &c);
	check("underrun: frames after partial", c.frames, 600);
	check("underrun: consumed", c.consumed, 100);
	check("underrun: counted twice", c.underruns, 2);
	push_tone(&m, DH_AFMT_S16LE, 2, 100, 300);
	dh_aeng_pull(e, out, 300, &took);
	dh_aeng_clock_get(e, &c);
	check("no underrun when the ring has enough", c.underruns, 2);
	check("exact pull takes all", took, 300);
	check("status ok", dh_aeng_status(e), 0);
	check("pull of 0 frames", dh_aeng_pull(e, out, 0, &took) + (int)took, 0);
	check("pull: null out", dh_aeng_pull(e, 0, 4, &took), DH_E_INVAL);
	finish(e, &m);
}

static void t_clock(void) {
	mem m; dh_aeng *e; float out[4800]; uint32_t took; dh_aeng_clock c;
	dh_audio_desc d = desc(1, DH_AFMT_S16LE, 256);
	open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
	dh_aeng_clock_get(e, &c);
	check("clock: starts at 0", c.ticks + c.frames + c.consumed + c.underruns, 0);
	check("clock: rate", c.rate_hz, 48000); check("clock: period", c.period_frames, 480); check("clock: latency", c.latency_frames, 0);
	check("clock: timebase", c.timebase_numer * 100 + c.timebase_denom, 101);
	dh_aeng_pull(e, out, 1, &took); dh_aeng_clock_get(e, &c);
	check("clock: 1 frame is 20833 ns", c.ticks, 20833);
	for (int i = 0; i < 10; i++) dh_aeng_pull(e, out, 4800, &took);
	dh_aeng_clock_get(e, &c);
	check("clock: 48001 frames", c.frames, 48001);
	check("clock: 48001 frames in ns", c.ticks, 1000000000ull + 20833);
	// the 32-bit halves
	dh_aeng_clock big = { .ticks = 0x123456789abcdef0ull, .frames = 0x1122334455667788ull, .consumed = 0x0000000100000002ull, .underruns = 7, .rate_hz = 44100,
		.period_frames = 512, .latency_frames = 100, .timebase_numer = 125, .timebase_denom = 3 };
	dh_audio_clock_t p; dh_aeng_clock_pack(&big, &p);
	check("pack: ticks", (uint64_t)p.ticks_hi << 32 | p.ticks_lo, (long long)big.ticks);
	check("pack: frames", (uint64_t)p.frames_hi << 32 | p.frames_lo, (long long)big.frames);
	check("pack: consumed", (uint64_t)p.consumed_hi << 32 | p.consumed_lo, (long long)big.consumed);
	check("pack: the rest", p.rate_hz + p.period_frames + p.latency_frames + p.timebase_numer + p.timebase_denom + p.underruns, 44100 + 512 + 100 + 125 + 3 + 7);
	finish(e, &m);
}

// A reader on another thread must never see ticks and frames of different moments.
typedef struct { dh_aeng *e; volatile int stop; long reads, torn; } race;
static void *reader(void *p) {
	race *r = p; dh_aeng_clock c;
	while (!r->stop) {
		dh_aeng_clock_get(r->e, &c);
		uint64_t want = c.frames / 48000 * 1000000000ull + c.frames % 48000 * 1000000000ull / 48000;
		r->torn += c.ticks != want || c.consumed != c.frames || c.underruns != 0;
		r->reads++;
	}
	return 0;
}
static void t_race(void) {
	mem m; dh_aeng *e; race r[2] = { 0 }; pthread_t th[2]; float out[64]; uint32_t took, done;
	dh_audio_desc d = desc(1, DH_AFMT_F32LE, 1u << 16);
	open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
	for (int i = 0; i < 2; i++) { r[i].e = e; pthread_create(&th[i], 0, reader, &r[i]); }
	float zeros[64] = { 0 };
	double end = now() + 1.0; uint64_t fed = 0;
	while (now() < end)
		for (int i = 0; i < 1000; i++) { // the ring is always full enough, so consumed == frames
			if (!dh_ring_push(&m.prod, zeros, 64, &done)) fed += done;
			dh_aeng_pull(e, out, 64, &took);
		}
	for (int i = 0; i < 2; i++) { r[i].stop = 1; pthread_join(th[i], 0); }
	check("clock race: the readers read", r[0].reads > 1000 && r[1].reads > 1000, 1);
	check("clock race: no torn snapshot", r[0].torn + r[1].torn, 0);
	(void)fed;
	finish(e, &m);
}


static void poke(uint32_t *w, uint32_t v) { __atomic_store_n(w, v, __ATOMIC_RELEASE); }
static int silent(const float *o, int n) { for (int i = 0; i < n; i++) if (o[i] != 0.0f) return 0; return 1; }
// The producer is hostile: each case breaks one rule of the ring, and the engine ends the stream with silence.
static void one_hostile(const char *name, uint32_t first_head, uint32_t bad_head) {
	char n[128]; mem m; dh_aeng *e; float out[512]; uint32_t took; dh_aeng_clock c;
	dh_audio_desc d = desc(1, DH_AFMT_S16LE, 256);
	open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
	memset(m.data, 0x55, 256 * 2);
	poke(m.head, first_head);
	snprintf(n, sizeof n, "hostile %s: a good index is played", name);
	dh_aeng_pull(e, out, 256, &took);
	check(n, took, first_head);
	dh_aeng_clock_get(e, &c);
	uint32_t live_underruns = c.underruns;
	poke(m.head, bad_head);
	for (int i = 0; i < 512; i++) out[i] = 1.0f;
	snprintf(n, sizeof n, "hostile %s: the bad index ends the stream", name);
	check(n, dh_aeng_pull(e, out, 200, &took), DH_E_DISCONNECTED);
	snprintf(n, sizeof n, "hostile %s: silence, nothing taken", name);
	check(n, silent(out, 200) && took == 0, 1);
	snprintf(n, sizeof n, "hostile %s: status", name);
	check(n, dh_aeng_status(e), DH_E_DISCONNECTED);
	poke(m.head, first_head + 100); // an honest value later does not revive it
	for (int i = 0; i < 512; i++) out[i] = 1.0f;
	dh_aeng_pull(e, out, 300, &took);
	snprintf(n, sizeof n, "hostile %s: for good", name);
	check(n, silent(out, 300) && took == 0, 1);
	dh_aeng_clock_get(e, &c);
	snprintf(n, sizeof n, "hostile %s: sample time goes on", name);
	check(n, c.frames, 756);
	snprintf(n, sizeof n, "hostile %s: a dead stream counts no underrun", name);
	check(n, c.underruns, live_underruns);
	snprintf(n, sizeof n, "hostile %s: consumed stays", name);
	check(n, c.consumed, first_head);
	finish(e, &m);
}
static void t_hostile(void) {
	one_hostile("more than a ring ahead", 10, 10 + 256 + 1);
	one_hostile("behind the consumer", 10, 5);
	one_hostile("huge jump", 10, 0x80000000u);
	one_hostile("all ones", 0, 0xffffffffu);
	one_hostile("wrap backwards", 10, 0xfffffff0u);
	// At full ring (256 ahead) the edge itself is honest.
	mem m; dh_aeng *e; float out[512]; uint32_t took; dh_audio_desc d = desc(1, DH_AFMT_S16LE, 256);
	open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
	poke(m.head, 256);
	check("hostile: a full ring is honest", dh_aeng_pull(e, out, 512, &took) + (int)took, 256);
	finish(e, &m);
}

// The indices run through 2^32. Both sides start just below it (as ring_test.c does: the product starts at 0, a test may start anywhere),
// with the engine's 64-bit counters at the same place, and every sample is checked across the wrap.
static void t_wrap(void) {
	for (uint32_t ring = 256; ring <= 1024; ring *= 4) {
		char name[96]; mem m; dh_aeng *e; float out[1024]; int16_t in[1024]; uint32_t took, done, start = 0u - 300;
		dh_audio_desc d = desc(1, DH_AFMT_S16LE, ring);
		open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e);
		poke(m.head, start); poke(m.tail, start);
		m.prod.own = m.prod.seen = start; e->ring.own = e->ring.seen = start;
		e->consumed = e->frames = start;
		uint64_t n = start, errs = 0; uint32_t step = 1;
		while (n < (1ull << 32) + 5 * ring) {
			uint32_t k = ring / 2 + (step++ * 40503u) % (ring / 2);
			for (uint32_t i = 0; i < k; i++) in[i] = tone16(n + i, 0);
			dh_ring_push(&m.prod, in, k, &done);
			if (done != k || dh_aeng_pull(e, out, k, &took) || took != k) { errs++; break; }
			for (uint32_t i = 0; i < k; i++) errs += out[i] != want16(n + i, 0);
			n += k;
		}
		snprintf(name, sizeof name, "wrap: ring %u, every sample right across 2^32", ring);
		check(name, errs, 0);
		check("wrap: the tail index passed 2^32", n > (1ull << 32) && *m.tail == (uint32_t)n, 1);
		dh_aeng_clock c; dh_aeng_clock_get(e, &c);
		check("wrap: consumed counts past 32 bits", c.consumed, (long long)n);
		check("wrap: frames too", c.frames, (long long)n);
		check("wrap: no underrun", c.underruns, 0);
		finish(e, &m);
	}
}

static uint32_t thread_count(void) {
	thread_act_array_t l; mach_msg_type_number_t n = 0;
	if (task_threads(mach_task_self(), &l, &n)) return 0;
	for (mach_msg_type_number_t i = 0; i < n; i++) mach_port_deallocate(mach_task_self(), l[i]);
	vm_deallocate(mach_task_self(), (vm_address_t)l, n * sizeof *l);
	return n;
}
// Ports that are alive: a dead name is what a port leaves behind when its other end went (plain pthreads do it, boundedly), not a leak.
static uint32_t port_count(void) {
	mach_port_name_array_t names; mach_msg_type_number_t nn = 0, nt = 0; mach_port_type_array_t types; uint32_t live = 0;
	if (mach_port_names(mach_task_self(), &names, &nn, &types, &nt)) return 0;
	for (mach_msg_type_number_t i = 0; i < nn && i < nt; i++) live += !(types[i] & MACH_PORT_TYPE_DEAD_NAME);
	vm_deallocate(mach_task_self(), (vm_address_t)names, nn * sizeof *names); vm_deallocate(mach_task_self(), (vm_address_t)types, nt * sizeof *types);
	return live;
}
static size_t heap_blocks(void) { malloc_statistics_t st; malloc_zone_statistics(0, &st); return st.blocks_in_use; }
// A snapshot of what a leak would grow, taken when the threads the engine ended have gone (the count is the same three times over 60 ms).
typedef struct { uint32_t threads, ports; size_t heap; } snap;
static snap take(void) {
	uint32_t a = 0, b = 1, c = 2;
	for (int k = 0; k < 300 && !(a == b && b == c); k++) { a = b; b = c; c = thread_count(); usleep(20000); }
	return (snap){ c, port_count(), heap_blocks() };
}
// What it takes to see a leak: NB equal batches of rounds, the growth of each, and the MEDIAN of those. CoreAudio drifts by a few threads or
// ports in a batch, and sometimes frees a lump of heap, so one batch proves nothing; a leak of one thread, port or block per round is the
// size of the batch in every one of them. DH_TEST_LEAK=thread|port|heap plants that leak (the red proof).
#define NB 7
typedef struct { long t[NB], p[NB], h[NB]; } deltas;
static void delta(deltas *d, int i, snap a, snap b) { d->t[i] = (long)b.threads - (long)a.threads; d->p[i] = (long)b.ports - (long)a.ports; d->h[i] = (long)b.heap - (long)a.heap; }
static long med(const long *v) { long w[NB]; memcpy(w, v, sizeof w); for (int i = 1; i < NB; i++) for (int j = i; j > 0 && w[j] < w[j - 1]; j--) { long x = w[j]; w[j] = w[j - 1]; w[j - 1] = x; } return w[NB / 2]; }
#if defined(__has_feature) && __has_feature(address_sanitizer)
#define SAN_NAME "ASan"
#elif defined(__has_feature) && __has_feature(thread_sanitizer)
#define SAN_NAME "TSan"
#endif
#define GROWTH_MAX 4
static const char *leak_mode;
static void *sleeper(void *p) { (void)p; sleep(30); return 0; }
static void leak_one(void) {
	mach_port_t p;
	pthread_t t;
	if (!leak_mode) return;
	if (!strcmp(leak_mode, "port")) mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &p);
	else if (!strcmp(leak_mode, "heap")) { void *volatile keep = malloc(24); (void)keep; }
	else if (!strcmp(leak_mode, "thread") && !pthread_create(&t, 0, sleeper, 0)) pthread_detach(t);
}
static void growth(const char *what, const deltas *d, int heap) {
	char n[96];
	snprintf(n, sizeof n, "%s: median thread growth over %d batches is at most %d", what, NB, GROWTH_MAX); check(n, med(d->t) <= GROWTH_MAX, 1);
	snprintf(n, sizeof n, "%s: median live-port growth over %d batches is at most %d", what, NB, GROWTH_MAX); check(n, med(d->p) <= GROWTH_MAX, 1);
#ifdef SAN_NAME
	(void)heap;
	printf("n/a  %s: heap blocks: the %s allocator's counts say nothing about leaks; the other builds check it\n", what, SAN_NAME);
#else
	if (!heap) printf("n/a  %s: heap blocks: compared with a bare AudioUnit loop instead\n", what);
	else { snprintf(n, sizeof n, "%s: median heap growth over %d batches is at most %d", what, NB, GROWTH_MAX); check(n, med(d->h) <= GROWTH_MAX, 1); }
#endif
}
typedef struct { int rounds, errs; double worst; } lifer;
static void *life_main(void *p) {
	lifer *l = p;
	for (int i = 0; i < l->rounds; i++) {
		mem m; dh_aeng *e; float out[64]; uint32_t took; int flag = 0;
		leak_one();
		dh_audio_desc d = desc(1 + i % 2, DH_AFMT_S16LE + i % 4, 256 << (i % 3));
		if (open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e)) { l->errs++; return 0; }
		push_tone(&m, d.format, d.channels, 0, 40);
		dh_aeng_pull(e, out, 32, &took);
		double t0 = now();
		l->errs += dh_aeng_close(e, on_flag, &flag) != 0;
		double dt = now() - t0;
		if (dt > l->worst) l->worst = dt;
		for (int k = 0; k < 5000 && !__atomic_load_n(&flag, __ATOMIC_SEQ_CST); k++) usleep(200);
		l->errs += !flag;
		mem_free(&m);
	}
	return 0;
}
static void own_rounds(const char *what, int dev, int n);
static void promise_rounds(const char *what, int dev);
static void t_life(void) {
	lifer l = { 50, 0, 0 }, all = { 0, 0, 0 }; pthread_t th[4]; lifer ls[4]; deltas d;
	leak_mode = getenv("DH_TEST_LEAK");
	life_main(&l); // warm up: first-use allocations are not leaks
	for (int i = 0; i < NB; i++) {
		snap a = take();
		l = (lifer){ 30, 0, 0 };
		life_main(&l);
		all.errs += l.errs; if (l.worst > all.worst) all.worst = l.worst;
		delta(&d, i, a, take());
	}
	check("life: 210 create/close rounds on the main thread", all.errs, 0);
	check("life: close returns at once", all.worst < 0.05, 1);
	for (int i = 0; i < 4; i++) { ls[i] = (lifer){ 40, 0, 0 }; pthread_create(&th[i], 0, life_main, &ls[i]); }
	int errs = 0; double worst = 0;
	for (int i = 0; i < 4; i++) { pthread_join(th[i], 0); errs += ls[i].errs; if (ls[i].worst > worst) worst = ls[i].worst; }
	check("life: 160 rounds on 4 threads", errs, 0);
	check("life: close returns at once on 4 threads", worst < 0.05, 1);
	growth("life", &d, 1);
	own_rounds("life", 0, 40);
	promise_rounds("life", 0);
}

// The device sink's block logic, driven without a device: start-of-block stamps, as the render callback gets them.
typedef struct { mem m; dh_aeng *e; uint64_t pushed; } rig;
static void rig_open(rig *r, uint32_t ring) {
	dh_audio_desc d = desc(1, DH_AFMT_S16LE, ring);
	open_eng(&r->m, &d, DH_AENG_OFFSCREEN, 0, &r->e);
	r->pushed = 0;
}
static void rig_push(rig *r, uint32_t n) { // frame number k carries the value k, so an output sample names its ring frame
	int16_t v[4096]; uint32_t done;
	for (uint32_t i = 0; i < n; i++) v[i] = (int16_t)(r->pushed + i);
	dh_ring_push(&r->m.prod, v, n, &done);
	r->pushed += done;
}
// One block. Fills *c with the snapshot it published, counts wrong samples in *wrong, and notes in track_at the device frame at which ring
// frame track_w came out (when it does).
static int64_t track_w = -1, track_at = -1;
static uint32_t rig_block(rig *r, uint32_t n, uint64_t ticks, double st, int valid, dh_aeng_clock *c, long *wrong) {
	float out[4096]; uint32_t got = dh_aeng_dev_block(r->e, out, n, 1, ticks, st, valid);
	dh_aeng_clock_get(r->e, c);
	for (uint32_t i = 0; i < n; i++) {
		if (i < got) { *wrong += out[i] != (float)(int16_t)(c->consumed + i) / 32768.0f; if ((int64_t)(c->consumed + i) == track_w) track_at = (int64_t)(c->frames + i); }
		else *wrong += out[i] != 0.0f;
	}
	return got;
}
static void t_devblock(void) {
	rig r; dh_aeng_clock c; long wrong = 0; uint32_t got;
	rig_open(&r, 1024);
	// full blocks: each snapshot is the block's start, so its consumed names the first frame of the block
	rig_push(&r, 600);
	got = rig_block(&r, 128, 1000, 0, 1, &c, &wrong);
	check("devblock: first block starts at frame 0", c.frames + c.consumed, 0);
	check("devblock: took a full block", got, 128);
	check("devblock: ticks are the callback's", c.ticks, 1000);
	rig_block(&r, 128, 2000, 128, 1, &c, &wrong);
	check("devblock: second block starts at 128", c.frames, 128);
	check("devblock: consumed is the count before the pull", c.consumed, 128);
	// no underrun so far: ring frame W plays at W + (frames - consumed); frame 500 is still in the ring
	uint64_t predicted = 500 + (c.frames - c.consumed);
	track_w = 500; track_at = -1;
	rig_block(&r, 128, 3000, 256, 1, &c, &wrong);
	rig_block(&r, 128, 4000, 384, 1, &c, &wrong);
	check("devblock: ring frame 500 plays where predicted", track_at, (long long)predicted);
	// partial block: 88 frames left, 128 asked
	rig_block(&r, 128, 5000, 512, 1, &c, &wrong);
	check("devblock: partial block starts where the last ended", c.frames, 512);
	check("devblock: partial block consumed before", c.consumed, 512);
	check("devblock: a short block is one underrun", c.underruns, 1);
	rig_block(&r, 128, 6000, 640, 1, &c, &wrong); // empty: 40 frames of silence came before it
	check("devblock: after the partial block frames - consumed is its silence", c.frames - c.consumed, 40);
	check("devblock: the empty block counts too", c.underruns, 2);
	rig_push(&r, 400); // ring frames 600..999
	rig_block(&r, 128, 7000, 768, 1, &c, &wrong);
	check("devblock: the block after silence starts at frame 768", c.frames, 768);
	check("devblock: its consumed is 600", c.consumed, 600);
	check("devblock: invariant consumed <= frames", c.consumed <= c.frames, 1);
	rig_push(&r, 400); // ring frames 1000..1399, so that the blocks below stay full
	predicted = 900 + (c.frames - c.consumed); // frame 900 follows 300 frames later: device frame 768 + 300
	track_w = 900; track_at = -1;
	for (int i = 0; i < 3; i++) rig_block(&r, 128, 8000 + i, 896 + 128 * i, 1, &c, &wrong);
	check("devblock: prediction after silence", track_at, (long long)predicted);
	// a gap in the output unit's sample time is device time that passed: frames jumps, consumed does not
	uint64_t k = c.consumed, f = c.frames;
	rig_block(&r, 128, 9000, 1280 + 1000, 1, &c, &wrong);
	check("devblock: a gap adds its frames", c.frames, (long long)f + 128 + 1000);
	check("devblock: a gap consumes nothing", c.consumed, (long long)k + 128); // the start of the block after the last one
	// a restart, as when the default device changes: the sample time goes back. frames does not.
	uint64_t before = c.frames;
	rig_block(&r, 128, 10000, 10, 1, &c, &wrong);
	check("devblock: a restart does not go back", c.frames, (long long)before + 128);
	rig_block(&r, 128, 11000, 10 + 128, 1, &c, &wrong);
	check("devblock: and continues from there", c.frames, (long long)before + 256);
	before = c.frames;
	rig_block(&r, 128, 12000, 5e9, 1, &c, &wrong); // a jump over a second is a restart too
	check("devblock: a huge jump adds no giant gap", c.frames, (long long)before + 128);
	before = c.frames;
	rig_block(&r, 128, 13000, 0, 0, &c, &wrong);
	check("devblock: no sample time, no gap", c.frames, (long long)before + 128);
	check("devblock: invariant at the end", c.consumed <= c.frames, 1);
	check("devblock: every sample right", wrong, 0);
	finish(r.e, &r.m);
	// the edges of the gap rule, on a fresh engine (48000 Hz): 1 frame is a gap, half a frame is not, a second is, a second and a frame is not
	rig_open(&r, 1024);
	uint64_t own = 0; double end = 0;
	struct { const char *name; double gap; uint64_t added; } gaps[] = {
		{ "none", 0, 0 }, { "half a frame", 0.5, 0 }, { "1 frame", 1, 1 }, { "1 second", 48000, 48000 }, { "1 second and a frame", 48001, 0 }, { "2000 frames", 2000, 2000 } };
	for (size_t i = 0; i < sizeof gaps / sizeof *gaps; i++) {
		char n[96]; rig_block(&r, 128, 100 + i, end + gaps[i].gap, 1, &c, &wrong);
		snprintf(n, sizeof n, "devblock: gap %s adds %llu", gaps[i].name, (unsigned long long)gaps[i].added);
		check(n, c.frames, (long long)(own + gaps[i].added));
		own = c.frames + 128; end = end + gaps[i].gap + 128;
	}
	// an invalid sample time forgets the last one: the next valid one is a first block, whatever its distance
	rig_block(&r, 128, 200, 0, 0, &c, &wrong); own = c.frames + 128;
	rig_block(&r, 128, 201, end + 128 + 1000, 1, &c, &wrong); // 1000 frames past the last valid block: a gap, if it were remembered
	check("devblock: after an invalid sample time there is no gap", c.frames, (long long)own);
	finish(r.e, &r.m);
	// mute: the ring is consumed and the clock goes on, the output is zero
	rig_open(&r, 1024); r.e->flags |= DH_AENG_MUTE; rig_push(&r, 300);
	{ float out[128]; uint32_t sum = 0; got = dh_aeng_dev_block(r.e, out, 128, 1, 7, 0, 1); dh_aeng_clock_get(r.e, &c);
	  for (int i = 0; i < 128; i++) sum += out[i] != 0.0f;
	  check("devblock: mute plays silence", sum, 0); check("devblock: mute still consumes", got, 128); check("devblock: mute still counts", c.consumed, 0); }
	dh_aeng_dev_block(r.e, (float[128]){ 0 }, 128, 1, 8, 128, 1); dh_aeng_clock_get(r.e, &c);
	check("devblock: mute advances the ring", c.consumed, 128);
	finish(r.e, &r.m);
}

// M3: the ring must hold more than a device period. The writer adds whole blocks whenever they fit; the device takes a period.
static uint64_t steady_underruns(uint32_t block, uint32_t period, uint32_t ring_req) {
	rig r; dh_aeng_clock c; uint32_t done; static int16_t blk[2048];
	static float out[4096];
	rig_open(&r, ring_req);
	uint64_t u0 = 0;
	for (int cb = 0; cb < 300; cb++) {
		uint32_t avail; // the writer always fills the ring with whole blocks
		for (;;) {
			if (dh_ring_avail(&r.m.prod, &avail) || avail < block) break;
			dh_ring_push(&r.m.prod, blk, block, &done);
		}
		dh_aeng_dev_block(r.e, out, period, 1, 0, cb * (double)period, 1);
		dh_aeng_clock_get(r.e, &c);
		if (cb == 3) u0 = c.underruns; // the first callbacks may find the ring still filling
	}
	uint64_t u = c.underruns - u0;
	finish(r.e, &r.m);
	return u;
}
static void t_period(void) {
	static const uint32_t blocks[] = { 128, 512, 2048 }, periods[] = { 480, 512, 4096 };
	for (int b = 0; b < 3; b++) for (int p = 0; p < 3; p++) {
		char name[128]; uint32_t B = blocks[b], P = periods[p], ring = dh_aeng_ring_for(B, P);
		snprintf(name, sizeof name, "period: block %u, period %u, ring %u: no underrun", B, P, ring);
		check(name, steady_underruns(B, P, ring), 0);
		if (2 * B < P) { // the old rule, two blocks, is broken exactly here
			snprintf(name, sizeof name, "period: block %u, period %u, ring 2 blocks: underruns", B, P);
			check(name, steady_underruns(B, P, 2 * B) > 0, 1);
		}
	}
	check("period: ring_for is max(2 block, 2 period + block)", dh_aeng_ring_for(128, 512) * 1000000ull + dh_aeng_ring_for(2048, 480), 1152 * 1000000ull + 4096);
}

// The device sink. Only digital silence ever reaches it: zero frames, and DH_AENG_MUTE on top in all but one case (zeros alone).
static int wakes;
#define WAKES __atomic_load_n(&wakes, __ATOMIC_SEQ_CST)
// The space callback, in three kinds: counting; slow once (a 0.5 s stall, then the calls that come at once are counted); slow always.
static dh_aeng *g_eng; static uint64_t seen_first, seen_last; static uint32_t seen_underruns;
static uint64_t cons_last, cons_max;
static int space_kind, in_space, space_calls, burst; static double stall_end;
static void on_space_kind(void *ctx) {
	(void)ctx;
	int n = __atomic_add_fetch(&space_calls, 1, __ATOMIC_SEQ_CST);
	__atomic_add_fetch(&wakes, 1, __ATOMIC_SEQ_CST);
	if (space_kind == 1 && n == 1) { usleep(500000); stall_end = now(); } // stall_end: the worker is the only thread that touches it
	else if (space_kind == 1 && now() - stall_end < 0.005) __atomic_add_fetch(&burst, 1, __ATOMIC_SEQ_CST);
	else if (space_kind == 3) { // the clock as a channel would copy it to the guest
		dh_aeng *g = __atomic_load_n(&g_eng, __ATOMIC_SEQ_CST); dh_aeng_clock c;
		if (g && !dh_aeng_clock_get(g, &c)) { if (!__atomic_load_n(&seen_first, __ATOMIC_SEQ_CST)) __atomic_store_n(&seen_first, c.frames + 1, __ATOMIC_SEQ_CST); __atomic_store_n(&seen_last, c.frames + 1, __ATOMIC_SEQ_CST); __atomic_store_n(&seen_underruns, c.underruns, __ATOMIC_SEQ_CST); }
	} else if (space_kind == 4) { // the clock the worker sees: the ring count at the start of the block
		dh_aeng *g = __atomic_load_n(&g_eng, __ATOMIC_SEQ_CST); dh_aeng_clock c;
		if (g && !dh_aeng_clock_get(g, &c)) { __atomic_store_n(&cons_last, c.consumed, __ATOMIC_SEQ_CST); if (c.consumed > __atomic_load_n(&cons_max, __ATOMIC_SEQ_CST)) __atomic_store_n(&cons_max, c.consumed, __ATOMIC_SEQ_CST); }
	} else if (space_kind == 2) { __atomic_store_n(&in_space, 1, __ATOMIC_SEQ_CST); usleep(150000); __atomic_store_n(&in_space, 0, __ATOMIC_SEQ_CST); }
}
static uint32_t top_up(mem *m, uint32_t n) { // zeros until the ring is full
	static uint8_t zeros[4096 * 8]; uint32_t done = 1, total = 0;
	while (done && total < n) { if (dh_ring_push(&m->prod, zeros, 4096, &done)) break; total += done; }
	return total;
}
static int32_t open_dev(mem *m, dh_audio_desc *d, uint32_t flags, dh_aeng **e) {
	uint32_t granted, fb = d->channels * (d->format == DH_AFMT_S16LE || d->format == DH_AFMT_S16BE ? 2 : 4);
	dh_aeng_cfg cfg = { .sink = DH_AENG_DEVICE, .flags = flags, .space = on_space_kind, .block_frames = 64 };
	int32_t r;
	if (d->ring_frames < DEV_RING) d->ring_frames = DEV_RING; // the ring must hold a device period and a block, whatever this host's period is
	granted = dh_aeng_ring_frames(d->ring_frames);
	cfg.data_bytes = (uint64_t)granted * fb;
	mem_new(m, granted, fb); cfg.head = m->head; cfg.tail = m->tail; cfg.data = m->data;
	memset(m->data, 0, (size_t)granted * fb);
	if ((r = dh_aeng_create(d, &cfg, e)) == DH_OK) dh_ring_init(&m->prod, DH_RING_PRODUCER, m->head, m->tail, m->data, granted, fb);
	return r;
}
// The engine's own allocations, counted by the test build: after every close the balance of heap blocks, semaphores, threads and audio units
// is exactly what it was before the create, so a block left behind per start (or per ten starts) shows, which the process-wide heap count
// (CoreAudio's own growth hides a small leak in it) cannot do. DH_TEST_PLANT=kind:every (1 block, 2 semaphore, 3 thread, 4 unit) makes destroy skip that release.
static void own_rounds(const char *what, int dev, int n) {
	const char *pl = getenv("DH_TEST_PLANT");
	int kind = 0, every = 0, badr = 0, live_ok = 1;
	char nm[120];
	if (pl && sscanf(pl, "%d:%d", &kind, &every) == 2) { atomic_store(&dh_aeng_plant_kind, kind); atomic_store(&dh_aeng_plant_every, every); }
	for (int i = 0; i < n; i++) {
		long a[DH_AENG_LIVE_N], b[DH_AENG_LIVE_N];
		mem m; dh_aeng *e; int f = 0; dh_audio_desc d = desc(1 + i % 2, DH_AFMT_S16LE + i % 4, 1024);
		for (int k = 0; k < DH_AENG_LIVE_N; k++) a[k] = atomic_load(&dh_aeng_live[k]);
		if (dev ? open_dev(&m, &d, DH_AENG_MUTE, &e) : open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e)) { check("own: create", 1, 0); return; }
		for (int k = 0; k < DH_AENG_LIVE_N; k++) b[k] = atomic_load(&dh_aeng_live[k]) - a[k];
		// alive: the engine holds a block, and on a device a semaphore, its worker and a unit
		live_ok &= b[DH_AENG_LIVE_BLOCK] >= 1 && b[DH_AENG_LIVE_SEM] == dev && b[DH_AENG_LIVE_THREAD] == dev && b[DH_AENG_LIVE_UNIT] == dev;
		if (dev) { top_up(&m, 1024); usleep(15000); } else { uint32_t took; float out[64]; push_tone(&m, d.format, d.channels, 0, 40); dh_aeng_pull(e, out, 32, &took); }
		dh_aeng_close(e, on_flag, &f); wait_done(&f);
		int off = !f;
		for (int k = 0; k < DH_AENG_LIVE_N; k++) off |= atomic_load(&dh_aeng_live[k]) != a[k];
		badr += off;
		mem_free(&m);
	}
	atomic_store(&dh_aeng_plant_every, 0); atomic_store(&dh_aeng_planted, 0);
	snprintf(nm, sizeof nm, "%s: the counted blocks, semaphores, threads and units are live while the engine runs", what); check(nm, live_ok, 1);
	snprintf(nm, sizeof nm, "%s: own balance of blocks, semaphores, threads and units is exactly 0 after each of %d closes", what, n); check(nm, badr, 0);
}
// The promise: once the ring has run empty, the clock that the worker sees (the space callback's read, on a device; the read after the
// last pull, offscreen) shows consumed equal to the frames written, and never more. 1, period-1, period+1 and 4 periods of frames.
static void promise_rounds(const char *what, int dev) {
	uint32_t rate = 0, period = 512; char nm[140];
	if (dev) dh_aeng_device_info(&rate, &period);
	uint32_t sizes[4] = { 1, period - 1, period + 1, 4 * period };
	for (int i = 0; i < 4; i++) {
		uint32_t N = sizes[i]; mem m; dh_aeng *e; int f = 0; dh_aeng_clock c; uint64_t mx = 0, last = 0; double t0, reached = -1;
		dh_audio_desc d = desc(2, DH_AFMT_F32LE, DEV_RING);
		if (dev) { space_kind = 4; __atomic_store_n(&cons_last, 0, __ATOMIC_SEQ_CST); __atomic_store_n(&cons_max, 0, __ATOMIC_SEQ_CST); }
		if (dev ? open_dev(&m, &d, DH_AENG_MUTE, &e) : open_eng(&m, &d, DH_AENG_OFFSCREEN, 0, &e)) { check("promise: create", 1, 0); space_kind = 0; return; }
		__atomic_store_n(&g_eng, e, __ATOMIC_SEQ_CST);
		t0 = now();
		push_tone(&m, d.format, d.channels, 0, N);
		if (dev) {
			while (now() - t0 < 1.0 + N / (double)rate) {
				if (!dh_aeng_clock_get(e, &c) && c.consumed > mx) mx = c.consumed;
				last = __atomic_load_n(&cons_last, __ATOMIC_SEQ_CST);
				if (last == N && reached < 0) { reached = now() - t0; break; }
				usleep(500);
			}
			usleep(100000); // ring empty: nothing may move it on
			last = __atomic_load_n(&cons_last, __ATOMIC_SEQ_CST);
			if (__atomic_load_n(&cons_max, __ATOMIC_SEQ_CST) > mx) mx = __atomic_load_n(&cons_max, __ATOMIC_SEQ_CST);
			if (!dh_aeng_clock_get(e, &c) && c.consumed > mx) mx = c.consumed;
		} else {
			float out[512 * 2]; uint32_t took;
			for (int k = 0; k < 8; k++) { dh_aeng_pull(e, out, 512, &took); if (!dh_aeng_clock_get(e, &c)) { if (c.consumed > mx) mx = c.consumed; last = c.consumed; } }
		}
		__atomic_store_n(&g_eng, NULL, __ATOMIC_SEQ_CST); space_kind = 0;
		snprintf(nm, sizeof nm, "%s: after %u frames the clock the worker sees reaches exactly the frames written", what, N); check(nm, last == N, 1);
		snprintf(nm, sizeof nm, "%s: after %u frames the clock never passes them", what, N); check(nm, mx <= N, 1);
		if (dev) { snprintf(nm, sizeof nm, "%s: after %u frames it gets there within two periods after the drain", what, N); check(nm, reached >= 0 && reached < (N / (double)rate) + 2.0 * period / rate + 0.05, 1); }
		dh_aeng_close(e, on_flag, &f); wait_done(&f); mem_free(&m);
	}
}
static void play(mem *m, dh_aeng *e, double secs, dh_aeng_clock *c1, dh_aeng_clock *c2, double *w) {
	double t0 = now(), t1 = t0;
	top_up(m, 1u << 20);
	usleep(100000); // let the unit run up before the first sample of the clock
	t0 = now(); dh_aeng_clock_get(e, c1);
	while ((t1 = now()) - t0 < secs) { top_up(m, 1u << 20); usleep(2000); }
	dh_aeng_clock_get(e, c2);
	*w = now() - t0;
	(void)t1;
}
// The latency the device reports, read here independently of the engine: device plus stream latency of the default output.
static int ref_latency(uint32_t *out) {
	AudioObjectPropertyAddress a = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain };
	AudioDeviceID dev = 0; AudioStreamID st[8]; UInt32 sz = sizeof dev, lat = 0, slat = 0;
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, 0, &sz, &dev)) return 0;
	a.mSelector = kAudioDevicePropertyLatency; a.mScope = kAudioObjectPropertyScopeOutput; sz = sizeof lat;
	if (AudioObjectGetPropertyData(dev, &a, 0, 0, &sz, &lat)) return 0;
	a.mSelector = kAudioDevicePropertyStreams; sz = sizeof st;
	if (!AudioObjectGetPropertyData(dev, &a, 0, 0, &sz, st) && sz >= sizeof st[0]) {
		a.mSelector = kAudioStreamPropertyLatency; a.mScope = kAudioObjectPropertyScopeGlobal; sz = sizeof slat;
		if (AudioObjectGetPropertyData(st[0], &a, 0, 0, &sz, &slat)) slat = 0;
	}
	*out = lat + slat;
	return 1;
}
static int done_calls, in_space_at_done, calls_at_done; static uint32_t tail_at_done; static const uint32_t *watch_tail;
static void on_done_watch(void *ctx) {
	(void)ctx;
	in_space_at_done = __atomic_load_n(&in_space, __ATOMIC_SEQ_CST); calls_at_done = __atomic_load_n(&space_calls, __ATOMIC_SEQ_CST);
	tail_at_done = __atomic_load_n(watch_tail, __ATOMIC_SEQ_CST);
	__atomic_add_fetch(&done_calls, 1, __ATOMIC_SEQ_CST);
}
// What a bare AudioUnit costs in heap blocks per round, with none of this code: the yardstick for "the unit is disposed".
static OSStatus silent_render(void *ref, AudioUnitRenderActionFlags *f, const AudioTimeStamp *t, UInt32 b, UInt32 n, AudioBufferList *io) {
	(void)ref; (void)t; (void)b; (void)n;
	for (UInt32 i = 0; i < io->mNumberBuffers; i++) if (io->mBuffers[i].mData) memset(io->mBuffers[i].mData, 0, io->mBuffers[i].mDataByteSize);
	*f |= kAudioUnitRenderAction_OutputIsSilence;
	return noErr;
}
static void bare_rounds(int n) {
	AudioComponentDescription cd = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioStreamBasicDescription f = { 48000, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked, 8, 1, 8, 2, 32, 0 };
	AURenderCallbackStruct cb = { silent_render, 0 };
	for (int i = 0; i < n; i++) {
		AudioComponentInstance au;
		if (AudioComponentInstanceNew(AudioComponentFindNext(NULL, &cd), &au)) return;
		AudioUnitSetProperty(au, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &f, sizeof f);
		AudioUnitSetProperty(au, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof cb);
		AudioUnitInitialize(au); AudioOutputUnitStart(au); usleep(15000); AudioOutputUnitStop(au); AudioUnitUninitialize(au); AudioComponentInstanceDispose(au);
	}
}
// Test hooks of the engine: pause the worker before its drain until close has set stop; delay after each step of destroy.
static int hook_armed, hook_in, order_delay, hook_stall_ms;
static void test_hook(dh_aeng *e, int point) {
	if (point == DH_AENG_HOOK_BEFORE_DRAIN && __atomic_load_n(&hook_stall_ms, __ATOMIC_SEQ_CST)) usleep(__atomic_exchange_n(&hook_stall_ms, 0, __ATOMIC_SEQ_CST) * 1000); // let signals pile up
	else if (point == DH_AENG_HOOK_BEFORE_DRAIN && __atomic_exchange_n(&hook_armed, 0, __ATOMIC_SEQ_CST)) {
		__atomic_store_n(&hook_in, 1, __ATOMIC_SEQ_CST);
		for (int k = 0; k < 2000 && !atomic_load(&e->stop); k++) usleep(1000);
		usleep(50000); // close() signals right after it sets stop: by now the signal is there for the drain to find
	} else if (point != DH_AENG_HOOK_BEFORE_DRAIN && __atomic_load_n(&order_delay, __ATOMIC_SEQ_CST)) usleep(30000);
}
static uint32_t fake_rate, fake_period;
static int32_t fake_probe(uint32_t *rate, uint32_t *period, uint32_t *latency) { *rate = fake_rate; *period = fake_period; *latency = 0; return 0; }
static void dev_rounds(int n) {
	for (int i = 0; i < n; i++) {
		mem m2; dh_aeng *e2; int f = 0; dh_audio_desc d2 = desc(1 + i % 2, DH_AFMT_S16LE + i % 4, 1024);
		leak_one();
		if (open_dev(&m2, &d2, i == 5 ? 0 : DH_AENG_MUTE, &e2)) { check("device: repeated create", 1, 0); break; }
		top_up(&m2, 1024); usleep(15000);
		dh_aeng_close(e2, on_flag, &f); wait_done(&f); mem_free(&m2);
		if (!f) check("device: repeated close completes", f, 1);
	}
}
static void t_device(void) {
	mem m; dh_aeng *e; dh_aeng_clock c1, c2; double w; int32_t r;
	leak_mode = getenv("DH_TEST_LEAK");
	if (!dh_aeng_have_device()) { skip("device (all cases)", "no default output device on this host; nothing was tested"); return; }
	dh_audio_desc d = desc(2, DH_AFMT_F32LE, 1u << 16); d.latency_us = 20000;
	own_rounds("device", 1, 30);
	promise_rounds("device", 1);
	dev_rounds(5); // warm up, so first-use threads and ports of CoreAudio are in the baseline
	__atomic_store_n(&wakes, 0, __ATOMIC_SEQ_CST);
	r = open_dev(&m, &d, DH_AENG_MUTE, &e);
	check("device: create", r, 0);
	if (r) return;
	check("device: rate in range", d.rate_hz >= 8000 && d.rate_hz <= 384000, 1);
	check("device: period", d.period_frames > 0, 1);
	{ uint32_t ir = 0, ip = 0; check("device: info before create", dh_aeng_device_info(&ir, &ip) == 0 && ir == d.rate_hz && ip == d.period_frames, 1); }
	check("device: granted ring", d.ring_frames, 1u << 16);
	dh_aeng_clock_get(e, &c1);
	uint32_t ref = 0;
	check("device: reference latency read", ref_latency(&ref), 1);
	check("device: latency_frames is device plus stream latency", c1.latency_frames, ref);
	check("device: latency_us is the target plus that latency", llabs((long long)d.latency_us - (20000 + (long long)ref * 1000000 / d.rate_hz)) <= 1, 1);
	play(&m, e, 1.0, &c1, &c2, &w);
	double frames = (double)(c2.frames - c1.frames), ns = (double)(c2.ticks - c1.ticks) * c2.timebase_numer / c2.timebase_denom;
	check("device: the callback runs", c2.frames > c1.frames, 1);
	check("device: the worker was woken", WAKES > 0, 1);
	printf("     measured: %.0f frames in %.3f s = %.1f Hz (nominal %u), ticks span %.3f s\n", frames, w, frames / w, c2.rate_hz, ns / 1e9);
	check("device: clock rate within 5% of nominal", fabs(frames / w / c2.rate_hz - 1.0) < 0.05, 1);
	check("device: ticks and frames agree within 5%", fabs(ns / 1e9 / (frames / c2.rate_hz) - 1.0) < 0.05, 1);
	check("device: consumed follows frames", c2.consumed > c1.consumed && c2.consumed <= c2.frames, 1);
	check("device: no underrun while fed", c2.underruns, c1.underruns);
	check("device: status", dh_aeng_status(e), 0);
	check("device: reported rate", c2.rate_hz, d.rate_hz);
	// ticks is the callback's output time stamp, so it lies ahead of the moment the callback runs, and so of a read that follows it
	int ahead = 0;
	for (int i = 0; i < 400; i++) { dh_aeng_clock_get(e, &c2); top_up(&m, 1u << 20); ahead += (int64_t)c2.ticks - (int64_t)mach_absolute_time() > 0; usleep(1000); }
	check("device: ticks is the output time stamp, ahead of the callback", ahead > 0, 1);
	__atomic_store_n(&closed, 0, __ATOMIC_SEQ_CST); double tc = now();
	check("device: close during playback", dh_aeng_close(e, on_done, 0), 0);
	double dt = now() - tc;
	check("device: close does not block", dt < 0.05, 1);
	wait_done(&closed);
	check("device: completion callback ran", __atomic_load_n(&closed, __ATOMIC_SEQ_CST), 1);
	mem_free(&m);
	// the ring must hold the period plus a block: the edge is exact
	{
		uint32_t R, P; int f = 0;
		dh_aeng_device_info(&R, &P);
		dh_aeng_cfg cfg = { .sink = DH_AENG_DEVICE, .flags = DH_AENG_MUTE, .space = on_space_kind, .block_frames = DEV_RING - P };
		dh_audio_desc d4 = desc(1, DH_AFMT_S16LE, DEV_RING); mem m4; dh_aeng *e4 = 0;
		mem_new(&m4, DEV_RING, 2); cfg.head = m4.head; cfg.tail = m4.tail; cfg.data = m4.data; cfg.data_bytes = DEV_RING * 2;
		check("device: ring of exactly period plus block", dh_aeng_create(&d4, &cfg, &e4), 0);
		if (e4) { dh_aeng_close(e4, on_flag, &f); wait_done(&f); }
		cfg.block_frames = DEV_RING - P + 1; d4 = desc(1, DH_AFMT_S16LE, DEV_RING);
		check("device: ring one frame short of period plus block", dh_aeng_create(&d4, &cfg, &e4), DH_E_INVAL);
		cfg.block_frames = 0; d4 = desc(1, DH_AFMT_S16LE, DEV_RING);
		check("device: no block size", dh_aeng_create(&d4, &cfg, &e4), DH_E_INVAL);
		mem_free(&m4);
	}
	// a space callback that stalls for 0.5 s: the signals of that time are one call, not one per callback
	{
		dh_audio_desc d5 = desc(2, DH_AFMT_F32LE, 1u << 16); int f = 0; mem m5; dh_aeng *e5;
		space_kind = 1; __atomic_store_n(&space_calls, 0, __ATOMIC_SEQ_CST); __atomic_store_n(&burst, 0, __ATOMIC_SEQ_CST);
		if (!open_dev(&m5, &d5, DH_AENG_MUTE, &e5)) {
			for (int k = 0; k < 120; k++) { top_up(&m5, 1u << 20); usleep(10000); }
			check("device: no burst of space calls after a stall", __atomic_load_n(&burst, __ATOMIC_SEQ_CST) <= 2, 1);
			dh_aeng_close(e5, on_flag, &f); wait_done(&f); mem_free(&m5);
		} else check("device: stall case opens", 1, 0);
		space_kind = 0;
	}
	// close: the completion runs once, after the worker has left the space callback, and after the unit cannot pull from the ring any more
	{
		dh_audio_desc d6 = desc(2, DH_AFMT_F32LE, 1u << 16); mem m6; dh_aeng *e6; int waited = 0;
		space_kind = 2; __atomic_store_n(&done_calls, 0, __ATOMIC_SEQ_CST);
		if (!open_dev(&m6, &d6, DH_AENG_MUTE, &e6)) {
			watch_tail = m6.tail;
			top_up(&m6, 1u << 20);
			for (int k = 0; k < 200 && !__atomic_load_n(&in_space, __ATOMIC_SEQ_CST); k++) usleep(5000);
			check("device: the worker is inside the space callback", __atomic_load_n(&in_space, __ATOMIC_SEQ_CST), 1);
			top_up(&m6, 1u << 20);
			dh_aeng_close(e6, on_done_watch, 0);
			for (int k = 0; k < 5000 && !__atomic_load_n(&done_calls, __ATOMIC_SEQ_CST); k++) usleep(1000);
			usleep(300000); waited = 1;
			check("device: done runs exactly once", __atomic_load_n(&done_calls, __ATOMIC_SEQ_CST), 1);
			check("device: done runs after the worker left the space callback", in_space_at_done, 0);
			check("device: the ring is not consumed after done", __atomic_load_n(m6.tail, __ATOMIC_SEQ_CST), tail_at_done);
			check("device: no space call after done", __atomic_load_n(&space_calls, __ATOMIC_SEQ_CST), calls_at_done);
			mem_free(&m6);
		} else check("device: close case opens", 1, 0);
		(void)waited; space_kind = 0;
	}
	// the drain must not eat close()'s signal: the worker is held before its drain until close has set stop
	{
		dh_audio_desc d7 = desc(2, DH_AFMT_F32LE, 1u << 16); mem m7; dh_aeng *e7; int f = 0;
		__atomic_store_n(&dh_aeng_hook, test_hook, __ATOMIC_SEQ_CST);
		if (!open_dev(&m7, &d7, DH_AENG_MUTE, &e7)) {
			__atomic_store_n(&hook_in, 0, __ATOMIC_SEQ_CST); __atomic_store_n(&hook_armed, 1, __ATOMIC_SEQ_CST);
			top_up(&m7, 1u << 20);
			for (int k = 0; k < 1000 && !__atomic_load_n(&hook_in, __ATOMIC_SEQ_CST); k++) usleep(5000);
			check("device: the worker is held before its drain", __atomic_load_n(&hook_in, __ATOMIC_SEQ_CST), 1);
			dh_aeng_close(e7, on_flag, &f); wait_done(&f);
			check("device: close completes although the drain could eat its signal", __atomic_load_n(&f, __ATOMIC_SEQ_CST), 1);
			mem_free(&m7);
		} else check("device: drain case opens", 1, 0);
		// an empty ring: the worker still calls space about once per period, and the clock it shows moves
		{
			dh_audio_desc dn = desc(2, DH_AFMT_F32LE, 1u << 16); mem mn; dh_aeng *en; int fn = 0; uint32_t rate, period;
			space_kind = 3; __atomic_store_n(&space_calls, 0, __ATOMIC_SEQ_CST);
			if (!open_dev(&mn, &dn, DH_AENG_MUTE, &en)) {
				__atomic_store_n(&g_eng, en, __ATOMIC_SEQ_CST);
				usleep(200000);
				__atomic_store_n(&g_eng, 0, __ATOMIC_SEQ_CST); // no call reads it after this one returns: close comes next
				dh_aeng_device_info(&rate, &period);
				int want = (int)(0.2 * rate / period / 2); // half of the periods in 200 ms
				check("device: an empty ring still calls space about once per period", __atomic_load_n(&space_calls, __ATOMIC_SEQ_CST) >= want && want > 0, 1);
				check("device: the clock seen from space moves during an underrun", __atomic_load_n(&seen_last, __ATOMIC_SEQ_CST) > __atomic_load_n(&seen_first, __ATOMIC_SEQ_CST), 1);
				check("device: and shows the underruns", __atomic_load_n(&seen_underruns, __ATOMIC_SEQ_CST) > 0, 1);
				dh_aeng_close(en, on_flag, &fn); wait_done(&fn); mem_free(&mn);
			} else check("device: underrun case opens", 1, 0);
			space_kind = 0;
		}
		// a wait that is aborted: the signals the drain finds still lead to a space call
		dh_audio_desc da = desc(2, DH_AFMT_F32LE, 1u << 16); mem ma; dh_aeng *ea; int fa = 0;
		if (!open_dev(&ma, &da, DH_AENG_MUTE, &ea)) {
			top_up(&ma, 1u << 20); usleep(30000);
			atomic_store(&dh_aeng_forced_call, 0);
			__atomic_store_n(&hook_stall_ms, 60, __ATOMIC_SEQ_CST); atomic_store(&dh_aeng_force_abort, 1);
			for (int k = 0; k < 400 && !atomic_load(&dh_aeng_forced_call); k++) { top_up(&ma, 1u << 20); usleep(5000); }
			check("device: an aborted wait whose drain found signals calls space", atomic_load(&dh_aeng_forced_call), 1);
			dh_aeng_close(ea, on_flag, &fa); wait_done(&fa); mem_free(&ma);
		} else check("device: abort case opens", 1, 0);
		// stop the unit before anything it signals or touches is gone: delays after the join, the semaphore and the free give a
		// callback that still runs the time to hit them (the ASan build reports it)
		dh_audio_desc d8 = desc(2, DH_AFMT_F32LE, 1u << 16); mem m8; dh_aeng *e8; f = 0;
		if (!open_dev(&m8, &d8, DH_AENG_MUTE, &e8)) {
			top_up(&m8, 1u << 20); usleep(50000);
			atomic_store(&dh_aeng_signal_errors, 0);
			__atomic_store_n(&order_delay, 1, __ATOMIC_SEQ_CST);
			dh_aeng_close(e8, on_flag, &f); for (int k = 0; k < 2000 && !__atomic_load_n(&f, __ATOMIC_SEQ_CST); k++) usleep(5000);
			__atomic_store_n(&order_delay, 0, __ATOMIC_SEQ_CST);
			check("device: close with delays after every step completes", __atomic_load_n(&f, __ATOMIC_SEQ_CST), 1);
			check("device: no callback signalled a semaphore that was gone", atomic_load(&dh_aeng_signal_errors), 0);
			mem_free(&m8);
		} else check("device: order case opens", 1, 0);
		__atomic_store_n(&dh_aeng_hook, 0, __ATOMIC_SEQ_CST); // after the done of the last engine that could read it
	}
	// the device's rate and period come together, unscaled, and the ring is compared with that period: 96 kHz/512 and 44.1 kHz/512
	{
		static const uint32_t rates[2] = { 96000, 44100 };
		__atomic_store_n(&dh_aeng_probe_fake, fake_probe, __ATOMIC_SEQ_CST);
		for (int i = 0; i < 2; i++) {
			uint32_t r = 0, p = 0; char n[96]; int f = 0;
			fake_rate = rates[i]; fake_period = 512;
			snprintf(n, sizeof n, "device: info reports %u Hz and the unscaled period 512", rates[i]);
			check(n, dh_aeng_device_info(&r, &p) == 0 && r == rates[i] && p == 512, 1);
			for (int blk = 512; blk <= 513; blk++) {
				dh_aeng_cfg cfg = { .sink = DH_AENG_DEVICE, .flags = DH_AENG_MUTE, .space = on_space_kind, .block_frames = (uint32_t)blk };
				dh_audio_desc d9 = desc(1, DH_AFMT_S16LE, 1024); mem m9; dh_aeng *e9 = 0; int32_t cr;
				mem_new(&m9, 1024, 2); cfg.head = m9.head; cfg.tail = m9.tail; cfg.data = m9.data; cfg.data_bytes = 1024 * 2;
				cr = dh_aeng_create(&d9, &cfg, &e9);
				snprintf(n, sizeof n, "device: %u Hz, ring 1024, period 512, block %d", rates[i], blk);
				check(n, cr, blk == 512 ? 0 : DH_E_INVAL);
				if (e9) { check("device: out rate is the probe's", d9.rate_hz, rates[i]); dh_aeng_close(e9, on_flag, &f); wait_done(&f); }
				mem_free(&m9);
			}
		}
		__atomic_store_n(&dh_aeng_probe_fake, 0, __ATOMIC_SEQ_CST);
	}
	// repeated create and close, and a bare AudioUnit loop, alternately: the engine's growth per batch against the bare unit's, by medians
	{
		deltas de, db; dev_rounds(5); bare_rounds(5);
		for (int i = 0; i < NB; i++) {
			snap a = take(); dev_rounds(25); snap b = take(); delta(&de, i, a, b);
			bare_rounds(25); delta(&db, i, b, take());
		}
		growth("device", &de, 0);
		// the unit is disposed: the engine's heap growth stays near that of the bare loop (a unit left alive doubles it)
		// CoreAudio sometimes frees a lump, which lowers a batch of either loop: the engine's median is held against the bare loop's largest batch
		long G = med(de.h), B = db.h[0];
		for (int i = 1; i < NB; i++) if (db.h[i] > B) B = db.h[i];
		printf("     heap blocks per 25 rounds over %d batches: engine median %ld, bare AudioUnit largest %ld\n", NB, G, B);
#ifdef SAN_NAME
		printf("n/a  device: heap bound against a bare AudioUnit: the %s allocator's counts say nothing about it\n", SAN_NAME);
#else
		check("device: median heap growth stays within 1.5 times the largest batch of a bare AudioUnit loop", G <= B + B / 2, 1);
#endif
	}
	// a hostile index ends the stream; the worker hears of it
	{
		dh_audio_desc d3 = desc(2, DH_AFMT_F32LE, 1024); int f = 0;
		open_dev(&m, &d3, DH_AENG_MUTE, &e);
		usleep(50000);
		int before = WAKES; poke(m.head, 0x90000000u);
		for (int k = 0; k < 200 && dh_aeng_status(e) == 0; k++) usleep(5000);
		check("device: a hostile index ends the stream", dh_aeng_status(e), DH_E_DISCONNECTED);
		for (int k = 0; k < 200 && WAKES == before; k++) usleep(5000);
		check("device: and the worker is told", WAKES > before, 1);
		dh_aeng_close(e, on_flag, &f); wait_done(&f); mem_free(&m);
		check("device: close after a dead stream", f, 1);
	}
}

int main(int argc, char **argv) {
	page = (size_t)sysconf(_SC_PAGESIZE);
	if (argc < 2) { fputs("usage: audio_engine_test MODE...\n", stderr); return 2; }
	for (int i = 1; i < argc; i++) {
		const char *a = argv[i];
		if (!strcmp(a, "check")) t_check();
		else if (!strcmp(a, "convert")) t_convert();
		else if (!strcmp(a, "offscreen")) t_offscreen();
		else if (!strcmp(a, "clock")) { t_clock(); t_race(); }
		else if (!strcmp(a, "hostile")) t_hostile();
		else if (!strcmp(a, "wrap")) t_wrap();
		else if (!strcmp(a, "life")) t_life();
		else if (!strcmp(a, "devblock")) { t_devblock(); t_period(); }
		else if (!strcmp(a, "device")) t_device();
		else if (!strcmp(a, "own")) { own_rounds("own-off", 0, 40); if (dh_aeng_have_device()) own_rounds("own-dev", 1, 30); else skip("own-dev", "no default output device on this host; nothing was tested"); }
		else { fprintf(stderr, "unknown mode %s\n", a); return 2; }
	}
	if (skipped) printf("%d case%s skipped\n", skipped, skipped == 1 ? "" : "s");
	return bad;
}
