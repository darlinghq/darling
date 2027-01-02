// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The loop that runs the program: a slice of the processor for each vertical blank, then what the machine does by itself, and Darling's
// run loop, which shows the screen and brings the input.
#include "iigs_scan.h"
#include "iigs_session.h"
#include "iigs_stick.h"

#include <dlfcn.h>
#include <mach/mach_time.h>
#include <stddef.h>
#include <stdio.h>
#include <unistd.h>

enum { FRAMES = 60 };
/* Where the vectors of the processor lead: into its last page, which traps. GUESS: any address that the manuals do not name would do. */
enum { INTERRUPT = 0xffc0, BREAK = 0xffc4, OTHER = 0xffc8 };
/* The bits of the state register for the auxiliary memory in the place of main memory. The stack has one of its own. */
enum { AUXILIARY = 0x30 };

static double seconds(void)
{
	static mach_timebase_info_data_t base;
	if (!base.denom)
		mach_timebase_info(&base);
	return (double)mach_absolute_time() * base.numer / base.denom / 1e9;
}

static uint32_t here(const struct iigs_cpu *cpu)
{
	return (uint32_t)cpu->pbr << 16 | cpu->pc;
}

/* What an interrupt asks for is done between the slices, so it only has to return, as RTI does. */
static bool return_from_interrupt(struct iigs_cpu *cpu)
{
	uint8_t frame[4] = {0};
	unsigned size = cpu->e ? 3 : 4; /* in emulation mode the bank is not on the stack */
	if (!iigs_guest_read(cpu->memory, cpu->s + 1u, frame, size))
		return false;
	cpu->s = (uint16_t)(cpu->s + size);
	cpu->p = frame[0];
	cpu->pc = (uint16_t)iigs_read(frame + 1, 2);
	cpu->pbr = frame[3];
	return true;
}

/* Whether the last call only asked for the time */
static bool asked_time(const struct iigs_dispatch_result *result)
{
	enum { TICK_COUNT = 0x1006, GET_TICK = 0x2503 };
	return result->family == IIGS_CALL_TOOL && (result->number == TICK_COUNT || result->number == GET_TICK);
}

/* A call that has lasted half a second waits for the user, and the blanks go on meanwhile. Not so for a call that only asks for the time: the
 * host has held it up, and its program may wait for a certain tick. */
static void follow_long_call(struct iigs_session *session)
{
	if (session->calls.depth && seconds() - session->calls.since >= 0.5 && !(session->calls.depth == 1 && asked_time(&session->dispatch.result)))
		iigs_clock_follow(&session->clock, TickCount());
}

uint64_t iigs_run_ticks(void *context)
{
	struct iigs_session *session = context;
	follow_long_call(session);
	return session->clock.ticks;
}

/* A call takes the time of the machine that it took here, or else a program that does nothing but calls would hold up what is done
 * between the slices. */
static void spend(struct iigs_session *session, double since, uint64_t cycles)
{
	double spent = seconds() - since;
	uint64_t most = iigs_hardware_speed(&session->hardware), passed = spent >= 1 ? most : spent <= 0 ? 0 : (uint64_t)(spent * (double)most);
	if (session->cpu.cycles - cycles < passed)
		session->cpu.cycles = cycles + passed;
}

static bool trap(void *context, struct iigs_cpu *cpu)
{
	struct iigs_dispatch *dispatch = context;
	struct iigs_session *session = (struct iigs_session *)((char *)dispatch - offsetof(struct iigs_session, dispatch));
	uint32_t entry = here(cpu);
	if (entry == INTERRUPT)
		return return_from_interrupt(cpu);
	if (entry == BREAK || entry == OTHER) {
		iigs_end_break(&session->end, cpu);
		return false;
	}
	if (iigs_end_entry(&session->end, cpu))
		return false;
	uint64_t cycles = cpu->cycles;
	double since = seconds();
	/* Native code works on main memory, so for a call the program's auxiliary memory is out of the place of bank $00. */
	uint8_t state = iigs_hardware_state(&session->hardware);
	if (state & AUXILIARY)
		iigs_hardware_set_state(&session->hardware, state & (uint8_t)~AUXILIARY);
	if (!session->calls.depth++)
		session->calls.since = since;
	bool goes_on = iigs_dispatch_trap(context, cpu);
	follow_long_call(session);
	--session->calls.depth;
	if (state & AUXILIARY)
		iigs_hardware_set_state(&session->hardware, iigs_hardware_state(&session->hardware) | (state & AUXILIARY));
	if (dispatch->result.call)
		iigs_requests_served(session);
	spend(session, since, cycles);
	return goes_on;
}

/* W65C816S data sheet, the table of the vectors in native and in emulation mode */
static void set_vectors(struct iigs_memory *memory)
{
	static const struct { uint16_t at, to; } vectors[] = {
		{0xffe4, OTHER}, {0xffe6, BREAK}, {0xffe8, OTHER}, {0xffea, INTERRUPT}, {0xffee, INTERRUPT},
		{0xfff4, OTHER}, {0xfff8, OTHER}, {0xfffa, OTHER}, {0xfffc, OTHER}, {0xfffe, BREAK},
	};
	/* Bank $00 shows the ROM, which is in bank $FF, or the memory of the language card. */
	for (size_t i = 0; i < sizeof(vectors) / sizeof(*vectors); ++i) {
		iigs_write(memory->ram + vectors[i].at, 2, vectors[i].to);
		iigs_write(memory->ram + (0xff0000u | vectors[i].at), 2, vectors[i].to);
	}
}

#pragma mark Input

/* A program that reads the mouse register counts the steps for a pointer of its own, which can be in another place than Darling's. Where
 * Darling's pointer comes to an edge of the screen, the way goes on until the program's is there too. */
static void mouse_register(struct iigs_session *session, int16_t x, int16_t y, bool down)
{
	enum { ACROSS = 640 };
	static bool known;
	static int last_x, last_y;
	/* The program may have chosen its mode with the bytes of the lines alone. */
	bool wide = !iigs_hardware_super_hires(&session->hardware) || session->memory.ram[IIGS_SCBS] & IIGS_SCB_640;
	int right = wide ? 639 : 319, bottom = IIGS_SCREEN_ROWS - 1;
	x = (int16_t)(x * (right + 1) / (int)CGDisplayPixelsWide(CGMainDisplayID()));
	int to_x = x < 0 ? 0 : x > right ? right : x, to_y = y < 0 ? 0 : y > bottom ? bottom : y;
	int way_x = to_x - last_x, way_y = to_y - last_y;
	if (way_x && (!to_x || to_x == right))
		way_x = to_x ? ACROSS : -ACROSS;
	if (way_y && (!to_y || to_y == bottom))
		way_y = to_y ? ACROSS : -ACROSS;
	if (known)
		iigs_hardware_mouse(&session->hardware, way_x, way_y, down);
	last_x = to_x;
	last_y = to_y;
	known = true;
}

/* GetFrontProcess names this process also while a program of the host is in front, as a Mac always has a front process. The window system
 * layer of Darling says then that there is none. */
static bool in_front(void)
{
	static CGError (*front_process)(pid_t *);
	static bool looked;
	pid_t front = 0;
	if (!looked)
		front_process = (CGError (*)(pid_t *))dlsym(RTLD_DEFAULT, "_CGSGetFrontProcess");
	looked = true;
	return !front_process || (front_process(&front) == kCGErrorSuccess && front == getpid());
}

/* The state of the keys and the mouse, which the registers show at any time */
static void look_at_input(struct iigs_session *session)
{
	KeyMap keys;
	UInt32 modifiers = GetCurrentKeyModifiers();
	struct iigs_hardware *hardware = &session->hardware;
	uint8_t *ram = session->memory.ram;
	uint16_t x, y;
	bool down;
	GetKeys(keys);
	iigs_stick_keys(hardware, (const uint8_t *)keys, (uint8_t)((modifiers & shiftKey ? IIGS_KEY_SHIFT : 0) |
		(modifiers & controlKey ? IIGS_KEY_CONTROL : 0) | (modifiers & alphaLock ? IIGS_KEY_CAPS : 0) |
		(modifiers & optionKey ? IIGS_KEY_OPTION : 0) | (modifiers & cmdKey ? IIGS_KEY_COMMAND : 0)), in_front());
	hardware->button = Button();
	iigs_event_mouse(&session->managers, &x, &y, &down);
	mouse_register(session, (int16_t)x, (int16_t)y, down);
	/* The firmware of the mouse leaves its place in the screen holes of slot 4 (Firmware Reference, table 10-3; Technical Note 25). */
	ram[0x47c] = (uint8_t)x;
	ram[0x57c] = (uint8_t)(x >> 8);
	ram[0x4fc] = (uint8_t)y;
	ram[0x5fc] = (uint8_t)(y >> 8);
	ram[0x77c] = down ? 0x80 : 0;
}

/* The keyboard register and the Event Manager have the same keys on the machine; here the first that asks takes a key. */
void iigs_run_want_key(void *context)
{
	static UInt32 last;
	struct iigs_session *session = context;
	UInt32 now = TickCount();
	uint8_t key;
	session->requests.at_work = true;
	if (now == last)
		return;
	last = now;
	if (iigs_event_key(&session->managers, &key))
		iigs_hardware_key(&session->hardware, key);
}

/* The drive is there and empty, so a program that only tries it goes on by itself. This is one that has done nothing else for a long time; if
 * it has asked for events meanwhile, its user can still quit it. */
void iigs_run_disk(void *context, uint32_t address, bool write)
{
	struct iigs_session *session = context;
	uint64_t looked = session->requests.looked, window = (uint64_t)IIGS_DISK_SECONDS * iigs_hardware_speed(&session->hardware);
	if (!iigs_end_told(&session->end) && (!looked || session->cpu.cycles - looked > window))
		iigs_end_disk(&session->end, &session->cpu, address, write);
}

#pragma mark The loop

/* Until the time of the next blank */
static void pass(double until)
{
	double left = until - seconds();
	do {
		SInt32 done = CFRunLoopRunInMode(kCFRunLoopDefaultMode, left > 0 ? left : 0, true);
		left = until - seconds();
		if (done != kCFRunLoopRunHandledSource)
			break;
	} while (left > 0);
}

/* What the machine does by itself with every blank. False when a routine of the program that belongs to it cannot run. */
static bool blank(struct iigs_session *session)
{
	static double last;
	double now = seconds(), passed = last ? (now - last) * 1e6 : 0;
	last = now;
	iigs_output_poll(session->output);
	iigs_midi_advance(&session->audio, passed < 1e6 ? (uint32_t)passed : 1000000);
	/* The routines of the program are in main memory. */
	if (iigs_hardware_state(&session->hardware) & IIGS_STATE_AUXILIARY)
		return true;
	return iigs_audio_run_routines(&session->audio, &session->cpu) && iigs_tools_poll(&session->dispatch, &session->cpu);
}

static int crashed(struct iigs_session *session, const char *what, const uint32_t *address)
{
	if (!iigs_end_told(&session->end))
		iigs_end_crash(&session->end, what, &session->cpu, address);
	return 1;
}

/* The dispatcher stopped, or one of the watches here did and has told the end already. False if the program only waits. */
static bool stopped(struct iigs_session *session, char *next, size_t size)
{
	const struct iigs_dispatch_result *result = &session->dispatch.result;
	if (iigs_end_told(&session->end))
		return true;
	switch (result->stop) {
	case IIGS_DISPATCH_MIDI_OUTPUT:
	case IIGS_DISPATCH_SPEECH:
		return false;
	case IIGS_DISPATCH_TEXT_INPUT:
		if (iigs_dispatch_resume_text(&session->dispatch, &session->cpu) || result->stop == IIGS_DISPATCH_TEXT_INPUT)
			return false;
		break;
	case IIGS_DISPATCH_QUIT: {
		const struct iigs_os_quit *quit = iigs_os_quit_result(session->dispatch.os);
		/* The start program is this one, or the one that has started it. It does not come back by itself. */
		if (quit && quit->path && !quit->first)
			snprintf(next, size, "%s", quit->path);
		else if (iigs_requests_gave_up(session))
			iigs_end_gave_up(&session->end, &session->cpu);
		break;
	}
	default:
		break;
	}
	if (!iigs_end_told(&session->end))
		iigs_end_stopped(&session->end, result, &session->cpu);
	return true;
}

int iigs_session_run(struct iigs_session *session, char *next, size_t size)
{
	struct iigs_cpu *cpu = &session->cpu;
	double time = seconds();
	bool waits = false; /* for a key: the processor stands still */
	*next = 0;
	set_vectors(&session->memory);
	cpu->trap = trap;
	for (;;) {
		/* The blanks come twice as often until the tick count has made up for those that were too late. */
		unsigned frames = FRAMES;
		if (waits)
			iigs_clock_follow(&session->clock, TickCount());
		else if (iigs_clock_blank(&session->clock, TickCount()))
			frames *= 2;
		look_at_input(session);
		if (!waits && !blank(session))
			return crashed(session, "A routine that it runs with every blank of the screen, or for its music, failed.", NULL);
		if (waits)
			iigs_output_poll(session->output);
		switch (waits ? IIGS_STOP_TRAP : iigs_scan_run(&session->dispatch, cpu, &session->hardware, iigs_hardware_speed(&session->hardware) / frames)) {
		case IIGS_STOP_BUDGET: break;
		case IIGS_STOP_TRAP:
			if (stopped(session, next, size))
				return iigs_end_told(&session->end);
			waits = session->dispatch.result.stop == IIGS_DISPATCH_TEXT_INPUT;
			break;
		case IIGS_STOP_WAI: cpu->irq = true; break; /* the interrupt of the next blank */
		case IIGS_STOP_STP: return crashed(session, "It stopped the processor.", NULL);
		case IIGS_STOP_FAULT: return crashed(session, "It used memory that is not there.", &cpu->fault_address);
		}
		/* The disk port tells its use in the middle of an instruction. */
		if (iigs_end_told(&session->end))
			return 1;
		iigs_screen_refresh(session);
		time += 1.0 / frames;
		/* A call that waited for the user, or a slow machine: the time is not made up for. */
		if (time < seconds() - 0.1)
			time = seconds();
		pass(time);
		if (cpu->irq) {
			/* One instruction takes it, or goes on after the WAI when interrupts are off. */
			iigs_cpu_run(cpu, 1);
			cpu->irq = false;
		}
	}
}
