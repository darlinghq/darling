/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the classic Event Manager's low-level traps (plan task T7): hand-built 68k frames and register blocks go through
   the generated glue to classic_events.c, which calls the mocks of Darling's functions and of the run-loop pass (events_mock.h).
   Darling's own code (GetKeys' bit packing, StillDown's queue test, KeyTranslate's KCHR walk) is not under test here. */
#include <signal.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "events_mock.h"
#include "glue_test.h"
#include "classic_events.h"

#define KEYMAP_AT 0x174u
#define SYSEVTMASK_AT 0x144u
#define MOUSELOC_AT 0x82Cu
#define TICKS_OFFSET_AT 0xFF04u
#define MBARHEIGHT_AT 0xBAAu

/* HIToolbox's, which classic_events.c calls as a program hides and shows the menu bar */
static int menu_bar_hidden_calls, menu_bar_shown_calls;
void HideMenuBar(void) { menu_bar_hidden_calls++; }
void ShowMenuBar(void) { menu_bar_shown_calls++; }

static void reset(void) { memset(&ev, 0, sizeof ev); classic_events_forget_pass(); }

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

static struct thread reg_trap(uint16_t word, uint32_t d0, uint32_t a0)
{
	struct thread t;

	thread_init(&t);
	cg_set_d(&t.r, 0, d0);
	cg_set_a(&t.r, 0, a0);
	thread_call(&t);
	CHECK("a glue exists for the trap word", run_trap(&t, word) != NULL);
	CHECK("returns to the caller, popping only the return address", pc_of(&t) == RET_ADDR && cg_a(&t.r, 7) == t.sp + 4);
	return t;
}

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
		case 3: (void)ClassicPostEvent(1, 0); break;
		case 4: (void)ClassicGetOSEvent(-1, gm(PB_AT)); break;
		case 5: (void)ClassicOSEventAvail(-1, gm(PB_AT)); break;
		}
		_exit(0);
	}
	waitpid(pid, &status, 0);
	return WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

extern unsigned classic_test_asked;  /* asking_stubs.c */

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
	CHECK("PostEvent before classic_events_init aborts", pre_init_aborts(3));
	CHECK("GetOSEvent before classic_events_init aborts", pre_init_aborts(4));
	CHECK("OSEventAvail before classic_events_init aborts", pre_init_aborts(5));
	classic_put16(lowmem(MBARHEIGHT_AT), 20);  /* as the launcher leaves it */
	CHECK("init binds the globals", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);
	set_mask(0x00AE);

	/* Button, StillDown, WaitMouseUp, GetMouse, TickCount: one run-loop pass, then Darling's answer */
	reset();
	classic_test_asked = 0;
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
	CHECK("the calls a program polls with go through those that can wait", classic_test_asked == 8);

	/* The pass is made at most once a tick (GUESS C159), whichever polling call asks: a second call at once asks Darling
	   alone, and one after a tick has passed makes the pass again */
	reset();
	(void)pascal0(0xA975, 4);
	(void)pascal0(0xA974, 2);
	(void)pascal0(0xA973, 2);
	(void)pascal0(0xA975, 4);
	CHECK("polling calls within a tick: one pass, then Darling for each",
		ran(5, EV_POLL, EV_TICKCOUNT, EV_BUTTON, EV_STILLDOWN, EV_TICKCOUNT));
	{
		struct timespec tick = { 0, 20 * 1000 * 1000 };

		nanosleep(&tick, NULL);
	}
	ev.n = 0;
	(void)pascal0(0xA974, 2);
	CHECK("a polling call after a tick makes the pass again", ran(2, EV_POLL, EV_BUTTON));
	ev.n = 0;
	(void)pascal0(0xA9B4, 0);
	CHECK("SystemTask in the same tick asks for no second pass", ev.n == 0);
	classic_events_forget_pass();
	(void)pascal0(0xA9B4, 0);
	CHECK("SystemTask after classic_events_forget_pass makes the pass", ran(1, EV_POLL));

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
	push16(&t, 0xEEEE);  /* the result slot */
	push32(&t, 0x60000);  /* the accessory's name */
	thread_call(&t);
	run_trap(&t, 0xA9B6);
	CHECK("OpenDeskAcc: 0, no accessory can be opened, and pops the name", ev.n == 0 && classic_get16(gm(cg_a(&t.r, 7))) == 0 && cg_a(&t.r, 7) == STACK_TOP - 2);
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
	classic_test_asked = 0;
	run_trap(&t, 0xA976);
	CHECK("GetKeys: the bits of the keys that are down, at the pointer", !memcmp(gm(PB_AT), keymap_jshift_first_last, 16));
	CHECK("GetKeys: the KeyMap global holds the same", !memcmp(lowmem(KEYMAP_AT), keymap_jshift_first_last, 16));
	CHECK("GetKeys: pops the pointer", cg_a(&t.r, 7) == STACK_TOP && ran(1, EV_GETKEYS));
	CHECK("GetKeys goes through the call that can wait", classic_test_asked == 1);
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

	/* PostEvent: A0 = event code, D0 = message, D0 = result */
	reset();
	set_mask(0x00AE);
	t = reg_trap(0xA02F, 0x12345678, 0xABCD0001);  /* mouseDown; the high word of A0 is not the code */
	CHECK("PostEvent: mouseDown reaches Darling with the code from A0 and the message from D0",
		ran(1, EV_POSTEVENT) && ev.post_code == 1 && ev.post_message == 0x12345678u);
	CHECK("PostEvent: D0 is Darling's result", cg_d(&t.r, 0) == 0);
	reset();
	ev.post_result = -50;
	t = reg_trap(0xA02F, 0, 3);
	CHECK("PostEvent: a negative result is sign extended in D0", cg_d(&t.r, 0) == 0xFFFFFFCEu && ev.post_code == 3);
	for (int code = 1; code <= 7; code++) {
		static const char want[8] = { 0, 1, 1, 1, 0, 1, 0, 1 };  /* by default: mouse down and up, key down, auto key, disk, not key up or update */

		reset();
		t = reg_trap(0xA02F, 0, (uint32_t)code);
		CHECK("PostEvent: the kinds of the default system event mask are posted, the others are evtNotEnb",
			(ev.n == 1) == want[code] && cg_d(&t.r, 0) == (want[code] ? 0u : 1u));
	}
	reset();
	set_mask(0xFFFF);
	reg_trap(0xA02F, 0, 4);
	CHECK("PostEvent: keyUp once the mask enables it", ran(1, EV_POSTEVENT) && ev.post_code == 4);
	for (uint32_t code = 0; code < 0x20; code++) {
		static const uint32_t posted = 0x70BE;  /* kinds 1-5 and 7, and app1Evt to app3Evt */

		reset();
		t = reg_trap(0xA02F, 0, code);
		CHECK("PostEvent: a kind outside the OS queue is evtNotEnb even with the mask open, and is not posted",
			(ev.n == 1) == (code < 16 && (posted >> code & 1)) && (ev.n == 1 || cg_d(&t.r, 0) == 1));
	}
	reset();
	set_mask(0xFFEF);  /* what classic_lowmem_init stores: check_lowmem.c */
	reg_trap(0xA02F, 0x00010006, 12);
	CHECK("PostEvent: app1Evt is posted with its message under the initial system event mask",
		ran(1, EV_POSTEVENT) && ev.post_code == 12 && ev.post_message == 0x00010006u);
	set_mask(0xFFFF);
	reset();
	t = reg_trap(0xA02F, 0, 0xFFFF);  /* -1 */
	CHECK("PostEvent: a negative code is evtNotEnb", ev.n == 0 && cg_d(&t.r, 0) == 1);
	reset();
	set_mask(0);
	t = reg_trap(0xA02F, 0, 1);
	CHECK("PostEvent: an empty system event mask posts nothing", ev.n == 0 && cg_d(&t.r, 0) == 1);

	/* GetOSEvent and OSEventAvail: D0 = mask, A0 = record, D0 = 0 for an event and -1 for the null event, A0 unchanged */
	classic_test_asked = 0;
	for (int avail = 0; avail < 2; avail++) {
		uint16_t word = avail ? 0xA030 : 0xA031;
		enum ev_call call = avail ? EV_EVENTAVAIL : EV_GETNEXT;
		uint8_t *ret = avail ? &ev.event_avail : &ev.get_next;
		uint16_t *mask = avail ? &ev.avail_mask : &ev.next_mask;
		void **rec = avail ? &ev.avail_event : &ev.next_event;

		reset();
		set_mask(0x00AE);
		*ret = 1;
		t = reg_trap(word, 0xFFFFFFFFu, PB_AT);  /* everyEvent; the high word of D0 is not part of the mask */
		CHECK("the call reaches Darling with the record translated", ran(1, call) && *rec == gm(PB_AT));
		CHECK("only the events of the OS queue the system event mask enables are asked for (not update, activate, key up)", *mask == 0x00AE);
		CHECK("an event: D0 is 0, A0 is the record", cg_d(&t.r, 0) == 0 && cg_a(&t.r, 0) == PB_AT);
		reset();
		set_mask(0x00AE);
		t = reg_trap(word, 0, PB_AT);
		CHECK("the null event: D0 is -1", cg_d(&t.r, 0) == 0xFFFFFFFFu && cg_a(&t.r, 0) == PB_AT);
		reset();
		set_mask(0xFFFF);
		reg_trap(word, 0x0010, PB_AT);  /* keyUpMask */
		CHECK("key up is asked for once the system event mask enables it", *mask == 0x0010);
		reset();
		set_mask(0xFFFF);
		reg_trap(word, 0x0040 | 0x0100 | 0x0400 | 0x8000, PB_AT);  /* update, activate, a high-level event, an OS event */
		CHECK("update, activate, operating-system and high-level events are not in the OS queue", *mask == 0);
		reset();
		set_mask(0x00AE);
		reg_trap(word, 0x0002, PB_AT);  /* mUpMask */
		CHECK("a mask of one kind asks for that kind", *mask == 0x0002);
	}
	CHECK("GetOSEvent and OSEventAvail go through the calls that can wait", classic_test_asked == 10);

	/* FlushEvents: D0 = which mask (low word) and stop mask (high word); D0 out is 0 */
	reset();
	t = reg_trap(0xA032, 0x00080006u, 0x1234);
	CHECK("FlushEvents: which from the low word, stop from the high word", ran(1, EV_FLUSH) && ev.flush_which == 0x0006 && ev.flush_stop == 0x0008);
	CHECK("FlushEvents: D0 is 0", cg_d(&t.r, 0) == 0 && cg_a(&t.r, 0) == 0x1234);
	reset();
	t = reg_trap(0xA032, 0x8000FFFFu, 0x1234);  /* everyEvent (0xFFFF) in the low word, osMask (0x8000) in the high word */
	CHECK("FlushEvents: bit 15 in both words reaches Darling unsigned",
		ran(1, EV_FLUSH) && ev.flush_which == 0xFFFFu && ev.flush_stop == 0x8000u && cg_d(&t.r, 0) == 0);

	/* KeyTranslate: KeyTrans(transData: Ptr; keycode: INTEGER; VAR state: LONGINT): LONGINT. Darling's own function. */
	reset();
	ev.key_translate = 0x00AB0065u;
	thread_init(&t);
	push32(&t, 0xEEEEEEEE);  /* result */
	push32(&t, 0x70000);     /* the KCHR */
	push16(&t, 0x0E0E);      /* modifiers byte 0x0E, key code 0x0E */
	push32(&t, 0x71000);     /* the state */
	thread_call(&t);
	run_trap(&t, 0xA9C3);
	CHECK("KeyTranslate: the KCHR, the key code word and the state go to Darling in order",
		ran(1, EV_KEYTRANSLATE) && ev.kt_data == gm(0x70000) && ev.kt_code == 0x0E0E && ev.kt_state == gm(0x71000));
	CHECK("KeyTranslate: the long result is in the slot, 10 bytes of arguments popped",
		classic_get32(gm(cg_a(&t.r, 7))) == 0x00AB0065u && cg_a(&t.r, 7) == STACK_TOP - 4);

	/* MBarHeight: a program hides the menu bar by writing 0 there and shows it again with the bar's height */
	classic_events_refresh_keymap();
	CHECK("MBarHeight 20: the menu bar is left as it is", menu_bar_hidden_calls == 0 && menu_bar_shown_calls == 0);
	classic_put16(lowmem(MBARHEIGHT_AT), 0);
	ClassicButton();
	CHECK("MBarHeight 0 hides the menu bar when the program asks for events", menu_bar_hidden_calls == 1 && menu_bar_shown_calls == 0);
	ClassicButton();
	classic_events_refresh_keymap();
	CHECK("MBarHeight still 0: hidden once", menu_bar_hidden_calls == 1);
	classic_put16(lowmem(MBARHEIGHT_AT), 20);
	classic_events_refresh_keymap();
	CHECK("MBarHeight given back shows the menu bar", menu_bar_hidden_calls == 1 && menu_bar_shown_calls == 1);

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
