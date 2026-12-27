/* SPDX-License-Identifier: GPL-3.0-only */
/* Host test of the Delay trap (plan task T5c): a hand-built register block goes through the generated glue to classic_time.c, which
   calls the mock of Darling's Delay (events_mock.h). Darling's own sleep is not under test here. */
#include "events_mock.h"
#include "glue_test.h"
#include "classic_events.h"
#include "classic_time.h"

#define TICKS_OFFSET_AT 0xFF04u

static void reset(void) { memset(&ev, 0, sizeof ev); }

int main(void)
{
	struct thread t;
	struct classic_error err;

	CHECK("init binds the globals", classic_events_init(arena + LOWMEM_AT, &err) == CLASSIC_OK);

	/* Delay(numTicks: A0, finalTicks: D0): Darling's count plus the engine's Ticks offset, in D0 */
	reset();
	ev.delay_final = 1000u;
	thread_init(&t);
	cg_set_a(&t.r, 0, 3);
	cg_set_d(&t.r, 0, 0xDEADBEEFu);
	thread_call(&t);
	CHECK("a glue exists for 0xA03B", run_trap(&t, 0xA03B) != NULL);
	CHECK("Delay: the tick count of A0 reaches Darling, once", ev.n == 1 && ev.log[0] == EV_DELAY && ev.delay_n == 3u);
	CHECK("Delay: what the program drew is shown before the wait", shown_before_delay == 1);
	CHECK("Delay: the final count is in D0 (no offset: 1000)", cg_d(&t.r, 0) == 1000u);
	CHECK("Delay: A0 keeps the count", cg_a(&t.r, 0) == 3u);
	CHECK("Delay: returns to the caller, popping only the return address", pc_of(&t) == RET_ADDR && cg_a(&t.r, 7) == t.sp + 4);
	CHECK("Delay: no run-loop pass, and Darling got a pointer", ev.bad_polls == 0 && ev.delay_ftp != NULL);

	/* the offset: added big-endian from 0xFF04, modulo 2^32, as TickCount adds it */
	reset();
	ev.delay_final = 0xFFFFFF00u;
	classic_put32(lowmem(TICKS_OFFSET_AT), 0x00000123u);
	thread_init(&t);
	cg_set_a(&t.r, 0, 60);
	thread_call(&t);
	run_trap(&t, 0xA03B);
	CHECK("Delay: the Ticks offset is added modulo 2^32", cg_d(&t.r, 0) == 0x00000023u && ev.delay_n == 60u);
	reset();
	ev.delay_final = 1005u;
	classic_put32(lowmem(TICKS_OFFSET_AT), 0xFFFFFC18u);  /* -1000, as after `Ticks := 0` at tick 1000 */
	thread_init(&t);
	thread_call(&t);
	run_trap(&t, 0xA03B);
	CHECK("Delay: a negative offset shifts the count", cg_d(&t.r, 0) == 5u && ev.delay_n == 0u);
	classic_put32(lowmem(TICKS_OFFSET_AT), 0);

	/* the host's unsigned long is 64 bits: the high half of Darling's count and of A0 does not leak */
	reset();
	ev.delay_final = 0xABCD00000000002Au;
	thread_init(&t);
	cg_set_a(&t.r, 0, 0xFFFFFFFFu);
	thread_call(&t);
	run_trap(&t, 0xA03B);
	CHECK("Delay: D0 is the low 32 bits of Darling's count", cg_d(&t.r, 0) == 0x2Au);
	CHECK("Delay: A0 reaches Darling as a 32-bit unsigned count", ev.delay_n == 0xFFFFFFFFul);

	printf("%d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
