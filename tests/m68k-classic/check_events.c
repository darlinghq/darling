/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the classic Event Manager's low-level traps (plan task T7): hand-built 68k frames and register blocks go through
   the generated glue to classic_events.c, which calls the mocks of Darling's functions and of the run-loop pass (events_mock.h).
   Darling's own code (GetKeys' bit packing, StillDown's queue test, KeyTranslate's KCHR walk) is not under test here. */
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include "events_mock.h"
#include "glue_test.h"
#include "classic_events.h"

#define KEYMAP_AT 0x174u
#define SYSEVTMASK_AT 0x144u
#define MOUSELOC_AT 0x82Cu
#define TICKS_OFFSET_AT 0xFF04u

static void reset(void) { memset(&ev, 0, sizeof ev); }

/* The mocks ran in exactly this order (the polling pass first, then Darling). */
static int ran(unsigned n, ...)
{
	__builtin_va_list ap;
	unsigned i;
	int ok = ev.n == n;

	__builtin_va_start(ap, n);
	for (i = 0; i < n; i++) {
		int want = __builtin_va_arg(ap, int);

		ok = ok && i < sizeof ev.log / sizeof ev.log[0] && (int)ev.log[i] == want;
	}
	__builtin_va_end(ap);
	return ok && !ev.bad_polls;
}

/* A Pascal call with a result slot of `result` bytes (0, 2 or 4) and no arguments pushed by the caller. */
static struct thread pascal0(uint16_t word, unsigned result)
{
	struct thread t;

	thread_init(&t);
	if (result == 2)
		push16(&t, 0xEEEE);
	if (result == 4)
		push32(&t, 0xEEEEEEEE);
	thread_call(&t);
	CHECK("a glue exists for the trap word", run_trap(&t, word) != NULL);
	CHECK("returns to the caller", pc_of(&t) == RET_ADDR);
	return t;
}

static uint8_t bool_result(const struct thread *t) { return gm(cg_a(&t->r, 7))[0]; }

static void set_mask(uint16_t m) { classic_put16(lowmem(SYSEVTMASK_AT), m); }

/* Runs one pre-init call in a child and checks that it aborts with SIGABRT rather than crashing or continuing. */
static int pre_init_aborts(int which)
{
	pid_t pid;
	int status;

	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		freopen("/dev/null", "w", stderr);
		switch (which) {
		case 0: (void)ClassicTickCount(); break;
		case 1: ClassicGetKeys(NULL); break;
		case 2: classic_events_refresh_keymap(); break;
		}
		_exit(0);
	}
	waitpid(pid, &status, 0);
	return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

int main(void)
{
	struct thread t;
	struct classic_error err;
	static const uint8_t keymap_jshift_first_last[16] = { 0x01, 0, 0, 0, 0x40, 0, 0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0x80 };
	static const uint8_t none[16];

	/* nothing may run before classic_events_init: every call that touches low-memory globals aborts loudly */
	CHECK("TickCount before classic_events_init aborts", pre_init_aborts(0));
	CHECK("GetKeys before classic_events_init aborts", pre_init_aborts(1));
	CHECK("refresh_keymap before classic_events_init aborts", pre_init_aborts(2));
	CHECK("init binds the globals", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	set_mask(0x00AE);  /* what classic_lowmem_init stores: check_lowmem.c */

	/* Button, StillDown, WaitMouseUp, GetMouse, TickCount: one run-loop pass, then Darling's answer */
	reset();
	ev.button = 1;
	t = pascal0(0xA974, 2);
	CHECK("Button: pass, then Darling's Button", ran(2, EV_POLL, EV_BUTTON));
	CHECK("Button: TRUE while pressed, in the high byte of the result word", bool_result(&t) == 1 && cg_a(&t.r, 7) == STACK_TOP - 2);
	reset();
	t = pascal0(0xA974, 2);
	CHECK("Button: FALSE when released", bool_result(&t) == 0 && ran(2, EV_POLL, EV_BUTTON));
	reset();
	ev.still_down = 1;
	t = pascal0(0xA973, 2);
	CHECK("StillDown: pass, then Darling's StillDown, TRUE", ran(2, EV_POLL, EV_STILLDOWN) && bool_result(&t) == 1);
	reset();
	t = pascal0(0xA973, 2);
	CHECK("StillDown: FALSE", ran(2, EV_POLL, EV_STILLDOWN) && bool_result(&t) == 0);
	reset();
	ev.wait_up = 1;
	t = pascal0(0xA977, 2);
	CHECK("WaitMouseUp: pass, then Darling's WaitMouseUp", ran(2, EV_POLL, EV_WAITMOUSEUP) && bool_result(&t) == 1);
	reset();
	t = pascal0(0xA977, 2);
	CHECK("WaitMouseUp: FALSE", bool_result(&t) == 0 && ran(2, EV_POLL, EV_WAITMOUSEUP));
	reset();
	ev.ticks = 0xFFFFFF00u;
	t = pascal0(0xA975, 4);
	CHECK("TickCount: pass, then the unsigned long", ran(2, EV_POLL, EV_TICKCOUNT) && classic_get32(gm(cg_a(&t.r, 7))) == 0xFFFFFF00u);
	reset();
	ev.ticks = 0xFFFFFF00u;
	classic_put32(lowmem(TICKS_OFFSET_AT), 0x00000123u);
	t = pascal0(0xA975, 4);
	CHECK("TickCount: adds the big-endian offset at 0xFF04 modulo 2^32",
		ran(2, EV_POLL, EV_TICKCOUNT) && classic_get32(gm(cg_a(&t.r, 7))) == 0x00000023u);
	reset();
	ev.ticks = 1005u;
	classic_put32(lowmem(TICKS_OFFSET_AT), 0xFFFFFC18u);  /* -1000, as after `Ticks := 0` at tick 1000 */
	t = pascal0(0xA975, 4);
	CHECK("TickCount: negative offset after Ticks := 0 shifts the count", classic_get32(gm(cg_a(&t.r, 7))) == 5u);
	classic_put32(lowmem(TICKS_OFFSET_AT), 0);
	reset();
	ev.mouse_v = -3;
	ev.mouse_h = 0x1234;
	thread_init(&t);
	push32(&t, PB_AT);
	thread_call(&t);
	run_trap(&t, 0xA972);
	CHECK("GetMouse: pass, then Darling's GetMouse", ran(2, EV_POLL, EV_GETMOUSE) && ev.mouse_dest == gm(PB_AT));
	CHECK("GetMouse: v then h, big-endian, at the pointer", classic_get16(gm(PB_AT)) == 0xFFFD && classic_get16(gm(PB_AT) + 2) == 0x1234);
	CHECK("GetMouse: pops the pointer", cg_a(&t.r, 7) == STACK_TOP);
	reset();
	thread_init(&t);
	push32(&t, MOUSELOC_AT);
	thread_call(&t);
	run_trap(&t, 0xA972);
	CHECK("GetMouse into a low-memory global goes to the block", ev.mouse_dest == lowmem(MOUSELOC_AT));

	/* Desk Manager */
	reset();
	t = pascal0(0xA9B4, 0);
	CHECK("SystemTask: the pass and nothing else", ran(1, EV_POLL) && cg_a(&t.r, 7) == STACK_TOP);
	reset();
	thread_init(&t);
	push32(&t, 0x60000);  /* the event record */
	push32(&t, 0x61000);  /* the window */
	thread_call(&t);
	run_trap(&t, 0xA9B3);
	CHECK("SystemClick: does nothing, pops its 8 bytes", ev.n == 0 && pc_of(&t) == RET_ADDR && cg_a(&t.r, 7) == STACK_TOP);
	reset();
	thread_init(&t);
	push16(&t, 0xEEEE);
	push16(&t, 3);  /* the Copy command */
	thread_call(&t);
	run_trap(&t, 0xA9C2);
	CHECK("SystemEdit: FALSE, no accessory takes the command", ev.n == 0 && bool_result(&t) == 0 && cg_a(&t.r, 7) == STACK_TOP - 2);

	/* GetKeys: the 16 bytes at the pointer and the KeyMap global agree, key code k is bit k & 7 of byte k >> 3 */
	reset();
	memset(lowmem(KEYMAP_AT), 0xEE, 16);
	ev.keys_down[0x26] = ev.keys_down[0x38] = ev.keys_down[0x00] = ev.keys_down[127] = 1;  /* J, Shift, A, the last key */
	thread_init(&t);
	memset(gm(PB_AT), 0xEE, 16);
	push32(&t, PB_AT);
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys: the bits of the keys that are down, at the pointer", !memcmp(gm(PB_AT), keymap_jshift_first_last, 16));
	CHECK("GetKeys: the KeyMap global holds the same", !memcmp(lowmem(KEYMAP_AT), keymap_jshift_first_last, 16));
	CHECK("GetKeys: pops the pointer", cg_a(&t.r, 7) == STACK_TOP && ran(1, EV_GETKEYS));
	reset();
	ev.keys_down[0x26] = 1;
	thread_init(&t);
	push32(&t, KEYMAP_AT);  /* GetKeys(&KeyMap): the pointer is below 64 KiB */
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys into the KeyMap global itself", lowmem(KEYMAP_AT)[4] == 0x40 && lowmem(KEYMAP_AT)[0] == 0 && lowmem(KEYMAP_AT)[7] == 0);
	reset();
	memset(lowmem(KEYMAP_AT), 0xEE, 16);
	ev.keys_down[0x00] = 1;
	thread_init(&t);
	push32(&t, 0);  /* GetKeys(NIL): refreshes KeyMap without copying to a caller buffer */
	thread_call(&t);
	run_trap(&t, 0xA976);
	CHECK("GetKeys(NIL): pops the pointer and refreshes KeyMap without crashing",
		cg_a(&t.r, 7) == STACK_TOP && ran(1, EV_GETKEYS) && lowmem(KEYMAP_AT)[0] == 0x01 && !memcmp(lowmem(KEYMAP_AT) + 1, none + 1, 15));
	reset();
	ev.keys_down[0x26] = 1;
	classic_events_refresh_keymap();
	CHECK("a key goes down: the KeyMap global shows it", lowmem(KEYMAP_AT)[4] == 0x40);
	ev.keys_down[0x26] = 0;
	classic_events_refresh_keymap();
	CHECK("the key goes up: the global shows that", !memcmp(lowmem(KEYMAP_AT), none, 16));

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
