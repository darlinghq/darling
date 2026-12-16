/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory mirror (plan task M3s) around the generated glue, over a mock Carbon: MemErr and ResErr one way, CurMap,
   ResLoad and TheZone both ways. The low-memory addresses are written out here, not taken from the accessors, so a wrong
   address in the mirror cannot agree with itself. */
#include "mem_test.h"
#include "classic_mirror.h"

#define LM_THEZONE 0x118
#define LM_MEMERR 0x220
#define LM_CURMAP 0xA5A
#define LM_RESLOAD 0xA5E
#define LM_RESERR 0xA60

static struct classic_mirror mir;

/* The windows in the application's storage (classic_windows.h): what the Window Manager is told of an application's write into one */
static unsigned window_writes;
static void note_kind(void *window, int16_t kind) { (void)window; (void)kind; window_writes++; }
static void note_ref_con(void *window, int32_t ref_con) { (void)window; (void)ref_con; window_writes++; }

/* A 68k callback Carbon runs inside a call, which stores the globals directly. */
static void callback_stores(void)
{
	classic_put16(lowmem(LM_MEMERR), 7);
	classic_put16(lowmem(LM_RESERR), 3);
	classic_put16(lowmem(LM_CURMAP), 9);
	*lowmem(LM_RESLOAD) = 0;
	classic_put32(lowmem(LM_THEZONE), classic_get32(lowmem(0x2A6)));  /* SysZone */
}

static void mirror_fixture(void)
{
	fixture();
	classic_mirror_init(&mir, &mock_carbon, &lm, &mem);
}

/* How often the classic screen's hooks run */
static unsigned screen_before_calls, screen_after_calls;
static void count_screen_before(void) { screen_before_calls++; }
static void count_screen_after(void) { screen_after_calls++; }

static uint16_t lm16(uint32_t a) { return classic_get16(lowmem(a)); }
static uint32_t lm32(uint32_t a) { return classic_get32(lowmem(a)); }

/* Calls the register trap through the mirror, as the dispatcher does. */
static struct thread reg_call(uint16_t word, uint32_t d0, uint32_t a0)
{
	struct thread t;

	thread_init(&t);
	cg_set_d(&t.r, 0, d0);
	cg_set_a(&t.r, 0, a0);
	thread_call(&t);
	CHECK("the mirror runs a served trap", classic_mirror_call(&mir, &env, word, &t.r) != NULL);
	return t;
}

/* GetResource(type, id): Pascal, [return][id][type][result]. The handle comes back in the result slot. */
static uint32_t get_resource(uint32_t type)
{
	struct thread t;

	thread_init(&t);
	push32(&t, 0xDEADBEEF);
	push32(&t, type);
	push16(&t, 128);
	thread_call(&t);
	CHECK("GetResource is served", classic_mirror_call(&mir, &env, 0xA9A0, &t.r) != NULL);
	return classic_get32(gm(t.sp + 4 + 6));
}

int main(void)
{
	struct thread t;

	/* the launch state */
	fixture();
	carbon_state.cur_res = 3;
	carbon_state.mem_err = -108;
	carbon_state.res_err = -192;
	classic_mirror_init(&mir, &mock_carbon, &lm, &mem);
	CHECK("init: CurMap is Carbon's CurResFile", lm16(LM_CURMAP) == 3);
	CHECK("init: ResLoad is true", *lowmem(LM_RESLOAD) == 1);
	CHECK("init: TheZone is the application zone", lm32(LM_THEZONE) == lm32(0x2AA) && lm32(0x2AA) != 0);
	CHECK("init: MemErr and ResErr are Carbon's", lm16(LM_MEMERR) == 0xFF94 && lm16(LM_RESERR) == 0xFF40);

	/* MemErr after a failing NewHandle */
	mirror_fixture();
	t = reg_call(0xA122, PARTITION + 1, 0);
	CHECK("NewHandle beyond the partition: D0 is memFullErr", (int32_t)cg_d(&t.r, 0) == -108 && cg_a(&t.r, 0) == 0);
	CHECK("NewHandle beyond the partition: 0x220 holds memFullErr", lm16(LM_MEMERR) == (uint16_t)-108);
	reg_call(0xA122, 100, 0);
	CHECK("a good NewHandle: 0x220 is noErr again", lm16(LM_MEMERR) == 0);

	/* ResErr after a missing resource, then a found one */
	mirror_fixture();
	carbon_state.resources = 0x41424344;
	CHECK("a missing resource returns NIL", get_resource(0x57585A5A) == 0);
	CHECK("a missing resource: 0xA60 holds resNotFound", lm16(LM_RESERR) == (uint16_t)-192);
	CHECK("a found resource returns a handle", get_resource(0x41424344) == 0x50000);
	CHECK("a found resource: 0xA60 is noErr", lm16(LM_RESERR) == 0);

	/* MemErr and ResErr: the 68k's store is pushed to Carbon, so it stands unless the call sets Carbon's value again */
	mirror_fixture();
	classic_put16(lowmem(LM_MEMERR), 5);
	classic_put16(lowmem(LM_RESERR), 7);
	reg_call(0xA975, 0, 0);  /* TickCount: touches neither */
	CHECK("a 68k store to MemErr stands and reaches Carbon", lm16(LM_MEMERR) == 5 && carbon_state.mem_err == 5 && carbon_state.set_mem_err_calls == 1);
	CHECK("a 68k store to ResErr stands and reaches Carbon", lm16(LM_RESERR) == 7 && carbon_state.res_err == 7 && carbon_state.set_res_err_calls == 1);
	reg_call(0xA975, 0, 0);
	CHECK("an unchanged store is not pushed again", carbon_state.set_mem_err_calls == 1 && carbon_state.set_res_err_calls == 1);
	carbon_state.mem_err = -108;
	carbon_state.res_err = -192;
	reg_call(0xA975, 0, 0);
	CHECK("a changed Carbon MemErr replaces it", lm16(LM_MEMERR) == (uint16_t)-108);
	CHECK("a changed Carbon ResErr replaces it", lm16(LM_RESERR) == (uint16_t)-192);
	classic_put16(lowmem(LM_MEMERR), 0);
	reg_call(0xA975, 0, 0);  /* clr.w MemErr; _TickCount; tst.w MemErr */
	CHECK("clr.w MemErr survives a call that does not touch it", lm16(LM_MEMERR) == 0 && carbon_state.mem_err == 0);

	/* The classic screen is compared with the program's writes before a call and copied after it, a pass over the whole screen each
	   time (the screen hooks). A call that does not draw and does not touch pixels (screen=none in trap-status.tsv: the Palette
	   Manager's entry calls) leaves it alone; a start-up fade makes tens of thousands of such calls. Others still synchronise it. */
	mirror_fixture();
	mir.screen_before = count_screen_before;
	mir.screen_after = count_screen_after;
	screen_before_calls = screen_after_calls = 0;
	reg_call(0xA975, 0, 0);  /* TickCount: the polling call through which a direct write is shown */
	CHECK("a call that may read pixels synchronises the screen before and after", screen_before_calls == 1 && screen_after_calls == 1);
	reg_call(0xAA3D, 0, 0);  /* ProtectEntry */
	reg_call(0xAA3E, 0, 0);  /* ReserveEntry */
	reg_call(0xAA9B, 0, 0);  /* GetEntryColor */
	reg_call(0xAA9C, 0, 0);  /* SetEntryColor */
	reg_call(0xAA40, 0, 0);  /* QDError */
	CHECK("the Palette Manager's entry calls do not synchronise the screen", screen_before_calls == 1 && screen_after_calls == 1);
	reg_call(0xA975, 0, 0);
	CHECK("a call after them synchronises it again", screen_before_calls == 2 && screen_after_calls == 2);

	/* REV-A: the 68k clears MemErr, then the same error recurs */
	mirror_fixture();
	reg_call(0xA122, PARTITION + 1, 0);
	classic_put16(lowmem(LM_MEMERR), 0);
	reg_call(0xA122, PARTITION + 1, 0);
	CHECK("a repeated memFullErr after a 68k clear shows at 0x220", lm16(LM_MEMERR) == (uint16_t)-108);
	/* the same for ResErr: a missing resource, a clear, the same miss */
	mirror_fixture();
	carbon_state.resources = 0x41424344;
	get_resource(0x57585A5A);
	classic_put16(lowmem(LM_RESERR), 0);
	get_resource(0x57585A5A);
	CHECK("a repeated resNotFound after a 68k clear shows at 0xA60", lm16(LM_RESERR) == (uint16_t)-192);

	/* a 68k callback that Carbon runs inside a call and that stores the globals directly: pushed, not overwritten */
	mirror_fixture();
	carbon_state.resources = 0x41424344;
	carbon_state.during = callback_stores;
	get_resource(0x41424344);
	carbon_state.during = NULL;
	CHECK("a callback's store to MemErr stands and reaches Carbon", lm16(LM_MEMERR) == 7 && carbon_state.mem_err == 7);
	CHECK("a callback's store to ResErr stands and reaches Carbon", lm16(LM_RESERR) == 3 && carbon_state.res_err == 3);
	CHECK("a callback's store to CurMap reaches UseResFile", lm16(LM_CURMAP) == 9 && carbon_state.used_ref == 9 && carbon_state.use_calls == 1);
	CHECK("a callback's store to ResLoad reaches SetResLoad", *lowmem(LM_RESLOAD) == 0 && carbon_state.res_load == 0 && carbon_state.set_load_calls == 1);
	CHECK("a callback's store to TheZone reaches the heap", mem.the_zone == lm32(0x2A6) && lm32(LM_THEZONE) == lm32(0x2A6));

	/* REV-B: a resource handle the 68k grew, then released: the growth is credited */
	mirror_fixture();
	carbon_state.resources = 0x41424344;
	carbon_state.foreign_size = 16;
	{
		uint32_t h = get_resource(0x41424344);
		struct thread r;

		reg_call(0xA024, 1000, h);
		CHECK("the growth of a resource handle is charged", mem.used == 984);
		thread_init(&r);
		push32(&r, h);
		thread_call(&r);
		classic_mirror_call(&mir, &env, 0xA9A3, &r.r);
		CHECK("ReleaseResource gives the growth back", mem.used == 0);
	}

	/* ResLoad: a 68k write of 0 reaches Carbon, and the next GetResource returns an empty handle */
	mirror_fixture();
	carbon_state.resources = 0x41424344;
	CHECK("ResLoad on: GetResource loads", get_resource(0x41424344) == 0x50000 && carbon_state.set_load_calls == 0);
	*lowmem(LM_RESLOAD) = 0;
	CHECK("ResLoad 0 written by the 68k: GetResource returns the empty handle", get_resource(0x41424344) == 0x50010);
	CHECK("SetResLoad(false) was called once", carbon_state.set_load_calls == 1 && carbon_state.res_load == 0);
	get_resource(0x41424344);
	CHECK("an unchanged ResLoad is not pushed again", carbon_state.set_load_calls == 1);
	CHECK("ResLoad stays 0 in low memory", *lowmem(LM_RESLOAD) == 0);
	*lowmem(LM_RESLOAD) = 0xFF;
	get_resource(0x41424344);
	CHECK("a nonzero ResLoad turns loading back on", carbon_state.res_load == 1 && carbon_state.set_load_calls == 2);
	carbon_state.res_load = 0;  /* Carbon's own SetResLoad(false), as the menu code does */
	reg_call(0xA975, 0, 0);
	CHECK("a ResLoad Carbon changed is written back", *lowmem(LM_RESLOAD) == 0);

	/* CurMap is CurResFile: the 68k's write reaches UseResFile; Carbon's change comes back */
	mirror_fixture();
	reg_call(0xA975, 0, 0);
	CHECK("an unchanged CurMap is not pushed", carbon_state.use_calls == 0);
	classic_put16(lowmem(LM_CURMAP), 7);
	reg_call(0xA975, 0, 0);
	CHECK("CurMap written by the 68k reaches UseResFile", carbon_state.use_calls == 1 && carbon_state.used_ref == 7);
	reg_call(0xA975, 0, 0);
	CHECK("and is pushed once", carbon_state.use_calls == 1);
	carbon_state.cur_res = 9;  /* Carbon's UseResFile inside a trap */
	reg_call(0xA975, 0, 0);
	CHECK("CurResFile as Carbon left it is written back", lm16(LM_CURMAP) == 9 && carbon_state.use_calls == 1);
	reg_call(0xA975, 0, 0);
	CHECK("a value written back is not pushed as the 68k's", carbon_state.use_calls == 1);

	/* TheZone: the 68k's write is what GetZone returns; SetZone shows in low memory */
	mirror_fixture();
	classic_put32(lowmem(LM_THEZONE), lm32(0x2A6));  /* SysZone */
	t = reg_call(0xA11A, 0, 0);
	CHECK("TheZone written by the 68k is what GetZone returns", cg_a(&t.r, 0) == lm32(0x2A6) && mem.the_zone == lm32(0x2A6));
	reg_call(0xA01B, 0, lm32(0x2AA));
	CHECK("SetZone shows in TheZone", lm32(LM_THEZONE) == lm32(0x2AA));

	/* a trap nothing serves is not mirrored and runs nothing */
	mirror_fixture();
	classic_put16(lowmem(LM_RESERR), 0x1234);
	carbon_state.res_err = 5;
	t = (struct thread){0};
	CHECK("an unserved trap word returns NULL", classic_mirror_call(&mir, &env, 0xA89F, &t.r) == NULL);
	CHECK("an unserved trap syncs nothing", lm16(LM_RESERR) == 0x1234);

	/* A Carbon without a ResLoad getter: the mirror cannot see Carbon's own SetResLoad, only the 68k's writes */
	fixture();
	classic_mirror_init(&mir, &mock_carbon_no_getter, &lm, &mem);
	carbon_state.resources = 0x41424344;
	*lowmem(LM_RESLOAD) = 0;
	CHECK("no getter: a 68k write of 0 still makes GetResource return the empty handle", get_resource(0x41424344) == 0x50010);
	carbon_state.res_load = 1;  /* Carbon turned loading on by itself: not visible */
	reg_call(0xA975, 0, 0);
	CHECK("no getter: ResLoad stays what the 68k wrote", *lowmem(LM_RESLOAD) == 0 && carbon_state.set_load_calls == 1);

	/* a window record the application wrote into is applied to Darling's window before the next trap, and the record follows it after */
	mirror_fixture();
	{
		static const struct classic_alias_ops ops = { note_kind, note_ref_con };
		static uint8_t window[160], storage[160];

		classic_alias_set_ops(&ops);
		classic_alias_add(storage, window);
		reg_call(0xA122, 100, 0);
		CHECK("a trap with an untouched storage applies nothing", window_writes == 0);
		classic_put32(storage + 152, 0x01020304u);
		window[20] = 0x77;
		reg_call(0xA122, 100, 0);
		CHECK("a trap applies the refCon the application wrote, once", window_writes == 1);
		CHECK("the storage follows the window after the trap", storage[20] == 0x77);
		reg_call(0xA122, 100, 0);
		CHECK("the next trap applies nothing more", window_writes == 1);
		classic_alias_remove(window);
		classic_alias_set_ops(NULL);
	}

	classic_mem_free(&mem);
	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
