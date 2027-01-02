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
	CS_KILL_IO = 1, CS_VOLUME = 2, CS_AMPLITUDE = 3,
	LM_SD_VOLUME = 0x260, LM_SOUND_PTR = 0x262, LM_SOUND_BASE = 0x266, LM_SOUND_LEVEL = 0x27F, LM_CUR_PITCH = 0x280,
	TICK_NS = 16625000,                   /* 60.15 Hz */
	CHUNK_TICKS = CLASSIC_SD_RUN_TICKS,                     /* ticks gathered before the sink gets them: about 66 ms, so that the output does not run dry between calls */
	FT_REC_SIZE = 50, TONE_SIZE = 6,
};
/* The square wave's count and the frequency: frequency = SW_CONSTANT / count (Inside Macintosh volume II, the square-wave synthesizer) */
#define SW_CONSTANT 783360.0

/* ---- the synthesizers ---- */

/* The four-tone record whose duration was counted down to 0, and what it was at the start of that sound (see ft_duration) */
static uint32_t spent_record;
static uint16_t spent_duration;

static uint8_t *ft_record(const struct classic_sd_synth *s)
{
	return s->mem->ptr(s->mem->ctx, s->ft, FT_REC_SIZE);
}

/* The ticks that a sound with this record is to play.
   GUESS: a record whose duration the driver itself has counted down to 0 plays for its first duration again, so that a program that sets the
   duration once and plays the record twice is heard twice. */
static uint16_t ft_duration(uint32_t address, const uint8_t *rec)
{
	uint16_t duration = classic_get16(rec);

	return duration == 0 && address == spent_record ? spent_duration : duration;
}

int16_t classic_sd_synth_init(struct classic_sd_synth *s, const uint8_t *record, uint32_t length, const struct classic_sd_mem *mem)
{
	const uint8_t *rec;

	memset(s, 0, sizeof *s);
	s->rec = record;
	s->len = length;
	s->mem = mem;
	if (record == NULL || length < 2)
		return ERR_PARAM;
	s->mode = (int16_t)classic_get16(record);
	switch (s->mode) {
	case CLASSIC_SD_SW_MODE:
		s->at = 2;
		s->amplitude = -1;
		s->ended = length < 2 + TONE_SIZE || classic_get16(record + 6) == 0;
		return 0;
	case CLASSIC_SD_FT_MODE:
		if (length < 6 || mem == NULL || mem->ptr == NULL)
			return ERR_PARAM;
		s->ft = classic_get32(record + 2);
		if ((rec = ft_record(s)) == NULL)
			return ERR_PARAM;
		s->ended = ft_duration(s->ft, rec) == 0;
		return 0;
	case CLASSIC_SD_FF_MODE:
		if (length < 6)
			return ERR_PARAM;
		if ((s->step = classic_get32(record + 2)) == 0)
			s->step = 0x10000;
		s->ended = length == 6;
		return 0;
	}
	return ERR_PARAM;
}

/* The triplets (count, amplitude, duration) up to one whose duration is 0 or the end of the record. The duration is read when the
   tone begins, the count and the amplitude at every tick. */
static void sw_tick(struct classic_sd_synth *s, uint8_t *out)
{
	const uint8_t *tone = s->rec + s->at;
	uint16_t count = classic_get16(tone), amp = classic_get16(tone + 2);
	double half = count ? count * CLASSIC_SD_RATE / (2.0 * SW_CONSTANT) : 0;  /* samples in half a period */
	unsigned a, i;

	if (s->ticks == 0)
		s->duration = classic_get16(tone + 4);
	if (s->amplitude >= 0)
		amp = (uint16_t)s->amplitude;  /* a control call has set it */
	a = amp > 255 ? 255 : amp;
	for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++) {
		/* the wave starts high, and is level 0x80 (the middle) when the count or the amplitude is 0 */
		size_t n = (size_t)s->ticks * CLASSIC_SD_TICK_SAMPLES + i;
		int high = half > 0 && ((size_t)((double)n / half) % 2) == 0;

		out[i] = half > 0 ? (uint8_t)(CLASSIC_SD_SILENCE + (high ? (int)(a / 2) : -(int)(a / 2))) : CLASSIC_SD_SILENCE;
	}
	if (++s->ticks >= s->duration) {
		s->ticks = 0;
		s->amplitude = -1;
		s->at += TONE_SIZE;
		s->ended = s->at + TONE_SIZE > s->len || classic_get16(s->rec + s->at + 4) == 0;
	}
}

/* Takes a tick from the duration in the record and returns whether any is left.
   QUIRK: the duration of a four-tone record is counted down in the record itself while it plays, so a program that stores it again and again
   keeps the sound going, and one that stores 0 ends it.
   Not documented: Inside Macintosh volume II calls the field the number of ticks that the sound will be generated, and has programs set it to
   a large value and change the rates. Evidence: an independent implementation of the driver counts the program's own field down
   (https://github.com/jjuran/metamage_1, 68k/modules/ams-io/Sound.cc; the fact only, no code of it is used), and a program of 1990 starts
   its music with 50 ticks and stores 10 on every vertical retrace for as long as the music lasts. Not observed on a Macintosh; system
   versions unknown.
   Test: check_sounddrv.c, "a duration that is stored again and again keeps the sound going", and the fixture sndrv2. */
static int ft_count_down(struct classic_sd_synth *s, uint8_t *rec)
{
	uint16_t *field = (uint16_t *)(void *)rec, was, now;

	/* the program may store it at the same moment, and what it stores counts */
	__atomic_load(field, &was, __ATOMIC_RELAXED);
	do {
		uint16_t left = classic_get16((const uint8_t *)&was);

		if (left == 0)
			return 0;
		classic_put16((uint8_t *)&now, (uint16_t)(left - 1));
	} while (!__atomic_compare_exchange(field, &was, &now, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED));
	if (classic_get16((const uint8_t *)&now) != 0)
		return 1;
	spent_record = s->ft;
	spent_duration = s->duration;
	return 0;
}

/* The record is read for every tick: Inside Macintosh volume II (Using the Sound Driver) has a program play one long sound and change its
   rates for each new note, and the driver fills the sound buffer with the next values at every vertical retrace. */
static void ft_tick(struct classic_sd_synth *s, uint8_t *out)
{
	uint8_t *rec = ft_record(s);
	const uint8_t *wave[4];
	uint32_t rate[4];
	unsigned i, v;

	memset(out, CLASSIC_SD_SILENCE, CLASSIC_SD_TICK_SAMPLES);
	if (rec != NULL && s->ticks == 0) {
		s->duration = ft_duration(s->ft, rec);
		if (classic_get16(rec) == 0)
			classic_put16(rec, s->duration);
		spent_record = 0;
	}
	if (rec == NULL || classic_get16(rec) == 0) {
		s->ended = 1;
		return;
	}
	for (v = 0; v < 4; v++) {
		uint32_t phase = classic_get32(rec + 6 + 8 * v);

		/* the phase is the number of the byte of the wave to begin with.
		   GUESS: one that the program changes while the sound plays starts the voice again from there */
		if (s->ticks == 0 || phase != s->phase[v])
			s->pos[v] = phase << 16;
		s->phase[v] = phase;
		rate[v] = classic_get32(rec + 2 + 8 * v);
		wave[v] = s->mem->ptr(s->mem->ctx, classic_get32(rec + 34 + 4 * v), 256);  /* an unreachable wave table is a silent voice */
	}
	for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++) {
		unsigned sum = 0;

		for (v = 0; v < 4; v++) {
			sum += wave[v] ? wave[v][(s->pos[v] >> 16) & 0xFF] : CLASSIC_SD_SILENCE;
			s->pos[v] += rate[v];
		}
		out[i] = (uint8_t)(sum / 4);
	}
	s->ticks = 1;
	s->ended = !ft_count_down(s, rec);
}

/* The bytes are read when they are played, so a program may fill the record ahead of the place that is playing */
static unsigned ff_tick(struct classic_sd_synth *s, uint8_t *out)
{
	uint32_t bytes = s->len - 6;
	unsigned i, n = 0;

	for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++) {
		uint64_t at = s->played >> 16;

		if (at < bytes) {
			out[i] = s->rec[6 + at];
			s->played += s->step;
			n = i + 1;
		} else {
			out[i] = CLASSIC_SD_SILENCE;
		}
	}
	s->ended = (s->played >> 16) >= bytes;
	return n;
}

unsigned classic_sd_synth_tick(struct classic_sd_synth *s, uint8_t *out)
{
	if (s->ended) {
		memset(out, CLASSIC_SD_SILENCE, CLASSIC_SD_TICK_SAMPLES);
		return 0;
	}
	if (s->mode == CLASSIC_SD_FF_MODE)
		return ff_tick(s, out);
	if (s->mode == CLASSIC_SD_FT_MODE)
		ft_tick(s, out);
	else
		sw_tick(s, out);
	return CLASSIC_SD_TICK_SAMPLES;
}

/* ---- the driver's queue and the hardware ---- */

struct req {
	struct req *next;
	uint8_t *pb;
	uint32_t proc, reqcount;
	struct classic_sd_synth synth;
	int sync, done;
	int16_t result;
};

static const struct classic_glue_env *env;
static struct classic_sd_mem memory;
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static struct req *head, *tail;
static int thread_on;
static classic_sd_sink_fn sink;
static classic_sd_done_fn done_hook;
static uint8_t chunk[CHUNK_TICKS * CLASSIC_SD_TICK_SAMPLES];
static unsigned chunk_ticks;
static int buffer_filled;  /* the main buffer holds samples of a sound of the driver */
static int chunk_loud;  /* the last chunk that went to the sink was not silent */
static uint8_t fallback_volume = 7;

static uint8_t *host_memory(void *ctx, uint32_t guest, uint32_t length)
{
	const struct classic_glue_env *e = ctx;
	(void)length;
	return guest < CLASSIC_GLUE_LOWMEM_SIZE ? NULL : cg_ptr(e, guest);
}

void classic_sd_bind(const struct classic_glue_env *e)
{
	env = e;
	memory.ptr = host_memory;
	memory.ctx = (void *)e;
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

/* The globals that tell a program about the sound that plays: the four-tone record, or the count and the amplitude of the square wave */
static void publish(const struct classic_sd_synth *s)
{
	uint8_t *p;
	int ft = s != NULL && s->mode == CLASSIC_SD_FT_MODE, sw = s != NULL && s->mode == CLASSIC_SD_SW_MODE && !s->ended;
	const uint8_t *tone = sw ? s->rec + s->at : NULL;

	if ((p = lowmem(LM_SOUND_PTR)))
		classic_put32(p, ft ? s->ft : 0);
	if ((p = lowmem(LM_CUR_PITCH)))
		classic_put16(p, sw ? classic_get16(tone) : 0);
	if (sw && (p = lowmem(LM_SOUND_LEVEL)))
		*p = (uint8_t)(s->amplitude >= 0 ? s->amplitude : classic_get16(tone + 2));
}

void classic_sd_tick(void)
{
	uint8_t *buf, tick[CLASSIC_SD_TICK_SAMPLES];
	struct req *r, *ended = NULL;
	size_t i;

	pthread_mutex_lock(&lk);
	buf = main_buffer();
	memset(tick, CLASSIC_SD_SILENCE, sizeof tick);
	r = head;
	if (r != NULL) {
		/* the driver puts the next tick of its sound into the main buffer, as the sound hardware's interrupt does */
		classic_sd_synth_tick(&r->synth, tick);
		if (buf != NULL)
			for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++)
				buf[2 * i] = tick[i];
		buffer_filled = 1;
		if (r->synth.ended) {
			head = r->next;
			if (head == NULL)
				tail = NULL;
			ended = r;
		}
	} else if (buffer_filled) {
		/* the sound is over: the hardware would repeat its last tick */
		if (buf != NULL)
			for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++)
				buf[2 * i] = CLASSIC_SD_SILENCE;
		buffer_filled = 0;
	}
	publish(head ? &head->synth : NULL);
	/* the hardware: the high byte of each word of the buffer is a sample (without a buffer, the driver's own samples are the output) */
	for (i = 0; i < CLASSIC_SD_TICK_SAMPLES; i++)
		chunk[chunk_ticks * CLASSIC_SD_TICK_SAMPLES + i] = buf != NULL ? buf[2 * i] : tick[i];
	if (++chunk_ticks == CHUNK_TICKS)
		flush_chunk();
	pthread_mutex_unlock(&lk);
	if (ended != NULL)
		complete(ended, 0);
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
		classic_sd_tick();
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
	struct classic_sd_synth synth;
	struct req *r;
	int16_t err;

	if (rec == NULL)
		return finish(pb, ERR_PARAM);
	if ((err = classic_sd_synth_init(&synth, rec, len, env ? &memory : NULL)) != 0)
		return finish(pb, err);
	if (synth.ended) {  /* nothing to play: done at once */
		classic_put32(pb + PB_IOACTCOUNT, len);
		return finish(pb, 0);
	}
	if (!(r = calloc(1, sizeof *r)))
		return finish(pb, -108);
	r->pb = pb;
	r->proc = async ? classic_get32(pb + PB_IOCOMPLETION) : 0;
	r->reqcount = len;
	r->synth = synth;
	r->sync = !async;
	classic_put16(pb + PB_IORESULT, 1);  /* inProgress */
	pthread_mutex_lock(&lk);
	if (tail)
		tail->next = r;
	else
		head = r;
	tail = r;
	publish(&head->synth);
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
	publish(NULL);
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
	if (code == CS_AMPLITUDE) {
		/* a new amplitude for the square wave that plays, until its tone ends (Inside Macintosh volume II, Sound Driver Hardware) */
		pthread_mutex_lock(&lk);
		if (head != NULL && head->synth.mode == CLASSIC_SD_SW_MODE) {
			head->synth.amplitude = classic_get16(pb + PB_CSPARAM);
			publish(&head->synth);
		}
		pthread_mutex_unlock(&lk);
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
