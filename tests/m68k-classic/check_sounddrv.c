/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The Sound Driver (classic_sounddrv.c): the records of the three synthesizers are rendered and measured (table-driven: the frequency that
   Inside Macintosh volume II gives for the square wave's count, the four-tone rate that steps through a 256-byte wave, the free-form
   sampling rate multiplier), and the Device Manager calls, the volume and the sink are exercised with the hardware ticked by hand. Plain C11, no guest. */
#define _GNU_SOURCE
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "classic_be.h"
#include "classic_glue.h"
#include "classic_sounddrv.h"

/* fixed addresses below 4 GiB, since MAP_32BIT exists only on x86-64 */
enum { LOW_AT = 0x30000000, LOW2_AT = 0x30100000 };

static int checks, failures;
#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

/* the frequency of unsigned 8-bit samples around 0x80: the zero crossings (upward) of the first n samples over the time they take */
static double frequency(const uint8_t *s, size_t n)
{
	size_t i, crossings = 0, first = 0, last = 0;

	for (i = 1; i < n; i++)
		if (s[i - 1] <= 0x80 && s[i] > 0x80) {
			if (!crossings)
				first = i;
			last = i;
			crossings++;
		}
	return crossings < 2 ? 0 : (crossings - 1) * CLASSIC_SD_RATE / (double)(last - first);
}

static void put_tone(uint8_t *rec, unsigned index, uint16_t count, uint16_t amplitude, uint16_t duration)
{
	classic_put16(rec + 2 + 6 * index, count);
	classic_put16(rec + 4 + 6 * index, amplitude);
	classic_put16(rec + 6 + 6 * index, duration);
}

/* the guest's memory of the four-tone test: a table of ranges (a guest address of the test is an offset into the arena) */
static uint8_t *arena;
static uint8_t *test_ptr(void *ctx, uint32_t guest, uint32_t length)
{
	(void)ctx;
	return guest >= 0x1000 && guest + length <= 0x1000 + 4096 ? arena + (guest - 0x1000) : NULL;
}

/* a whole sound: its samples in a buffer from malloc (NULL for none) */
static int16_t render(const uint8_t *record, uint32_t length, const struct classic_sd_mem *mem, uint8_t **pcm, size_t *count)
{
	struct classic_sd_synth s;
	int16_t err = classic_sd_synth_init(&s, record, length, mem);

	*pcm = NULL;
	*count = 0;
	if (err != 0 || s.ended)
		return err;
	*pcm = malloc(1000 * CLASSIC_SD_TICK_SAMPLES);
	while (!s.ended && *count < 999 * CLASSIC_SD_TICK_SAMPLES)
		*count += classic_sd_synth_tick(&s, *pcm + *count);
	return 0;
}

/* a captured sink: what the hardware sent */
static uint8_t heard[1 << 20];
static size_t heard_n;
static void sink(const uint8_t *s, size_t n)
{
	if (heard_n + n <= sizeof heard)
		memcpy(heard + heard_n, s, n);
	heard_n += n;
}

static void tick_n(unsigned n)
{
	while (n--)
		classic_sd_tick();
}

int main(void)
{
	uint8_t rec[64], *pcm;
	size_t n, i;
	int16_t err;
	struct classic_sd_mem mem = { test_ptr, NULL };

	/* square wave: frequency = 783360 / count (Inside Macintosh volume II), each tick is 370 samples */
	static const struct { uint16_t count; double hz; } sw[] = { { 1780, 440.1 }, { 3000, 261.1 }, { 784, 999.2 }, { 7840, 99.9 } };
	for (i = 0; i < sizeof sw / sizeof sw[0]; i++) {
		memset(rec, 0, sizeof rec);
		classic_put16(rec, (uint16_t)-1);
		put_tone(rec, 0, sw[i].count, 255, 60);
		err = render(rec, 2 + 6 * 2, &mem, &pcm, &n);
		CHECK("a square wave renders", err == 0 && pcm != NULL);
		CHECK("a tone lasts its duration in ticks of 370 samples", n == 60 * 370);
		CHECK("its frequency is 783360 over the count", pcm && fabs(frequency(pcm, n) - sw[i].hz) < sw[i].hz * 0.02);
		free(pcm);
	}
	/* amplitude: 255 swings 0x80 by 127, 100 by 50, 0 is flat; two triplets are played one after the other, a zero duration ends the record */
	memset(rec, 0, sizeof rec);
	classic_put16(rec, (uint16_t)-1);
	put_tone(rec, 0, 1780, 100, 2);
	put_tone(rec, 1, 1780, 0, 1);
	put_tone(rec, 2, 1780, 255, 0);
	put_tone(rec, 3, 1780, 255, 5);
	err = render(rec, 2 + 6 * 4, &mem, &pcm, &n);
	CHECK("two tones then a zero duration", err == 0 && n == 3 * 370);
	{
		unsigned hi = 0, lo = 255, flat = 1;

		for (i = 0; pcm && i < 740; i++) {
			hi = pcm[i] > hi ? pcm[i] : hi;
			lo = pcm[i] < lo ? pcm[i] : lo;
		}
		for (i = 740; pcm && i < n; i++)
			flat &= pcm[i] == 0x80;
		CHECK("amplitude 100 swings 50 each way", hi == 0x80 + 50 && lo == 0x80 - 50);
		CHECK("amplitude 0 is silence", flat);
	}
	free(pcm);
	/* a record of no triplet, and a count of 0, play nothing audible but succeed */
	classic_put16(rec, (uint16_t)-1);
	classic_put16(rec + 6, 0);
	err = render(rec, 8, &mem, &pcm, &n);
	CHECK("a square wave of no tone plays nothing", err == 0 && n == 0 && pcm == NULL);

	/* four tone: a sine wave table, one voice at 440 Hz (the rate steps through the 256 entries of the wave: Fixed 16.16 entries per sample) */
	arena = calloc(1, 4096);
	for (i = 0; i < 256; i++) {
		arena[i] = (uint8_t)(0x80 + 100 * sin(2 * M_PI * i / 256));
		arena[256 + i] = 0x80;  /* a silent wave for the other voices */
	}
	{
		static const double hz[] = { 440, 880, 110, 1760 };
		unsigned k;

		for (k = 0; k < 4; k++) {
			uint8_t *ft = arena + 1024;
			unsigned v;
			uint32_t rate = (uint32_t)(hz[k] * 256.0 * 65536.0 / CLASSIC_SD_RATE + 0.5);

			memset(ft, 0, 50);
			classic_put16(ft, 30);
			for (v = 0; v < 4; v++) {
				classic_put32(ft + 2 + 8 * v, v == 0 ? rate : 0);
				classic_put32(ft + 34 + 4 * v, v == 0 ? 0x1000 : 0x1100);
			}
			classic_put16(rec, 1);
			classic_put32(rec + 2, 0x1000 + 1024);
			err = render(rec, 6, &mem, &pcm, &n);
			CHECK("a four-tone record renders", err == 0 && pcm != NULL && n == 30 * 370);
			CHECK("its voice has the frequency of the rate", pcm && fabs(frequency(pcm, n) - hz[k]) < hz[k] * 0.02);
			free(pcm);
		}
	}
	/* four voices sum, each a quarter: two equal waves at 0x80 + 100 sin give half of it, the other two silent */
	{
		uint8_t *ft = arena + 1024;
		unsigned v;

		memset(ft, 0, 50);
		classic_put16(ft, 5);
		for (v = 0; v < 4; v++) {
			classic_put32(ft + 2 + 8 * v, 0x00050000);
			classic_put32(ft + 34 + 4 * v, v < 2 ? 0x1000 : 0x1100);
		}
		err = render(rec, 6, &mem, &pcm, &n);
		{
			unsigned hi = 0;

			for (i = 0; pcm && i < n; i++)
				hi = pcm[i] > hi ? pcm[i] : hi;
			CHECK("four voices are averaged: two sines and two silent ones swing half as far", err == 0 && hi >= 0x80 + 48 && hi <= 0x80 + 52);
		}
		free(pcm);
	}
	/* the record is the program's while it plays: a rate, a wave and a phase that change are heard in the next tick, and the duration is counted
	   down in the record (the quirk in classic_sounddrv.c) */
	{
		uint8_t *ft = arena + 1024, out[CLASSIC_SD_TICK_SAMPLES * 4];
		struct classic_sd_synth s;
		unsigned v, t;
		uint32_t rate = (uint32_t)(440 * 256.0 * 65536.0 / CLASSIC_SD_RATE + 0.5);

		memset(ft, 0, 50);
		classic_put16(ft, 50);
		for (v = 0; v < 4; v++)
			classic_put32(ft + 34 + 4 * v, v ? 0x1100 : 0x1000);
		classic_put32(ft + 2, rate);
		CHECK("a record starts", classic_sd_synth_init(&s, rec, 6, &mem) == 0 && !s.ended);
		for (t = 0; t < 4; t++)
			classic_sd_synth_tick(&s, out + t * CLASSIC_SD_TICK_SAMPLES);
		CHECK("the first note has its frequency", fabs(frequency(out, sizeof out) - 440) < 9);
		CHECK("four ticks are taken from the duration in the record", classic_get16(ft) == 46);
		classic_put32(ft + 2, rate * 3);
		for (t = 0; t < 4; t++)
			classic_sd_synth_tick(&s, out + t * CLASSIC_SD_TICK_SAMPLES);
		CHECK("a changed rate is heard from the next tick", fabs(frequency(out, sizeof out) - 1320) < 27);
		classic_put32(ft + 34, 0x1100);
		classic_sd_synth_tick(&s, out);
		for (i = 0; i < CLASSIC_SD_TICK_SAMPLES && out[i] == 0x80; i++)
			;
		CHECK("a changed wave is heard from the next tick", i == CLASSIC_SD_TICK_SAMPLES);
		classic_put32(ft + 34, 0x1000);
		classic_put32(ft + 2, 0);
		classic_put32(ft + 6, 64);
		classic_sd_synth_tick(&s, out);
		CHECK("the phase is the number of a byte of the wave", out[0] == (arena[64] + 3 * 0x80) / 4);
		classic_put32(ft + 6, 192);
		classic_sd_synth_tick(&s, out);
		CHECK("a changed phase is heard from the next tick", out[0] == (arena[192] + 3 * 0x80) / 4);
		for (t = 0; t < 200; t++) {
			classic_put16(ft, 10);
			classic_sd_synth_tick(&s, out);
		}
		CHECK("a duration that is stored again and again keeps the sound going", !s.ended);
		for (t = 0; !s.ended && t < 100; t++)
			classic_sd_synth_tick(&s, out);
		CHECK("it ends when the last one is over", t == 9 && classic_get16(ft) == 0);
		err = render(rec, 6, &mem, &pcm, &n);
		CHECK("the record plays again for its first duration", err == 0 && n == 50 * CLASSIC_SD_TICK_SAMPLES);
		free(pcm);
		classic_put16(ft, 50);
		classic_sd_synth_init(&s, rec, 6, &mem);
		classic_sd_synth_tick(&s, out);
		classic_put16(ft, 0);
		classic_sd_synth_tick(&s, out);
		CHECK("a duration of 0 ends the sound", s.ended);
		err = render(rec, 6, &mem, &pcm, &n);
		CHECK("a record with a duration of 0 from the program plays nothing", err == 0 && n == 0);
	}
	classic_put16(rec, 1);
	classic_put32(rec + 2, 0x9000);
	err = render(rec, 6, &mem, &pcm, &n);
	CHECK("a four-tone record outside memory is paramErr", err == -50 && pcm == NULL);
	err = render(rec, 4, &mem, &pcm, &n);
	CHECK("a four-tone record that is too short is paramErr", err == -50);

	/* free form: the bytes are the samples; fcount (Fixed) is the speed, 1.0 the sampling rate of the hardware */
	{
		static const struct { uint32_t fcount; size_t want_n; } ff[] = { { 0x10000, 100 }, { 0x20000, 50 }, { 0x8000, 200 }, { 0, 100 } };
		uint8_t buf[6 + 100];

		for (i = 0; i < sizeof ff / sizeof ff[0]; i++) {
			unsigned k;

			classic_put16(buf, 0);
			classic_put32(buf + 2, ff[i].fcount);
			for (k = 0; k < 100; k++)
				buf[6 + k] = (uint8_t)k;
			err = render(buf, sizeof buf, NULL, &pcm, &n);
			CHECK("a free-form record renders", err == 0 && n == ff[i].want_n);
			CHECK("its samples are the record's bytes at the speed of fcount", pcm && pcm[0] == 0 && (ff[i].fcount == 0x20000 ? pcm[1] == 2 : ff[i].fcount == 0x8000 ? pcm[2] == 1 : pcm[1] == 1));
			free(pcm);
		}
		{
			uint8_t big[6 + 1000], out[CLASSIC_SD_TICK_SAMPLES];
			struct classic_sd_synth s;

			memset(big, 0x80, sizeof big);
			classic_put16(big, 0);
			classic_put32(big + 2, 0x10000);
			classic_sd_synth_init(&s, big, sizeof big, NULL);
			classic_sd_synth_tick(&s, out);
			big[6 + 370] = 0x55;
			classic_sd_synth_tick(&s, out);
			CHECK("a free-form record can be filled ahead of the place that plays", out[0] == 0x55);
		}
		err = render(buf, 4, NULL, &pcm, &n);
		CHECK("a free-form record shorter than its header is paramErr", err == -50);
	}
	/* bad mode */
	classic_put16(rec, 2);
	CHECK("a mode that is not one of the three is paramErr", render(rec, 8, &mem, &pcm, &n) == -50);
	CHECK("a record shorter than its mode word is paramErr", render(rec, 1, &mem, &pcm, &n) == -50);

	/* the unit */
	{
		int16_t ref = 0;
		static const uint8_t ok[] = { 6, '.', 'S', 'o', 'u', 'n', 'd' }, lower[] = { 6, '.', 's', 'O', 'U', 'N', 'D' };
		static const uint8_t longer[] = { 7, '.', 'S', 'o', 'u', 'n', 'd', 's' }, bare[] = { 5, 'S', 'o', 'u', 'n', 'd' }, other[] = { 5, '.', 'A', 'I', 'N', 'p' };

		CHECK("the Sound Driver is reference number -4", classic_sd_is_driver(-4) && !classic_sd_is_driver(-5) && !classic_sd_is_driver(3));
		CHECK("PBOpen of .Sound answers -4", classic_sd_open_by_name(ok, &ref) == 1 && ref == -4);
		CHECK("the name is compared without regard to case", classic_sd_open_by_name(lower, &ref) == 1);
		CHECK("other names are not the driver", !classic_sd_open_by_name(longer, &ref) && !classic_sd_open_by_name(bare, &ref) && !classic_sd_open_by_name(other, &ref)
			&& !classic_sd_open_by_name(NULL, &ref));
	}

	/* the calls: parameter blocks in low memory (the record's address is a 32-bit field) */
	{
		uint8_t *low = mmap((void *)(uintptr_t)LOW_AT, 65536, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		uint8_t *pb = low, *pc = low + 128, *srec = low + 256;
		unsigned t, loud = 0;

		if (low == MAP_FAILED || low != (uint8_t *)(uintptr_t)LOW_AT) {
			printf("SKIP: no low memory\n");
			return 77;
		}
		classic_sd_set_sink(sink);
		memset(srec, 0, 64);
		classic_put16(srec, (uint16_t)-1);
		put_tone(srec, 0, 1780, 255, 8);
		classic_put32(pb + 32, (uint32_t)(uintptr_t)srec);
		classic_put32(pb + 36, 2 + 6 * 2);
		classic_put16(pb + 24, (uint16_t)-4);
		err = classic_sd_write(pb, 1);
		CHECK("an asynchronous write returns at once", err == 0 && classic_get16(pb + 16) == 1);
		CHECK("status says a sound is playing", classic_sd_status(pc) == 0 && classic_get16(pc + 28) == 1);
		tick_n(7);
		CHECK("the sound is still playing after seven of its eight ticks", classic_get16(pb + 16) == 1);
		tick_n(1);
		CHECK("it ends with the eighth: ioResult 0 and ioActCount the length", classic_get16(pb + 16) == 0 && classic_get32(pb + 40) == 14);
		CHECK("status says nothing plays", classic_sd_status(pc) == 0 && classic_get16(pc + 28) == 0);
		tick_n(8);
		for (t = 0; t < heard_n && t < sizeof heard; t++)
			if (heard[t] != 0x80)
				loud = 1;
		CHECK("the hardware sent the sound to the sink in whole runs of ticks", heard_n % (4 * 370) == 0 && heard_n >= 8 * 370 && loud);
		CHECK("the sink's samples have the tone's frequency", fabs(frequency(heard, 8 * 370) - 440.1) < 10);

		/* the volume: control code 2 with the level in the first word of csParam, 0 to 7, scales the output; 0 mutes */
		heard_n = 0;
		classic_put16(pc + 26, 2);
		classic_put16(pc + 28, 0);
		CHECK("the volume call succeeds", classic_sd_control(pc) == 0);
		classic_put16(pb + 16, 0);
		classic_sd_write(pb, 1);
		tick_n(12);
		{
			unsigned hi = 0;

			for (t = 0; t < heard_n && t < sizeof heard; t++)
				hi = heard[t] > hi ? heard[t] : hi;
			CHECK("at volume 0 the sink hears silence (or nothing)", hi <= 0x80);
		}
		heard_n = 0;
		classic_put16(pc + 28, 4);
		classic_sd_control(pc);
		classic_put16(pb + 16, 0);
		classic_sd_write(pb, 1);
		tick_n(12);
		{
			unsigned hi = 0;

			for (t = 0; t < heard_n && t < sizeof heard; t++)
				hi = heard[t] > hi ? heard[t] : hi;
			CHECK("at volume 4 of 7 the swing of 127 is 72", hi == 0x80 + 127 * 4 / 7);
		}
		classic_put16(pc + 28, 0x0107);
		CHECK("only the low three bits of the level count (7)", classic_sd_control(pc) == 0);
		classic_put16(pc + 26, 99);
		CHECK("an unknown control code is controlErr", classic_sd_control(pc) == -17 && classic_get16(pc + 16) == (uint16_t)-17);

		/* kill: the sound that plays ends with abortErr */
		classic_put16(pb + 16, 0);
		classic_sd_write(pb, 1);
		tick_n(2);
		CHECK("a sound plays", classic_get16(pb + 16) == 1);
		CHECK("killIO succeeds", classic_sd_kill(pc) == 0);
		CHECK("the sound's result is abortErr", classic_get16(pb + 16) == (uint16_t)-27);
		CHECK("nothing plays after a kill", classic_sd_status(pc) == 0 && classic_get16(pc + 28) == 0);
		classic_put16(pc + 26, 1);
		classic_put16(pb + 16, 0);
		classic_sd_write(pb, 1);
		CHECK("control code 1 is killIO too", classic_sd_control(pc) == 0 && classic_get16(pb + 16) == (uint16_t)-27);
		/* a synchronous write plays the sound itself when no hardware thread runs, and answers 0 */
		classic_put32(pb + 36, 2 + 6 * 2);
		err = classic_sd_write(pb, 0);
		CHECK("a synchronous write returns when the sound has played", err == 0 && classic_get16(pb + 16) == 0);
		/* a record with a bad mode: paramErr in ioResult, nothing queued */
		classic_put16(srec, 7);
		err = classic_sd_write(pb, 1);
		CHECK("a bad record is paramErr in the block", err == -50 && classic_get16(pb + 16) == (uint16_t)-50);
		classic_put32(pb + 32, 0);
		CHECK("a NIL buffer is paramErr", classic_sd_write(pb, 1) == -50);
	}

	/* the hardware reads the main sound buffer that SoundBase points to, whoever wrote it: a program that fills it itself (a 440 Hz square wave, the
	   high byte of each of the 370 words, a new run every tick) is heard at the sink, scaled by SdVolume, and a program with SoundBase 0 cannot hurt low memory */
	{
		uint8_t *low = mmap((void *)(uintptr_t)LOW2_AT, 65536 * 2, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
		struct classic_glue_env e;
		uint8_t *buffer;
		unsigned t, hi = 0, lo = 255;
		size_t phase = 0;

		if (low == MAP_FAILED || low != (uint8_t *)(uintptr_t)LOW2_AT) {
			printf("SKIP: no low memory\n");
			return 77;
		}
		memset(&e, 0, sizeof e);
		e.lowmem = (uint32_t)(uintptr_t)low;  /* the block that stands for the addresses below 64 KiB */
		buffer = low + 65536;
		classic_sd_bind(&e);
		classic_sd_set_sink(sink);
		classic_put32(low + 0x266, (uint32_t)(uintptr_t)buffer);  /* SoundBase */
		low[0x260] = 7;                                           /* SdVolume */
		memset(buffer, 0x80, 740);
		tick_n(4);  /* what the earlier sounds left in the run of ticks that the sink gets */
		heard_n = 0;
		for (t = 0; t < 12; t++) {
			for (i = 0; i < 370; i++, phase++)
				buffer[2 * i] = (uint8_t)(((size_t)(phase / 25.3)) % 2 ? 0x40 : 0xC0);  /* 440 Hz: half a period is 25.3 samples */
			classic_sd_tick();
		}
		CHECK("the sink hears what the program wrote into the main buffer", heard_n == 12 * 370 && fabs(frequency(heard, heard_n) - 440) < 10);
		for (i = 0; i < heard_n; i++) {
			hi = heard[i] > hi ? heard[i] : hi;
			lo = heard[i] < lo ? heard[i] : lo;
		}
		CHECK("at full volume it is unchanged", hi == 0xC0 && lo == 0x40);
		heard_n = 0;
		low[0x260] = 3;
		for (t = 0; t < 8; t++) {
			for (i = 0; i < 370; i++, phase++)
				buffer[2 * i] = (uint8_t)(((size_t)(phase / 25.3)) % 2 ? 0x40 : 0xC0);
			classic_sd_tick();
		}
		for (hi = 0, i = 0; i < heard_n; i++)
			hi = heard[i] > hi ? heard[i] : hi;
		CHECK("at SdVolume 3 the swing of 64 is 27", heard_n == 8 * 370 && hi == 0x80 + 64 * 3 / 7);
		/* the driver's own sound goes through the same buffer: SoundPtr and CurPitch are set while a square wave plays and cleared after */
		heard_n = 0;
		low[0x260] = 7;
		{
			uint8_t *pb = low + 4096, *rec = low + 4352;

			memset(pb, 0, 128);
			memset(rec, 0, 64);
			classic_put16(rec, (uint16_t)-1);
			put_tone(rec, 0, 1780, 255, 4);
			classic_put32(pb + 32, (uint32_t)(uintptr_t)rec);
			classic_put32(pb + 36, 14);
			classic_put16(pb + 24, (uint16_t)-4);
			classic_sd_write(pb, 1);
			CHECK("CurPitch holds the count of the square wave that plays", classic_get16(low + 0x280) == 1780);
			tick_n(3);
			CHECK("the driver's sound is in the main buffer, in the high bytes", buffer[0] != 0x80 || buffer[2] != 0x80 || buffer[4] != 0x80);
			tick_n(1);
			CHECK("SoundLevel holds its amplitude", low[0x27F] == 255);
			CHECK("CurPitch is 0 again when the sound ends", classic_get16(low + 0x280) == 0 && classic_get16(pb + 16) == 0);
		}
		tick_n(8);
		heard_n = 0;
		tick_n(8);
		for (i = 0; i < 370 && buffer[2 * i] == 0x80; i++)
			;
		CHECK("after the end of a sound the main buffer is silent, its last tick does not repeat", i == 370 && heard_n == 0);
		/* control code 3: the amplitude of the square wave that plays */
		{
			uint8_t *pb = low + 4096, *pc = low + 4480, *rec = low + 4352;

			classic_put16(rec + 6, 20);
			classic_sd_write(pb, 1);
			tick_n(1);
			CHECK("the amplitude of the record", buffer[0] == 0x80 + 127);
			memset(pc, 0, 64);
			classic_put16(pc + 26, 3);
			classic_put16(pc + 28, 100);
			CHECK("the amplitude call succeeds", classic_sd_control(pc) == 0 && low[0x27F] == 100);
			tick_n(1);
			for (hi = 0, i = 0; i < 370; i++)
				hi = buffer[2 * i] > hi ? buffer[2 * i] : hi;
			CHECK("the new amplitude is heard from the next tick, and the sound goes on", hi == 0x80 + 50 && classic_get16(pb + 16) == 1);
			tick_n(18);
			CHECK("it lasts as long as the record says", classic_get16(pb + 16) == 0);
		}
		/* two writes: the second begins when the first has ended, with what its record holds then */
		{
			uint8_t *pb = low + 4096, *pb2 = low + 4608, *rec2 = low + 4736;

			classic_put16(low + 4352 + 6, 3);
			memset(pb2, 0, 128);
			memset(rec2, 0, 64);
			classic_put16(rec2, (uint16_t)-1);
			put_tone(rec2, 0, 1780, 60, 4);
			classic_put32(pb2 + 32, (uint32_t)(uintptr_t)rec2);
			classic_put32(pb2 + 36, 14);
			classic_sd_write(pb, 1);
			classic_sd_write(pb2, 1);
			tick_n(3);
			CHECK("the first sound has ended, the second waits", classic_get16(pb + 16) == 0 && classic_get16(pb2 + 16) == 1);
			classic_put16(rec2 + 4, 200);
			tick_n(1);
			CHECK("the second follows at once", buffer[0] == 0x80 + 100);
			tick_n(3);
			CHECK("and ends after its own duration", classic_get16(pb2 + 16) == 0);
			tick_n(1);
		}
		/* SoundBase 0 (the global of a program whose image gave none): the hardware reads nothing and the low memory is not touched */
		classic_put32(low + 0x266, 0);
		classic_put16(low + 0x28E, 0x7FFF);
		tick_n(8);
		CHECK("with SoundBase 0 the tick leaves low memory alone", classic_get16(low + 0x28E) == 0x7FFF);
		classic_sd_bind(NULL);
	}

	free(arena);
	printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
