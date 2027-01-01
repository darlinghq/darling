// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Sound Tool Set and the Note Synthesizer: guest programs make the calls, and the samples are compared with the waves

#include "iigs_hardware.h"
#include "iigs_sound.h"
#include "tool_test.h"

#include <math.h>

#define CALLER (&f->c)
enum {
	ROUTINE = 0x030100, COUNT = 0x030200, LOOP = 0x030300, DATA = 0x030400, INSTRUMENT = 0x030500, WAVE = 0x034000, SEQUENCE = 0x031000,
	PAGE = 0x2000, SECOND = IIGS_DOC_RATE, MOST = 3 * SECOND,
};
enum { FREE_FORM = 1, UNIT = 512 /* the frequency at which a buffer goes by with a byte for each sample */ };

struct fixture {
	struct machine m;
	struct caller c;
	struct iigs_doc doc;
	struct iigs_audio audio;
	struct iigs_sound sound;
	int16_t samples[MOST];
};

static uint8_t *ram(struct fixture *f, uint32_t address)
{
	return f->m.memory->ram + address;
}

static struct fixture *make_fixture(void)
{
	struct fixture *f = calloc(1, sizeof(*f));
	uint32_t handle;
	CHECK(f);
	f->m = machine();
	f->c.memory = f->m.memory;
	f->c.dispatch.mm = f->m.mm;
	f->c.dispatch.launch.owner = f->m.id;
	iigs_doc_start(&f->doc);
	f->audio.memory = f->m.memory;
	f->sound = (struct iigs_sound){.memory = f->m.memory, .doc = &f->doc, .audio = &f->audio};
	CHECK(iigs_audio_register(&f->audio, &f->c.dispatch) && iigs_sound_register(&f->sound, &f->c.dispatch));
	CHECK(!iigs_mm_allocate(f->m.mm, 0x8000, f->m.id, IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS, ENTRY, &handle));
	/* INC COUNT, with a data bank of 0: LDA long; INC A; STA long; RTL */
	const uint8_t code[] = {0xaf, 0x00, 0x02, 0x03, 0x1a, 0x8f, 0x00, 0x02, 0x03, 0x6b};
	memcpy(ram(f, ROUTINE), code, sizeof(code));
	memcpy(ram(f, LOOP), (const uint8_t[]){0x80, 0xfe}, 2); /* BRA * */
	return f;
}

static void destroy_fixture(struct fixture *f)
{
	iigs_audio_close(&f->audio);
	iigs_sound_close(&f->sound);
	CHECK(!iigs_doc_sounds(&f->doc));
	destroy(&f->m);
	free(f);
}

static void parameters(struct fixture *f, uint32_t at, uint32_t wave, unsigned pages, unsigned frequency, unsigned buffer, unsigned size,
	uint32_t next, unsigned volume)
{
	put(&f->c, at, 4, wave);
	put(&f->c, at + 4, 2, pages);
	put(&f->c, at + 6, 2, frequency);
	put(&f->c, at + 8, 2, buffer);
	put(&f->c, at + 10, 2, size);
	put(&f->c, at + 12, 4, next);
	put(&f->c, at + 16, 2, volume);
}

/* A wave without zeros that does not repeat soon */
static uint8_t wave_byte(unsigned i)
{
	unsigned value = (i * 37 + i / 256 * 11) % 255 + 1;
	return (uint8_t)(value == 0x80 ? 0x81 : value);
}

static int sample_of(uint8_t byte, unsigned volume)
{
	return (byte - 0x80) * (int)volume / 4;
}

/* The samples follow the wave from the first one that is not silent on, and silence follows. A swap from the odd
 * oscillator to the even one after a zero takes a sample. */
static void compare(const struct fixture *f, unsigned from, unsigned first, unsigned count, unsigned volume)
{
	unsigned at = from;
	while (at < from + 4 && !f->samples[at])
		++at;
	for (unsigned i = first; i < first + count; ++i, ++at) {
		if (f->samples[at] != sample_of(wave_byte(i), volume))
			fprintf(stderr, "sample %u is %d and not %d\n", i, f->samples[at], sample_of(wave_byte(i), volume));
		CHECK(f->samples[at] == sample_of(wave_byte(i), volume));
	}
}

static bool silent(const struct fixture *f, unsigned from, unsigned count)
{
	for (unsigned i = from; i < from + count; ++i) {
		if (f->samples[i])
			return false;
	}
	return true;
}

static void calls(struct fixture *f)
{
	/* The Sound Tool Set */
	OK(0108, NORMAL);
	CHECK(OK(0408, NORMAL) == 0x0303 && OK(0608, NORMAL) == 0);
	parameters(f, DATA, WAVE, 1, UNIT, 0x4000, 0, 0, 255);
	ERR(0E08, EDGE, 0x0812, FREE_FORM, DATA);
	ERR(1508, EDGE, 0x0812, FREE_FORM, DATA);
	f->sound.doc = NULL;
	ERR(0208, EDGE, 0x0810, PAGE);
	ERR(0908, EDGE, 0x0810, WAVE, 0, 1);
	ERR(0A08, EDGE, 0x0810, WAVE, 0, 1);
	OK(0D08, EDGE, 0, 3);
	CHECK(OK(0C08, EDGE, 3) == 0);
	OK(1708, EDGE, DATA);
	OK(1808, EDGE, DATA);
	iigs_sound_render(&f->sound, f->samples, 100);
	CHECK(silent(f, 0, 100));
	f->sound.doc = &f->doc;
	OK(0208, NORMAL, PAGE);
	ERR(0208, EDGE, 0x0818, PAGE);
	CHECK(OK(0608, EDGE) == 0xffff);
	for (unsigned i = 0; i < 1000; ++i)
		*ram(f, WAVE + i) = wave_byte(i);
	OK(0908, NORMAL, WAVE, 0xfc18, 1000);
	CHECK(!memcmp(f->doc.ram + 0xfc18, ram(f, WAVE), 1000));
	ERR(0908, EDGE, 0x0811, WAVE, 0xfc19, 1000);
	OK(0A08, NORMAL, WAVE + 0x1000, 0xfc18, 1000);
	CHECK(!memcmp(ram(f, WAVE), ram(f, WAVE + 0x1000), 1000));
	ERR(0A08, EDGE, 0x0811, WAVE, 0xffff, 2);
	ERR(0A08, EDGE, 0x0811, 0xfffff0, 0, 100);
	/* Volumes of a generator and of the system */
	OK(0D08, NORMAL, 0x73, 4);
	CHECK(OK(0C08, NORMAL, 4) == 0x73 && f->doc.reg[0x48] == 0x73 && f->doc.reg[0x49] == 0x73);
	OK(0D08, NORMAL, 0x7f, 15);
	CHECK((OK(0C08, NORMAL, 99) & 0xf0) == 0x70 && (f->doc.control & 15) == 7);
	OK(0D08, NORMAL, 0xff, 15);
	/* The registers of an oscillator */
	const uint8_t block[14] = {8, 0xc5, 1, 2, 3, 4, 0x11, 6, 7, 8, 9, 10, 0x13, 12};
	memcpy(ram(f, DATA + 64), block, sizeof(block));
	OK(1708, NORMAL, DATA + 64);
	CHECK(f->doc.reg[10] == 1 && f->doc.reg[0x20 + 11] == 8 && f->doc.reg[0xab] == 0x13 && f->doc.reg[0xca] == 6);
	memset(ram(f, DATA + 64), 0, 14);
	*ram(f, DATA + 65) = 0x85;
	OK(1808, NORMAL, DATA + 64);
	CHECK(*ram(f, DATA + 64) == 8 && !memcmp(ram(f, DATA + 66), block + 2, 6) && !*ram(f, DATA + 72));
	CHECK(OK(1108, NORMAL, 5) == 0x0805 && OK(1008, NORMAL) == 1u << 5 && *ram(f, PAGE + 0x50) == 8 && *ram(f, PAGE + 0x51) == 5);
	OK(0F08, NORMAL, 0xffff);
	CHECK(OK(1108, NORMAL, 5) == 5 && OK(1008, EDGE) == 0);
	ERR(1108, EDGE, 0x0813, 15);
	ERR(1408, EDGE, 0x0813, 15);
	ERR(0E08, EDGE, 0x0813, 15 << 8 | FREE_FORM, DATA);
	ERR(0E08, EDGE, 0x0814, 2, DATA);
	ERR(1508, EDGE, 0x0814, 8, DATA);
	OK(0E08, NORMAL, FREE_FORM, 0xffffff); /* a block that cannot be read is a sound without samples */
	iigs_sound_render(&f->sound, f->samples, 100);
	CHECK(silent(f, 0, 100) && OK(1408, NORMAL, 0) == 0xffff);
	OK(1508, NORMAL, FREE_FORM, DATA);
	OK(1608, NORMAL, 1);
	OK(0F08, EDGE, 1);
	OK(1608, EDGE, 0);
	uint32_t table = OK(0B08, NORMAL);
	CHECK(OK(0B08, EDGE) == table && iigs_read(ram(f, table + 0x18), 4) > table);
	OK(0508, NORMAL);
	CHECK(OK(0608, NORMAL) == 0);

	/* The Note Synthesizer */
	OK(0119, NORMAL);
	CHECK(OK(0419, NORMAL) == 0x0104 && OK(0619, NORMAL) == 0);
	ERR(0319, EDGE, 0x1923);
	ERR(0919, EDGE, 0x1923, 64);
	ERR(0A19, EDGE, 0x1923, 0);
	ERR(0B19, EDGE, 0x1923, 0, 60, 100, INSTRUMENT);
	OK(0C19, EDGE, 0, 60);
	OK(0D19, EDGE);
	ERR(0E19, EDGE, 0x1923, 100);
	ERR(0F19, EDGE, 0x1923, 0);
	ERR(0219, EDGE, 0x1902, 500, 0);
	OK(0208, NORMAL, PAGE);
	OK(0219, NORMAL, 0, 0);
	ERR(0219, EDGE, 0x1901, 500, 0);
	CHECK(OK(0619, EDGE) == 0xffff);
	CHECK(OK(0E19, NORMAL, 250) == 500 && OK(0E19, NORMAL, 0) == 250 && OK(0E19, NORMAL, 500) == 500);
	CHECK(OK(0F19, NORMAL, ROUTINE) == 0 && OK(0F19, NORMAL, 0) == ROUTINE);
	/* Priorities: 14 generators, then those of lower priority, and never a locked one */
	for (unsigned i = 0; i < 14; ++i)
		CHECK(OK(0919, NORMAL, i ? 40 : 30) == i);
	ERR(0919, EDGE, 0x1921, 30);
	CHECK(OK(0919, NORMAL, 128) == 0);
	CHECK(OK(0919, NORMAL, 128) == 1);
	OK(0A19, NORMAL, 0);
	CHECK(OK(0919, NORMAL, 1) == 0);
	ERR(0A19, EDGE, 0x1922, 14);
	ERR(0B19, EDGE, 0x1922, 14, 60, 100, INSTRUMENT);
	OK(0B19, NORMAL, 0, 60, 100, 0xffffff);
	OK(0C19, NORMAL, 0, 60);
	OK(0C19, NORMAL, 14, 60);
	OK(0D19, NORMAL);
	CHECK(OK(1008, NORMAL) == 0);
	OK(0319, NORMAL);
	OK(0119, EDGE);
	OK(0419, EDGE);
	OK(0519, NORMAL);
	OK(0519, EDGE);
	check_coverage(&f->c, 0x19);
	OK(0308, NORMAL);
	OK(0308, EDGE);
	OK(0108, EDGE);
	OK(0408, EDGE);
	OK(0508, EDGE);
	check_coverage(&f->c, 0x08);
}

/* The Free-Form Synthesizer */
static void waves(struct fixture *f)
{
	for (unsigned i = 0; i < 0x3000; ++i)
		*ram(f, WAVE + i) = wave_byte(i);
	OK(0208, NORMAL, PAGE);
	/* A wave of nine pages through buffers of one and of four pages. The end is in a buffer that is full, and in one that is not. */
	for (unsigned size = 0; size < 3; size += 2) {
		parameters(f, DATA, WAVE, 9, UNIT, 0x4000, size, 0, 200);
		OK(0E08, NORMAL, 3 << 12 | 2 << 8 | FREE_FORM, DATA);
		CHECK(OK(1008, NORMAL) == 4 && OK(1408, NORMAL, 2) == 0 && OK(1108, NORMAL, 2) == 0x8132);
		iigs_sound_render(&f->sound, f->samples, 2400);
		compare(f, 0, 0, 2304, 200);
		CHECK(silent(f, 2310, 90) && OK(1008, NORMAL) == 0 && OK(1408, NORMAL, 2) == 0xffff && !iigs_doc_sounds(&f->doc));
	}
	/* A zero is the end, at the start of a buffer too, and the next block follows with its own frequency and volume. */
	static const unsigned ends[] = {0, 100, 255, 256, 700};
	for (unsigned i = 0; i < 5; ++i) {
		uint8_t before = *ram(f, WAVE + ends[i]);
		*ram(f, WAVE + ends[i]) = 0;
		parameters(f, DATA, WAVE, 9, UNIT, 0x4000, 0, DATA + 32, 200);
		parameters(f, DATA + 32, WAVE + 0x1000, 2, UNIT, 0x6000, 1, 0, 100);
		OK(0E08, NORMAL, FREE_FORM, DATA);
		iigs_sound_render(&f->sound, f->samples, 1400);
		if (ends[i])
			compare(f, 0, 0, ends[i], 200);
		compare(f, ends[i], 0x1000, 512, 100);
		CHECK(silent(f, ends[i] + 520, 100) && OK(1008, NORMAL) == 0);
		*ram(f, WAVE + ends[i]) = before;
	}
	/* A ring plays until it is stopped, and SetSoundVolume lasts. */
	parameters(f, DATA, WAVE, 1, UNIT, 0x4000, 0, DATA, 200);
	OK(0E08, NORMAL, 14 << 8 | FREE_FORM, DATA);
	CHECK(OK(1108, NORMAL, 14) == 0x010e);
	iigs_sound_render(&f->sound, f->samples, 10000);
	CHECK(OK(1408, NORMAL, 14) == 0);
	OK(0F08, NORMAL, 1 << 14);
	iigs_sound_render(&f->sound, f->samples, 100);
	CHECK(silent(f, 0, 100));
	/* Set up now, play later; twice as fast */
	parameters(f, DATA, WAVE, 4, 2 * UNIT, 0x4000, 0, 0, 200);
	OK(1508, NORMAL, 1 << 8 | FREE_FORM, DATA);
	iigs_sound_render(&f->sound, f->samples, 100);
	CHECK(silent(f, 0, 100) && OK(1008, NORMAL) == 2 && OK(1408, NORMAL, 1) == 0xffff);
	OK(1608, NORMAL, 0x7fff);
	OK(0D08, NORMAL, 40, 1);
	iigs_sound_render(&f->sound, f->samples, 600);
	CHECK(f->samples[1] == sample_of(wave_byte(0), 40) || f->samples[0] == sample_of(wave_byte(0), 40));
	CHECK(!silent(f, 490, 20) && silent(f, 520, 80) && !OK(1008, NORMAL));
	/* A size of 0 is 65,536 pages: more than there is memory. The wave ends with it. */
	parameters(f, DATA, 0xdf0000, 0, 0xffff, 0x4000, 0, 0, 200);
	memset(ram(f, 0xdf0000), 0x90, 0x10000);
	OK(0E08, NORMAL, FREE_FORM, DATA);
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(!OK(1408, NORMAL, 0) || OK(1408, NORMAL, 0) == 0xffff);
	OK(0308, NORMAL);
	CHECK(!iigs_doc_sounds(&f->doc));
}

/* An instrument with a wave of one turn in a page: so many segments, each with a level and a step */
static void instrument(struct fixture *f, const unsigned (*segments)[2], unsigned count, unsigned release)
{
	uint8_t bytes[32 + 2 * 6] = {0};
	for (unsigned i = 0; i < 8; ++i) {
		bytes[3 * i] = (uint8_t)(i < count ? segments[i][0] : 0);
		iigs_write(bytes + 3 * i + 1, 2, i < count ? segments[i][1] : 0x7f00);
	}
	bytes[24] = (uint8_t)release;
	bytes[25] = 10; /* less priority when it sustains */
	bytes[26] = 2;  /* semitones of bend */
	bytes[30] = 2;
	/* Up to note 60 an octave higher, then as it is */
	const uint8_t waves[12] = {60, 0x40, 0, 0, 0, 12, 127, 0x40, 0, 0, 0, 0};
	memcpy(bytes + 32, waves, sizeof(waves));
	memcpy(ram(f, INSTRUMENT), bytes, sizeof(bytes));
	for (unsigned i = 0; i < 256; ++i)
		f->doc.ram[0x4000 + i] = (uint8_t)lround(128 + 100 * sin(i * 6.283185307 / 256));
}
#define INSTRUMENT_OF(release, ...) instrument(f, (const unsigned[][2]){__VA_ARGS__}, sizeof((const unsigned[][2]){__VA_ARGS__}) / 8, release)

/* Hertz, by the turns in the samples */
static double pitch(const struct fixture *f, unsigned from, unsigned count)
{
	unsigned turns = 0, first = 0, last = 0;
	for (unsigned i = from + 1; i < from + count; ++i) {
		if (f->samples[i - 1] < 0 && f->samples[i] >= 0) {
			first = turns++ ? first : i;
			last = i;
		}
	}
	CHECK(turns > 2);
	return (double)SECOND * (turns - 1) / (last - first);
}

static int peak(const struct fixture *f, unsigned from, unsigned count)
{
	int most = 0;
	for (unsigned i = from; i < from + count; ++i)
		most = abs(f->samples[i]) > most ? abs(f->samples[i]) : most;
	return most;
}

static bool near(double value, double expected, double part)
{
	if (fabs(value - expected) > expected * part)
		fprintf(stderr, "%f and not %f\n", value, expected);
	return fabs(value - expected) <= expected * part;
}

static void notes(struct fixture *f)
{
	OK(0208, NORMAL, PAGE);
	OK(0219, NORMAL, 500, 0);
	INSTRUMENT_OF(2, {127, 0x7f00}, {111, 0}, {0, 0x0100});
	CHECK(OK(0919, NORMAL, 64) == 0);
	OK(0B19, NORMAL, 0, 69, 127, INSTRUMENT);
	ERR(0B19, EDGE, 0x1924, 0, 69, 127, INSTRUMENT);
	CHECK(OK(1108, NORMAL, 0) == 0x0200 && OK(1408, NORMAL, 0) == 0);
	CHECK(!memcmp(ram(f, PAGE), (const uint8_t[]){2, 0, 69, 127, 64, 0}, 6));
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(near(pitch(f, 0, SECOND), 440, 0.003));
	/* The level stays at the first one until NoteOff, because a step of 0 is the sustain. */
	CHECK(near(peak(f, SECOND / 2, SECOND / 2), 100 * 255 / 4.0, 0.02));
	OK(0C19, NORMAL, 0, 68); /* another note */
	iigs_sound_render(&f->sound, f->samples, 2000);
	CHECK(near(peak(f, 0, 2000), 100 * 255 / 4.0, 0.02));
	/* The release: from 127 down by one in each of 200 updates in a second. 16 steps are 6 decibels, about a half. */
	OK(0C19, NORMAL, 0, 69);
	iigs_sound_render(&f->sound, f->samples, SECOND);
	unsigned step = SECOND / 200;
	CHECK(near(peak(f, 32 * step, step), 100 * 255 / 4.0 / 4, 0.08));
	CHECK(silent(f, 128 * step, step) && OK(1408, NORMAL, 0) == 0xffff && OK(1108, NORMAL, 0) == 0);
	/* The first wave is for the notes up to 60, and is tuned an octave higher. The volume counts like the envelope. */
	INSTRUMENT_OF(1, {127, 0x7f00}, {0, 0x7f00});
	OK(0B19, NORMAL, 3, 57, 111, INSTRUMENT);
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(silent(f, SECOND / 2, SECOND / 2)); /* the segments go on by themselves */
	INSTRUMENT_OF(7, {127, 0x7f00}, {127, 0});
	OK(0B19, NORMAL, 3, 57, 111, INSTRUMENT);
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(near(pitch(f, 0, SECOND), 440, 0.003) && near(peak(f, 0, SECOND), 100 * 127 / 4.0, 0.03));
	/* The bend in the control block: two semitones up */
	*ram(f, PAGE + 0x34) = 127;
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(near(pitch(f, 1000, SECOND - 1000), 440 * pow(2, 2 / 12.0), 0.003));
	*ram(f, PAGE + 0x34) = 0;
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(near(pitch(f, 1000, SECOND - 1000), 440 * pow(2, -2 / 12.0), 0.003));
	/* NoteOff right after NoteOn is still heard. */
	OK(0D19, NORMAL);
	INSTRUMENT_OF(1, {127, 0x7f00}, {0, 0x0400});
	CHECK(OK(0919, NORMAL, 64) == 0);
	OK(0B19, NORMAL, 0, 69, 127, INSTRUMENT);
	OK(0C19, NORMAL, 0, 69);
	iigs_sound_render(&f->sound, f->samples, SECOND);
	CHECK(peak(f, 0, 200) > 5000 && silent(f, SECOND / 2, 100));
	/* A free-form sound cannot have the generator of a note, and a note not that of such a sound. */
	*ram(f, WAVE) = 0x90;
	parameters(f, DATA, WAVE, 1, 1, 0x4000, 0, 0, 255);
	CHECK(OK(0919, NORMAL, 64) == 0);
	ERR(0E08, EDGE, 0x0815, FREE_FORM, DATA);
	OK(0E08, NORMAL, 1 << 8 | FREE_FORM, DATA);
	CHECK(OK(0919, NORMAL, 64) == 2);
	/* The clock of the MIDI Tool Set takes one, and gives it back. */
	CHECK(!iigs_notes_reserve_clock(&f->sound) && OK(1108, NORMAL, 3) == 0x0403 && f->doc.ram[0] == 1);
	ERR(0A19, EDGE, 0x1922, 3);
	OK(0F08, NORMAL, 0xffff);
	CHECK(OK(1008, NORMAL) == 8);
	iigs_notes_release_clock(&f->sound);
	CHECK(!OK(1008, NORMAL));
	OK(0319, NORMAL);
}

static void run_routines(struct fixture *f)
{
	struct iigs_cpu *cpu = &f->c.cpu;
	iigs_cpu_reset(cpu, f->m.memory);
	iigs_dispatch_install(&f->c.dispatch, cpu);
	cpu->e = false;
	cpu->p = 0;
	cpu->s = TOOL_STACK;
	cpu->pbr = LOOP >> 16;
	cpu->pc = (uint16_t)LOOP;
	CHECK(iigs_audio_run_routines(&f->audio, cpu));
	CHECK(iigs_cpu_run(cpu, 20000) == IIGS_STOP_BUDGET && cpu->s == TOOL_STACK && !f->audio.waiting && !cpu->p);
}

/* The update routine of the program, and a sequence that plays notes */
static void sequence(struct fixture *f)
{
	/* The update routine begins with registers of 16 bits: LDA #$1234, LDX #$5678 and what they store. */
	const uint32_t seen = DATA, code = ROUTINE + 0x40;
	const uint8_t widths[] = {0xa9, 0x34, 0x12, 0x8f, (uint8_t)seen, (uint8_t)(seen >> 8), (uint8_t)(seen >> 16), 0xa2, 0x78, 0x56, 0x8a,
		0x8f, (uint8_t)(seen + 2), (uint8_t)((seen + 2) >> 8), (uint8_t)((seen + 2) >> 16), 0x6b};
	memcpy(ram(f, code), widths, sizeof(widths));
	OK(0208, NORMAL, PAGE);
	OK(0219, NORMAL, 250, code);
	iigs_sound_render(&f->sound, f->samples, SECOND / 10);
	run_routines(f);
	CHECK(iigs_read(ram(f, seen), 2) == 0x1234 && iigs_read(ram(f, seen + 2), 2) == 0x5678);
	OK(0319, NORMAL);
	OK(0308, NORMAL);

	OK(0208, NORMAL, PAGE);
	OK(0219, NORMAL, 250, ROUTINE);
	for (unsigned i = 0; i < 10; ++i) {
		iigs_sound_render(&f->sound, f->samples, SECOND / 10);
		run_routines(f);
	}
	CHECK(abs((int)*ram(f, COUNT) - 100) <= 1);
	/* A program that does not run is not flooded. */
	iigs_sound_render(&f->sound, f->samples, MOST);
	CHECK(f->audio.waiting == 64);
	run_routines(f);
	OK(0319, NORMAL);
	OK(0308, NORMAL);

	/* 100 interrupts in a second, and a tick for every tenth: two notes of a second, one after the other */
	OK(021A, NORMAL, PAGE, 0, 250, 10);
	INSTRUMENT_OF(1, {127, 0x7f00}, {0, 0x7f00});
	INSTRUMENT_OF(7, {127, 0x7f00}, {127, 0});
	put(&f->c, SEQUENCE, 2, 1);
	put(&f->c, SEQUENCE + 2, 4, INSTRUMENT);
	put(&f->c, SEQUENCE + 8, 4, SEQUENCE);
	OK(121A, NORMAL, SEQUENCE + 8);
	OK(0E1A, NORMAL, 64, 0, 0);
	const uint32_t items[] = {
		SEQUENCE + 20, 1, SEQUENCE + 32, UINT32_MAX,
		0, 0x80008000u | 10 << 16 | 69 << 8 | 127, 0x80008000u | 10 << 16 | 81 << 8 | 127, UINT32_MAX,
	};
	for (unsigned i = 0; i < sizeof(items) / sizeof(*items); ++i)
		put(&f->c, SEQUENCE + 16 + 4 * i, 4, items[i]);
	OK(0F1A, NORMAL, 0, 0, SEQUENCE + 16);
	iigs_sound_render(&f->sound, f->samples, MOST);
	CHECK(near(pitch(f, SECOND / 5, SECOND / 2), 440, 0.004) && near(pitch(f, SECOND * 13 / 10, SECOND / 2), 880, 0.004));
	OK(031A, NORMAL);
	CHECK(OK(0608, NORMAL) == 0 && OK(0619, NORMAL) == 0);
}

/* The routines of GetTableAddress, called by guest code, with the registers of the sound hardware */
static void low_level(struct fixture *f)
{
	static struct iigs_hardware hardware;
	/* A write to a register is a use of the chip, and so is the start of a tool set; each is told once. */
	CHECK(!iigs_sound_used(&f->sound));
	iigs_doc_write(&f->doc, 2, 0);
	CHECK(iigs_sound_used(&f->sound) && !iigs_sound_used(&f->sound));
	iigs_doc_read(&f->doc, 0);
	CHECK(!iigs_sound_used(&f->sound));
	OK(0232, NORMAL);
	CHECK(iigs_sound_used(&f->sound) && !iigs_sound_used(&f->sound));
	OK(0332, NORMAL);
	OK(0208, NORMAL, PAGE);
	CHECK(iigs_sound_used(&f->sound) && !iigs_sound_used(&f->sound));
	uint32_t table = OK(0B08, NORMAL);
	iigs_hardware_install(&hardware, f->m.memory, &f->c.cpu);
	f->sound.doc = &hardware.doc;
	uint32_t entry[10];
	for (unsigned i = 0; i < 10; ++i)
		entry[i] = iigs_read(ram(f, table + 4 * i), 4);
	CHECK(*ram(f, entry[6] + 5) == 10 && *ram(f, entry[7] + 11) == 5 && iigs_read(ram(f, entry[8] + 6), 2) == PAGE + 0x30);
	hardware.doc.control = 9;
	uint8_t code[128];
	unsigned at = 0;
#define BYTES(...) do { \
	const uint8_t more[] = {__VA_ARGS__}; \
	memcpy(code + at, more, sizeof(more)); \
	at += sizeof(more); \
} while (0)
#define ROUTINE_AT(i) 0x22, (uint8_t)entry[i], (uint8_t)(entry[i] >> 8), (uint8_t)(entry[i] >> 16)
	BYTES(0xe2, 0x20);                                              /* SEP #$20 */
	BYTES(0xa2, 0x45, 0, 0xa9, 0x77, ROUTINE_AT(1));                /* register $45 = $77 */
	BYTES(0xa9, 0x78, ROUTINE_AT(5));                               /* $46 = $78 */
	BYTES(0xa2, 0x34, 0x12, 0xa9, 0x55, ROUTINE_AT(3));             /* memory $1234 = $55 */
	BYTES(0xa9, 0x56, ROUTINE_AT(5));                               /* $1235 = $56 */
	BYTES(0xa2, 0x45, 0, ROUTINE_AT(0), 0x8d, 0x00, 0x04);          /* register $45 */
	BYTES(0xa2, 0x34, 0x12, ROUTINE_AT(2), 0x8d, 0x01, 0x04);       /* memory $1234 */
	BYTES(0xa2, 0x33, 0x12, ROUTINE_AT(2), ROUTINE_AT(4), 0x8d, 0x02, 0x04); /* the next one after $1233 */
	BYTES(0xa2, 0x33, 0x12, ROUTINE_AT(2), ROUTINE_AT(9), ROUTINE_AT(4), ROUTINE_AT(4), ROUTINE_AT(4), 0x8d, 0x03, 0x04); /* the same again */
	BYTES(0xdb);
	memcpy(ram(f, ENTRY), code, at);
	struct iigs_cpu *cpu = &f->c.cpu;
	iigs_cpu_reset(cpu, f->m.memory);
	cpu->e = false;
	cpu->p = 0;
	cpu->s = TOOL_STACK;
	cpu->pbr = cpu->dbr = ENTRY >> 16;
	cpu->pc = (uint16_t)ENTRY;
	CHECK(iigs_cpu_run(cpu, 5000) == IIGS_STOP_STP && cpu->s == TOOL_STACK);
	CHECK(hardware.doc.reg[0x45] == 0x77 && hardware.doc.reg[0x46] == 0x78 && hardware.doc.ram[0x1234] == 0x55 && hardware.doc.ram[0x1235] == 0x56);
	CHECK(!memcmp(ram(f, DATA), "\x77\x55\x55\x56", 4) || !memcmp(ram(f, DATA), "\x77\x55\x56\x56", 4));
	CHECK((hardware.doc.control & 15) == 9);
	iigs_sound_close(&f->sound);
	f->sound.doc = &f->doc;
}

/* The speech tool sets, as the program calls them that they are known from */
static void speech(struct fixture *f)
{
	static const uint32_t words[2][3] = {{0x0150, 8, 2}, {0x0050, 4, 7}};
	static const char text[] = "\x0b" "3mAHn 1dEY.";
	unsigned lengths[2];
	CHECK(iigs_guest_write(f->m.memory, DATA, text, sizeof(text) - 1));
	/* LoadTools finds both. */
	f->c.dispatch.tools = iigs_tools_create((struct iigs_tools_host){0}, NULL);
	CHECK(f->c.dispatch.tools);
	const uint8_t tools[] = {2, 0, 0x32, 0, 0, 1, 0x33, 0, 0, 1};
	CHECK(iigs_guest_write(f->m.memory, DATA + 64, tools, sizeof(tools)));
	OK(0E01, NORMAL, DATA + 64);
	iigs_tools_destroy(f->c.dispatch.tools);
	f->c.dispatch.tools = NULL;
	for (unsigned voice = 0; voice < 2; ++voice) {
		uint16_t base = (uint16_t)(0x3200 + 0x100 * voice);
#define VOICE(function, how, ...) (voice ? RUN(function##33, how, ##__VA_ARGS__) : RUN(function##32, how, ##__VA_ARGS__))
#define SPEAK(how, address) VOICE(09, how, words[voice][0], words[voice][1], words[voice][2], address)
		ok_impl(VOICE(01, NORMAL), 4);
		ok_impl(VOICE(01, EDGE), 4);
		CHECK((uint16_t)ok_impl(VOICE(04, NORMAL), 2) == 0x0100 && (uint16_t)ok_impl(VOICE(04, EDGE), 2) == 0x0100);
		CHECK(!ok_impl(VOICE(06, NORMAL), 2));
		error_impl(SPEAK(EDGE, DATA), base | 3);
		ok_impl(VOICE(02, NORMAL), 4);
		error_impl(VOICE(02, EDGE), base | 1);
		CHECK(ok_impl(VOICE(06, EDGE), 2) == 0xffff);
		/* A string that goes on beyond the end of the memory, one without characters, and one without codes */
		*ram(f, 0xffffff) = 1;
		error_impl(SPEAK(EDGE, 0xffffff), base | 2);
		*ram(f, 0xffffff) = 0;
		ok_impl(SPEAK(EDGE, 0xffffff), 4);
		put(&f->c, DATA + 32, 4, 0x3f3f3f03);
		ok_impl(SPEAK(EDGE, DATA + 32), 4);
		/* The program waits until the text is spoken. */
		stopped_impl(SPEAK(NORMAL, DATA), IIGS_DISPATCH_SPEECH);
		CHECK(iigs_sound_sounds(&f->sound));
		struct iigs_cpu waiting = f->c.cpu;
		iigs_sound_render(&f->sound, f->samples, 2000);
		CHECK(!silent(f, 0, 2000));
		CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_TRAP && f->c.dispatch.result.stop == IIGS_DISPATCH_SPEECH);
		/* A call from a routine that interrupts it, with another stack */
		f->c.alternate = true;
		error_impl(SPEAK(EDGE, DATA), base | 4);
		f->c.alternate = false;
		f->c.cpu = waiting;
		lengths[voice] = 2000;
		while (iigs_sound_sounds(&f->sound) && lengths[voice] < 4 * SECOND) {
			iigs_sound_render(&f->sound, f->samples, 100);
			lengths[voice] += 100;
		}
		CHECK(!iigs_sound_sounds(&f->sound) && lengths[voice] > SECOND / 4);
		CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && !f->c.cpu.a && f->c.cpu.s == TOOL_STACK && !(f->c.cpu.p & IIGS_P_C));
		/* ShutDown ends the text, and the call that waits returns. */
		stopped_impl(SPEAK(NORMAL, DATA), IIGS_DISPATCH_SPEECH);
		waiting = f->c.cpu;
		f->c.alternate = true;
		ok_impl(VOICE(03, NORMAL), 4);
		f->c.alternate = false;
		f->c.cpu = waiting;
		CHECK(!iigs_sound_sounds(&f->sound) && iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && !f->c.cpu.a);
		ok_impl(VOICE(03, EDGE), 4);
		ok_impl(VOICE(05, NORMAL), 4);
		ok_impl(VOICE(05, EDGE), 4);
	}
	CHECK(lengths[0] != lengths[1]); /* the speed */
	/* Another function stops the program with a report. */
	CHECK(!iigs_call_lookup(IIGS_CALL_TOOL, 0x0a32) && !iigs_call_lookup(IIGS_CALL_TOOL, 0x0733));
	check_coverage(&f->c, 0x32);
	check_coverage(&f->c, 0x33);
	/* Any words and characters */
	uint32_t seed = 0x591e7cd2;
	OK(0232, NORMAL);
	for (unsigned i = 0; i < 2000; ++i) {
		*ram(f, DATA) = (uint8_t)random_value(&seed);
		for (unsigned j = 1; j < 256; ++j)
			*ram(f, DATA + j) = (uint8_t)random_value(&seed);
		uint32_t value = random_value(&seed);
		struct outcome out = RUN(0932, NORMAL, value & 0xffff, value >> 16, random_value(&seed) & 0xffff, DATA);
		CHECK(!out.error && (out.stop == IIGS_DISPATCH_NONE || out.stop == IIGS_DISPATCH_SPEECH));
		iigs_sound_render(&f->sound, f->samples, 500);
		OK(0332, NORMAL);
		OK(0232, NORMAL);
		f->sound.speech.waits = false; /* the program that has waited is gone */
	}
	OK(0332, NORMAL);
}

static void random_sounds(struct fixture *f)
{
	uint32_t seed = 0x71a9b2c3;
	OK(0208, NORMAL, PAGE);
	OK(0219, NORMAL, 500, 0);
	for (unsigned i = 0; i < 0x3000; ++i)
		*ram(f, WAVE + i) = (uint8_t)random_value(&seed);
	for (unsigned i = 0; i < 20000; ++i) {
		uint32_t value = random_value(&seed);
		for (unsigned j = 0; j < 44; ++j)
			*ram(f, INSTRUMENT + j) = (uint8_t)random_value(&seed);
		for (unsigned j = 0; j < 36; ++j)
			*ram(f, DATA + j) = (uint8_t)random_value(&seed);
		if (value & 1)
			put(&f->c, DATA, 4, WAVE + (value >> 8 & 0xfff));
		if (value & 6)
			put(&f->c, DATA + 12, 4, DATA + (value >> 24 & 15));
		(void)RUN(0919, NORMAL, value & 0xff);
		(void)RUN(0B19, NORMAL, value >> 4 & 15, value >> 8 & 0xff, value >> 16 & 0xff, INSTRUMENT);
		(void)RUN(0E08, NORMAL, (value >> 12 & 0xff00) | FREE_FORM, DATA);
		if (value >> 28 < 4)
			OK(0F08, NORMAL, value & 0xffff);
		if (value >> 28 == 5)
			OK(0D19, NORMAL);
		iigs_sound_render(&f->sound, f->samples, value & 255);
	}
	random_calls(&f->c, 0x08, 7);
	iigs_sound_render(&f->sound, f->samples, 1000);
	random_calls(&f->c, 0x19, 9);
	iigs_sound_render(&f->sound, f->samples, 1000);
}

int main(int argc, char **argv)
{
	static const struct {
		const char *name;
		void (*run)(struct fixture *f);
	} tests[] = {
		{"calls", calls}, {"waves", waves}, {"notes", notes}, {"sequence", sequence}, {"low_level", low_level}, {"speech", speech}, {"random", random_sounds},
	};
	bool found = false;
	/* All of them without a name */
	for (unsigned i = 0; i < sizeof(tests) / sizeof(*tests); ++i) {
		if (argc < 2 || !strcmp(argv[1], tests[i].name)) {
			struct fixture *f = make_fixture();
			tests[i].run(f);
			destroy_fixture(f);
			found = true;
		}
	}
	return found ? 0 : 2;
}
