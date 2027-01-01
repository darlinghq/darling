// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Note Sequencer, the MIDI Tool Set and Audio Compression and Expansion. A small guest program makes the calls, and the service
// routines are the guest's too: each writes down what it finds in its registers and on its stack.

#include "iigs_audio.h"
#include "tool_test.h"

#define CALLER (&f->c)
enum {
	ROUTINE = 0x030100, HANDLER = 0x030180, LOOP = 0x0301f0, LOG = 0x030200, /* a count of bytes, then four words for each run */
	DATA = 0x030400, IN = 0x031000, OUT = 0x031100, ROOT = 0x032000, PATTERN = 0x032400, TABLE = 0x032800, INSTRUMENT = 0x032900,
	PAGE = 0x2000, MIDI_PAGE = 0x2400, UNUSED = 0x1fff,
};
#define END UINT32_MAX
#define NEGATIVE UINT32_MAX /* a time */

struct fixture {
	struct machine m;
	struct caller c;
	struct iigs_audio audio;
	uint16_t start_error, note_error, device_error, clock_error, receive_error;
	unsigned started, stopped, on, off, changed, sent, packets, opened, closed, clocks, incoming;
	unsigned directions, bend;
	int depth;
	bool sound, interrupts, broken;
	uint8_t wire[512], input[64];
};

struct run_log {
	unsigned which, a, page, word;
};

static bool sound_active(void *context)
{
	return ((struct fixture *)context)->sound;
}

static uint16_t start(void *context, uint16_t page, uint16_t rate)
{
	struct fixture *f = context;
	CHECK(page == PAGE && rate == 500);
	f->started += !f->start_error;
	return f->start_error;
}

static uint16_t stop(void *context)
{
	++((struct fixture *)context)->stopped;
	return 0;
}

static void interrupts(void *context, bool enabled)
{
	((struct fixture *)context)->interrupts = enabled;
}

static uint16_t note_on(void *context, unsigned priority, unsigned pitch, unsigned volume, uint32_t instrument, unsigned bend, int depth,
	uint32_t *voice)
{
	struct fixture *f = context;
	CHECK(priority <= UINT16_MAX && pitch && pitch < 128 && volume && volume < 128 && instrument == INSTRUMENT && bend < 128 && depth < 128);
	if (f->note_error)
		return f->note_error;
	++f->on;
	*voice = f->on << 8 | (f->on & 7);
	return 0;
}

static void note_off(void *context, uint32_t voice, unsigned pitch)
{
	CHECK(voice >> 8 && pitch);
	++((struct fixture *)context)->off;
}

static void note_control(void *context, uint32_t voice, unsigned bend, int depth)
{
	struct fixture *f = context;
	CHECK(voice >> 8);
	f->bend = bend;
	f->depth = depth;
	++f->changed;
}

static uint16_t reserve_clock(void *context)
{
	struct fixture *f = context;
	f->clocks += !f->clock_error;
	return f->clock_error;
}

static void release_clock(void *context)
{
	--((struct fixture *)context)->clocks;
}

static uint16_t open_port(void *context, unsigned slot, bool external, unsigned *directions)
{
	struct fixture *f = context;
	CHECK(slot < 8 && !external);
	*directions = f->directions;
	f->opened += !f->device_error;
	return f->device_error;
}

static void close_port(void *context)
{
	++((struct fixture *)context)->closed;
}

static bool send_bytes(void *context, const uint8_t *bytes, unsigned count)
{
	struct fixture *f = context;
	if (f->broken)
		return false;
	for (unsigned i = 0; i < count && f->sent < sizeof(f->wire); ++i)
		f->wire[f->sent++] = bytes[i];
	++f->packets;
	return true;
}

static unsigned receive_bytes(void *context, uint8_t *bytes, unsigned capacity, uint16_t *error)
{
	struct fixture *f = context;
	unsigned count = f->incoming < capacity ? f->incoming : capacity;
	memcpy(bytes, f->input, count);
	memmove(f->input, f->input + count, f->incoming - count);
	f->incoming -= count;
	*error = f->receive_error;
	f->receive_error = 0;
	return count;
}

static uint8_t *ram(struct fixture *f, uint32_t address)
{
	return f->m.memory->ram + address;
}

/* The routine at an address: it adds which one it is, A, D and the word above its return address to the log. */
static void write_routine(struct fixture *f, uint32_t address, uint8_t which)
{
	const uint8_t code[] = {
		0xa8,                         /* TAY */
		0xaf, 0x00, 0x02, 0x03, 0xaa, /* LDA LOG; TAX */
		0xa9, which, 0x00, 0x9f, 0x02, 0x02, 0x03, /* LDA #which; STA LOG+2,X */
		0x98, 0x9f, 0x04, 0x02, 0x03, /* TYA; STA LOG+4,X */
		0x7b, 0x9f, 0x06, 0x02, 0x03, /* TDC; STA LOG+6,X */
		0xa3, 0x04, 0x9f, 0x08, 0x02, 0x03, /* LDA 4,S; STA LOG+8,X */
		0x8a, 0x18, 0x69, 0x08, 0x00, /* TXA; CLC; ADC #8 */
		0x8d, 0x00, 0x02,             /* STA |LOG, which needs the data bank of the start */
		0x6b,                         /* RTL */
	};
	memcpy(ram(f, address), code, sizeof(code));
}

/* How many routines have run since the last time, and what they saw */
static unsigned ran(struct fixture *f, struct run_log *logs, unsigned capacity)
{
	unsigned count = iigs_read(ram(f, LOG), 2) / 8;
	for (unsigned i = 0; i < count && i < capacity; ++i) {
		const uint8_t *entry = ram(f, LOG + 2 + 8 * i);
		logs[i] = (struct run_log){iigs_read(entry, 2), iigs_read(entry + 2, 2), iigs_read(entry + 4, 2), iigs_read(entry + 6, 2)};
	}
	iigs_write(ram(f, LOG), 2, 0);
	return count;
}

static struct fixture *make_fixture(void)
{
	struct fixture *f = calloc(1, sizeof(*f));
	uint32_t handle;
	CHECK(f);
	f->m = machine();
	f->c.memory = f->m.memory;
	f->c.dispatch.mm = f->m.mm;
	f->directions = IIGS_MIDI_IN | IIGS_MIDI_OUT;
	f->audio = (struct iigs_audio){
		.memory = f->m.memory,
		.synthesizer = {f, sound_active, start, stop, interrupts, note_on, note_off, note_control, reserve_clock, release_clock},
		.port = {f, open_port, close_port, send_bytes, receive_bytes},
	};
	CHECK(iigs_audio_register(&f->audio, &f->c.dispatch));
	const uint16_t attributes = IIGS_MM_LOCKED | IIGS_MM_FIXED | IIGS_MM_ADDRESS;
	CHECK(!iigs_mm_allocate(f->m.mm, 0x4000, f->m.id, attributes, ENTRY, &handle));
	write_routine(f, ROUTINE, 1);
	write_routine(f, HANDLER, 2);
	memcpy(ram(f, LOOP), (const uint8_t[]){0x80, 0xfe}, 2); /* BRA * */
	return f;
}

static void destroy_fixture(struct fixture *f)
{
	iigs_audio_close(&f->audio);
	CHECK(!f->clocks && f->opened == f->closed);
	destroy(&f->m);
	free(f);
}

/* The program is in a loop of its own while the tool sets have their routines run. */
static void interrupt_program(struct fixture *f)
{
	struct iigs_cpu *cpu = &f->c.cpu;
	iigs_cpu_reset(cpu, f->m.memory);
	iigs_dispatch_install(&f->c.dispatch, cpu);
	cpu->e = false;
	cpu->p = IIGS_P_M;
	cpu->s = TOOL_STACK;
	cpu->pbr = LOOP >> 16;
	cpu->pc = (uint16_t)LOOP;
	cpu->a = 0x1234;
	cpu->x = 0x5678;
	cpu->y = 0x9abc;
	cpu->d = 0x1111;
	cpu->dbr = 7;
	/* Not while the program has interrupts disabled */
	unsigned waiting = f->audio.waiting;
	cpu->p |= IIGS_P_I;
	CHECK(iigs_audio_run_routines(&f->audio, cpu) && f->audio.waiting == waiting && !f->c.dispatch.guest_depth);
	cpu->p = IIGS_P_M;
	CHECK(iigs_audio_run_routines(&f->audio, cpu));
	CHECK(iigs_cpu_run(cpu, 20000) == IIGS_STOP_BUDGET);
	CHECK(cpu->a == 0x1234 && cpu->x == 0x5678 && cpu->y == 0x9abc && cpu->d == 0x1111 && cpu->dbr == 7 && cpu->s == TOOL_STACK);
	CHECK(cpu->p == IIGS_P_M && cpu->pc == (uint16_t)LOOP && !f->audio.waiting && !f->c.dispatch.guest_depth);
}

static uint32_t block(struct fixture *f, uint32_t size)
{
	uint32_t handle;
	CHECK(!iigs_mm_allocate(f->m.mm, size, f->m.id, IIGS_MM_LOCKED, 0, &handle));
	return handle;
}

/* Chapter 27 */
static void compression(struct fixture *f)
{
	OK(011D, NORMAL);
	CHECK(OK(041D, NORMAL) == 0x0102 && OK(061D, NORMAL) == 0 && OK(071D, NORMAL, 0) == 256);
	ERR(071D, EDGE, 0x1d04, 1);
	ERR(031D, EDGE, 0x1d03);
	ERR(0B1D, EDGE, 0x1d03);
	ERR(0C1D, EDGE, 0x1d03);
	ERR(091D, EDGE, 0x1d03, 0, 0, 0, 0, 1, 1);
	ERR(0A1D, EDGE, 0x1d03, 0, 0, 0, 0, 1, 1);
	ERR(021D, EDGE, 0x1d02, PAGE + 1);
	ERR(021D, EDGE, 0x1d02, 0);
	OK(021D, NORMAL, PAGE);
	ERR(021D, EDGE, 0x1d01, PAGE);
	CHECK(OK(061D, EDGE) == 0xffff);
	OK(0B1D, NORMAL);
	OK(0C1D, NORMAL);
	uint32_t large = block(f, 1024), small = block(f, 512);
	ERR(091D, EDGE, 0x1d05, large, 0, small, 0, 1, 3);
	ERR(0A1D, EDGE, 0x1d06, large, 950, small, 0, 1, 2);
	ERR(091D, EDGE, 0x1d06, large, UINT32_MAX, small, 0, 1, 2);
	ERR(091D, EDGE, 0x1d07, large, 0, small, 330, 1, 2);
	ERR(0A1D, EDGE, 0x1d07, large, 0, small, 1, 1, 1);
	ERR(091D, EDGE, 0x1d08, large, 0, large, 1, 1, 1);
	ERR(0A1D, EDGE, 0x1d08, large, 0, large, 0, 1, 1);
	/* The codes are not known. */
	ERR(091D, NORMAL, 0x1dff, large, 0, large, 0, 1, 1);
	ERR(091D, NORMAL, 0x1dff, large, 0, small, 320, 1, 2);
	ERR(0A1D, NORMAL, 0x1dff, small, 0, large, 0, 1, 2);
	OK(031D, NORMAL);
	OK(021D, NORMAL, PAGE);
	OK(051D, NORMAL);
	CHECK(OK(061D, EDGE) == 0);
	OK(011D, EDGE);
	OK(041D, EDGE);
	OK(051D, EDGE);
	check_coverage(&f->c, 0x1d);
}

/* A handle at DATA to a phrase at ROOT, with so many phrases one in the other, and the pattern in the last */
static void phrase(struct fixture *f, bool relative, unsigned depth)
{
	put(&f->c, DATA, 4, ROOT);
	for (unsigned i = 0; i <= depth; ++i) {
		uint32_t address = ROOT + i * 12, next = i < depth ? address + 12 : PATTERN;
		put(&f->c, address, 4, 1);
		/* The block of the relative one starts at the entry of the test program. */
		put(&f->c, address + 4, 4, relative ? next - ROOT : next);
		put(&f->c, address + 8, 4, END);
	}
	put(&f->c, PATTERN, 4, 0);
}

static void pattern(struct fixture *f, const uint32_t *items, size_t count)
{
	for (size_t i = 0; i < count; ++i)
		put(&f->c, PATTERN + 4 + 4 * (uint32_t)i, 4, items[i]);
	put(&f->c, PATTERN + 4 + 4 * (uint32_t)count, 4, END);
}
#define ITEMS(...) pattern(f, (const uint32_t[]){__VA_ARGS__}, sizeof((const uint32_t[]){__VA_ARGS__}) / 4)

#define CHORD 0x80u
#define DELAY 0x80000000u
#define JUMP_BACK_FOR_EVER 0x83 /* to item 0 */

static uint32_t note(unsigned track, unsigned pitch, unsigned volume, unsigned duration, uint32_t flags)
{
	return flags | track << 27 | duration << 16 | 0x8000 | pitch << 8 | volume;
}
/* A control command: its number, val1, val2 and what is above */
static uint32_t control(unsigned command, unsigned first, unsigned second, uint32_t high)
{
	return CHORD | command | first << 8 | second << 16 | high << 24;
}
#define FILLER(ticks) note(0, 0, 0, ticks, CHORD)

static void set_tracks(struct fixture *f)
{
	put(&f->c, DATA + 4, 4, TABLE);
	put(&f->c, TABLE, 2, 1);
	put(&f->c, TABLE + 2, 4, INSTRUMENT);
	OK(121A, NORMAL, DATA + 4);
	OK(0E1A, NORMAL, 90, 0, 0);
	OK(0E1A, NORMAL, 80, 0, 1);
	ERR(0E1A, EDGE, 0x1a06, 1, 1, 0);  /* the table has one instrument */
	ERR(0E1A, EDGE, 0x1a06, 1, 0, 16); /* and there are 16 tracks */
}

static void not_started(struct fixture *f)
{
	ERR(031A, EDGE, 0x1a05);
	ERR(091A, EDGE, 0x1a05, 2);
	ERR(0A1A, EDGE, 0x1a05);
	ERR(0B1A, EDGE, 0x1a05);
	ERR(0C1A, EDGE, 0x1a05);
	ERR(0D1A, EDGE, 0x1a05);
	ERR(0E1A, EDGE, 0x1a05, 1, 0, 0);
	ERR(0F1A, EDGE, 0x1a05, 0, 0, DATA);
	ERR(101A, EDGE, 0x1a05);
	ERR(111A, EDGE, 0x1a05, 0);
	ERR(121A, EDGE, 0x1a05, 0);
	ERR(131A, EDGE, 0x1a05);
	ERR(141A, EDGE, 0x1a05);
	ERR(151A, EDGE, 0x1a05, 0, 0, DATA);
	ERR(021A, EDGE, 0x0810, PAGE + 1, 1, 500, 2);
	ERR(021A, EDGE, 0x0810, 0xfe00, 1, 500, 2);
	ERR(021A, EDGE, 0x2004, PAGE, 0x8001, 500, 2);
	f->start_error = IIGS_MM_MEMORY;
	ERR(021A, EDGE, IIGS_MM_MEMORY, PAGE, 1, 500, 2);
	f->start_error = 0;
}

/* The steps of a sequence, one at a time (chapter 40) */
static void sequencer_steps(struct fixture *f)
{
	struct run_log logs[4];
	/* A register, a chord, a bend, a vibrato, a chord that takes no time, a filler, the end of the first note, a routine */
	phrase(f, true, 12);
	ITEMS(control(6, 16, 0, 0), control(8, 0, 0, 0), control(9, 0, 0, 0), control(7, 16, 2, 0), 127,
		note(0, 60, 50, 0, CHORD), control(0, 80, 0, 0), control(4, 7, 2, 0),
		note(1, 67, 55, 2, CHORD), FILLER(2),
		note(0, 60, 0, 0, CHORD), control(30, 0, 0, 0) | (uint32_t)(ROUTINE & 0xffff) << 16, control(2, 0, 0, 0));
	OK(151A, NORMAL, HANDLER, ROUTINE, DATA);
	iigs_sequencer_interrupt(&f->audio); /* does nothing in this mode */
	CHECK(OK(0B1A, NORMAL) == 0 && OK(0C1A, NORMAL) == 0);
	OK(101A, NORMAL);
	CHECK(f->on == 2 && f->changed == 2 && f->bend == 80 && f->depth == 7 && f->off == 0);
	CHECK(*ram(f, PAGE + 256 + 2) == 2);
	/* The level, the item of the pattern, which counts from 1, and that of the phrase */
	CHECK(OK(0B1A, NORMAL) == 1);
	struct outcome location = RUN(0C1A, NORMAL);
	CHECK(iigs_read(location.bytes, 2) == 12 && iigs_read(location.bytes + 2, 2) == 10 && iigs_read(location.bytes + 4, 2) == 1);
	OK(101A, NORMAL);
	CHECK(!f->off && !ran(f, NULL, 0));
	/* The first routine is the one of the sequence, and the second says that it is complete. */
	OK(101A, NORMAL);
	CHECK(f->off == 2 && ran(f, logs, 4) == 2 && logs[0].which == 1 && logs[1].which == 1 && logs[0].page == PAGE + 256);
	OK(101A, NORMAL);
	OK(111A, EDGE, 0);
	CHECK(!ran(f, NULL, 0));

	/* One phrase too many: the error is the call's, and the handler's */
	phrase(f, true, 13);
	OK(151A, NORMAL, HANDLER, ROUTINE, DATA);
	ERR(101A, EDGE, 0x1a02);
	CHECK(ran(f, logs, 4) == 2 && logs[0].which == 2 && logs[0].a == 0x1a02 && logs[1].which == 1 && logs[1].page == PAGE + 256);
}

static void sequencer_control(struct fixture *f)
{
	struct run_log logs[4];
	phrase(f, false, 0);
	ITEMS(control(3, 0, 2, 0), 127, control(1, 1, 0, 0), note(1, 0, 0, 2, DELAY));
	OK(0F1A, NORMAL, HANDLER, ROUTINE, DATA);
	OK(101A, NORMAL);
	CHECK(OK(0A1A, NORMAL) == 1 && OK(0A1A, NORMAL) == 0);
	OK(0D1A, NORMAL);
	OK(111A, NORMAL, 0);
	CHECK(ran(f, logs, 4) == 1 && logs[0].which == 1);
	/* A circle does not hold up the machine. */
	ITEMS(JUMP_BACK_FOR_EVER);
	OK(0F1A, NORMAL, HANDLER, ROUTINE, DATA);
	OK(101A, NORMAL);
	CHECK(!ran(f, NULL, 0));
	OK(111A, NORMAL, 1);
	CHECK(ran(f, NULL, 0) == 1);
	/* StopSeq with a next phrase goes on after the inner one. */
	phrase(f, false, 1);
	OK(0F1A, NORMAL, 0, ROUTINE, DATA);
	OK(101A, NORMAL);
	OK(111A, NORMAL, 1);
	CHECK(!ran(f, NULL, 0));
	OK(101A, NORMAL);
	CHECK(ran(f, NULL, 0) == 1);

	phrase(f, false, 0);
	ITEMS(note(0, 70, 0, 0, CHORD)); /* a note to end that is not there */
	OK(0F1A, NORMAL, HANDLER, 0, DATA);
	ERR(101A, EDGE, 0x1a04);
	CHECK(ran(f, logs, 4) == 1 && logs[0].a == 0x1a04);
	static const uint32_t bad[] = {
		CHORD | 100, CHORD | 3 | 100 << 16 | 127 << 8, /* no such command, no such item */
	};
	for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
		ITEMS(bad[i]);
		OK(0F1A, NORMAL, HANDLER, 0, DATA);
		if (i == 0) {
			OK(101A, NORMAL); /* MIDI commands are left out in a mode without MIDI */
			CHECK(!ran(f, NULL, 0));
			continue;
		}
		ERR(101A, EDGE, 0x1a01);
		CHECK(ran(f, NULL, 0) == 1);
	}
	ITEMS(note(0, 60, 60, 0, CHORD));
	f->note_error = 0x1921;
	OK(0F1A, NORMAL, HANDLER, 0, DATA);
	ERR(101A, EDGE, 0x1921);
	CHECK(ran(f, NULL, 0) == 1);
	f->note_error = 0;
	put(&f->c, ROOT, 4, 0);
	ERR(0F1A, EDGE, 0x1a01, 0, 0, DATA); /* not a phrase */
	ERR(151A, EDGE, 0x1a01, 0xffffff, 0, DATA);
	OK(121A, EDGE, 0);
	ERR(121A, EDGE, 0x1a06, 0xffffff);
}

/* 32 notes at once (page 40-63), then no more */
static void sequencer_notes(struct fixture *f)
{
	uint32_t items[33];
	phrase(f, false, 0);
	for (unsigned i = 0; i < 33; ++i)
		items[i] = note(0, 40 + i, 64, 0, CHORD);
	pattern(f, items, 33);
	OK(0E1A, NORMAL, 90, 0, 0);
	OK(0F1A, NORMAL, 0, 0, DATA);
	unsigned before = f->on;
	OK(101A, NORMAL); /* the generators are taken from the older notes, whose places are free again */
	CHECK(f->on == before + 33);
	unsigned off = f->off;
	OK(0D1A, NORMAL);
	CHECK(f->off == off + 8);
}

static void sequencer_interrupts(struct fixture *f)
{
	struct run_log logs[2];
	OK(021A, NORMAL, PAGE, 0, 500, 2);
	phrase(f, false, 0);
	ITEMS(control(1, 3, 0, 0), FILLER(1));
	OK(0F1A, NORMAL, HANDLER, ROUTINE, DATA);
	OK(141A, NORMAL);
	CHECK(!f->interrupts);
	for (unsigned i = 0; i < 5; ++i)
		iigs_sequencer_interrupt(&f->audio);
	CHECK(OK(0B1A, NORMAL) == 0);
	OK(131A, NORMAL);
	CHECK(f->interrupts);
	iigs_sequencer_interrupt(&f->audio);
	iigs_sequencer_interrupt(&f->audio);
	CHECK(OK(0B1A, NORMAL) == 0 && !f->audio.waiting);
	iigs_sequencer_interrupt(&f->audio);
	CHECK(OK(0B1A, NORMAL) == 1 && f->audio.waiting == 1 && !ran(f, NULL, 0));
	interrupt_program(f);
	CHECK(ran(f, logs, 2) == 1 && logs[0].which == 1 && logs[0].page == PAGE + 256);

	/* A routine of the sequence holds the sequence up until it has returned; the next one then runs too. */
	ITEMS(control(30, 0, 0, 0) | (uint32_t)(ROUTINE & 0xffff) << 16, control(30, 0, 0, 0) | (uint32_t)(HANDLER & 0xffff) << 16, control(1, 5, 0, 0),
		FILLER(9));
	OK(091A, NORMAL, 1);
	OK(0F1A, NORMAL, 0, 0, DATA);
	CHECK(ran(f, logs, 2) == 2 && logs[0].which == 1 && logs[1].which == 2 && OK(0A1A, NORMAL) == 5);
	OK(091A, NORMAL, 1);
	phrase(f, false, 0);
	put(&f->c, ROOT + 8, 4, PATTERN);
	put(&f->c, ROOT + 12, 4, END);
	for (unsigned i = 0; i < 9; ++i)
		iigs_sequencer_interrupt(&f->audio);
	CHECK(f->audio.waiting == 1);
	interrupt_program(f);
	CHECK(ran(f, NULL, 0) == 2);
	OK(051A, NORMAL);
	CHECK(OK(061A, EDGE) == 0);
}

static void sequencer(struct fixture *f)
{
	OK(011A, NORMAL);
	CHECK(OK(041A, NORMAL) == 0x0104 && OK(061A, NORMAL) == 0);
	not_started(f);
	OK(021A, NORMAL, PAGE, 1, 500, 2);
	ERR(021A, EDGE, 0x1a03, PAGE, 1, 500, 2);
	CHECK(OK(061A, EDGE) == 0xffff && OK(0A1A, NORMAL) == 2);
	OK(091A, NORMAL, 3);
	set_tracks(f);
	sequencer_steps(f);
	sequencer_control(f);
	set_tracks(f);
	sequencer_notes(f);
	OK(031A, NORMAL);
	sequencer_interrupts(f);
	CHECK(f->started == 2 && f->stopped == 2);
	OK(011A, EDGE);
	OK(041A, EDGE);
	OK(051A, EDGE);
	check_coverage(&f->c, 0x1a);
}

static void midi_buffers(struct fixture *f, unsigned in, unsigned out)
{
	put(&f->c, DATA, 2, in);
	put(&f->c, DATA + 2, 4, IN);
	OK(0920, NORMAL, 2, DATA);
	put(&f->c, DATA, 2, out);
	put(&f->c, DATA + 2, 4, OUT);
	OK(0920, NORMAL, 3, DATA);
}

static void packet(struct fixture *f, uint32_t time, const uint8_t *bytes, unsigned count)
{
	put(&f->c, DATA + 32, 2, count + 4);
	put(&f->c, DATA + 34, 4, time);
	memcpy(ram(f, DATA + 38), bytes, count);
}
#define PACKET(time, ...) packet(f, time, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static void incoming(struct fixture *f, const uint8_t *bytes, unsigned count)
{
	memcpy(f->input, bytes, count);
	f->incoming = count;
	iigs_midi_advance(&f->audio, 0);
	CHECK(!f->incoming);
}
#define INCOMING(...) incoming(f, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static bool wire_is(struct fixture *f, const uint8_t *bytes, unsigned count)
{
	bool same = f->sent == count && !memcmp(f->wire, bytes, count);
	f->sent = f->packets = 0;
	return same;
}
#define WIRE(...) wire_is(f, (const uint8_t[]){__VA_ARGS__}, sizeof((const uint8_t[]){__VA_ARGS__}))

static void midi_setup(struct fixture *f)
{
	OK(0120, NORMAL);
	CHECK(OK(0420, NORMAL) == 0x0103 && OK(0620, NORMAL) == 0);
	ERR(0920, EDGE, 0x2000, 2, DATA);
	ERR(0A20, EDGE, 0x2000, 1, DATA);
	ERR(0B20, EDGE, 0x2000, 1, 0);
	ERR(0C20, EDGE, 0x2000, 8);
	ERR(0D20, EDGE, 0x2000, DATA, 16);
	ERR(0E20, EDGE, 0x2000, DATA);
	ERR(0220, EDGE, 0x0812, f->m.id, MIDI_PAGE);
	f->sound = true;
	ERR(0220, EDGE, 0x2002, f->m.id, MIDI_PAGE + 1);
	OK(0220, NORMAL, f->m.id, MIDI_PAGE);
	ERR(0220, EDGE, 0x2000, f->m.id, MIDI_PAGE);
	CHECK(OK(0620, EDGE) == 0xffff);
	ERR(0920, EDGE, 0x2002, 99, 0);
	ERR(0A20, EDGE, 0x2008, 0, 0);
	ERR(0A20, EDGE, 0x2008, 1, 0xffffff);
	put(&f->c, INSTRUMENT, 4, 2);
	*ram(f, INSTRUMENT + 4) = 0;
	f->device_error = 0x2080;
	ERR(0A20, EDGE, 0x2080, 1, INSTRUMENT);
	f->device_error = 0;
	ERR(0D20, EDGE, 0x2007, DATA, 16);
	ERR(0E20, EDGE, 0x2001, DATA + 0x300);
	PACKET(0, 0x90, 60, 90);
	ERR(0E20, EDGE, 0x2007, DATA + 32);
	ERR(0C20, EDGE, 0x2007, 0);
	for (unsigned function = 4; function < 12; ++function) {
		if (function != 6 && function != 7)
			ERR(0920, EDGE, 0x2007, function, 0);
	}
	/* Buffers have 32 to 32768 bytes in one bank. With no address the tool set gets one itself. */
	put(&f->c, DATA, 2, 31);
	ERR(0920, EDGE, 0x2002, 2, DATA);
	put(&f->c, DATA, 2, 32);
	put(&f->c, DATA + 2, 4, 0x03fff2);
	ERR(0920, EDGE, 0x2002, 2, DATA);
	put(&f->c, DATA, 2, 0);
	put(&f->c, DATA + 2, 4, 0);
	OK(0920, NORMAL, 2, DATA);
	midi_buffers(f, 32, 64);
	ERR(0920, EDGE, 0x200c, 4, 0);
	f->directions = IIGS_MIDI_OUT;
	OK(0A20, NORMAL, 1, INSTRUMENT);
	ERR(0920, EDGE, 0x2084, 4, 0);
	f->directions |= IIGS_MIDI_IN;
	OK(0A20, NORMAL, 1, INSTRUMENT);
}

static void midi_clock(struct fixture *f)
{
	CHECK(OK(0C20, NORMAL, 8) == 13160);
	ERR(0C20, EDGE, 0x2002, 5);
	ERR(0B20, EDGE, 0x2009, 3, 65536);
	ERR(0B20, EDGE, 0x2002, 99, 0);
	f->clock_error = 0x1923;
	ERR(0B20, EDGE, 0x1923, 1, 0);
	f->clock_error = 0;
	OK(0B20, NORMAL, 3, 1000);
	OK(0B20, NORMAL, 0, 0x01ff); /* without the low byte */
	CHECK(OK(0C20, NORMAL, 7) == 0x100);
	OK(0B20, NORMAL, 1, 0);
	CHECK(f->clocks == 1);
	iigs_midi_advance(&f->audio, 1500);
	CHECK(OK(0C20, NORMAL, 7) == 0x102);
	iigs_midi_advance(&f->audio, 500);
	CHECK(OK(0C20, NORMAL, 7) == 0x103);
}

static void midi_input(struct fixture *f)
{
	struct run_log logs[4];
	OK(0920, NORMAL, 0, ROUTINE); /* real-time commands */
	OK(0920, NORMAL, 1, HANDLER);
	OK(0920, NORMAL, 4, ROUTINE); /* data have come */
	CHECK(!ran(f, NULL, 0));
	/* An error of the interface: the next read returns it, once. */
	f->receive_error = 0x2085;
	iigs_midi_advance(&f->audio, 0);
	ERR(0D20, EDGE, 0x2085, TABLE, 16);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 0);
	/* Two notes, the second with the running status; a real-time command is in the middle of the first. */
	INCOMING(80, 0x90, 60);
	CHECK(OK(0C20, NORMAL, 0) == 0);
	iigs_midi_advance(&f->audio, 1000);
	INCOMING(0xf8, 80, 61, 81);
	CHECK(f->audio.waiting == 2);
	interrupt_program(f);
	CHECK(ran(f, logs, 4) == 2 && logs[0].word == 0xf8 && logs[0].page == MIDI_PAGE);
	CHECK(OK(0C20, NORMAL, 0) == 9 && OK(0C20, NORMAL, 1) == 18 && OK(0C20, NORMAL, 3) == 18);
	ERR(0D20, EDGE, 0x2002, TABLE, 8);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 9);
	CHECK(iigs_read(ram(f, TABLE), 2) == 7 && iigs_read(ram(f, TABLE + 2), 4) == 0x103 && !memcmp(ram(f, TABLE + 6), "\x90\x3c\x50", 3));
	CHECK(OK(0C20, EDGE, 3) == 18 && OK(0C20, EDGE, 3) == 9);
	/* More than there is room for */
	INCOMING(82, 82, 83, 83);
	INCOMING(84, 84);
	ERR(0D20, EDGE, 0x2003, TABLE, 16);
	OK(0920, NORMAL, 10, 0);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 9 && OK(0D20, NORMAL, TABLE, 16) == 9 && OK(0D20, NORMAL, TABLE, 16) == 0);
	OK(0920, NORMAL, 8, 0);
	/* Without packets: up to four bytes */
	OK(0920, NORMAL, 12, 0);
	INCOMING(1, 2, 3, 4, 5);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 10 && OK(0D20, NORMAL, TABLE, 16) == 7 && *ram(f, TABLE + 6) == 5);
	OK(0920, NORMAL, 12, 1);
	/* Exclusive messages, which can be left out, and whose end can be missing */
	OK(0920, NORMAL, 17, 0);
	INCOMING(0xf0, 1, 2, 0xf7);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 0);
	OK(0920, NORMAL, 17, 1);
	INCOMING(0xf0, 1);
	INCOMING(2, 0xf7);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 10);
	INCOMING(0xf0, 1, 0xc0, 5);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 9 && *ram(f, TABLE + 8) == 0xf7 && OK(0D20, NORMAL, TABLE, 16) == 8);
	INCOMING(0x90, 1, 0x90, 1, 2);
	ERR(0D20, EDGE, 0x2001, TABLE, 16);
	CHECK(OK(0D20, NORMAL, TABLE, 16) == 9);
	interrupt_program(f);
	(void)ran(f, NULL, 0);
}

/* MidiInputPoll: a vector that a program calls when it has kept interrupts away for long (page 38-22) */
static void poll_vector(struct fixture *f)
{
	struct iigs_cpu *cpu = &f->c.cpu;
	const uint8_t code[] = {0x22, 0xb2, 0x01, 0xe1, 0xdb};
	memcpy(ram(f, ENTRY), code, sizeof(code));
	iigs_cpu_reset(cpu, f->m.memory);
	iigs_dispatch_install(&f->c.dispatch, cpu);
	cpu->e = false;
	cpu->p = 0;
	cpu->s = TOOL_STACK;
	cpu->pbr = ENTRY >> 16;
	cpu->pc = (uint16_t)ENTRY;
	CHECK(iigs_cpu_run(cpu, 100) == IIGS_STOP_STP && cpu->s == TOOL_STACK);
}

static void midi_poll(struct fixture *f)
{
	memcpy(f->input, (const uint8_t[]){0xb0, 1, 2}, 3);
	f->incoming = 3;
	poll_vector(f);
	CHECK(!f->incoming && OK(0D20, NORMAL, TABLE, 16) == 9 && *ram(f, TABLE + 6) == 0xb0);
	interrupt_program(f);
	CHECK(ran(f, NULL, 0) == 1); /* data have come */
}

static void midi_output(struct fixture *f)
{
	struct run_log logs[2];
	OK(0B20, NORMAL, 2, 0);
	CHECK(!f->clocks);
	OK(0B20, NORMAL, 0, 0x100);
	PACKET(0x105, 0x90, 60, 90);
	for (unsigned i = 0; i < 7; ++i)
		CHECK(OK(0E20, NORMAL, DATA + 32) == 9);
	CHECK(OK(0E20, EDGE, DATA + 32) == 0 && OK(0C20, NORMAL, 4) == 63 && OK(0C20, NORMAL, 2) == 63); /* full, which is no error */
	ERR(0920, EDGE, 0x2005, 11, 0);
	ERR(0920, EDGE, 0x2005, 9, 0);
	OK(0920, NORMAL, 9, END); /* works with the output off */
	CHECK(OK(0C20, NORMAL, 2) == 0);
	CHECK(OK(0E20, NORMAL, DATA + 32) == 9 && OK(0E20, NORMAL, DATA + 32) == 9);
	OK(0920, NORMAL, 5, ROUTINE);
	CHECK(!f->sent && !ran(f, NULL, 0));
	ERR(0920, EDGE, 0x2005, 11, 0); /* nothing goes out while the clock stands still */
	OK(0B20, NORMAL, 1, 0);
	/* A negative time goes before all others, and at once. */
	PACKET(NEGATIVE, 0xfa);
	CHECK(OK(0E20, NORMAL, DATA + 32) == 7);
	iigs_midi_advance(&f->audio, 0);
	CHECK(WIRE(0xfa));
	iigs_midi_advance(&f->audio, 10000);
	CHECK(WIRE(0x90, 60, 90, 60, 90));
	/* The buffer is empty again. */
	interrupt_program(f);
	CHECK(ran(f, logs, 2) == 1 && logs[0].which == 1 && logs[0].page == MIDI_PAGE);
	OK(0920, NORMAL, 16, 0);
	PACKET(0, 0x90, 61, 90);
	OK(0E20, NORMAL, DATA + 32);
	OK(0E20, NORMAL, DATA + 32);
	OK(0920, NORMAL, 15, 2); /* a delay of 152 microseconds from now on */
	iigs_midi_advance(&f->audio, 0);
	CHECK(WIRE(0x90, 61, 90));
	iigs_midi_advance(&f->audio, 151);
	CHECK(!f->sent);
	/* The program waits for the end of its output, while time goes on. */
	STOP(0920, NORMAL, IIGS_DISPATCH_MIDI_OUTPUT, 11, 0);
	iigs_midi_advance(&f->audio, 1);
	CHECK(iigs_cpu_run(&f->c.cpu, 1000) == IIGS_STOP_STP && !f->c.cpu.a && f->c.cpu.s == TOOL_STACK && WIRE(0x90, 61, 90));
	(void)ran(f, NULL, 0);
	/* The two notes that are on are turned off, and then all notes of a channel. */
	OK(0920, NORMAL, 15, 0);
	iigs_midi_advance(&f->audio, 152);
	OK(0920, NORMAL, 9, 0x10);
	CHECK(WIRE(0x80, 60, 0, 0x80, 61, 0));
	OK(0920, NORMAL, 9, 0x10003);
	CHECK(f->sent == 384 && f->wire[0] == 0x83);
	f->sent = 0;
	ERR(0920, EDGE, 0x2002, 9, 0x11);
	PACKET(0, 0x90, 60, 90);
	OK(0E20, NORMAL, DATA + 32);
	iigs_midi_advance(&f->audio, 0);
	OK(0920, NORMAL, 14, 0);
	f->sent = 0;
	OK(0920, NORMAL, 9, 0x10);
	CHECK(!f->sent);
	PACKET(0, 60, 90);
	ERR(0E20, EDGE, 0x2001, DATA + 32);
	PACKET(0, 0x90, 60);
	ERR(0E20, EDGE, 0x2001, DATA + 32);
	OK(0920, NORMAL, 13, 0); /* what is not a message goes out only without packets */
	CHECK(OK(0E20, NORMAL, DATA + 32) == 8);
	iigs_midi_advance(&f->audio, 0);
	CHECK(WIRE(0x90, 60));
	OK(0920, NORMAL, 13, 1);
	(void)ran(f, NULL, 0);
}

static void midi_failures(struct fixture *f)
{
	struct run_log logs[4];
	while (f->audio.waiting)
		interrupt_program(f);
	(void)ran(f, NULL, 0);
	/* The clock wraps around. */
	OK(0B20, NORMAL, 0, 0x7fffff00);
	OK(0B20, NORMAL, 3, 65535);
	for (unsigned i = 0; i < 8; ++i)
		iigs_midi_advance(&f->audio, UINT32_MAX);
	interrupt_program(f);
	CHECK(ran(f, logs, 4) == 1 && logs[0].which == 2 && logs[0].word == 0x200a);
	ERR(0D20, EDGE, 0x200a, TABLE, 16);
	/* The interface is gone. */
	f->broken = true;
	PACKET(0, 0x90, 60, 90);
	OK(0E20, NORMAL, DATA + 32);
	iigs_midi_advance(&f->audio, 0);
	interrupt_program(f);
	CHECK(ran(f, logs, 4) == 1 && logs[0].word == 0x2084);
	ERR(0D20, EDGE, 0x2084, TABLE, 16);
	f->broken = false;
	OK(0920, NORMAL, 7, 0);
	OK(0920, NORMAL, 6, 0);
	OK(0A20, NORMAL, 2, 0);
	CHECK(f->closed == f->opened);
	OK(0320, NORMAL);
	OK(0320, EDGE);
	OK(0220, NORMAL, f->m.id, MIDI_PAGE);
	OK(0520, NORMAL);
	CHECK(OK(0620, NORMAL) == 0);
	OK(0120, EDGE);
	OK(0420, EDGE);
	OK(0520, EDGE);
}

static void midi(struct fixture *f)
{
	midi_setup(f);
	midi_clock(f);
	midi_input(f);
	midi_poll(f);
	midi_output(f);
	midi_failures(f);
	poll_vector(f); /* returns at once while the tool set is not started */
	check_coverage(&f->c, 0x20);
}

/* A sequence whose tracks go to the MIDI interface */
static void midi_sequence(struct fixture *f)
{
	f->sound = true;
	OK(0220, NORMAL, f->m.id, MIDI_PAGE);
	OK(021A, NORMAL, PAGE, 0x8001, 500, 2);
	ERR(0F1A, EDGE, 0x2007, 0, 0, DATA);
	put(&f->c, INSTRUMENT, 4, 0);
	*ram(f, INSTRUMENT + 4) = 0;
	OK(0A20, NORMAL, 1, INSTRUMENT);
	midi_buffers(f, 32, 1024);
	OK(0920, NORMAL, 5, 0);
	OK(0920, NORMAL, 16, 0);
	set_tracks(f);
	OK(0E1A, NORMAL, 80, 0x8000, 0x8201); /* channel 2, without a voice of the synthesizer */
	phrase(f, false, 0);
	const uint8_t exclusive[] = {0xf0, 0x7d, 1, 0xf7};
	packet(f, 0, exclusive, sizeof(exclusive));
	const uint32_t track = 1u << 3, address = DATA + 32;
	const struct {
		uint32_t items[2];
		uint8_t bytes[6];
		unsigned count;
	} cases[] = {
		{{note(1, 61, 93, 1, CHORD)}, {0x92, 61, 93, 0x82, 61, 0}, 6},
		{{control(0, 64, 0, track)}, {0xe2, 0, 64}, 3},
		{{control(0, 64, 0, track | 1)}, {0}, 0}, /* only the synthesizer */
		{{control(4, 9, 1, track)}, {0xb2, 1, 9}, 3},
		{{control(5, 0, 12, track)}, {0xc2, 12}, 2},
		{{control(11, 3, 60, 80)}, {0x93, 60, 80}, 3},
		{{control(10, 3, 60, 32)}, {0x83, 60, 32}, 3},
		{{control(12, 3, 60, 54)}, {0xa3, 60, 54}, 3},
		{{control(13, 3, 7, 100)}, {0xb3, 7, 100}, 3},
		{{control(14, 3, 49, 0)}, {0xc3, 49}, 2},
		{{control(15, 3, 50, 0)}, {0xd3, 50}, 2},
		{{control(16, 3, 0, 64)}, {0xe3, 0, 64}, 3},
		{{control(17, 3, 123, 0)}, {0xb3, 123, 0}, 3},
		{{control(19, 2 | 2 << 3, 3, 4)}, {0xf2, 3, 4}, 3},
		{{control(20, 0, 2, 0)}, {0xfa}, 1},
		{{control(21, 0, address >> 16, 0), control(18, 0, address & 0xff, address >> 8 & 0xff)}, {0xf0, 0x7d, 1, 0xf7}, 4},
	};
	for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); ++i) {
		ITEMS(cases[i].items[0], cases[i].items[1] ? cases[i].items[1] : FILLER(1), FILLER(1));
		OK(0F1A, NORMAL, 0, 0, DATA);
		for (unsigned step = 0; step < 3; ++step) {
			OK(101A, NORMAL);
			iigs_midi_advance(&f->audio, 0);
		}
		if (!wire_is(f, cases[i].bytes, cases[i].count)) {
			fprintf(stderr, "MIDI item %u\n", i);
			CHECK(false);
		}
	}
	CHECK(!f->on);
	ITEMS(control(18, 0, 0, 0)); /* the bank is missing */
	OK(0F1A, NORMAL, 0, 0, DATA);
	ERR(101A, EDGE, 0x1a01);
	/* Page 40-63: 32 notes at most are kept to be turned off. */
	uint32_t items[33];
	for (unsigned i = 0; i < 33; ++i)
		items[i] = control(11, 0, 1 + i, 80);
	pattern(f, items, 33);
	OK(0F1A, NORMAL, HANDLER, ROUTINE, DATA);
	ERR(101A, EDGE, 0x1a00);
	CHECK(ran(f, NULL, 0) == 2);
	iigs_midi_advance(&f->audio, 0);
	f->sent = 0;
	OK(0D1A, NORMAL);
	iigs_midi_advance(&f->audio, 0);
	CHECK(f->sent == 96);
	OK(031A, NORMAL);
	OK(0320, NORMAL);
}

/* A routine that does not return, and one that leaves a stack that is not usable */
static void routines(struct fixture *f)
{
	OK(021A, NORMAL, PAGE, 1, 500, 2);
	phrase(f, false, 0);
	ITEMS(control(2, 0, 0, 0));
	OK(0F1A, NORMAL, 0, LOOP, DATA);
	struct outcome out = RUN(101A, NORMAL);
	CHECK(out.cpu_stop == IIGS_STOP_BUDGET && f->c.dispatch.guest_depth == 1);
	f->c.dispatch.guest_depth = 0;
	OK(0F1A, NORMAL, 0, 0, DATA);
	OK(101A, NORMAL);
	/* The list of routines has an end. */
	for (unsigned i = 0; i < 1000; ++i)
		iigs_audio_queue(&f->audio, (struct iigs_audio_routine){.address = ROUTINE, .page = PAGE, .bank = ROUTINE >> 16});
	interrupt_program(f);
	CHECK(iigs_read(ram(f, LOG), 2) == 8 * sizeof(f->audio.routines) / sizeof(*f->audio.routines));
}

static void random_data(struct fixture *f)
{
	uint32_t seed = 0x42998ab1;
	f->sound = true;
	OK(0220, NORMAL, f->m.id, MIDI_PAGE);
	put(&f->c, INSTRUMENT, 4, 0);
	*ram(f, INSTRUMENT + 4) = 0;
	OK(0A20, NORMAL, 1, INSTRUMENT);
	midi_buffers(f, 64, 64);
	OK(0920, NORMAL, 4, 0);
	OK(0920, NORMAL, 5, 0);
	OK(021A, NORMAL, PAGE, 0x8001, 500, 2);
	set_tracks(f);
	for (unsigned i = 0; i < 20000; ++i) {
		uint32_t words[6];
		for (unsigned j = 0; j < 6; ++j) {
			words[j] = random_value(&seed);
			if (words[j] % 3)
				words[j] = (words[j] & 0xffff7f80) | (words[j] >> 24) % 22; /* a command that there is */
		}
		bool relative = i & 1;
		phrase(f, relative, i >> 1 & 3);
		pattern(f, words, 6);
		if (i % 16 == 3)
			put(&f->c, ROOT + 4, 4, words[0]);
		(void)RUN(0F1A, NORMAL, 0, 0, DATA);
		f->c.dispatch.guest_depth = 0;
		(void)RUN(101A, NORMAL);
		f->c.dispatch.guest_depth = 0;
		(void)RUN(0D1A, NORMAL);
		incoming(f, (const uint8_t *)words, i % (sizeof(words) + 1));
		packet(f, words[5] & 1 ? 0 : words[4], (const uint8_t *)words, i % (sizeof(words) + 1));
		(void)RUN(0E20, NORMAL, i & 7 ? DATA + 32 : seed);
		iigs_midi_advance(&f->audio, i & 127);
		(void)RUN(0D20, NORMAL, TABLE, 64);
		if (i % 64 == 0)
			OK(0920, NORMAL, 8, 0);
		if (i % 64 == 32) { /* the program writes into the buffers */
			memset(ram(f, IN), (int)words[0] & 255, 64);
			memset(ram(f, OUT), (int)words[1] & 255, 64);
			OK(0920, NORMAL, 5, 0);
		}
	}
	f->audio.waiting = 0;
	random_calls(&f->c, 0x1a, 9);
	random_calls(&f->c, 0x20, 9);
	random_calls(&f->c, 0x1d, 9);
}

int main(int argc, char **argv)
{
	static const struct {
		const char *name;
		void (*run)(struct fixture *f);
	} tests[] = {
		{"compression", compression}, {"sequencer", sequencer}, {"midi", midi}, {"midi_sequence", midi_sequence}, {"routines", routines},
		{"random", random_data},
	};
	for (unsigned i = 0; argc == 2 && i < sizeof(tests) / sizeof(*tests); ++i) {
		if (!strcmp(argv[1], tests[i].name)) {
			struct fixture *f = make_fixture();
			tests[i].run(f);
			destroy_fixture(f);
			return 0;
		}
	}
	return 2;
}
