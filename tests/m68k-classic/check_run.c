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

#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>

#include "classic_engine_test.h"
#include "classic_gestalt.h"
#include "classic_glue.h"
#include "classic_launch.h"
#include "classic_mm.h"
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
static struct {
	unsigned register_calls, background_calls;
	void *window;
	int16_t brush;
	unsigned char update;
	int32_t status;  /* what both answer */
} appearance;

/* The engine lock: Darling's function runs without it (host_leave) so that a thread that Darling waits for can call a 68k routine back. While one of the
   mocks runs, a thread of its own calls the routine at CB_B (result = parameter + 1) through env.call68k; it can only finish if the engine thread let go
   of the lock, so a mock that waits for it in vain (3 seconds) says the lock was held. The thread is detached: a call that is still waiting then
   ends with the process. */
static struct {
	int armed;
	unsigned calls, finished;
	uint32_t arg, result;
	volatile int done;
} lock_probe;

static void *lock_probe_thread(void *p)
{
	struct classic_launch *l = &current->l;

	(void)p;
	if (l->env.call68k(l->env.call_ctx, CB_B(current), 0xA0, &lock_probe.arg, NULL, 0, &lock_probe.result) == NULL)
		lock_probe.done = 1;
	return NULL;
}

static void run_lock_probe(void)
{
	pthread_t th;
	unsigned i;

	if (!lock_probe.armed)
		return;
	lock_probe.calls++;
	lock_probe.arg = 41;
	lock_probe.result = 0;
	lock_probe.done = 0;
	if (pthread_create(&th, NULL, lock_probe_thread, NULL) != 0)
		return;
	pthread_detach(th);
	for (i = 0; i < 300 && !lock_probe.done; i++)
		usleep(10000);
	if (lock_probe.done && lock_probe.result == 42)
		lock_probe.finished++;
}

static int32_t mock_register_appearance_client(void)
{
	appearance.register_calls++;
	run_lock_probe();
	return appearance.status;
}

static int32_t mock_set_theme_window_background(void *window, int16_t brush, unsigned char update)
{
	appearance.background_calls++;
	appearance.window = window;
	appearance.brush = brush;
	appearance.update = update;
	run_lock_probe();
	return appearance.status;
}

/* One routine of each shape that needs no region or callback: narrow signed and Boolean parameters with a Boolean result (IsThemeInColor), an
   out pointer the function writes (GetThemeMenuBarHeight) and a pointer to a record with a Boolean (DrawThemeFocusRect). Each notes what the
   mirror and the engine lock had done by the time it ran. */
static struct {
	int16_t depth, top, left, bottom, right;
	unsigned char color, focus;
	unsigned calls, before, after;
	int before_at_call, after_at_call;
} shapes;

static void note_call(void)
{
	shapes.calls++;
	shapes.before_at_call = (int)shapes.before;
	shapes.after_at_call = (int)shapes.after;
	run_lock_probe();
}

static unsigned char mock_is_theme_in_color(int16_t depth, unsigned char color)
{
	note_call();
	shapes.depth = depth;
	shapes.color = color;
	return depth < 0 && color;  /* true only when the narrow parameter was sign-extended */
}

static int32_t mock_get_theme_menu_bar_height(void *out)
{
	note_call();
	classic_put16(out, 22);
	return 0;
}

static int32_t mock_draw_theme_focus_rect(const void *rect, unsigned char focus)
{
	const uint8_t *r = rect;

	note_call();
	shapes.top = (int16_t)classic_get16(r), shapes.left = (int16_t)classic_get16(r + 2);
	shapes.bottom = (int16_t)classic_get16(r + 4), shapes.right = (int16_t)classic_get16(r + 6);
	shapes.focus = focus;
	return -30560;
}

/* The four routines of the region and callback shapes (GUESS C125, C131): what the native side was handed, and, for the two that draw through a
   program's routine, a call of that routine the way Darling does (its own copy of the rectangle, depth 8, a color device, the program's data). */
static struct {
	unsigned calls, called_back;
	int observe_only;  /* record the procedure pointer and do not call it: a thunk bound for a NIL one has no routine behind it */
	const void *bar_or_menu, *rect;
	uint16_t state, type;
	uint32_t attributes, data;
	int16_t top, bottom;
	void *proc;
	unsigned char focus;
	int16_t bbox[4];
	uint8_t native_rect[8];
} cbk;

static void call_proc(void *proc, const void *rect, uint32_t data)
{
	cbk.proc = proc;
	if (proc == NULL || (uintptr_t)proc == 0xFFFFFFFFu || cbk.observe_only)
		return;
	memcpy(cbk.native_rect, rect, sizeof cbk.native_rect);
	((void (*)(const void *, int16_t, unsigned char, int32_t))proc)(cbk.native_rect, 8, 1, (int32_t)data);
	cbk.called_back++;
}

static int32_t mock_draw_theme_menu_title(const void *bar, const void *title, uint16_t state, uint32_t attributes, void *proc, uint32_t data)
{
	cbk.calls++, cbk.bar_or_menu = bar, cbk.rect = title, cbk.state = state, cbk.attributes = attributes, cbk.data = data;
	call_proc(proc, title, data);
	return 0;
}

static int32_t mock_draw_theme_menu_item(const void *menu, const void *item, int16_t top, int16_t bottom, uint16_t state, uint16_t type, void *proc,
	uint32_t data)
{
	cbk.calls++, cbk.bar_or_menu = menu, cbk.rect = item, cbk.top = top, cbk.bottom = bottom, cbk.state = state, cbk.type = type, cbk.data = data;
	call_proc(proc, item, data);
	return 0;
}

/* a region handle is read and written in place: the program's master pointer is the one the native side follows */
static int32_t mock_draw_theme_focus_region(void *handle, unsigned char focus)
{
	const uint8_t *rgn = (const uint8_t *)(uintptr_t)classic_get32(handle);
	unsigned i;

	cbk.calls++, cbk.focus = focus;
	for (i = 0; i < 4; i++)
		cbk.bbox[i] = (int16_t)classic_get16(rgn + 2 + 2 * i);
	return 0;
}

static int32_t mock_get_theme_menu_background_region(const void *menu_rect, uint16_t type, void *handle)
{
	uint8_t *rgn = (uint8_t *)(uintptr_t)classic_get32(handle);

	cbk.calls++, cbk.type = type;
	memcpy(rgn + 2, menu_rect, 8);
	return 0;
}

void (*classic_glue_import(const char *name))(void)
{
	if (strcmp(name, "DrawThemeMenuTitle") == 0)
		return (void (*)(void))mock_draw_theme_menu_title;
	if (strcmp(name, "DrawThemeMenuItem") == 0)
		return (void (*)(void))mock_draw_theme_menu_item;
	if (strcmp(name, "DrawThemeFocusRegion") == 0)
		return (void (*)(void))mock_draw_theme_focus_region;
	if (strcmp(name, "GetThemeMenuBackgroundRegion") == 0)
		return (void (*)(void))mock_get_theme_menu_background_region;
	if (strcmp(name, "IsThemeInColor") == 0)
		return (void (*)(void))mock_is_theme_in_color;
	if (strcmp(name, "GetThemeMenuBarHeight") == 0)
		return (void (*)(void))mock_get_theme_menu_bar_height;
	if (strcmp(name, "DrawThemeFocusRect") == 0)
		return (void (*)(void))mock_draw_theme_focus_rect;
	if (strcmp(name, "RegisterAppearanceClient") == 0)
		return (void (*)(void))mock_register_appearance_client;
	if (strcmp(name, "SetThemeWindowBackground") == 0)
		return (void (*)(void))mock_set_theme_window_background;
	return NULL;
}

/* SysBeep(7) calls the universal procedure pointer mm.upp the way Carbon does for a callback it was given: with mm.proc_info and mm.args */
static struct {
	uint32_t upp, proc_info, args[2], result;
	const char *why;
} mm;

/* SysBeep(5) runs the routine at CB_A with the parameter 5 on the engine again, which traps SysBeep(6) itself and so runs CB_B: two
   levels of nesting. Any other call is only counted. A Pascal routine with a word parameter and a word result: procInfo 0xA0. */
void SysBeep(int16_t n)
{
	enum { PASCAL_WORD_TO_WORD = 0xA0 };
	uint32_t arg = (uint32_t)(uint16_t)n, *result = n == 5 ? &cb_a_result : &cb_b_result;
	struct classic_launch *l = &current->l;

	beeps++;
	if (n == 7 && l->env.call68k)
		mm.why = l->env.call68k(l->env.call_ctx, mm.upp, mm.proc_info, mm.args, NULL, 0, &mm.result);
	if ((n == 5 || n == 6) && l->env.call68k)
		cb_why = l->env.call68k(l->env.call_ctx, n == 5 ? CB_A(current) : CB_B(current), PASCAL_WORD_TO_WORD, &arg, NULL, 0, result);
}

/* ModalDialog(filterProc, itemHit) as Carbon would run it: the filter the generated glue bound (cg_ModalDialog -> classic_cb_bind) is a native
   thunk; it is called with a dialog, an event record of 16 bytes and the item number, whose blocks are modal.event and modal.item */
static struct {
	uint8_t *event, *item;
	int called;
	uint8_t result;
} modal;

void ModalDialog(void *filter, void *item)
{
	(void)item;
	modal.called = filter != NULL;
	if (filter != NULL)
		modal.result = ((uint8_t (*)(void *, void *, void *))filter)((void *)(uintptr_t)0x1234, modal.event, modal.item);
}

/* TrackControl(control, point, actionProc) as Carbon runs it: the action procedure the generated glue bound is a native thunk, called once
   for each of ten part codes (more than the nesting limit, so that a depth that is not given back shows) */
static struct { int called; int16_t result; } track;

int16_t TrackControl(void *control, uint32_t point, void *action)
{
	int16_t part;

	(void)point;
	track.called = action != NULL;
	for (part = 0; part < 10 && action != NULL; part++)
		((void (*)(void *, int16_t))action)(control, part);
	return track.result;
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

static const char *fake_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	(void)ctx; (void)proc; (void)proc_info; (void)args; (void)bufs; (void)nbufs; (void)result;
	return "not an engine";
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

	/* the selector functions registered while the engine ran hold the engine's frame: classic_run forgets them when it ends */
	if (setup(&s, model)) {
		struct classic_glue_env genv = { .call68k = fake_call68k };
		int32_t resp = 5;

		PUT(&s, APP(&s), 0x4E75);
		classic_gestalt_init(CLASSIC_KIND_CODE, model);
		classic_gestalt_new(&genv, 0x74657374u, 0x5000, 0x3E0);
		snprintf(what, sizeof what, "%s: classic_run forgets the registered selector functions when it ends", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && ClassicGestalt(0x74657374, &resp) == -5551 && resp == 0);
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

/* Mixed Mode (plan task C6-3): a universal procedure pointer that a Toolbox function calls back, resolved by classic_mm.c. The world of a
   CFM-68K fragment is at WORLD with its A5 at WORLD_A5; the routine behind its transition vector is the glue of CF1: it loads its own A5 from
   (A1) (RT 2-13), then stores A5, A1 and its two C parameters in its world, adds them and returns with RTS (the caller pops, RT 5-4..5-7). */
#define DESC(s) (APP(s) + 0x300)
#define WORLD(s) (APP(s) + 0x400)
#define WORLD_LEN 0x100u
#define WORLD_A5(s) (WORLD(s) + 0x80)
#define VEC(s) (WORLD(s) + 0x10)
#define VEC_HALF(s) (WORLD(s) + 0x30)
#define CALLEE(s) (APP(s) + 0x200)
enum { TWO_WORDS_TO_WORD = 0x2A0, WORD_TO_WORD = 0xA0, CALLER_A5 = 0x555 };

/* a RoutineDescriptor of one 68k record (MixedMode.yaml): the trap word, version 7, no flags, count 0, procInfo, ISA 0, flags 4, proc */
static void put_descriptor(struct sc *s, uint32_t at, uint32_t proc_info, uint32_t proc)
{
	PUT(s, at, 0xAAFE, 0x0700, 0, 0, 0, 0, HI(proc_info), LO(proc_info), 0x0000, 0x0004, HI(proc), LO(proc), 0, 0, 0, 0);
}

/* the application: A5 = CALLER_A5; SysBeep(7); OUT = A5; RTS */
static void put_caller(struct sc *s)
{
	PUT(s, APP(s), 0x2A7C, 0x0000, CALLER_A5, 0x3F3C, 0x0007, 0xA9C8, 0x23CD, HI(OUT(s)), LO(OUT(s)), 0x4E75);
}

static void put_callee(struct sc *s)
{
	PUT(s, CALLEE(s), 0x2A51,                        /* MOVEA.L (A1),A5 */
		0x2B4D, 0x0004, 0x2B49, 0x0008,              /* MOVE.L A5,4(A5); MOVE.L A1,8(A5) */
		0x2B6F, 0x0004, 0x000C, 0x2B6F, 0x0008, 0x0010,  /* MOVE.L 4(SP),12(A5); MOVE.L 8(SP),16(A5) */
		0x202F, 0x0004, 0xD0AF, 0x0008, 0x4E75);     /* MOVE.L 4(SP),D0; ADD.L 8(SP),D0; RTS */
}

/* The registry of classic_mm has no reset and refuses a range that overlaps a registered one, and the work region of every case is mapped at
   the same address: each world is registered once per process, and a refusal is a failure of its own (not a later A1 or A5 mismatch) */
static void world_ready(const struct sc *s, const char *label)
{
	static uint32_t done[CLASSIC_MM_MAX_WORLDS];
	static unsigned ndone;
	unsigned i;
	char what[160];

	for (i = 0; i < ndone; i++)
		if (done[i] == WORLD(s))
			return;
	snprintf(what, sizeof what, "%s: classic_mm_register_world accepts the test world", label);
	CHECK(what, ndone < CLASSIC_MM_MAX_WORLDS && classic_mm_register_world(WORLD(s), WORLD_LEN, WORLD_A5(s)) == 1);
	if (ndone < CLASSIC_MM_MAX_WORLDS)
		done[ndone++] = WORLD(s);
}

static void mm_case(struct sc *s, uint32_t upp, uint32_t proc_info, uint32_t a0, uint32_t a1)
{
	beeps = 0;
	mm.upp = upp; mm.proc_info = proc_info; mm.args[0] = a0; mm.args[1] = a1; mm.result = 0xDEADBEEF; mm.why = NULL;
	wr32(s, OUT(s), 0);
	put_caller(s);
}

static void check_mixedmode(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (setup(&s, model)) {
		world_ready(&s, label);
		put_callee(&s);
		wr32(&s, VEC(&s), CALLEE(&s));
		wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
		put_descriptor(&s, DESC(&s), 0, VEC(&s));
		mm_case(&s, DESC(&s), TWO_WORDS_TO_WORD, 0xA0001, 0xFFFF);
		snprintf(what, sizeof what, "%s: a descriptor of a CFM-68K vector runs the callee, which loads its own A5 from (A1)", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s));
		snprintf(what, sizeof what, "%s: A1 is the vector + 4", label);
		CHECK(what, rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
		snprintf(what, sizeof what, "%s: Pascal word parameters arrive as zero-extended C longs, first parameter first", label);
		CHECK(what, rd32(&s, WORLD_A5(&s) + 12) == 1 && rd32(&s, WORLD_A5(&s) + 16) == 0xFFFF);
		snprintf(what, sizeof what, "%s: the result comes back in D0 narrowed to the Pascal result's size", label);
		CHECK(what, mm.result == 0);
		snprintf(what, sizeof what, "%s: the caller's A5 is back after the call", label);
		CHECK(what, rd32(&s, OUT(&s)) == CALLER_A5);
	}
	teardown(&s);

	/* the classic cases: a callee of the plain 68k kind, Pascal frame kept */
	if (setup(&s, model)) {
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1 */
		mm_case(&s, CB_B(&s), WORD_TO_WORD, 41, 0);
		snprintf(what, sizeof what, "%s: a bare 68k pointer is called directly with the Pascal frame", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && mm.result == 42);
	}
	teardown(&s);

	if (setup(&s, model)) {
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		put_descriptor(&s, DESC(&s), 0, CB_B(&s));
		mm_case(&s, DESC(&s), WORD_TO_WORD, 41, 0);
		snprintf(what, sizeof what, "%s: a descriptor of classic 68k code calls its code with the Pascal frame", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && mm.result == 42);
	}
	teardown(&s);

	if (setup(&s, model)) {
		world_ready(&s, label);
		put_callee(&s);
		wr32(&s, VEC_HALF(&s), CALLEE(&s));
		wr32(&s, VEC_HALF(&s) + 4, 0xBAD);
		put_descriptor(&s, DESC(&s), 0, VEC_HALF(&s));
		mm_case(&s, DESC(&s), TWO_WORDS_TO_WORD, 1, 2);
		wr32(&s, WORLD_A5(&s) + 4, 0);
		snprintf(what, sizeof what, "%s: a half-prepared vector is refused with its message and nothing runs", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why != NULL && strstr(mm.why, "A5") != NULL && rd32(&s, WORLD_A5(&s) + 4) == 0);
	}
	teardown(&s);

	/* a 24-bit program's pointer may carry flag bits in its high byte (the Memory Manager's): the descriptor is read through the address mask */
	if (model == CLASSIC_MODEL_68000 && setup(&s, model)) {
		world_ready(&s, label);
		s.l.env.addr_mask = 0x00FFFFFFu;
		put_callee(&s);
		wr32(&s, VEC(&s), CALLEE(&s));
		wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
		put_descriptor(&s, DESC(&s), 0, VEC(&s));
		mm_case(&s, DESC(&s) | 0x80000000u, TWO_WORDS_TO_WORD, 0xA0001, 0xFFFF);
		snprintf(what, sizeof what, "%s: a descriptor address with a flag in its high byte is read through the 24-bit mask", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why == NULL && rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
	}
	teardown(&s);

	/* a descriptor whose record is in memory that cannot be read is refused with its message, not a fault of the host */
	if (setup(&s, model)) {
		uint32_t page = (uint32_t)sysconf(_SC_PAGESIZE), end = REGS(&s) + WORK_SIZE - page, at = end - 12;

		PUT(&s, at, 0xAAFE, 0x0700, 0, 0, 0, 0);
		mm_case(&s, at, WORD_TO_WORD, 1, 0);
		CHECK("the last page of the work region is protected", mprotect((void *)(uintptr_t)end, page, PROT_NONE) == 0);
		snprintf(what, sizeof what, "%s: a descriptor cut off by unreadable memory is refused", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && mm.why != NULL && strstr(mm.why, "cannot be read") != NULL);
		mprotect((void *)(uintptr_t)end, page, PROT_READ | PROT_WRITE);
	}
	teardown(&s);
}

/* Mixed Mode (plan task C6-4b): classic 68k code JSRs to a descriptor, so the A-line word 0xAAFE of its first word is executed (the trap
   goMixedModeTrap, RT 6-15 to 6-17). The caller pushes a Pascal frame (result space, then the parameters) or a C frame, saves SP before
   and after the call in D4 and D5, and the call's result in D3, which go to OUT. Hand-encoded; the words are our own. */
enum { C_LONGS_TO_LONG = 0x3F1, PASCAL_NONE_TO_BYTE = 0x10 };

static void put_jsr_caller(struct sc *s, int pascal_frame, uint32_t desc, int byte_result)
{
	uint32_t at = APP(s);

	PUT(s, at, 0x280F);  /* MOVE.L A7,D4 */
	at += 2;
	if (pascal_frame) {
		PUT(s, at, 0x4267);  /* CLR.W -(A7): the result space */
		at += 2;
		if (!byte_result) {
			PUT(s, at, 0x3F3C, 1, 0x3F3C, 2);  /* MOVE.W #1,-(A7); MOVE.W #2,-(A7) */
			at += 8;
		}
		PUT(s, at, 0x4EB9, HI(desc), LO(desc), 0x361F);  /* JSR desc; MOVE.W (A7)+,D3 */
		at += 8;
	} else {
		PUT(s, at, 0x2F3C, 0, 2, 0x2F3C, 0, 1);  /* MOVE.L #2,-(A7); MOVE.L #1,-(A7): right to left */
		at += 12;
		PUT(s, at, 0x4EB9, HI(desc), LO(desc), 0x508F, 0x2600);  /* JSR desc; ADDQ.L #8,A7; MOVE.L D0,D3 */
		at += 10;
	}
	PUT(s, at, 0x2A0F, 0x23C3, HI(OUT(s)), LO(OUT(s)), 0x23C4, HI(OUT(s) + 4), LO(OUT(s) + 4),  /* MOVE.L A7,D5; D3, D4 -> OUT, OUT+4 */
		0x23C5, HI(OUT(s) + 8), LO(OUT(s) + 8), 0x4E75);
}

static void check_jsr_descriptor(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];
	int pascal_case;

	for (pascal_case = 0; pascal_case < 4; pascal_case++) {
		if (!setup(&s, model))
			continue;
		world_ready(&s, label);
		put_callee(&s);
		wr32(&s, VEC(&s), CALLEE(&s));
		wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
		/* 0: Pascal, two words to a word; 1: C, two longs to a long; 2: Pascal, no parameters to a byte (the callee's D0 = 0x7B) */
		if (pascal_case == 2)
			PUT(&s, CALLEE(&s), 0x707B, 0x4E75);  /* MOVEQ #0x7B,D0; RTS */
		/* 3: the record is classic 68k code, not a vector: the Pascal frame is kept and the routine puts its own result in the result space */
		if (pascal_case == 3)
			PUT(&s, CALLEE(&s), 0x302F, 0x0004, 0xD06F, 0x0006, 0x3F40, 0x0008, 0x4E75);  /* MOVE.W 4(SP),D0; ADD.W 6(SP),D0; MOVE.W D0,8(SP); RTS */
		put_descriptor(&s, DESC(&s), pascal_case == 1 ? C_LONGS_TO_LONG : pascal_case == 2 ? PASCAL_NONE_TO_BYTE : TWO_WORDS_TO_WORD,
			pascal_case == 3 ? CALLEE(&s) : VEC(&s));
		put_jsr_caller(&s, pascal_case != 1, DESC(&s), pascal_case == 2);
		wr32(&s, OUT(&s), 0xFEEDFEED);
		wr32(&s, OUT(&s) + 8, 0xFEEDFEED);
		snprintf(what, sizeof what, "%s: a JSR to a descriptor of %s runs the callee and the caller resumes", label,
			pascal_case == 0 ? "a Pascal word routine" : pascal_case == 1 ? "a C long routine" : pascal_case == 2 ? "a Pascal byte routine"
			: "classic 68k code");
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0);
		if (pascal_case < 2) {
			snprintf(what, sizeof what, "%s: the callee ran with the vector's A5 and its parameters in C order", label);
			CHECK(what, rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s) && rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4
				&& rd32(&s, WORLD_A5(&s) + 12) == 1 && rd32(&s, WORLD_A5(&s) + 16) == 2);
		}
		snprintf(what, sizeof what, "%s: the result is %s", label, pascal_case == 1 ? "in D0" : pascal_case == 2 ? "in the high byte of the Pascal result slot" : "in the Pascal result space");
		CHECK(what, rd32(&s, OUT(&s)) == (pascal_case == 2 ? 0x7B00u : 3u));
		snprintf(what, sizeof what, "%s: %s", label, pascal_case == 1 ? "the C caller pops its own parameters and the trap pops only the return address"
			: "the trap pops the Pascal parameters and the return address, the caller pops the result");
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
		teardown(&s);
	}
	if (setup(&s, model)) {
		PUT(&s, DESC(&s), 0xAAFE, 0x0700, 0, 0, 0, 0, 0, 0, 0x0001, 0x0004, 0, 0, 0, 0, 0, 0);  /* ISA 1: a PowerPC record only */
		put_jsr_caller(&s, 1, DESC(&s), 1);
		snprintf(what, sizeof what, "%s: a JSR to a descriptor that has no 68k record ends the run with the message", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && s.msg != NULL && strstr(s.msg, "PowerPC") != NULL);
	}
	teardown(&s);
}

/* C6-5a: a ModalDialog-style filter through the real generated thunk (classic_cb_bind): the application traps ModalDialog with a descriptor
   of a CFM-68K filter, the thunk calls it with copies of the event record and the item number on the 68k stack, and it sees its own A5. */
#define EVENT_AT(s) (REGS(s) + 0x900)
#define ITEM_AT(s) (REGS(s) + 0x940)

static void check_modal_filter(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (!setup(&s, model))
		return;
	world_ready(&s, label);
	PUT(&s, CALLEE(&s), 0x2A51, 0x2B4D, 0x0004, 0x2B49, 0x0008,  /* MOVEA.L (A1),A5; MOVE.L A5,4(A5); MOVE.L A1,8(A5) */
		0x2B6F, 0x0004, 0x000C, 0x2B6F, 0x0008, 0x0010, 0x2B6F, 0x000C, 0x0014,  /* the three parameters to 12, 16, 20(A5) */
		0x206F, 0x0008, 0x3B50, 0x0018,   /* MOVEA.L 8(SP),A0; MOVE.W (A0),24(A5): the event's what */
		0x30BC, 0x7777,                   /* MOVE.W #$7777,(A0): the filter changes the event */
		0x206F, 0x000C, 0x30BC, 0x0005,   /* MOVEA.L 12(SP),A0; MOVE.W #5,(A0): itemHit */
		0x7001, 0x4E75);                  /* MOVEQ #1,D0; RTS: the event is handled */
	wr32(&s, VEC(&s), CALLEE(&s));
	wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
	put_descriptor(&s, DESC(&s), 0x0FD0, VEC(&s));
	/* MOVE.L #DESC,-(A7); MOVE.L #ITEM,-(A7); _ModalDialog; RTS */
	PUT(&s, APP(&s), 0x2F3C, HI(DESC(&s)), LO(DESC(&s)), 0x2F3C, HI(ITEM_AT(&s)), LO(ITEM_AT(&s)), 0xA991, 0x4E75);
	modal.event = (uint8_t *)(uintptr_t)EVENT_AT(&s);
	modal.item = (uint8_t *)(uintptr_t)ITEM_AT(&s);
	modal.called = 0;
	modal.result = 0;
	wr16(&s, EVENT_AT(&s), 0x0003);
	wr16(&s, ITEM_AT(&s), 0);
	snprintf(what, sizeof what, "%s: the filter descriptor of a ModalDialog call runs through the generated thunk", label);
	CHECK(what, run_at(&s, APP(&s)) == 0 && modal.called && s.msglen == 0);
	snprintf(what, sizeof what, "%s: the filter returned its result byte and saw its own A5 and A1 = vector + 4", label);
	CHECK(what, modal.result == 1 && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s) && rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
	snprintf(what, sizeof what, "%s: it was given the dialog and read the event record's what from its copy", label);
	CHECK(what, rd32(&s, WORLD_A5(&s) + 12) == 0x1234 && rd16(&s, WORLD_A5(&s) + 24) == 3);
	snprintf(what, sizeof what, "%s: its changes to the event record and item number are copied back to the caller's buffers", label);
	CHECK(what, rd16(&s, EVENT_AT(&s)) == 0x7777 && rd16(&s, ITEM_AT(&s)) == 5);
	teardown(&s);
}

/* C6-5b: a ControlActionUPP action procedure (a CFM-68K descriptor) called ten times through the thunk, each call making the application's
   routine trap SysBeep, which calls a second descriptor (a nested run), and TrackControl's result back in the Pascal result space. A routine
   that is not given its nesting depth back fails at the ninth nested run. */
#define CALLEE_A(s) (APP(s) + 0x240)
#define DESC_A(s) (APP(s) + 0x340)
#define VEC_A(s) (WORLD(s) + 0x50)

static void check_track_nested(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[160];

	if (!setup(&s, model))
		return;
	world_ready(&s, label);
	put_callee(&s);   /* the sum routine at CALLEE, behind VEC, is the nested one */
	wr32(&s, VEC(&s), CALLEE(&s));
	wr32(&s, VEC(&s) + 4, WORLD_A5(&s));
	put_descriptor(&s, DESC(&s), TWO_WORDS_TO_WORD, VEC(&s));
	PUT(&s, CALLEE_A(&s), 0x2A51, 0x5295,            /* MOVEA.L (A1),A5; ADDQ.L #1,(A5): a call counter in the world */
		0x2B6F, 0x0004, 0x0014, 0x2B6F, 0x0008, 0x0018,  /* the control and the part code to 20 and 24(A5) */
		0x3F3C, 0x0007, 0xA9C8, 0x4E75);           /* MOVE.W #7,-(SP); _SysBeep (calls mm.upp); RTS */
	wr32(&s, VEC_A(&s), CALLEE_A(&s));
	wr32(&s, VEC_A(&s) + 4, WORLD_A5(&s));
	put_descriptor(&s, DESC_A(&s), 0x2C0, VEC_A(&s));
	/* CLR.W -(A7); MOVE.L #0x123456,-(A7); MOVE.L #0,-(A7); MOVE.L #DESC_A,-(A7); _TrackControl; MOVE.W (A7)+,D3; D3 -> OUT; RTS */
	PUT(&s, APP(&s), 0x4267, 0x2F3C, 0x0012, 0x3456, 0x2F3C, 0, 0, 0x2F3C, HI(DESC_A(&s)), LO(DESC_A(&s)), 0xA968, 0x361F,
		0x23C3, HI(OUT(&s)), LO(OUT(&s)), 0x4E75);
	beeps = 0;
	mm.upp = DESC(&s); mm.proc_info = TWO_WORDS_TO_WORD; mm.args[0] = 3; mm.args[1] = 4; mm.result = 0; mm.why = NULL;
	track.called = 0;
	track.result = 42;
	wr32(&s, OUT(&s), 0);
	wr32(&s, WORLD_A5(&s), 0);
	snprintf(what, sizeof what, "%s: TrackControl's action procedure, a descriptor, runs ten times through the generated thunk", label);
	CHECK(what, run_at(&s, APP(&s)) == 0 && track.called && s.msglen == 0 && rd32(&s, WORLD_A5(&s)) == 10);
	snprintf(what, sizeof what, "%s: it was given the control and the last part code (a word, zero-extended)", label);
	CHECK(what, rd32(&s, WORLD_A5(&s) + 20) == 0x123456 && rd32(&s, WORLD_A5(&s) + 24) == 9);
	snprintf(what, sizeof what, "%s: each call ran a nested descriptor, with its result, and every nesting depth was given back", label);
	CHECK(what, beeps == 10 && mm.why == NULL && mm.result == 7 && rd32(&s, WORLD_A5(&s) + 12) == 3 && rd32(&s, WORLD_A5(&s) + 16) == 4);
	snprintf(what, sizeof what, "%s: TrackControl's result is in the application's Pascal result space", label);
	CHECK(what, (rd32(&s, OUT(&s)) & 0xFFFFu) == 42);
	teardown(&s);
}

/* C6-6: the three Mixed Mode routines that a CFM-68K program imports by name, served at their import stubs. The caller is hand-encoded 68k code
   that JSRs to the stub as the fixture's main does through its import vector (seg1.s): D4 is SP before the pushes, D5 SP right after the call
   returns, D3 the result; OUT, OUT+4 and OUT+8 hold D3, D4 and D5. NewRoutineDescriptor allocates through the seam, here a bump allocator in POOL. */
#define POOL(s) (REGS(s) + 0x3000)
static uint32_t pool_next;

static void *pool_new_ptr(void *ctx, int32_t size, int clear)
{
	uint32_t at = pool_next;

	(void)clear;
	pool_next += ((uint32_t)size + 3u) & ~3u;
	memset((void *)(uintptr_t)(POOL((struct sc *)ctx) + at), 0, (size_t)size);
	return (void *)(uintptr_t)(POOL((struct sc *)ctx) + at);
}

static uint32_t import_stub(const struct sc *s, enum classic_mm_import which)
{
	return classic_stub_address(&s->e.img, s->e.img.import_first + (uint32_t)which);
}

/* the stub of an AppearanceLib import, by name: the table is generated, so no enum names it */
static uint32_t app_stub(const struct sc *s, const char *name)
{
	const int which = classic_mm_import_find("AppearanceLib", name);
	char what[120];

	snprintf(what, sizeof what, "AppearanceLib has an import %s", name);
	CHECK(what, which >= 0);
	return import_stub(s, (enum classic_mm_import)(which < 0 ? 0 : which));
}

static int import_setup(struct sc *s, enum classic_model model, const char *label)
{
	if (!setup(s, model))
		return 0;
	world_ready(s, label);
	pool_next = 0;
	s->l.seam = (struct classic_carbon){ .ctx = s, .new_ptr = pool_new_ptr };
	put_callee(s);
	wr32(s, VEC(s), CALLEE(s));
	wr32(s, VEC(s) + 4, WORLD_A5(s));
	return 1;
}

/* emits the words at at and moves at past them */
#define EMIT(s, at, ...) do { const uint16_t e_[] = { __VA_ARGS__ }; PUT(s, at, __VA_ARGS__); at += sizeof e_; } while (0)

/* the tail every caller ends with: OUT = D3, OUT+4 = D4, OUT+8 = D5; RTS */
static void put_tail(struct sc *s, uint32_t at)
{
	EMIT(s, at, 0x23C3, HI(OUT(s)), LO(OUT(s)), 0x23C4, HI(OUT(s) + 4), LO(OUT(s) + 4), 0x23C5, HI(OUT(s) + 8), LO(OUT(s) + 8), 0x4E75);
}

/* CallUniversalProc(upp, procInfo, arg1, 2) with A5 cleared across the call: the caller pops its four longs, the result is in D0 */
static void put_cup_caller(struct sc *s, uint32_t upp, uint32_t proc_info, uint32_t arg1)
{
	uint32_t at = APP(s);
	const uint32_t stub = import_stub(s, CLASSIC_MM_CALL_UNIVERSAL_PROC);

	EMIT(s, at, 0x280F, 0x2F3C, 0, 2, 0x2F3C, HI(arg1), LO(arg1), 0x2F3C, HI(proc_info), LO(proc_info), 0x2F3C, HI(upp), LO(upp), 0x9BCD,
		0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x4FEF, 0x0010, 0x2600);  /* D5 = SP after the call; LEA 16(A7),A7; MOVE.L D0,D3 */
	put_tail(s, at);
}

/* NewRoutineDescriptor(proc, procInfo, isa): the Pascal frame, the result space first, then proc, procInfo and the isa word; D3 = the result */
static void put_new_caller(struct sc *s, uint32_t proc, uint32_t proc_info, uint16_t isa)
{
	uint32_t at = APP(s);
	const uint32_t stub = import_stub(s, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR);

	/* the isa is a byte: MOVE.B #isa,-(A7) drops SP by 2 and writes the first byte of the slot, so the low byte is what was there; a word of
	   A5A5 is pushed and dropped first, so that it is stale data and the callee must not read it */
	EMIT(s, at, 0x280F, 0x42A7, 0x2F3C, HI(proc), LO(proc), 0x2F3C, HI(proc_info), LO(proc_info), 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, isa,
		0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x261F);  /* D5 = SP after the call: the result space is still pushed; MOVE.L (A7)+,D3 */
	put_tail(s, at);
}

/* NewGestalt(selector, upp), the C frame as the fixture's main pushes it (seg1.s): the UPP, then the selector; the callee pops both; D3 = D0 */
static void put_ng_caller(struct sc *s, uint32_t at, uint32_t selector, uint32_t upp)
{
	const uint32_t stub = import_stub(s, CLASSIC_MM_NEW_GESTALT);

	EMIT(s, at, 0x280F, 0x2F3C, HI(upp), LO(upp), 0x2F3C, HI(selector), LO(selector), 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600);
	put_tail(s, at);
}

/* the selector function, a Pascal routine (OSErr (OSType, long *), procInfo 0x3E0): stores 0x12345678 through the response pointer and the
   selector in OUT+20, returns noErr in its result space (above the two longs) and pops 8 (MOVEA.L (A7)+,A1; ADDQ.L #8,A7; JMP (A1): RTD is not on a 68000) */
static void put_selector_function(struct sc *s, uint32_t at)
{
	EMIT(s, at, 0x206F, 0x0004, 0x20BC, 0x1234, 0x5678, 0x23EF, 0x0008, HI(OUT(s) + 20), LO(OUT(s) + 20), 0x426F, 0x000C, 0x225F, 0x508F, 0x4ED1);
}

static void check_new_gestalt_import(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	const uint32_t sel = 0x74657374u;  /* 'test' */

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);
		const uint32_t stub = import_stub(&s, CLASSIC_MM_NEW_GESTALT);

		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_selector_function(&s, CB_B(&s));
		put_descriptor(&s, DESC(&s), 0x3E0, CB_B(&s));
		/* D4 = SP before the pushes; NewGestalt; D5 = SP after, D3 = D0; then Gestalt('test') : OUT+12 = D0, OUT+16 = A0 */
		EMIT(&s, at, 0x280F, 0x2F3C, HI(DESC(&s)), LO(DESC(&s)), 0x2F3C, HI(sel), LO(sel), 0x4EB9, HI(stub), LO(stub), 0x2A0F, 0x2600,
			0x203C, HI(sel), LO(sel), 0xA1AD, 0x23C0, HI(OUT(&s) + 12), LO(OUT(&s) + 12), 0x23C8, HI(OUT(&s) + 16), LO(OUT(&s) + 16));
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: NewGestalt registers the selector function: noErr in the low word of D0 with the upper bytes clear", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: NewGestalt is a C-convention import whose callee pops the return address and both longs: SP is as before the pushes", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
		snprintf(what, sizeof what, "%s: Gestalt then runs the function with the selector it was registered for (not the UPP) and answers noErr and its response", label);
		CHECK(what, rd32(&s, OUT(&s) + 20) == sel && rd32(&s, OUT(&s) + 12) == 0 && rd32(&s, OUT(&s) + 16) == 0x12345678);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_descriptor(&s, DESC(&s), 0x3E0, CB_B(&s));
		put_ng_caller(&s, APP(&s), 0x73797376u, DESC(&s));  /* 'sysv', which the table answers */
		snprintf(what, sizeof what, "%s: NewGestalt of a selector the table answers is gestaltDupSelectorErr (-5552) in the low word of D0", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0xEA50 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_ng_caller(&s, APP(&s), sel, CB_B(&s));  /* a bare pointer, not a routine descriptor */
		snprintf(what, sizeof what, "%s: a selector function that is not a routine descriptor ends the run, saying so", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewGestalt") && said(&s, "not a routine descriptor"));
	}
	teardown(&s);

	/* a descriptor whose procedure information is not the selector function's (here 0, then a word to word routine) is refused, and says so as a
	   descriptor does: a procInfo of 0 is not "no descriptor" */
	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_descriptor(&s, DESC(&s), 0, CB_B(&s));
		put_ng_caller(&s, APP(&s), sel, DESC(&s));
		snprintf(what, sizeof what, "%s: a selector function whose procedure information is 0 ends the run, saying it is not 0x3E0 and not that it is no descriptor", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewGestalt") && said(&s, "procedure information") && !said(&s, "not a routine descriptor"));
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		classic_gestalt_init(CLASSIC_KIND_CFM68K, model);
		put_descriptor(&s, DESC(&s), WORD_TO_WORD, CB_B(&s));
		put_ng_caller(&s, APP(&s), sel, DESC(&s));
		snprintf(what, sizeof what, "%s: a selector function with one parameter is refused: Gestalt would answer noErr with response 0", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewGestalt") && said(&s, "procedure information"));
	}
	teardown(&s);
}

/* RegisterAppearanceClient(): the Pascal frame, a 4-byte result space and nothing else; D3 = the result, D4 and D5 the SP before and after the call */
static void put_register_caller(struct sc *s)
{
	uint32_t at = APP(s);

	EMIT(s, at, 0x280F, 0x42A7, 0x4EB9, HI(app_stub(s, "RegisterAppearanceClient")), LO(app_stub(s, "RegisterAppearanceClient")),
		0x2A0F, 0x261F);
	put_tail(s, at);
}

/* SetThemeWindowBackground(window, brush, update): the result space, the window, the brush word and the Boolean, which MOVE.B writes into the first byte
   of its slot over a stale A5A5 */
static void put_background_caller(struct sc *s, uint32_t window, uint16_t brush, uint16_t update)
{
	uint32_t at = APP(s);
	const uint32_t stub = app_stub(s, "SetThemeWindowBackground");

	EMIT(s, at, 0x280F, 0x42A7, 0x2F3C, HI(window), LO(window), 0x3F3C, brush, 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, update, 0x4EB9, HI(stub), LO(stub),
		0x2A0F, 0x261F);
	put_tail(s, at);
}

static void check_appearance_imports(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&appearance, 0, sizeof appearance);
	memset(&lock_probe, 0, sizeof lock_probe);
	if (import_setup(&s, model, label)) {
		put_register_caller(&s);
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1, for the lock probe */
		lock_probe.armed = 1;
		snprintf(what, sizeof what, "%s: RegisterAppearanceClient calls Darling's once and its OSStatus lands in the 4-byte result space", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && appearance.register_calls == 1 && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: Darling's function runs without the engine lock: a thread calling a 68k routine back meanwhile gets through", label);
		CHECK(what, lock_probe.calls == 1 && lock_probe.finished == 1);
		lock_probe.armed = 0;
		snprintf(what, sizeof what, "%s: it has no parameter: the callee pops only the return address, the result space is left to the caller", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		appearance.status = -30561;  /* appearanceProcessRegisteredErr */
		put_register_caller(&s);
		snprintf(what, sizeof what, "%s: an error of Darling's reaches the program whole, in all four bytes", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0xFFFF889Fu);
	}
	teardown(&s);

	appearance.status = 0;
	if (import_setup(&s, model, label)) {
		static uint8_t darling_window[256];  /* Darling's window, of which the program's storage at OUT + 0x200 is the alias */
		const uint32_t storage = OUT(&s) + 0x200;

		classic_alias_add(cg_host(&s.l.env, storage), darling_window);
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		put_background_caller(&s, storage, 0xFFFF, 1);
		snprintf(what, sizeof what, "%s: SetThemeWindowBackground gets Darling's window for the program's storage, brush -1 as a signed 16-bit value and update true", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && appearance.background_calls == 1
			&& appearance.window == (void *)darling_window && appearance.brush == -1 && appearance.update == 1);
		classic_alias_remove(darling_window);
		snprintf(what, sizeof what, "%s: the same holds for SetThemeWindowBackground", label);
		CHECK(what, lock_probe.calls == 1 && lock_probe.finished == 1);
		lock_probe.armed = 0;
		snprintf(what, sizeof what, "%s: it gives noErr and the callee pops its 8 bytes of parameters, leaving the result space", label);
		CHECK(what, rd32(&s, OUT(&s)) == 0 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		appearance.status = -30560;  /* appearanceBadBrushIndexErr */
		put_background_caller(&s, DESC(&s) + 0x100, 999, 0);
		snprintf(what, sizeof what, "%s: a bad-brush error reaches the program, and update false is read as false whatever the slot's low byte holds", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0xFFFF88A0u && appearance.brush == 999 && appearance.update == 0
			&& rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);
	appearance.status = 0;
}

static void count_before(void) { shapes.before++; }
static void count_after(void) { shapes.after++; }

/* the three shapes of AppearanceLib import (GUESS C125) from a 68k caller that pushes each as the printed Pascal declaration says */
static void check_appearance_shapes(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&shapes, 0, sizeof shapes);
	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		/* IsThemeInColor(-8, true): Boolean result (a word, the byte in its high half), SInt16, Boolean (MOVE.B over a stale A5A5) */
		EMIT(&s, at, 0x280F, 0x4267, 0x3F3C, 0xFFF8, 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 1, 0x4EB9, HI(app_stub(&s, "IsThemeInColor")),
			LO(app_stub(&s, "IsThemeInColor")), 0x2A0F, 0x361F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: IsThemeInColor gets the SInt16 sign-extended and the Boolean from the high byte", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && shapes.calls == 1 && shapes.depth == -8 && shapes.color == 1);
		snprintf(what, sizeof what, "%s: its Boolean result goes in the high byte of the 2-byte result space, 2 bytes of the frame popped by the callee", label);
		CHECK(what, (rd32(&s, OUT(&s)) & 0xFFFFu) == 0x0100u && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 2);
	}
	teardown(&s);

	memset(&shapes, 0, sizeof shapes);
	if (import_setup(&s, model, label)) {
		const uint32_t cell = OUT(&s) + 0x200;
		uint32_t at = APP(&s);

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		wr32(&s, cell, 0xFFFFFFFFu);
		/* GetThemeMenuBarHeight(&h) */
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(cell), LO(cell), 0x4EB9, HI(app_stub(&s, "GetThemeMenuBarHeight")),
			LO(app_stub(&s, "GetThemeMenuBarHeight")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: GetThemeMenuBarHeight writes the SInt16 the program's pointer names, and not the next two bytes", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && shapes.calls == 1 && rd32(&s, cell) == 0x0016FFFFu && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: Darling's function ran between the mirror's two syncs and outside the engine", label);
		CHECK(what, shapes.before_at_call == 1 && shapes.after_at_call == 0 && shapes.before == 1 && shapes.after == 1
			&& lock_probe.finished == 1);
	}
	teardown(&s);

	memset(&shapes, 0, sizeof shapes);
	if (import_setup(&s, model, label)) {
		const uint32_t rect = OUT(&s) + 0x210;
		uint32_t at = APP(&s);

		s.l.mirror.screen_before = count_before;
		s.l.mirror.screen_after = count_after;
		memset(&lock_probe, 0, sizeof lock_probe);
		lock_probe.armed = 1;
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);
		/* DrawThemeFocusRect(&r, true): an error of Darling's reaches the program, the pointer is read in place */
		wr32(&s, rect, 0x00010002u);
		wr32(&s, rect + 4, 0x00030004u);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(rect), LO(rect), 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 1, 0x4EB9, HI(app_stub(&s, "DrawThemeFocusRect")),
			LO(app_stub(&s, "DrawThemeFocusRect")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeFocusRect reads the rectangle in place and the Boolean, and its error reaches the program whole", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && shapes.calls == 1 && shapes.top == 1 && shapes.left == 2 && shapes.bottom == 3
			&& shapes.right == 4 && shapes.focus == 1 && rd32(&s, OUT(&s)) == 0xFFFF88A0u && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
		snprintf(what, sizeof what, "%s: the call was between its own pair of syncs and outside the engine", label);
		CHECK(what, shapes.before == 1 && shapes.after == 1 && shapes.before_at_call == 1 && shapes.after_at_call == 0 && lock_probe.finished == 1);
	}
	teardown(&s);
}

/* A classic 68k routine of the MenuTitleDrawingUPP and MenuItemDrawingUPP type (Pascal: rect pointer, depth, Boolean, SInt32 data; the last one nearest
   the return address), which writes what it was given to base: the data, depth, the Boolean's slot, the 8 bytes its rectangle points at, the
   rectangle's address, and counts its calls. */
static void put_menu_callee(struct sc *s, uint32_t at, uint32_t base)
{
	EMIT(s, at, 0x206F, 0x000C, 0x23EF, 0x0004, HI(base), LO(base), 0x33EF, 0x000A, HI(base + 4), LO(base + 4), 0x33EF, 0x0008, HI(base + 6), LO(base + 6),
		0x23D0, HI(base + 8), LO(base + 8), 0x23E8, 0x0004, HI(base + 12), LO(base + 12), 0x23C8, HI(base + 16), LO(base + 16),
		0x52B9, HI(base + 20), LO(base + 20), 0x4E75);
}

#define CBK_OUT(s) (OUT(s) + 0x300)   /* where a callee writes: one block of 0x20 bytes for each */
#define RECT_A(s) (OUT(s) + 0x500)
#define RECT_B(s) (OUT(s) + 0x510)

static int callee_got(const struct sc *s, uint32_t base, uint32_t data, uint32_t rect_at, uint32_t rect_hi, uint32_t rect_lo)
{
	return rd32(s, base) == data && rd16(s, base + 4) == 8 && rd16(s, base + 6) == 0x0100 && rd32(s, base + 8) == rect_hi && rd32(s, base + 12) == rect_lo
		&& rd32(s, base + 16) != rect_at && rd32(s, base + 20) == 1;
}

static void check_menu_callbacks(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	enum { N = 9 };
	uint32_t at, i;

	/* the rectangle the routine gets is a copy in guest memory: a callee that only records A0, so that a dropped copy fails by name before anything dereferences it */
	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t got = CBK_OUT(&s) + 16;
		uint32_t routine = APP(&s) + 0x400, addr;
		const uint8_t *p;

		{ uint32_t w = routine; EMIT(&s, w, 0x206F, 0x000C, 0x23C8, HI(got), LO(got), 0x4E75); }
		wr32(&s, got, 0);
		wr32(&s, RECT_A(&s), 0x00010002u), wr32(&s, RECT_A(&s) + 4, 0x00030004u);
		wr32(&s, RECT_B(&s), 0x00050006u), wr32(&s, RECT_B(&s) + 4, 0x00070008u);
		at = APP(&s);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_B(&s)), LO(RECT_B(&s)), 0x3F3C, 2, 0x2F3C, 0, 0x1234, 0x2F3C, HI(routine),
			LO(routine), 0x2F3C, 0, 0x5678, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuTitle")), LO(app_stub(&s, "DrawThemeMenuTitle")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		run_at(&s, APP(&s));
		addr = rd32(&s, got);
		p = eng_at((struct eng *)&s, addr, 8);
		snprintf(what, sizeof what, "%s: the rectangle the routine got is a guest copy", label);
		CHECK(what, p != NULL && addr != RECT_B(&s) && classic_get32(p) == 0x00050006u && classic_get32(p + 4) == 0x00070008u);
	}
	teardown(&s);

	/* DrawThemeMenuTitle with a classic 68k routine as the MenuTitleDrawingUPP */
	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t routine = APP(&s) + 0x400;

		put_menu_callee(&s, routine, CBK_OUT(&s));
		wr32(&s, RECT_A(&s), 0x00010002u), wr32(&s, RECT_A(&s) + 4, 0x00030004u);
		wr32(&s, RECT_B(&s), 0x00050006u), wr32(&s, RECT_B(&s) + 4, 0x00070008u);
		at = APP(&s);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_B(&s)), LO(RECT_B(&s)), 0x3F3C, 2, 0x2F3C, 0, 0x1234, 0x2F3C, HI(routine),
			LO(routine), 0x2F3C, 0, 0x5678, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuTitle")), LO(app_stub(&s, "DrawThemeMenuTitle")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeMenuTitle gets the two rectangles in place, the state, the attributes and the data from the frame", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && cbk.calls == 1 && cbk.bar_or_menu == (void *)(uintptr_t)RECT_A(&s)
			&& cbk.rect == (void *)(uintptr_t)RECT_B(&s) && cbk.state == 2 && cbk.attributes == 0x1234 && cbk.data == 0x5678 && rd32(&s, OUT(&s)) == 0);
		snprintf(what, sizeof what, "%s: the 68k routine is bound to a native thunk, not handed on as its address", label);
		CHECK(what, cbk.proc != NULL && (uintptr_t)cbk.proc != routine && cbk.called_back == 1);
		snprintf(what, sizeof what, "%s: the 68k routine ran with its Pascal frame in order (data, depth, color flag in the high byte) and a copy of the rectangle", label);
		CHECK(what, callee_got(&s, CBK_OUT(&s), 0x5678, RECT_B(&s), 0x00050006u, 0x00070008u));
	}
	teardown(&s);

	/* a NIL procedure stays NIL */
	memset(&cbk, 0, sizeof cbk);
	cbk.observe_only = 1;
	if (import_setup(&s, model, label)) {
		put_menu_callee(&s, APP(&s) + 0x400, CBK_OUT(&s));
		wr32(&s, RECT_A(&s), 1), wr32(&s, RECT_A(&s) + 4, 2);
		at = APP(&s);
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x3F3C, 0, 0x2F3C, 0, 0, 0x2F3C, 0, 0,
			0x2F3C, 0, 0, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuTitle")), LO(app_stub(&s, "DrawThemeMenuTitle")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: a NIL MenuTitleDrawingUPP reaches Darling's function as NULL and no routine runs", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && cbk.calls == 1 && cbk.proc == NULL && cbk.called_back == 0 && rd32(&s, CBK_OUT(&s) + 20) == 0);
	}
	teardown(&s);

	/* DrawThemeMenuItem with nine different routines in one run: more than the pool of 8 thunks of the type. The pool does not fail when it is full: a
	   thunk is held for the length of one call, so the one bound longest ago is given to the ninth routine, and each call runs its own routine */
	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		wr32(&s, RECT_A(&s), 0x00010002u), wr32(&s, RECT_A(&s) + 4, 0x00030004u);
		wr32(&s, RECT_B(&s), 0x00050006u), wr32(&s, RECT_B(&s) + 4, 0x00070008u);
		at = APP(&s);
		for (i = 0; i < N; i++) {
			const uint32_t routine = APP(&s) + 0x400 + 0x40 * i;

			put_menu_callee(&s, routine, CBK_OUT(&s) + 0x20 * i);
			EMIT(&s, at, 0x42A7, 0x2F3C, HI(RECT_A(&s)), LO(RECT_A(&s)), 0x2F3C, HI(RECT_B(&s)), LO(RECT_B(&s)), 0x3F3C, 0xFFF0 + i, 0x3F3C, 100 + i, 0x3F3C, 3,
				0x3F3C, 0x0100, 0x2F3C, HI(routine), LO(routine), 0x2F3C, 0, 0x9000 + i, 0x4EB9, HI(app_stub(&s, "DrawThemeMenuItem")),
				LO(app_stub(&s, "DrawThemeMenuItem")), 0x588F);
		}
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeMenuItem passes its two signed words, two unsigned words and the data on, nine times", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && cbk.calls == N && cbk.top == -16 + 8 && cbk.bottom == 108 && cbk.state == 3 && cbk.type == 0x0100
			&& cbk.data == 0x9008u && cbk.called_back == N);
		for (i = 0; i < N; i++) {
			snprintf(what, sizeof what, "%s: nine routines, each bound in turn, ran once each with its own data (routine %u)", label, i);
			CHECK(what, callee_got(&s, CBK_OUT(&s) + 0x20 * i, 0x9000 + i, RECT_B(&s), 0x00050006u, 0x00070008u));
		}
	}
	teardown(&s);
}

/* the region shapes: the handle is the program's own, read and written in place (a master pointer to a region record: size, then the bounding box) */
static void check_region_handles(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t handle = OUT(&s) + 0x600, rgn = OUT(&s) + 0x610, menu = OUT(&s) + 0x620;
		uint32_t at = APP(&s);

		wr32(&s, handle, rgn);
		wr16(&s, rgn, 10), wr32(&s, rgn + 2, 0x000A0014u), wr32(&s, rgn + 6, 0x001E0028u);
		wr32(&s, menu, 0x00110022u), wr32(&s, menu + 4, 0x00330044u);
		/* DrawThemeFocusRegion(h, true) */
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(handle), LO(handle), 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 1, 0x4EB9, HI(app_stub(&s, "DrawThemeFocusRegion")),
			LO(app_stub(&s, "DrawThemeFocusRegion")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DrawThemeFocusRegion follows the program's handle to its region and reads the box and the Boolean", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && cbk.calls == 1 && cbk.focus == 1 && cbk.bbox[0] == 10 && cbk.bbox[1] == 20 && cbk.bbox[2] == 30 && cbk.bbox[3] == 40
			&& rd32(&s, OUT(&s)) == 0);
	}
	teardown(&s);

	memset(&cbk, 0, sizeof cbk);
	if (import_setup(&s, model, label)) {
		const uint32_t handle = OUT(&s) + 0x600, rgn = OUT(&s) + 0x610, menu = OUT(&s) + 0x620;
		uint32_t at = APP(&s);

		wr32(&s, handle, rgn);
		wr16(&s, rgn, 10), wr32(&s, rgn + 2, 0), wr32(&s, rgn + 6, 0);
		wr32(&s, menu, 0x00110022u), wr32(&s, menu + 4, 0x00330044u);
		/* GetThemeMenuBackgroundRegion(&menu, 1, h) */
		EMIT(&s, at, 0x280F, 0x42A7, 0x2F3C, HI(menu), LO(menu), 0x3F3C, 1, 0x2F3C, HI(handle), LO(handle), 0x4EB9, HI(app_stub(&s, "GetThemeMenuBackgroundRegion")),
			LO(app_stub(&s, "GetThemeMenuBackgroundRegion")), 0x2A0F, 0x261F);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: GetThemeMenuBackgroundRegion writes the box into the region the program's handle names", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && cbk.calls == 1 && cbk.type == 1 && rd32(&s, rgn + 2) == 0x00110022u && rd32(&s, rgn + 6) == 0x00330044u
			&& rd16(&s, rgn) == 10);
		snprintf(what, sizeof what, "%s: the handle still holds the master pointer, so the program's region is the same one", label);
		CHECK(what, rd32(&s, handle) == rgn && rd32(&s, OUT(&s)) == 0 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);
}

static void check_mm_imports(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];
	uint32_t made;

	/* CallUniversalProc of a descriptor of a CFM-68K vector, A5 cleared: the callee loads its own from the vector, gets A1 = vector + 4 and its
	   two parameters as C longs, and returns the sum in D0; CallUniversalProc takes only the return address off, the caller the four longs */
	if (import_setup(&s, model, label)) {
		put_descriptor(&s, DESC(&s), C_LONGS_TO_LONG, VEC(&s));
		put_cup_caller(&s, DESC(&s), C_LONGS_TO_LONG, 1);
		snprintf(what, sizeof what, "%s: CallUniversalProc runs a CFM-68K routine, which sets its own A5 from the vector", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s)
			&& rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
		snprintf(what, sizeof what, "%s: it gets the parameters first nearest and the result comes back in D0", label);
		CHECK(what, rd32(&s, WORLD_A5(&s) + 12) == 1 && rd32(&s, WORLD_A5(&s) + 16) == 2 && rd32(&s, OUT(&s)) == 3);
		snprintf(what, sizeof what, "%s: CallUniversalProc leaves its parameters to the caller (variadic): SP is 16 below after the call, balanced after the pop", label);
		CHECK(what, rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 16);
	}
	teardown(&s);

	/* a routine of another convention than C: the caller's longs become the routine's own frame (a Pascal word to word routine) */
	if (import_setup(&s, model, label)) {
		PUT(&s, CB_B(&s), 0x7800, 0x302F, 0x0004, 0x5240, 0x3F40, 0x0006, 0x4E75);  /* result = parameter + 1 */
		put_cup_caller(&s, CB_B(&s), WORD_TO_WORD, 41);
		snprintf(what, sizeof what, "%s: CallUniversalProc of a bare 68k pointer calls it with the frame its procInfo names", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 42 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 16);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		put_new_caller(&s, VEC(&s), C_LONGS_TO_LONG, 0);
		snprintf(what, sizeof what, "%s: NewRoutineDescriptor returns a descriptor of the vector and pops its parameters", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && (made = rd32(&s, OUT(&s))) != 0 && rd32(&s, made) == 0xAAFE0700
			&& rd32(&s, made + 12) == C_LONGS_TO_LONG && rd32(&s, made + 20) == VEC(&s) && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4) - 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);

		/* made = NewRoutineDescriptor(VEC, C_LONGS_TO_LONG, 0); then CallUniversalProc(made, C_LONGS_TO_LONG, 1, 2): the app's own round trip */
		const uint32_t nrd = import_stub(&s, CLASSIC_MM_NEW_ROUTINE_DESCRIPTOR), cup = import_stub(&s, CLASSIC_MM_CALL_UNIVERSAL_PROC);

		EMIT(&s, at, 0x42A7, 0x2F3C, HI(VEC(&s)), LO(VEC(&s)), 0x2F3C, 0, C_LONGS_TO_LONG, 0x3F3C, 0xA5A5, 0x548F, 0x1F3C, 0, 0x4EB9, HI(nrd), LO(nrd),
			0x261F, 0x280F,  /* MOVE.L (A7)+,D3; MOVE.L A7,D4 */
			0x2F3C, 0, 2, 0x2F3C, 0, 1, 0x2F3C, 0, C_LONGS_TO_LONG, 0x2F03, 0x9BCD,  /* the longs, then the descriptor (D3) */
			0x4EB9, HI(cup), LO(cup), 0x2A0F, 0x4FEF, 0x0010, 0x2600);
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: a descriptor that NewRoutineDescriptor made is called through CallUniversalProc: the callee ran with its own A5 and gave 3", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 3 && rd32(&s, WORLD_A5(&s) + 4) == WORLD_A5(&s)
			&& rd32(&s, WORLD_A5(&s) + 8) == VEC(&s) + 4);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		put_new_caller(&s, 0, 0xF, 99);
		snprintf(what, sizeof what, "%s: NewRoutineDescriptor of NULL returns NULL before the procInfo or the ISA is looked at", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && rd32(&s, OUT(&s)) == 0 && pool_next == 0);
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		put_new_caller(&s, VEC(&s), C_LONGS_TO_LONG, 1);
		snprintf(what, sizeof what, "%s: NewRoutineDescriptor of a PowerPC routine ends the run, saying so", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "NewRoutineDescriptor") && said(&s, "PowerPC"));
	}
	teardown(&s);

	if (import_setup(&s, model, label)) {
		uint32_t at = APP(&s);

		/* DisposeRoutineDescriptor(upp): a Pascal procedure, which pops its one parameter and leaves nothing */
		const uint32_t dispose = import_stub(&s, CLASSIC_MM_DISPOSE_ROUTINE_DESCRIPTOR);

		EMIT(&s, at, 0x280F, 0x2F3C, HI(DESC(&s)), LO(DESC(&s)), 0x4EB9, HI(dispose), LO(dispose), 0x2A0F, 0x7600);  /* D5 = SP after the call; MOVEQ #0,D3 */
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: DisposeRoutineDescriptor returns with its parameter popped and nothing freed", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4));
	}
	teardown(&s);
}

/* _CodeFragmentDispatch (0xAA5A) through the run loop: the Pascal frame (result slot, parameters, selector word), the selector served by classic_cfm, and
   the stack as the trap leaves it. The fragments themselves are classic_cfm's own test; the engine proof is check_cfm_run. */
#define MARK(s) (OUT(s) + 0x20)  /* written by the code after the trap: set only when the trap returned to the program */

static void check_cfm_dispatch(enum classic_model model, const char *label)
{
	static struct sc s;
	char what[200];

	/* CloseConnection(&id) of an ID nothing gave: fragConnectionIDNotFound (-2801) in the result slot, which the caller pops, the stack balanced */
	if (setup(&s, model)) {
		uint32_t at = APP(&s);

		wr32(&s, OUT(&s) + 16, 1234);
		EMIT(&s, at, 0x280F, 0x4267, 0x4879, HI(OUT(&s) + 16), LO(OUT(&s) + 16), 0x3F3C, 4, 0xAA5A, 0x23FC, 0, 1, HI(MARK(&s)), LO(MARK(&s)),
			0x4283, 0x361F, 0x2A0F);  /* the marker is written when the trap returns to the program */
		put_tail(&s, at);
		snprintf(what, sizeof what, "%s: CloseConnection of an unknown ID is -2801 in the result slot and leaves the stack balanced", label);
		CHECK(what, run_at(&s, APP(&s)) == 0 && s.msglen == 0 && rd32(&s, OUT(&s)) == 0xF50Fu && rd32(&s, OUT(&s) + 8) == rd32(&s, OUT(&s) + 4)
			&& rd32(&s, OUT(&s) + 16) == 1234
			&& rd32(&s, MARK(&s)) == 1);
	}
	teardown(&s);

	/* selector 0 is not a routine of the Code Fragment Manager: the run ends and says so */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4267, 0x3F3C, 0, 0xAA5A, 0x23FC, 0, 1, HI(MARK(&s)), LO(MARK(&s)), 0x4E75);
		snprintf(what, sizeof what, "%s: selector 0 ends the run with a message, and nothing after the trap runs", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "selector 0") && said(&s, "CodeFragmentDispatch")
			&& rd32(&s, MARK(&s)) == 0);
	}
	teardown(&s);

	/* GetDiskFragment is not served: the run ends naming it */
	if (setup(&s, model)) {
		PUT(&s, APP(&s), 0x4267, 0x3F3C, 2, 0xAA5A, 0x23FC, 0, 1, HI(MARK(&s)), LO(MARK(&s)), 0x4E75);
		snprintf(what, sizeof what, "%s: GetDiskFragment ends the run naming it, and nothing after the trap runs", label);
		CHECK(what, run_at(&s, APP(&s)) != 0 && said(&s, "GetDiskFragment") && said(&s, "not served") && rd32(&s, MARK(&s)) == 0);
	}
	teardown(&s);
}

int main(void)
{
	check_model(CLASSIC_MODEL_68000, "68000");
	check_model(CLASSIC_MODEL_68030, "68030");
	check_mixedmode(CLASSIC_MODEL_68000, "68000");
	check_mixedmode(CLASSIC_MODEL_68030, "68030");
	check_jsr_descriptor(CLASSIC_MODEL_68000, "68000");
	check_jsr_descriptor(CLASSIC_MODEL_68030, "68030");
	check_modal_filter(CLASSIC_MODEL_68000, "68000");
	check_modal_filter(CLASSIC_MODEL_68030, "68030");
	check_track_nested(CLASSIC_MODEL_68000, "68000");
	check_track_nested(CLASSIC_MODEL_68030, "68030");
	check_new_gestalt_import(CLASSIC_MODEL_68000, "68000");
	check_new_gestalt_import(CLASSIC_MODEL_68030, "68030");
	check_appearance_imports(CLASSIC_MODEL_68000, "68000");
	check_appearance_imports(CLASSIC_MODEL_68030, "68030");
	check_appearance_shapes(CLASSIC_MODEL_68000, "68000");
	check_appearance_shapes(CLASSIC_MODEL_68030, "68030");
	check_menu_callbacks(CLASSIC_MODEL_68000, "68000");
	check_menu_callbacks(CLASSIC_MODEL_68030, "68030");
	check_region_handles(CLASSIC_MODEL_68000, "68000");
	check_region_handles(CLASSIC_MODEL_68030, "68030");
	check_mm_imports(CLASSIC_MODEL_68000, "68000");
	check_mm_imports(CLASSIC_MODEL_68030, "68030");
	check_cfm_dispatch(CLASSIC_MODEL_68000, "68000");
	check_cfm_dispatch(CLASSIC_MODEL_68030, "68030");
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
