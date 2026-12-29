/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_sounddrv.h. */
#define _POSIX_C_SOURCE 200809L
#include "classic_sounddrv.h"

#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "classic_be.h"
#include "classic_glue.h"

enum {
	PB_IOCOMPLETION = 12, PB_IORESULT = 16, PB_CSCODE = 26, PB_CSPARAM = 28, PB_IOBUFFER = 32, PB_IOREQCOUNT = 36, PB_IOACTCOUNT = 40,
	IO_COMPLETION_PROC_INFO = 0x131002,   /* a register-based routine, a word in D0 and the block in A0 (classic_files.c) */
	ERR_PARAM = -50, ERR_ABORT = -27, ERR_CONTROL = -17,
	CS_KILL_IO = 1, CS_VOLUME = 2,
	LM_SD_VOLUME = 0x260, LM_SOUND_PTR = 0x262, LM_SOUND_BASE = 0x266, LM_CUR_PITCH = 0x280,
	TICK_NS = 16625000,                   /* 60.15 Hz */
	CHUNK_TICKS = 4,                       /* ticks gathered before the sink gets them: about 66 ms, so that the output does not run dry between calls */
	FT_REC_SIZE = 50, TONE_SIZE = 6,
	MAX_SAMPLES = 1 << 26,                 /* a sound longer than 50 minutes is cut */
};
/* The square wave's count and the frequency: frequency = SW_CONSTANT / count (Inside Macintosh volume II, the square-wave synthesizer) */
#define SW_CONSTANT 783360.0

/* ---- the synthesizers ---- */

static int16_t render_sw(const uint8_t *rec, uint32_t len, uint8_t **pcm, size_t *count)
{
	size_t total = 0, pos = 0;
	uint32_t off;
	uint8_t *out;

	/* the first pass counts the samples: the triplets (count, amplitude, duration) up to one whose duration is 0 or the end of the record */
	for (off = 2; off + TONE_SIZE <= len; off += TONE_SIZE) {
		uint16_t duration = classic_get16(rec + off + 4);

		if (duration == 0)
			break;
		total += (size_t)duration * CLASSIC_SD_TICK_SAMPLES;
		if (total > MAX_SAMPLES) {
			total = MAX_SAMPLES;
			break;
		}
	}
	*count = total;
	*pcm = NULL;
	if (total == 0)
		return 0;
	if (!(out = malloc(total)))
		return -108;  /* memFullErr */
	for (off = 2; off + TONE_SIZE <= len && pos < total; off += TONE_SIZE) {
		uint16_t tcount = classic_get16(rec + off), amp = classic_get16(rec + off + 2), duration = classic_get16(rec + off + 4);
		size_t n = (size_t)duration * CLASSIC_SD_TICK_SAMPLES, i;
		double half = tcount ? tcount * CLASSIC_SD_RATE / (2.0 * SW_CONSTANT) : 0;  /* samples in half a period */
		unsigned a = amp > 255 ? 255 : amp;

		if (duration == 0)
			break;
		if (n > total - pos)
			n = total - pos;
		for (i = 0; i < n; i++) {
			/* the wave starts high, and is level 0x80 (the middle) when the count or the amplitude is 0 */
			int high = half > 0 && ((size_t)((double)i / half) % 2) == 0;

			out[pos + i] = half > 0 ? (uint8_t)(CLASSIC_SD_SILENCE + (high ? (int)(a / 2) : -(int)(a / 2))) : CLASSIC_SD_SILENCE;
		}
		pos += n;
	}
	*pcm = out;
	return 0;
}

static int16_t render_ft(const uint8_t *rec, uint32_t len, const struct classic_sd_mem *mem, uint8_t **pcm, size_t *count)
{
	const uint8_t *s;
	const uint8_t *wave[4];
	uint32_t rate[4], phase[4];
	size_t n, i;
	unsigned v;
	uint8_t *out;

	*pcm = NULL;
	*count = 0;
	if (len < 6 || mem == NULL || mem->ptr == NULL)
		return ERR_PARAM;
	if (!(s = mem->ptr(mem->ctx, classic_get32(rec + 2), FT_REC_SIZE)))
		return ERR_PARAM;
	n = (size_t)classic_get16(s) * CLASSIC_SD_TICK_SAMPLES;
	if (n == 0)
		return 0;
	if (n > MAX_SAMPLES)
		n = MAX_SAMPLES;
	for (v = 0; v < 4; v++) {
		rate[v] = classic_get32(s + 2 + 8 * v);
		phase[v] = classic_get32(s + 6 + 8 * v);
		wave[v] = mem->ptr(mem->ctx, classic_get32(s + 34 + 4 * v), 256);  /* an unreachable wave table is a silent voice */
	}
	if (!(out = malloc(n)))
		return -108;
	for (i = 0; i < n; i++) {
		unsigned sum = 0;

		for (v = 0; v < 4; v++) {
			sum += wave[v] ? wave[v][(phase[v] >> 16) & 0xFF] : CLASSIC_SD_SILENCE;
			phase[v] += rate[v];
		}
		out[i] = (uint8_t)(sum / 4);
	}
	*pcm = out;
	*count = n;
	return 0;
}

static int16_t render_ff(const uint8_t *rec, uint32_t len, uint8_t **pcm, size_t *count)
{
	uint32_t fcount = len >= 6 ? classic_get32(rec + 2) : 0, bytes = len > 6 ? len - 6 : 0;
	uint64_t n, i;
	uint8_t *out;

	*pcm = NULL;
	*count = 0;
	if (len < 6)
		return ERR_PARAM;
	if (fcount == 0)
		fcount = 0x10000;
	n = ((uint64_t)bytes << 16) / fcount;
	if (n == 0)
		return 0;
	if (n > MAX_SAMPLES)
		n = MAX_SAMPLES;
	if (!(out = malloc((size_t)n)))
		return -108;
	for (i = 0; i < n; i++) {
		uint64_t at = (i * fcount) >> 16;

		out[i] = at < bytes ? rec[6 + at] : CLASSIC_SD_SILENCE;
	}
	*pcm = out;
	*count = (size_t)n;
	return 0;
}

int16_t classic_sd_render(const uint8_t *record, uint32_t length, const struct classic_sd_mem *mem, uint8_t **pcm, size_t *count)
{
	int16_t mode;

	*pcm = NULL;
	*count = 0;
	if (record == NULL || length < 2)
		return ERR_PARAM;
	mode = (int16_t)classic_get16(record);
	if (mode == CLASSIC_SD_SW_MODE)
		return render_sw(record, length, pcm, count);
	if (mode == CLASSIC_SD_FT_MODE)
		return render_ft(record, length, mem, pcm, count);
	if (mode == CLASSIC_SD_FF_MODE)
		return render_ff(record, length, pcm, count);
	return ERR_PARAM;
}

/* ---- the driver's queue and the hardware ---- */

struct req {
	struct req *next;
	uint8_t *pb;
	uint32_t proc, reqcount;
	uint8_t *pcm;
	size_t n, pos;
	int sync, done;
	int16_t result;
};

static const struct classic_glue_env *env;
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static struct req *head, *tail;
static int thread_on;
static pthread_mutex_t retrace_lk = PTHREAD_MUTEX_INITIALIZER;  /* which of the two threads is the hardware's clock */
static int retrace_on;
static unsigned stalled;  /* the hardware thread's turns since the last retrace, under retrace_lk */
static classic_sd_sink_fn sink;
static classic_sd_done_fn done_hook;
static uint8_t chunk[CHUNK_TICKS * CLASSIC_SD_TICK_SAMPLES];
static unsigned chunk_ticks;
static int chunk_loud;  /* the last chunk that went to the sink was not silent */
static uint8_t fallback_volume = 7;

void classic_sd_bind(const struct classic_glue_env *e)
{
	env = e;
}

void classic_sd_set_sink(classic_sd_sink_fn fn)
{
	sink = fn;
}

void classic_sd_set_completion(classic_sd_done_fn fn)
{
	done_hook = fn;
}

static uint8_t *lowmem(uint32_t address)
{
	return env ? cg_ptr(env, address) : NULL;
}

static unsigned volume(void)
{
	uint8_t *v = lowmem(LM_SD_VOLUME);

	return (v ? *v : fallback_volume) & 7;
}

static const uint8_t *host_wave(void *ctx, uint32_t guest, uint32_t length)
{
	const struct classic_glue_env *e = ctx;
	(void)length;
	return guest < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : cg_ptr(e, guest);
}

/* The main sound buffer the program's SoundBase points to, or NULL */
static uint8_t *main_buffer(void)
{
	uint8_t *p = lowmem(LM_SOUND_BASE);
	uint32_t base;

	if (!p)
		return NULL;
	base = classic_get32(p);
	return base < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : cg_ptr(env, base);
}

/* Ends a request: the result and the count in its block, then its completion routine (a synchronous call wakes its caller instead) */
static void complete(struct req *r, int16_t result)
{
	classic_put16(r->pb + PB_IORESULT, (uint16_t)result);
	classic_put32(r->pb + PB_IOACTCOUNT, result == 0 ? r->reqcount : 0);
	if (r->sync) {
		pthread_mutex_lock(&lk);
		r->result = result;
		r->done = 1;
		pthread_cond_broadcast(&cv);
		pthread_mutex_unlock(&lk);
		return;
	}
	if (r->proc != 0 && done_hook != NULL)
		done_hook(r->proc, result, r->pb);
	free(r->pcm);
	free(r);
}

static void flush_chunk(void)
{
	unsigned vol = volume();
	size_t i, n = (size_t)chunk_ticks * CLASSIC_SD_TICK_SAMPLES;
	int loud = 0;

	for (i = 0; i < n; i++) {
		int s = (int)chunk[i] - CLASSIC_SD_SILENCE;

		s = s * (int)vol / 7;
		chunk[i] = (uint8_t)(CLASSIC_SD_SILENCE + s);
		if (s != 0)
			loud = 1;
	}
	/* silence is not sent, but the end of a sound is: a chunk after a loud one goes, so that the sink sees the tail */
	if (sink != NULL && (loud || chunk_loud))
		sink(chunk, n);
	chunk_loud = loud;
	chunk_ticks = 0;
}

void classic_sd_tick(void)
{
	uint8_t *buf, *p, tick[CLASSIC_SD_TICK_SAMPLES];
	struct req *r, *ended = NULL;
	size_t i, take = 0;

	pthread_mutex_lock(&lk);
	buf = main_buffer();
	memset(tick, CLASSIC_SD_SILENCE, sizeof tick);
	r = head;
	if (r != NULL) {
		/* the driver puts the next tick of its sound into the main buffer, as the sound hardware's interrupt does */
		take = r->n - r->pos < CLASSIC_SD_TICK_SAMPLES ? r->n - r->pos : CLASSIC_SD_TICK_SAMPLES;
		memcpy(tick, r->pcm + r->pos, take);
		if (buf != NULL)
			for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++)
				buf[2 * i] = tick[i];
		r->pos += take;
		if (r->pos >= r->n) {
			head = r->next;
			if (head == NULL)
				tail = NULL;
			ended = r;
		}
	}
	if (head == NULL) {
		if ((p = lowmem(LM_SOUND_PTR)))
			classic_put32(p, 0);
		if ((p = lowmem(LM_CUR_PITCH)))
			classic_put16(p, 0);
	}
	/* the hardware: the high byte of each word of the buffer is a sample (without a buffer, the driver's own samples are the output) */
	for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++)
		chunk[chunk_ticks * CLASSIC_SD_TICK_SAMPLES + i] = buf != NULL ? buf[2 * i] : tick[i];
	if (++chunk_ticks == CHUNK_TICKS)
		flush_chunk();
	pthread_mutex_unlock(&lk);
	if (ended != NULL)
		complete(ended, 0);
}

void classic_sd_set_retrace(int on)
{
	pthread_mutex_lock(&retrace_lk);
	retrace_on = on;
	stalled = 0;
	pthread_mutex_unlock(&retrace_lk);
}

void classic_sd_retrace(void)
{
	pthread_mutex_lock(&retrace_lk);
	stalled = 0;
	pthread_mutex_unlock(&retrace_lk);
	classic_sd_tick();
}

void classic_sd_timer_tick(void)
{
	int ours;

	pthread_mutex_lock(&retrace_lk);
	ours = !retrace_on || stalled >= CLASSIC_SD_STALL_TICKS;
	if (!ours)
		stalled++;
	pthread_mutex_unlock(&retrace_lk);
	if (ours)
		classic_sd_tick();
}

static void *hardware(void *arg)
{
	struct timespec next, now, wait;

	(void)arg;
	clock_gettime(CLOCK_MONOTONIC, &next);
	for (;;) {
		next.tv_nsec += TICK_NS;
		if (next.tv_nsec >= 1000000000L) {
			next.tv_nsec -= 1000000000L;
			next.tv_sec++;
		}
		clock_gettime(CLOCK_MONOTONIC, &now);
		wait.tv_sec = next.tv_sec - now.tv_sec;
		wait.tv_nsec = next.tv_nsec - now.tv_nsec;
		if (wait.tv_nsec < 0) {
			wait.tv_nsec += 1000000000L;
			wait.tv_sec--;
		}
		if (wait.tv_sec >= 0)  /* a tick that is late is made up for at once */
			nanosleep(&wait, NULL);
		classic_sd_timer_tick();
	}
	return NULL;
}

void classic_sd_start(void)
{
	pthread_t t;

	pthread_mutex_lock(&lk);
	if (!thread_on && pthread_create(&t, NULL, hardware, NULL) == 0) {
		pthread_detach(t);
		thread_on = 1;
	}
	pthread_mutex_unlock(&lk);
}

/* ---- the Device Manager's calls ---- */

int classic_sd_is_driver(int16_t ref)
{
	return ref == CLASSIC_SD_REF;
}

int classic_sd_open_by_name(const uint8_t *name, int16_t *ref)
{
	static const char driver[] = ".sound";
	unsigned i;

	if (name == NULL || name[0] != sizeof driver - 1)
		return 0;
	for (i = 0; i < sizeof driver - 1; i++) {
		uint8_t c = name[1 + i];

		if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != (uint8_t)driver[i])
			return 0;
	}
	*ref = CLASSIC_SD_REF;
	return 1;
}

static int16_t finish(uint8_t *pb, int16_t err)
{
	classic_put16(pb + PB_IORESULT, (uint16_t)err);
	return err;
}

int16_t classic_sd_write(void *block, int async)
{
	uint8_t *pb = block;
	const uint8_t *rec = (const uint8_t *)(uintptr_t)classic_get32(pb + PB_IOBUFFER);
	uint32_t len = classic_get32(pb + PB_IOREQCOUNT);
	struct classic_sd_mem mem = { host_wave, (void *)env };
	struct req *r;
	uint8_t *pcm;
	size_t n;
	int16_t err;

	if (rec == NULL)
		return finish(pb, ERR_PARAM);
	if ((err = classic_sd_render(rec, len, env ? &mem : NULL, &pcm, &n)) != 0)
		return finish(pb, err);
	if (n == 0) {  /* nothing to play: done at once */
		free(pcm);
		classic_put32(pb + PB_IOACTCOUNT, len);
		return finish(pb, 0);
	}
	if (!(r = calloc(1, sizeof *r))) {
		free(pcm);
		return finish(pb, -108);
	}
	r->pb = pb;
	r->proc = async ? classic_get32(pb + PB_IOCOMPLETION) : 0;
	r->reqcount = len;
	r->pcm = pcm;
	r->n = n;
	r->sync = !async;
	classic_put16(pb + PB_IORESULT, 1);  /* inProgress */
	pthread_mutex_lock(&lk);
	if (tail)
		tail->next = r;
	else
		head = r;
	tail = r;
	{
		uint8_t *p;

		if (len >= 6 && (int16_t)classic_get16(rec) == CLASSIC_SD_FT_MODE && (p = lowmem(LM_SOUND_PTR)))
			classic_put32(p, classic_get32(rec + 2));
		if (len >= 4 && (int16_t)classic_get16(rec) == CLASSIC_SD_SW_MODE && (p = lowmem(LM_CUR_PITCH)))
			classic_put16(p, classic_get16(rec + 2));
	}
	pthread_mutex_unlock(&lk);
	if (async)
		return 0;
	for (;;) {
		pthread_mutex_lock(&lk);
		if (r->done)
			break;
		if (thread_on) {
			pthread_cond_wait(&cv, &lk);
			pthread_mutex_unlock(&lk);
			continue;
		}
		pthread_mutex_unlock(&lk);
		classic_sd_tick();  /* no hardware thread (a host test): the call plays the sound itself */
	}
	pthread_mutex_unlock(&lk);
	err = r->result;
	free(r->pcm);
	free(r);
	return err;
}

/* Ends every sound: each request's result is abortErr */
static void kill_all(void)
{
	struct req *r, *next;

	pthread_mutex_lock(&lk);
	r = head;
	head = tail = NULL;
	pthread_mutex_unlock(&lk);
	for (; r; r = next) {
		next = r->next;
		complete(r, ERR_ABORT);
	}
}

int16_t classic_sd_kill(void *block)
{
	kill_all();
	return finish(block, 0);
}

int16_t classic_sd_control(void *block)
{
	uint8_t *pb = block, *v;
	uint16_t code = classic_get16(pb + PB_CSCODE);

	if (code == CS_KILL_IO)
		return classic_sd_kill(pb);
	if (code == CS_VOLUME) {
		uint8_t level = classic_get16(pb + PB_CSPARAM) & 7;

		if ((v = lowmem(LM_SD_VOLUME)))
			*v = level;
		else
			fallback_volume = level;
		return finish(pb, 0);
	}
	return finish(pb, ERR_CONTROL);
}

int16_t classic_sd_status(void *block)
{
	uint8_t *pb = block;
	int busy;

	pthread_mutex_lock(&lk);
	busy = head != NULL;
	pthread_mutex_unlock(&lk);
	classic_put16(pb + PB_CSPARAM, busy);
	return finish(pb, 0);
}
