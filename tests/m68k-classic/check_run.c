/* SPDX-License-Identifier: GPL-3.0-only */
/* The 68k run loop (classic_run.c) on the real engine: hand-encoded 68k routines run from the entry point of an image of the
   classic image builder, and each case checks how the run ends (the status classic_run returns and what it says on its error
   stream) and what the routine left behind. The cases are run for a 68000 (24-bit addresses, the 68000's exception frames) and
   a 68030. The Toolbox side is the mock Carbon of this file, behind the generated glue: SysBeep stands in for a Toolbox function
   that calls a 68k routine back (classic_glue_env.call68k), the way a thunk of classic_callback.c does.

   Sources: Inside Macintosh: Processes, Segment Manager (ch. 7: the entry point returns to the Segment Loader, which exits;
   _ExitToShell), Operating System Utilities, Trap Manager (the A-line instruction, the dispatcher) and the 68000 Family
   Programmer's Reference Manual (STOP, MOVE from SR, the exception stack frames). */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "classic_engine_test.h"
#include "classic_glue.h"
#include "classic_launch.h"
#include "classic_run.h"
#include "events_mock.h"

#define APP(s) (REGS(s) + 0x1000)
#define CB_A(s) (APP(s) + 0x100)
#define CB_B(s) (APP(s) + 0x180)
#define OUT(s) (REGS(s) + 0x800)

struct sc {
	struct eng e;
	struct classic_launch l;
	struct classic_mem mem;
	struct classic_seg seg;  /* CODE 3, whose code is the work region from APP */
	char *msg;
	size_t msglen;
	int failed_before;
};

static struct sc *current;
static unsigned beeps;
static uint32_t cb_a_result, cb_b_result;
static const char *cb_why;

static int16_t c_mem_error(void *ctx) { (void)ctx; return 0; }
static void c_set_err(void *ctx, int16_t e) { (void)ctx; (void)e; }
static int16_t c_cur_res_file(void *ctx) { (void)ctx; return 0; }
static void c_use_res_file(void *ctx, int16_t r) { (void)ctx; (void)r; }
static int c_res_load(void *ctx) { (void)ctx; return 1; }
static void c_set_res_load(void *ctx, int l) { (void)ctx; (void)l; }

static const struct classic_carbon mock_carbon = {
	.mem_error = c_mem_error, .set_mem_error = c_set_err, .res_error = c_mem_error, .set_res_error = c_set_err,
	.cur_res_file = c_cur_res_file, .use_res_file = c_use_res_file, .res_load = c_res_load, .set_res_load = c_set_res_load,
};

/* The one function the cases need from the application's own side of the process: LaunchCFMApp's classic_glue_import finds Darling's
   functions by name, and the cases serve only traps whose functions are linked in. */
void (*classic_glue_import(const char *name))(void)
{
	(void)name;
	return NULL;
}

/* SysBeep(5) runs the routine at CB_A with the parameter 5 on the engine again, which traps SysBeep(6) itself and so runs CB_B: two
   levels of nesting. Any other call is only counted. A Pascal routine with a word parameter and a word result: procInfo 0xA0. */
void SysBeep(int16_t n)
{
	enum { PASCAL_WORD_TO_WORD = 0xA0 };
	uint32_t arg = (uint32_t)(uint16_t)n, *result = n == 5 ? &cb_a_result : &cb_b_result;
	struct classic_launch *l = &current->l;

	beeps++;
	if ((n == 5 || n == 6) && l->env.call68k)
		cb_why = l->env.call68k(l->env.call_ctx, n == 5 ? CB_A(current) : CB_B(current), PASCAL_WORD_TO_WORD, &arg, NULL, 0, result);
}

static void teardown(struct sc *s)
{
	if (failures != s->failed_before && s->msg)
		printf("  the run said: %s", s->msg);
	free(s->msg);
	eng_release(s);
	memset(s, 0, sizeof *s);
	current = NULL;
}

static int setup(struct sc *s, enum classic_model model)
{
	static struct fx x;
	struct classic_host h = { .ctx = &s->e.host, .map = real_map, .warn = real_warn };
	struct classic_error err;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	fx_init(&x);
	x.opt.model = model;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &s->e.img, &err) != CLASSIC_OK || !real_map(&s->e.host, WORK_SIZE, &s->e.work, &s->e.w)) {
		printf("FAIL: build for %d: %s\n", (int)model, err.message);
		failures++;
		return 0;
	}
	s->failed_before = failures;
	s->seg = (struct classic_seg){ .id = 3, .loaded = 1, .address = APP(s) - 4, .length = 0x1000 };
	s->l.seg.segs = &s->seg;
	s->l.seg.nsegs = 1;
	s->l.model = model;
	s->l.img = s->e.img;
	s->l.env = (struct classic_glue_env){ .base = NULL, .lowmem = s->e.img.lowmem.address };
	CHECK("the low-memory accessors bind", classic_lm_bind(&s->l.lm, s->e.img.lowmem.host, &err) == CLASSIC_OK);
	classic_mirror_init(&s->l.mirror, &mock_carbon, &s->l.lm, &s->mem);
	current = s;
	return 1;
}

/* Runs the routine at `pc` to its end and returns classic_run's status; what it said is in s->msg. */
static int run_at(struct sc *s, uint32_t pc)
{
	struct classic_host h = { .ctx = &s->e.host, .map = real_map, .warn = real_warn };
	FILE *f = open_memstream(&s->msg, &s->msglen);
	int rc;

	s->l.img.pc = pc;
	rc = classic_run(&s->l, &h, "app", f);
	fclose(f);
	return rc;
}

static int said(const struct sc *s, const char *what)
{
	return s->msg != NULL && strstr(s->msg, what) != NULL;
}

static const struct classic_stub *stub_where(const struct sc *s, int (*pred)(const struct classic_stub *))
{
	uint32_t i;

	for (i = 1; i < s->e.img.nstubs; i++)
		if (pred(&s->e.img.stubs[i]))
			return &s->e.img.stubs[i];
	return NULL;
}

static int is_todo_os(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_OS && st->name != NULL && st->status != CLASSIC_STATUS_CLASSIC && st->status != CLASSIC_STATUS_DARLING;
}

static int is_todo_toolbox(const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX && st->status == CLASSIC_STATUS_TODO && st->name != NULL;
}

/* The routine offset after "(CODE 3:0x" in what the run said, -1 if there is none */
static int reported_offset(const struct sc *s)
{
	const char *p = s->msg != NULL ? strstr(s->msg, "(CODE 3:0x") : NULL;
	unsigned off;

	return p != NULL && sscanf(p, "(CODE 3:0x%x)", &off) == 1 ? (int)off : -1;
}

static void check_model(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];
	const struct classic_stub *todo;
	uint32_t at;
	char want[64];

	/* a return from the entry point is an exit */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4E75);
		snprintf(what, sizeof what, "%s: RTS from the entry point exits with status 0 and says nothing", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0);
	}
	teardown(&s);

	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0xA9F4);
		snprintf(what, sizeof what, "%s: _ExitToShell exits with status 0", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0);
	}
	teardown(&s);

	/* the registers the 68k starts with: supervisor mode, condition codes clear (plan section 3) */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x40C0, 0x33C0, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);  /* MOVE SR,D0; MOVE.W D0,OUT; RTS */
		snprintf(what, sizeof what, "%s: the application starts in supervisor mode with SR 0x2000", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd16(&s, OUT(&s)) == 0x2000);
	}
	teardown(&s);

	/* POLL: after the instruction budget the keyboard state is read into the KeyMap global (0x174), which ends the loop */
	if (setup(&s, model)) {
		memset(&ev, 0, sizeof ev);
		ev.keys_down[0] = 1;
		PUT(&s, APP(&s), 0x4AB8, 0x0174, 0x67FA, 0x4E75);  /* loop: TST.L (KeyMap).W; BEQ loop; RTS */
		snprintf(what, sizeof what, "%s: a run that exhausts its budget refreshes KeyMap and goes on", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && ev.n > 0 && ev.log[0] == EV_GETKEYS);
	}
	teardown(&s);

	/* HALT: STOP with nothing to wake it */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4E72, 0x2000);  /* STOP #0x2000 */
		snprintf(what, sizeof what, "%s: STOP ends the run with a report", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "STOP with nothing to wake it")
			&& said(&s, "(CODE 3:0x0004)"));
	}
	teardown(&s);

	/* FAULT: a read of memory that is not mapped */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x3039, 0x00F8, 0x0000);  /* MOVE.W (0x00F80000).L,D0 */
		snprintf(what, sizeof what, "%s: a memory fault ends the run with its address, size and direction", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "memory fault accessing 0x00f80000 (read, 2 bytes)")
			&& said(&s, "(CODE 3:0x0000)"));
	}
	teardown(&s);

	/* the same fault outside any loaded segment gives the raw address */
	if (setup(&s, model)) {
		s.l.seg.nsegs = 0;
		PUT(&s, APP(&s), 0x3039, 0x00F8, 0x0000);
		snprintf(what, sizeof what, "%s: a fault outside every loaded segment reports the address only", label);
		snprintf(want, sizeof want, "at pc 0x%08x\n", APP(&s));
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, want) && !said(&s, "CODE"));
	}
	teardown(&s);

	/* a trap that exists but has no routine yet */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		CHECK("a trap of status todo exists", todo != NULL);
		if (todo) {
			PUT(&s, APP(&s), 0x4E71, todo->word, 0x4E75);  /* NOP; the trap */
			snprintf(what, sizeof what, "%s: a Toolbox trap nothing serves ends the run, naming the trap and where it was executed", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && said(&s, todo->name)
				&& said(&s, "(CODE 3:0x0002)"));
		}
	}
	teardown(&s);

	/* an OS trap reaches its stub from the dispatcher, whose saved registers are between the stub and the trap's return address */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_os);
		CHECK("an OS trap that nothing serves exists", todo != NULL);
		if (todo) {
			PUT(&s, APP(&s), 0x4E71, todo->word, 0x4E75);
			snprintf(what, sizeof what, "%s: an OS trap nothing serves ends the run, naming the trap and where it was executed", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && said(&s, todo->name)
				&& said(&s, "(CODE 3:0x0002)"));
		}
	}
	teardown(&s);

	/* a stub reached by a JSR has no trap word before its return address: the report must not invent a site */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			uint32_t at = classic_stub_address(&s.e.img, (uint32_t)(todo - s.e.img.stubs));

			PUT(&s, APP(&s), 0x4E71, 0x4EB9, HI(at), LO(at), 0x4E75);  /* NOP; JSR stub; RTS */
			snprintf(what, sizeof what, "%s: a stub entered by a JSR reports its own pc, not a call site", label);
			CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "is not served yet") && said(&s, "stub pc 0x") && !said(&s, "(CODE"));
		}
	}
	teardown(&s);

	/* code that is in guest memory but in no loaded CODE segment (a resource such as an MDEF, a routine in the heap) still reports its site */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			uint32_t at = s.e.img.stack.address + 0x100;
			uint8_t *p = classic_image_at(&s.e.img, at, 6);

			CHECK("the stack region holds the test routine", p != NULL);
			if (p) {
				classic_put16(p, 0x4E71);  /* NOP; the trap; RTS */
				classic_put16(p + 2, todo->word);
				classic_put16(p + 4, 0x4E75);
				snprintf(what, sizeof what, "%s: a trap executed outside every loaded segment still reports its address", label);
				snprintf(want, sizeof want, "(pc 0x%08x)", at + 2);
				CHECK(what, run_at(&s, at) == CLASSIC_EXIT_FAILURE && said(&s, want) && !said(&s, "CODE") && !said(&s, "stub pc"));
			}
		}
	}
	teardown(&s);

	/* a routine in a 24-bit application's zone (a resource such as an MDEF, a heap routine) is neither in the image nor in a segment */
	if (setup(&s, model)) {
		todo = stub_where(&s, is_todo_toolbox);
		if (todo) {
			struct classic_host h = { .ctx = &s.e.host, .map = real_map, .warn = real_warn };
			uint8_t *zone_host;
			uint32_t zone_at, at;

			CHECK("the zone maps", h.map(h.ctx, 0x8000, &zone_host, &zone_at)
				&& classic_zone_init(&s.l.mem.zone_store, &s.l.env, zone_at, 0x8000, 0x8000));
			s.l.mem.zone = &s.l.mem.zone_store;
			at = classic_zone_new_ptr(s.l.mem.zone, 16, 1);
			CHECK("the zone holds the test routine", at != 0);
			if (at) {
				uint8_t *p = cg_host(&s.l.env, at);

				classic_put16(p, 0x4E71);  /* NOP; the trap; RTS */
				classic_put16(p + 2, todo->word);
				classic_put16(p + 4, 0x4E75);
				snprintf(what, sizeof what, "%s: a trap executed from the application's zone still reports its address", label);
				snprintf(want, sizeof want, "(pc 0x%08x)", at + 2);
				CHECK(what, run_at(&s, at) == CLASSIC_EXIT_FAILURE && said(&s, want) && !said(&s, "stub pc"));
			}
			classic_zone_free(&s.l.mem.zone_store);
			s.l.mem.zone = NULL;
		}
	}
	teardown(&s);

	/* an exception nobody handles is reported at the pc it stacked */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4E71, 0x4AFC);  /* NOP; ILLEGAL */
		snprintf(what, sizeof what, "%s: an illegal instruction is reported with its own address", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "exception vector 4 at pc") && reported_offset(&s) == 2);
	}
	teardown(&s);

	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x027C, 0xDFFF, 0xA9C8);  /* ANDI #$DFFF,SR (to user mode); an A-line instruction */
		snprintf(what, sizeof what, "%s: an A-line trap in user mode is reported at the trap word", label);
		CHECK(what, run_at(&s, APP(&s)) == CLASSIC_EXIT_FAILURE && said(&s, "exception vector 10 at pc") && reported_offset(&s) == 4);
	}
	teardown(&s);

	/* nested runs: SysBeep calls a routine back, which traps SysBeep and so calls another; the caller's registers survive */
	if (setup(&s, model)) {
		beeps = cb_a_result = cb_b_result = 0;
		cb_why = NULL;
		at = APP(&s);
		PUT(&s, at, 0x7613, 0x3F3C, 0x0005, 0xA9C8, 0x23C3, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);  /* D3 = 0x13; SysBeep(5); D3 -> OUT; RTS */
		PUT(&s, CB_A(&s), 0x7600, 0x3F3C, 0x0006, 0xA9C8, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1; clobbers D3/D4 */
		snprintf(what, sizeof what, "%s: a routine called back from a trap runs nested, two levels deep", label);
		CHECK(what, run_at(&s, at) == 0 && cb_why == NULL && beeps == 2 && cb_a_result == 6 && cb_b_result == 7);
		snprintf(what, sizeof what, "%s: the registers of the caller survive the nested runs", label);
		CHECK(what, rd32(&s, OUT(&s)) == 0x13);
	}
	teardown(&s);
}

int main(void)
{
	check_model(CLASSIC_MODEL_68000, "68000");
	check_model(CLASSIC_MODEL_68030, "68030");
	if (failures)
		printf("FAIL: %d of %d checks\n", failures, checks);
	return failures != 0;
}
