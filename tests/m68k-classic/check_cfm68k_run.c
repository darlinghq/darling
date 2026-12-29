/* SPDX-License-Identifier: GPL-3.0-only */
/* A CFM-68K application of the fixture (tests/m68k-classic/cfm68k, no-import variant) run on the classic image's engine after
   classic_cfm68k_load prepared it: its init vector installs the _LoadSeg and _UnloadSeg patches through _SetToolTrapAddress, a
   call through the jump table reaches segment 2 (which calls back into segment 1) through the patched _LoadSeg, and a call
   through a transition vector goes through %_segLoader once and straight to the function the second time.

   The %_segLoader and the init routine are the fixture's MODEL (segloader.s, our own code, not Apple's): every check that depends
   on them says so. RT leaves open when the patches go in and how the loader is entered (GUESS CG1, CG2, CF1 to CF5). What is
   served here, as Launch68kApp's run loop will serve it: _GetResource and _HLock from the application's resources, and the
   Trap Manager calls through classic_trapaddr. The 68020 modes of the fixture (RT 2-13's calling sequence) make the model a
   68030 test only. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "classic_cfm68k_load.h"
#include "classic_engine_test.h"
#include "classic_internal.h"
#include "classic_mm.h"
#include "classic_segload.h"
#include "classic_trapaddr.h"
#include "cfm68k_fixture_test.h"

/* classic_mm.c's generated Appearance wrappers find Darling's functions here; this test serves none of them */
void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}

/* The fixture's layout, copied from cfm68k/cfm68k.inc as check_cfm68k_load.c does. */
#define JT_SEG2_VALUE 64u
#define VEC_TRIPLE 108u
#define VEC_INIT 120u
#define SEGLOADER_OFF 0u
#define LOADSEG_PATCH_OFF 0x40u
#define UNLOADSEG_PATCH_OFF 0x60u
#define SEG2_TRIPLE 0x60u
#define TN_LOADSEG 0x1F0u
#define TN_UNLOADSEG 0x1F1u
#define GET_TOOL_TRAP 0xA746u
#define SEG2_RESULT 0x3333u
#define TRIPLE_RESULT 21u
#define TRIPLE_RESULT2 24u
#define TRIPLE_ARG 7u
#define TRIPLE_ARG2 8u

struct sc {
	struct eng e;
	struct app_fixture x;
	struct classic_cfm68k_adapter a;
	struct classic_cfm68k_app app;
	unsigned gets, hlocks, loadseg_stubs, sets, tgets;  /* the traps served, and _LoadSeg's own stub reached (the unpatched trap) */
	uint32_t code_at[8];                         /* where each CODE resource was copied */
	struct classic_segloader sl;                 /* Darling's own Segment Loader, served only when use_sl is set (no patch installed) */
	int use_sl;
	enum classic_native last;
	struct classic_error err;
};

#define APP(s) (REGS(s) + 0x1000)
#define MASTERS(s) (REGS(s) + 0x2000)  /* one master pointer per CODE id */

static void teardown(struct sc *s)
{
	if (s->use_sl)
		classic_segload_free(&s->sl);
	classic_cfm68k_free(&s->app);
	eng_release(s);
	memset(s, 0, sizeof *s);
}

static int setup(struct sc *s, const char *gen, const char *prebuilt)
{
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_options opt;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	app_fixture(&s->x, gen, prebuilt, 88, 88, 0, "rseg1_noimports.bin");
	opt = (struct classic_options){ .model = CLASSIC_MODEL_68030, .app_name = "CFM68K", .refnum = 2, .res = &s->x.seam };
	if (classic_build_image(&h, &opt, &s->e.img, &s->err) != CLASSIC_OK) {
		printf("FAIL: build: %s\n", s->err.message);
		failures++;
		return 0;
	}
	classic_cfm68k_host_init(&s->a, &s->e.img, &h);
	if (classic_cfm68k_load(&s->e.img, &s->x.seam, &s->a.host, &s->app, &s->err) != CLASSIC_OK) {
		printf("FAIL: load: %s\n", s->err.message);
		failures++;
		return 0;
	}
	return eng_create(s, CLASSIC_MODEL_68030);
}

/* _GetResource('CODE', id): the resource copied into guest memory once, behind a master pointer at a fixed cell per id. */
static void serve_get_resource(struct sc *s, uint32_t sp)
{
	struct classic_res seam = fake_res_seam(&s->x.res);
	const uint8_t *bytes;
	uint32_t length, handle = 0;
	int16_t id = (int16_t)rd16(s, sp + 4);

	s->gets++;
	if (rd32(s, sp + 6) == CLASSIC_RES_CODE && id > 0 && id < 8 && seam.get(seam.ctx, CLASSIC_RES_CODE, id, &bytes, &length)) {
		uint8_t *host;

		if (!s->code_at[id] && real_map(&s->e.host, length, &host, &s->code_at[id]))
			memcpy(host, bytes, length);
		if (s->code_at[id]) {
			handle = MASTERS(s) + 4u * (uint32_t)id;
			wr32(s, handle, s->code_at[id]);
		}
	}
	wr32(s, sp + 10, handle);
	set32(s, R_PC, rd32(s, sp));
	set32(s, R_A(7), sp + 10);
}

static int serve(struct sc *s, uint32_t n)
{
	const struct classic_stub *st = &s->e.img.stubs[n];
	uint32_t sp = reg32(s, R_A(7));

	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "GetResource")) {
		serve_get_resource(s, sp);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_OS && !strcmp(st->name, "HLock")) {  /* register based: A0 the handle; the model's blocks do not move */
		s->hlocks++;
		set32(s, R_D(0), 0);
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 4);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_OS && (!strcmp(st->name, "GetTrapAddress") || !strcmp(st->name, "SetTrapAddress"))) {
		struct classic_trapaddr_regs r = { reg32(s, R_D(0)), reg32(s, R_D(1)), reg32(s, R_A(0)) };

		if (classic_trapaddr(&s->e.img, &r) != CLASSIC_TRAPADDR_OK)
			return 0;
		s->sets += !strcmp(st->name, "SetTrapAddress");
		s->tgets += !strcmp(st->name, "GetTrapAddress");
		set32(s, R_D(0), r.d0);
		set32(s, R_A(0), r.a0);
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 4);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "LoadSeg")) {
		s->loadseg_stubs++;
		if (s->use_sl) {
			s->last = classic_segload_serve(&s->sl, st, at(s, REGS(s), sizeof(struct m68k_regs)), &s->err);
			return s->last == CLASSIC_NATIVE_DONE;
		}
	}
	return 0;
}

/* Runs until the program returns to stub 0 or reaches a stub nobody serves. */
static void run(struct sc *s)
{
	for (;;) {
		s->e.event = m68k_run(s->e.ctx, REGS(s), 100000);
		if (M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE && serve(s, M68K_EVENT_ARG(s->e.event)))
			continue;
		s->e.stopped = M68K_EVENT_KIND(s->e.event) == M68K_EVENT_NATIVE ? M68K_EVENT_ARG(s->e.event) : 0;
		return;
	}
}

static uint32_t code_base(struct sc *s) { return s->app.fragment.section_address[0]; }
static uint32_t vector(struct sc *s, uint32_t off) { return s->e.img.a5 + off; }

/* The trap table entry of a Toolbox trap, read through _GetToolTrapAddress's own implementation. */
static uint32_t tool_trap(struct sc *s, uint32_t number)
{
	struct classic_trapaddr_regs r = { number, GET_TOOL_TRAP, 0 };

	return classic_trapaddr(&s->e.img, &r) == CLASSIC_TRAPADDR_OK ? r.a0 : 0xDEADBEEFu;
}

/* Calls a function through its transition vector as RT 2-13 gives the sequence: A1 = vector + 4, the entry from the first word,
   one argument on the stack (the init block pointer, or the function's argument), and a return to stub 0. */
static void call_vector(struct sc *s, uint32_t vec, uint32_t arg)
{
	uint32_t sp = s->e.img.a7 - 8;

	eng_start(s, rd32(s, vec), 0);
	wr32(s, sp, classic_stub_address(&s->e.img, 0));
	wr32(s, sp + 4, arg);
	set32(s, R_A(7), sp);
	set32(s, R_SSP, sp);
	set32(s, R_A(1), vec + 4);
	set32(s, R_A(5), s->e.img.a5);
}

/* The model's init routine: installs the patches. */
static void run_init(struct sc *s)
{
	call_vector(s, vector(s, VEC_INIT), 0);
	run(s);
}

/* JSR abs.L to a jump table entry (+2, where a call enters), then MOVE.L D0,cell 0 and RTS: how segment code calls through the table. */
static void call_jump_table(struct sc *s, uint32_t entry)
{
	uint32_t pc = APP(s);

	eng_start(s, pc, 0);
	set32(s, R_A(5), s->e.img.a5);
	PUT(s, pc, 0x4EB9, HI(entry + 2), LO(entry + 2), 0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), 0x4E75);
	run(s);
}

/* MOVE.L #arg,-(A7); LEA vector,A1; MOVEA.L (A1)+,A0; JSR (A0); MOVE.L D0,cell 0; RTS: the caller's side of RT 2-13. */
static void call_through_vector(struct sc *s, uint32_t vec, uint32_t arg)
{
	uint32_t pc = APP(s);

	eng_start(s, pc, 0);
	set32(s, R_A(5), s->e.img.a5);
	PUT(s, pc, 0x2F3C, HI(arg), LO(arg), 0x43F9, HI(vec), LO(vec), 0x2059, 0x4E90, 0x23C0, HI(CELL(s, 0)), LO(CELL(s, 0)), 0x4E75);
	run(s);
}

static void init_patches_the_traps(const char *gen, const char *prebuilt)
{
	static struct sc s;

	if (!setup(&s, gen, prebuilt))
		return;
	CHECK("before init the _LoadSeg trap is not the model's patch", tool_trap(&s, TN_LOADSEG) != code_base(&s) + LOADSEG_PATCH_OFF);
	run_init(&s);
	CHECK("the init vector's routine (MODEL) runs and returns noErr with its argument popped",
		returned(&s) && reg32(&s, R_D(0)) == 0 && reg32(&s, R_A(7)) == s.e.img.a7);
	CHECK("it used _GetToolTrapAddress and _SetToolTrapAddress twice each", s.tgets == 2 && s.sets == 2);
	CHECK("MODEL: _LoadSeg now leads to the model's patch in the container's code section",
		tool_trap(&s, TN_LOADSEG) == code_base(&s) + LOADSEG_PATCH_OFF);
	CHECK("MODEL: _UnloadSeg now leads to the model's no-op patch", tool_trap(&s, TN_UNLOADSEG) == code_base(&s) + UNLOADSEG_PATCH_OFF);
	teardown(&s);
}

static void jump_table_reaches_segment_2(const char *gen, const char *prebuilt)
{
	static struct sc s;
	uint8_t entry_before[8];

	if (!setup(&s, gen, prebuilt))
		return;
	run_init(&s);
	memcpy(entry_before, eng_must_at(&s.e, vector(&s, 0) + JT_SEG2_VALUE, 8), 8);
	call_jump_table(&s, vector(&s, JT_SEG2_VALUE));
	CHECK("a call through the jump table into segment 2, which calls segment 1 the same way, returns", returned(&s));
	CHECK("MODEL: it returns seg2_value's 0x3333 (segment 1's 0x1111 plus 0x2222)", rd32(&s, CELL(&s, 0)) == SEG2_RESULT);
	CHECK("both segments came from GetResource, once each, and were locked", s.gets == 2 && s.hlocks == 2 && s.code_at[1] && s.code_at[2]);
	CHECK("the patched _LoadSeg served it: Darling's own _LoadSeg stub was never reached", s.loadseg_stubs == 0);
	CHECK("MODEL: the jump table entry keeps its unloaded form (the model does not rewrite it)",
		!memcmp(eng_must_at(&s.e, vector(&s, JT_SEG2_VALUE), 8), entry_before, 8));
	call_jump_table(&s, vector(&s, JT_SEG2_VALUE));
	CHECK("a second call returns the same value without another GetResource", returned(&s) && rd32(&s, CELL(&s, 0)) == SEG2_RESULT
		&& s.gets == 2 && s.loadseg_stubs == 0);
	teardown(&s);
}

static void vector_call_twice(const char *gen, const char *prebuilt)
{
	static struct sc s;
	uint32_t vec;

	if (!setup(&s, gen, prebuilt))
		return;
	run_init(&s);
	vec = vector(&s, VEC_TRIPLE);
	CHECK("before the first call the vector holds the model's %_segLoader address", rd32(&s, vec) == code_base(&s) + SEGLOADER_OFF);
	call_through_vector(&s, vec, TRIPLE_ARG);
	CHECK("the first call goes through the model %_segLoader, loads segment 2 and returns three times its argument",
		returned(&s) && rd32(&s, CELL(&s, 0)) == TRIPLE_RESULT && s.gets == 1 && s.code_at[2]);
	CHECK("the vector's first word now holds the function's address in segment 2", rd32(&s, vec) == s.code_at[2] + SEG2_TRIPLE);
	CHECK("its A5 word and its third word are untouched", rd32(&s, vec + 4) == s.e.img.a5 && rd32(&s, vec + 8) == 2 * 0x200000u + 0x30u);
	call_through_vector(&s, vec, TRIPLE_ARG2);
	CHECK("the second call goes straight to the function: no second GetResource, 3 * 8", returned(&s)
		&& rd32(&s, CELL(&s, 0)) == TRIPLE_RESULT2 && s.gets == 1);
	CHECK("the arguments were popped by the callee (RTD) and the stack is balanced", reg32(&s, R_A(7)) == s.e.img.a7);
	teardown(&s);
}

static uint8_t *sl_at(void *ctx, uint32_t address, uint32_t length) { return eng_at(ctx, address, length); }

static int sl_load(void *ctx, int16_t id, uint8_t **host, uint32_t *address, uint32_t *length)
{
	struct sc *s = ctx;
	struct classic_res seam = fake_res_seam(&s->x.res);
	const uint8_t *bytes;

	if (!seam.get(seam.ctx, CLASSIC_RES_CODE, id, &bytes, length) || !real_map(&s->e.host, *length, host, address))
		return 0;
	memcpy(*host, bytes, *length);
	s->gets++;
	return 1;
}

static void sl_release(void *ctx, int16_t id) { (void)ctx; (void)id; }

/* Without the application's patch (init not run) the same call reaches Darling's _LoadSeg, which refuses the 0xFFFD segment
   by name: through a real CFM-68K image whose jt_length covers the entry (GUESS item 4 of the C3 plan). */
static void unpatched_loadseg_refuses(const char *gen, const char *prebuilt)
{
	static struct sc s;
	struct classic_host h;
	struct classic_segio io = { &s, sl_at, NULL, sl_load, sl_release };
	uint8_t entry_before[8];

	if (!setup(&s, gen, prebuilt))
		return;
	h = (struct classic_host){ &s.e.host, real_map, real_warn };
	if (classic_segload_init(&s.sl, &h, &s.e.img, &io, &s.err) != CLASSIC_OK) {
		printf("FAIL: segload_init: %s\n", s.err.message);
		failures++;
		teardown(&s);
		return;
	}
	s.use_sl = 1;
	CHECK("the image's jump table covers the application's entries (CFM-68K rule)", s.e.img.jt_length > JT_SEG2_VALUE);
	memcpy(entry_before, eng_must_at(&s.e, vector(&s, 0) + JT_SEG2_VALUE, 8), 8);
	call_jump_table(&s, vector(&s, JT_SEG2_VALUE));
	CHECK("the call reached Darling's own _LoadSeg stub once", s.loadseg_stubs == 1);
	CHECK("CODE 2 was read once before the header check refused it", s.gets == 1);
	CHECK("which refused it: the run stops there", s.last == CLASSIC_NATIVE_FAILED && !returned(&s));
	CHECK("as unsupported, naming the CFM-68K segment", s.err.status == CLASSIC_ERR_UNSUPPORTED
		&& strstr(s.err.message, "CODE 2 is a CFM-68K segment (header 0xFFFD)") != NULL);
	if (s.last == CLASSIC_NATIVE_FAILED && !strstr(s.err.message, "CODE 2 is a CFM-68K segment"))
		printf("  message: %s\n", s.err.message);
	CHECK("and the jump table entry is untouched", !memcmp(eng_must_at(&s.e, vector(&s, 0) + JT_SEG2_VALUE, 8), entry_before, 8));
	teardown(&s);
}

int main(int argc, char **argv)
{
	if (argc != 3) {
		fprintf(stderr, "usage: check_cfm68k_run GENERATED_DIR PREBUILT_DIR\n");
		return 2;
	}
	init_patches_the_traps(argv[1], argv[2]);
	jump_table_reaches_segment_2(argv[1], argv[2]);
	vector_call_twice(argv[1], argv[2]);
	unpatched_loadseg_refuses(argv[1], argv[2]);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
