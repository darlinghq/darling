/* SPDX-License-Identifier: GPL-3.0-only */
/* The start of a CFM-68K application by classic_run (task C5-3b1a): its init routine with the fragment initialization block, then its main, both
   through their transition vectors and Mixed Mode (cfm_run over the hooks of classic_run.c). The application is the fixture of
   tests/m68k-classic/cfm68k without its imports (rseg1_noimports.bin): its init installs the _LoadSeg and _UnloadSeg patches, its main runs
   the checks that need no import and then calls the first import pointer, which the loader left 0, so the run ends with a fault. The second case
   replaces the init and main vectors by two hand-encoded routines to see what each is given and what main returns.

   The %_segLoader, the init routine and main are the fixture's own code (a model, not Apple's); RT gives no timing for the patches (GUESS CG2).
   GetResource, HLock and BitXor are the test's: the Resource Manager and the Memory Manager of Darling, which the patched _LoadSeg calls, and the Toolbox's BitXor. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <signal.h>
#include <sys/wait.h>

#include "classic_cfm68k_load.h"
#include "classic_gestalt.h"
#include "classic_engine_test.h"
#include "classic_internal.h"
#include "classic_launch.h"
#include "classic_mm.h"
#include "classic_nav.h"
#include "classic_run.h"
#include "classic_trapaddr.h"
#include "events_mock.h"
#include "cfm68k_fixture_test.h"
#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_fragments.h"
#include "../../src/frameworks/Carbon/LaunchCFMApp/cfm_initblock.h"
#include "fixture_m68k.h"

/* the Appearance imports are generated rows, found by name */
static enum classic_mm_import app_import(const char *name)
{
	const int which = classic_mm_import_find("AppearanceLib", name);
	char what[120];

	snprintf(what, sizeof what, "AppearanceLib has an import %s", name);
	CHECK(what, which >= 0);
	return (enum classic_mm_import)(which < 0 ? 0 : which);  /* a missing one fails the check above; no stub before the table is indexed */
}
#define APP_IMPORT(name) app_import(name)
#define APP_REG APP_IMPORT("RegisterAppearanceClient")
#define APP_STWB APP_IMPORT("SetThemeWindowBackground")
#define APP_MBH APP_IMPORT("GetThemeMenuBarHeight")
#define APP_ITIC APP_IMPORT("IsThemeInColor")
#define APP_FRECT APP_IMPORT("DrawThemeFocusRect")

/* and the NavigationLib one whose served routine calls Darling (the other two are the classic layer's own) */
static enum classic_mm_import nav_dispose_import(void)
{
	const int which = classic_mm_import_find("NavigationLib", "NavDisposeReply");

	CHECK("NavigationLib has an import NavDisposeReply", which >= 0);
	return (enum classic_mm_import)(which < 0 ? 0 : which);
}

/* The fixture's layout (cfm68k.inc), copied as check_cfm68k_load.c does */
#define BELOW_A5 88u
#define LOADSEG_PATCH_OFF 0x40u
#define TN_LOADSEG 0x1F0u
#define GET_TOOL_TRAP 0xA746u
#define G_R_XOR (-44)
#define G_R_SEG2 (-48)
#define G_R_TRIPLE (-52)
#define G_R_TRIPLE2 (-56)
#define XOR_RESULT 0x0FF00FF0u
#define SEG2_RESULT 0x3333u
#define TRIPLE_RESULT 21u
#define TRIPLE_RESULT2 24u

struct sc {
	struct eng e;
	struct app_fixture x;
	struct classic_cfm68k_adapter a;
	struct classic_cfm68k_app app;
	struct classic_launch l;
	struct classic_mem mem;
	struct classic_region block;
	uint32_t code_at[8];
	char *msg;
	size_t msglen;
	struct classic_error err;
};

static struct sc *current;
static uint32_t pool_next;

/* what NewRoutineDescriptor, and so the descriptors of the init and main routines, allocate through: a bump allocator in the work region */
static void *pool_new_ptr(void *ctx, int32_t size, int clear)
{
	uint32_t at = REGS(ctx) + 0x8000 + pool_next;

	(void)clear;
	pool_next += ((uint32_t)size + 3u) & ~3u;
	memset(eng_host(ctx, at), 0, (size_t)size);
	return eng_host(ctx, at);
}

#define APP(s) (REGS(s) + 0x1000)
#define MASTERS(s) (REGS(s) + 0x2000)  /* one master pointer per CODE id */

/* the weak stand-ins of the generated glue that the fixture's model reaches: _GetResource('CODE', id) gives a handle over the resource copied into
   guest memory once, and _HLock does nothing (the blocks do not move) */
void *GetResource(int32_t type, int16_t id)
{
	struct sc *s = current;
	struct classic_res seam = fake_res_seam(&s->x.res);
	const uint8_t *bytes;
	uint32_t length;

	if ((uint32_t)type != CLASSIC_RES_CODE || id <= 0 || id >= 8 || !seam.get(seam.ctx, CLASSIC_RES_CODE, id, &bytes, &length))
		return NULL;
	if (!s->code_at[id]) {
		uint8_t *host;

		if (!real_map(&s->e.host, length, &host, &s->code_at[id]))
			return NULL;
		memcpy(host, bytes, length);
	}
	wr32(s, MASTERS(s) + 4u * (uint32_t)id, s->code_at[id]);
	return eng_host(s, MASTERS(s) + 4u * (uint32_t)id);
}

void HLock(void *h) { (void)h; }

/* BitXor(a, b), the first thing main does (a Toolbox trap with a Pascal frame): Darling serves it, here the exclusive or */
int32_t BitXor(int32_t a, int32_t b) { return a ^ b; }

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

/* The Appearance calls the fixture's main makes through its AppearanceLib imports (GUESS C109): Darling's functions, found by name, and the window
   NewWindow gave (the classic layer's own functions, which the generated glue calls directly, so these definitions replace the weak stand-ins of
   classic_glue_mocks.c; InitGraf and InitWindows have nothing to do here). Darling's window is a record of its own, of which the program's storage
   (in the guest memory) is the alias: SetThemeWindowBackground must get Darling's window for it, through cg_ptr. */
static uint8_t darling_window[256];
static struct {
	unsigned new_windows, registers, backgrounds, heights, in_colors, focus_rects;
	void *window, *seen_window;
	int16_t brush;
	unsigned char update;
	int16_t depth;                   /* IsThemeInColor's */
	unsigned char color, focus;      /* its Boolean, and DrawThemeFocusRect's */
	uint16_t rect[4];                /* the rectangle DrawThemeFocusRect was given: top, left, bottom, right */
	unsigned disposes, reply_zeros;  /* Darling's NavDisposeReply: its calls, and how many were given a reply of zeros (nothing was chosen) */
	unsigned first_map, a5_cleared;  /* the first mapping of the run; how many calls found A5 = 0 in the live register block */
} appearance;

/* The caller's A5 when a native import is entered: the fixture clears it across every import (the callee must not need it), so the two
   Appearance calls must find 0, as the callee of the other two imports does */
static void note_a5(enum classic_mm_import which)
{
	const uint32_t stub = classic_stub_address(&current->e.img, current->e.img.import_first + (uint32_t)which);
	unsigned i;

	/* the live registers are the block whose pc is just past the import's stub (the engine has fetched its word) */
	for (i = appearance.first_map; i < current->e.host.nmaps; i++) {
		const uint8_t *regs = current->e.host.maps[i].p;

		if (classic_get32(regs + offsetof(struct m68k_regs, pc)) == stub + 2 && classic_get32(regs + offsetof(struct m68k_regs, a) + 4 * 5) == 0)
			appearance.a5_cleared++;
	}
}

void *classic_NewWindow(void *storage, void *bounds, void *title, uint8_t visible, int16_t proc, void *behind, uint8_t go_away, int32_t ref_con)
{
	(void)bounds; (void)title; (void)proc; (void)behind; (void)go_away; (void)ref_con;
	appearance.new_windows++;
	if (storage != NULL || visible)
		return NULL;
	appearance.window = darling_window;
	return classic_alias_add(cg_host(&current->l.env, REGS(current) + 0x2800), darling_window);
}

void classic_InitGraf(void *the_port_address) { (void)the_port_address; }
void classic_InitWindows(void) { }

static int32_t register_appearance_client(void)
{
	appearance.registers++;
	note_a5(APP_REG);
	return 0;
}

static int32_t set_theme_window_background(void *window, int16_t brush, unsigned char update)
{
	appearance.backgrounds++;
	appearance.seen_window = window;
	appearance.brush = brush;
	appearance.update = update;
	note_a5(APP_STWB);
	return 0;
}

/* The three more of the fixture's imports, one of each frame shape: an out pointer the function writes (big-endian, as the program reads it), a Boolean
   result after a narrow parameter and a Boolean, and a rectangle with a Boolean */
static int32_t get_theme_menu_bar_height(void *out)
{
	appearance.heights++;
	classic_put16(out, 22);
	note_a5(APP_MBH);
	return 0;
}

static unsigned char is_theme_in_color(int16_t depth, unsigned char color)
{
	appearance.in_colors++;
	appearance.depth = depth;
	appearance.color = color;
	note_a5(APP_ITIC);
	return depth == 8 && color;
}

static int32_t draw_theme_focus_rect(const void *rect, unsigned char focus)
{
	unsigned i;

	appearance.focus_rects++;
	for (i = 0; i < 4; i++)
		appearance.rect[i] = classic_get16((const uint8_t *)rect + 2 * i);
	appearance.focus = focus;
	note_a5(APP_FRECT);
	return 0;
}

/* Navigation Services: the fixture disposes a reply of zeros, which the classic layer hands to Darling's NavDisposeReply in a record of its own size */
static int16_t nav_dispose_reply(void *reply)
{
	const uint8_t *b = reply;
	unsigned i;

	for (i = 0; i < NAVREPLY_SIZE && b[i] == 0; i++)
		;
	appearance.disposes++;
	appearance.reply_zeros += i == NAVREPLY_SIZE;
	note_a5(nav_dispose_import());
	return 0;
}

void (*classic_glue_import(const char *name))(void)
{
	if (strcmp(name, "NavDisposeReply") == 0)
		return (void (*)(void))nav_dispose_reply;
	if (strcmp(name, "GetThemeMenuBarHeight") == 0)
		return (void (*)(void))get_theme_menu_bar_height;
	if (strcmp(name, "IsThemeInColor") == 0)
		return (void (*)(void))is_theme_in_color;
	if (strcmp(name, "DrawThemeFocusRect") == 0)
		return (void (*)(void))draw_theme_focus_rect;
	if (strcmp(name, "RegisterAppearanceClient") == 0)
		return (void (*)(void))register_appearance_client;
	if (strcmp(name, "SetThemeWindowBackground") == 0)
		return (void (*)(void))set_theme_window_background;
	return NULL;
}

static void teardown(struct sc *s)
{
	if (failures != 0 && s->msg)
		printf("  the run said: %s", s->msg);
	free(s->msg);
	classic_cfm68k_free(&s->app);
	eng_release(s);
	memset(s, 0, sizeof *s);
	current = NULL;
}

static int setup(struct sc *s, const char *gen, const char *prebuilt, const char *rseg1)
{
	struct classic_host h = { &s->e.host, real_map, real_warn };
	struct classic_options opt;

	memset(s, 0, sizeof *s);
	s->e.host.next = 0x00800000u;
	app_fixture(&s->x, gen, prebuilt, BELOW_A5, BELOW_A5, 0, rseg1);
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
	if (!real_map(&s->e.host, WORK_SIZE, &s->e.work, &s->e.w) || !real_map(&s->e.host, 0x1000, &s->block.host, &s->block.address)) {
		printf("FAIL: no memory for the work region\n");
		failures++;
		return 0;
	}
	s->block.length = 0x1000;
	cfm_init_block_fill(s->block.host, s->block.address, s->block.address, 0, "start");
	s->l.model = CLASSIC_MODEL_68030;
	s->l.kind = CLASSIC_KIND_CFM68K;
	s->l.img = s->e.img;
	s->l.create_engine = eng_engine;
	s->l.seam = (struct classic_carbon){ .ctx = s, .new_ptr = pool_new_ptr };
	pool_next = 0;
	s->l.cfm68k = &s->app;
	s->l.init_block = s->block;
	s->l.env = (struct classic_glue_env){ .base = eng_base(&s->e), .lowmem = s->e.img.lowmem.address };
	if (classic_lm_bind(&s->l.lm, s->e.img.lowmem.host, &s->err) != CLASSIC_OK) {
		printf("FAIL: lm: %s\n", s->err.message);
		failures++;
		return 0;
	}
	classic_mirror_init(&s->l.mirror, &mock_carbon, &s->l.lm, &s->mem);
	current = s;
	return 1;
}

static int run(struct sc *s)
{
	struct classic_host h = { &s->e.host, real_map, real_warn };
	FILE *f = open_memstream(&s->msg, &s->msglen);
	int rc = classic_run(&s->l, &h, "app", f);

	fclose(f);
	return rc;
}

static int said(const struct sc *s, const char *what) { return s->msg != NULL && strstr(s->msg, what) != NULL; }
static uint32_t code_base(const struct sc *s) { return s->app.fragment.section_address[0]; }

static uint32_t tool_trap(struct sc *s, uint32_t number)
{
	struct classic_trapaddr_regs r = { number, GET_TOOL_TRAP, 0 };

	return classic_trapaddr(&s->e.img, &r) == CLASSIC_TRAPADDR_OK ? r.a0 : 0xDEADBEEFu;
}

/* The fixture itself: init installs the patches, main runs its first four checks and then calls the import pointer that is 0. The run does not
   return: the fault ends the process (call_routine_on, already reported), so it runs in a child whose exit handler writes what the engine's memory
   holds to a pipe, after the message the run printed. */
static struct sc child;
static int child_fd;

static void child_report(void)
{
	char line[200];
	uint32_t a5 = child.e.img.a5;
	int n = snprintf(line, sizeof line, "RESULT trap=%x base=%x xor=%x seg2=%x triple=%x triple2=%x main=%x\n", tool_trap(&child, TN_LOADSEG),
		code_base(&child), rd32(&child, a5 + (uint32_t)G_R_XOR), rd32(&child, a5 + (uint32_t)G_R_SEG2), rd32(&child, a5 + (uint32_t)G_R_TRIPLE),
		rd32(&child, a5 + (uint32_t)G_R_TRIPLE2), child.l.main_result);

	if (write(child_fd, line, (size_t)n) < 0)
		_exit(99);
}

static void fixture_runs(const char *gen, const char *prebuilt)
{
	char out[2048] = "";
	int fds[2], status = 0;
	unsigned trap = 0, base = 0, xor_ = 0, seg2 = 0, triple = 0, triple2 = 0, main_ = 1;
	const char *p;
	ssize_t n;
	size_t len = 0;
	pid_t pid;

	if (pipe(fds) != 0)
		return;
	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		struct classic_host h = { &child.e.host, real_map, real_warn };
		FILE *f;

		close(fds[0]);
		child_fd = fds[1];
		if (!setup(&child, gen, prebuilt, "rseg1_noimports.bin"))
			_exit(98);
		f = fdopen(fds[1], "w");
		setvbuf(f, NULL, _IONBF, 0);
		atexit(child_report);
		_exit(classic_run(&child.l, &h, "app", f));  /* not reached on a fault: exit() in the run runs child_report */
	}
	close(fds[1]);
	while ((n = read(fds[0], out + len, sizeof out - 1 - len)) > 0)
		len += (size_t)n;
	close(fds[0]);
	waitpid(pid, &status, 0);
	out[len] = 0;
	p = strstr(out, "RESULT ");
	if (p)
		sscanf(p, "RESULT trap=%x base=%x xor=%x seg2=%x triple=%x triple2=%x main=%x", &trap, &base, &xor_, &seg2, &triple, &triple2, &main_);
	CHECK("the run ends loudly, with CLASSIC_EXIT_FAILURE", WIFEXITED(status) && WEXITSTATUS(status) == CLASSIC_EXIT_FAILURE && p != NULL);
	CHECK("the init routine ran: _LoadSeg leads to the model's patch in the container's code section", base != 0 && trap == base + LOADSEG_PATCH_OFF);
	CHECK("main was entered, not CODE 0's start (CODE 6): its first four checks ran, through the patched _LoadSeg and the vector",
		xor_ == XOR_RESULT && seg2 == SEG2_RESULT && triple == TRIPLE_RESULT && triple2 == TRIPLE_RESULT2);
	/* what a call to address 0 runs into depends on the address the long there holds */
	CHECK("then it called its import pointer, which is 0: the run says why it stopped", strstr(out, "LaunchCFMApp: app: ") != NULL);
	if (failures)
		printf("  the child said: %s", out);
	CHECK("and main returned nothing", main_ == 0);
}

/* The init and main vectors replaced by two routines of the test, to see what each is given and what main returns */
#define CELL_INIT_ARG 0
#define CELL_MAIN_ARG 1
#define CELL_MAIN_RAN 2

/* init returns init_d0 in D0 and main main_d0; the term routine is a bare RTS, registered by cfm_run once init succeeded and not run yet */
static void hand_coded_run(struct sc *s, uint32_t init_d0, uint32_t main_d0, int *status)
{
	uint32_t a5 = s->e.img.a5, vec = s->e.img.world.address + s->e.img.world.length - 0x40;  /* three vectors of the data section: code address, A5 */
	uint32_t code = APP(s);

	/* init: the one argument at 4(SP) goes to cell 0; main: cell 2 marks that it ran, the word above its return address (nothing was pushed) goes to cell 1 */
	PUT(s, code, 0x23EF, 0x0004, HI(CELL(s, CELL_INIT_ARG)), LO(CELL(s, CELL_INIT_ARG)), 0x203C, HI(init_d0), LO(init_d0), 0x4E75);
	PUT(s, code + 0x40, 0x203C, HI(main_d0), LO(main_d0), 0x23FC, 0, 1, HI(CELL(s, CELL_MAIN_RAN)), LO(CELL(s, CELL_MAIN_RAN)),
		0x23EF, 0x0004, HI(CELL(s, CELL_MAIN_ARG)), LO(CELL(s, CELL_MAIN_ARG)), 0x4E75);
	PUT(s, code + 0x80, 0x4E75);
	wr32(s, vec, code);
	wr32(s, vec + 4, a5);
	wr32(s, vec + 8, code + 0x40);
	wr32(s, vec + 12, a5);
	wr32(s, vec + 16, code + 0x80);
	wr32(s, vec + 20, a5);
	wr32(s, CELL(s, CELL_MAIN_ARG), 0xA5A5A5A5u);
	s->app.fragment.entries.init.present = 1;
	s->app.fragment.entries.init.address = vec;
	s->app.fragment.entries.main.address = vec + 8;
	s->app.fragment.entries.term.present = 1;
	s->app.fragment.entries.term.address = vec + 16;
	*status = run(s);
}

static void hand_coded(const char *gen, const char *prebuilt)
{
	static struct sc s;
	int status;

	/* init succeeds, main returns 0x1234: the status is its low 8 bits and the run says what it returned */
	if (!setup(&s, gen, prebuilt, "rseg1_noimports.bin"))
		return;
	hand_coded_run(&s, 0, 0x1234, &status);
	CHECK("the run's status is the low 8 bits of main's D0 (0x34)", status == 0x34);
	CHECK("and it says what main returned, to the eight digits", said(&s, "LaunchCFMApp: app: main returned 0x00001234\n"));
	CHECK("init was given the address of the init block, not 0", rd32(&s, CELL(&s, CELL_INIT_ARG)) == s.block.address && s.block.address != 0);
	CHECK("main's result is the launch's main_result", s.l.main_result == 0x1234);
	CHECK("main was called with no argument pushed: what 4(SP) holds there is not an argument of the test's making",
		rd32(&s, CELL(&s, CELL_MAIN_ARG)) != 0 && rd32(&s, CELL(&s, CELL_MAIN_ARG)) != s.block.address);
	CHECK("the term routine was registered after init succeeded", s.l.app_term == s.e.img.world.address + s.e.img.world.length - 0x40 + 16);
	teardown(&s);

	/* main returns 0: status 0 and nothing said */
	if (!setup(&s, gen, prebuilt, "rseg1_noimports.bin"))
		return;
	hand_coded_run(&s, 0, 0, &status);
	CHECK("a main that returns 0 gives status 0 and the run says nothing", status == 0 && s.msglen == 0 && rd32(&s, CELL(&s, CELL_MAIN_RAN)) == 1);
	teardown(&s);

	/* init returns 0xFFFF0000 | (uint16_t)-50: the low word is the OSErr (RT 1-35 asks for 0), and preparation fails */
	if (!setup(&s, gen, prebuilt, "rseg1_noimports.bin"))
		return;
	hand_coded_run(&s, 0xFFFF0000u | (uint16_t)-50, 0x1234, &status);
	CHECK("an init that returns an error ends the run with CLASSIC_EXIT_FAILURE", status == CLASSIC_EXIT_FAILURE);
	CHECK("naming the error", said(&s, "the application's initialization routine returned the error -50"));
	CHECK("main was not called, and returned nothing", rd32(&s, CELL(&s, CELL_MAIN_RAN)) == 0 && s.l.main_result == 0 && !said(&s, "main returned"));
	CHECK("and no term routine was registered", s.l.app_term == 0);
	teardown(&s);
}

/* The quit (task C5-4a): the application's term routine runs once on every way the application ends except a crash and a quit during init. Each case
   is a child (ExitToShell ends the process), and its exit handler writes what the cells hold. The routines are hand-coded: the term adds 1 to cell 3. */
#define CELL_TERMS 3
#define CELL_SAW 4      /* the first library's marker as the application's term saw it */
#define CELL_MAIN1 8    /* the main vectors GetMemFragment gave: its init leaves its argument 8 below, its term FX68_TERM_MARK */
#define CELL_CID1 10    /* and CELL_CID1 + 1, for a second library, likewise CELL_MAIN1 + 1 */
#define CELL_LAST 14    /* what a patched term routine writes: 1 from the first library's, and the second's copies it to CELL_SEEN */
#define CELL_SEEN 15
#define CONTAINER(s, k) (REGS(s) + 0x4000 + 0x800 * (uint32_t)(k))
#define LIBNAME(s) (REGS(s) + 0x3800)
static const uint8_t *q_container[2];  /* the case's library containers, NULL for none */
static size_t q_container_len[2];
static unsigned q_saw, q_m1, q_last, q_seen;
static char q_said[1024];
#define EXIT_TO_SHELL 0xA9F4
#define ADDQ_1_ABS 0x52B9
#define RTS 0x4E75
#define JMP_ABS 0x4EF9
static int child_returned;

static void quit_report(void)
{
	char line[128];
	uint32_t m1 = rd32(&child, CELL(&child, CELL_MAIN1));
	int n = snprintf(line, sizeof line, "T=%u R=%d S=%x M1=%x L=%u N=%u\n", rd32(&child, CELL(&child, CELL_TERMS)), child_returned,
		rd32(&child, CELL(&child, CELL_SAW)), m1 != 0 ? rd32(&child, m1 - 8) : 0, rd32(&child, CELL(&child, CELL_LAST)),
		rd32(&child, CELL(&child, CELL_SEEN)));

	if (write(child_fd, line, (size_t)n) < 0)
		_exit(99);
}

static void install(struct sc *s, const uint16_t *init, size_t ni, const uint16_t *main_, size_t nm, const uint16_t *term, size_t nt)
{
	uint32_t a5 = s->e.img.a5, vec = s->e.img.world.address + s->e.img.world.length - 0x40, code = APP(s), k;
	const uint16_t *w[3] = { init, main_, term };
	size_t n[3] = { ni, nm, nt };

	for (k = 0; k < 3; k++) {
		for (size_t i = 0; i < n[k]; i++)
			wr16(s, code + 0x100 * k + 2 * (uint32_t)i, w[k][i]);
		wr32(s, vec + 8 * k, code + 0x100 * k);
		wr32(s, vec + 8 * k + 4, a5);
	}
	wr32(s, CELL(s, CELL_TERMS), 0);
	s->app.fragment.entries.init.present = 1;
	s->app.fragment.entries.init.address = vec;
	s->app.fragment.entries.main.address = vec + 8;
	s->app.fragment.entries.term.present = 1;
	s->app.fragment.entries.term.address = vec + 16;
}

/* Runs the three routines in a child; *terms is the count of the term routine's runs, *returned 1 if classic_run returned, the result is the exit status */
static int quit_case(const char *gen, const char *prebuilt, const uint16_t *init, size_t ni, const uint16_t *main_, size_t nm,
	const uint16_t *term, size_t nt, unsigned *terms, int *returned)
{
	char out[1024] = "";
	int fds[2], status = 0;
	unsigned r = 0;
	const char *p;
	ssize_t n;
	size_t len = 0;
	pid_t pid;

	q_saw = q_m1 = q_last = q_seen = 0;
	*terms = 99;
	*returned = -1;
	if (pipe(fds) != 0)
		return -1;
	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		struct classic_host h = { &child.e.host, real_map, real_warn };
		FILE *f;
		int rc;

		close(fds[0]);
		child_fd = fds[1];
		if (getenv("DARLING_CLASSIC_IDLE_TRACE") != NULL)
			dup2(fds[1], 2);
		if (!setup(&child, gen, prebuilt, "rseg1_noimports.bin"))
			_exit(98);
		install(&child, init, ni, main_, nm, term, nt);
		for (unsigned k = 0; k < 2; k++) {
			if (q_container[k] == NULL)
				continue;
			memcpy(eng_host(&child, CONTAINER(&child, k)), q_container[k], q_container_len[k]);
			memcpy(eng_host(&child, LIBNAME(&child) + 0x10 * k), k == 0 ? "\x04Lib1" : "\x04Lib2", 5);
		}
		alarm(20);  /* a run that hangs fails the case */
		f = fdopen(fds[1], "w");
		setvbuf(f, NULL, _IONBF, 0);
		atexit(quit_report);
		rc = classic_run(&child.l, &h, "app", f);
		child_returned = 1;
		quit_report();
		_exit(rc);
	}
	close(fds[1]);
	while ((n = read(fds[0], out + len, sizeof out - 1 - len)) > 0)
		len += (size_t)n;
	close(fds[0]);
	waitpid(pid, &status, 0);
	out[len] = 0;
	snprintf(q_said, sizeof q_said, "%s", out);
	p = strstr(out, "T=");
	if (p && sscanf(p, "T=%u R=%u S=%x M1=%x L=%u N=%u", terms, &r, &q_saw, &q_m1, &q_last, &q_seen) == 6)
		*returned = (int)r;
	if (failures)
		printf("  the child said: %s", out);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

/* main: GetMemFragment of the container, then ExitToShell or an RTS with D0 = 0 or a jump to 0 */
static size_t get_mem_main(struct sc *s, uint16_t *w, unsigned nlibs, const uint16_t *ending, size_t nend)
{
	size_t n = 0, k;
	unsigned lib;

	for (lib = 0; lib < nlibs; lib++) {
		const uint32_t imm[4] = { CONTAINER(s, lib), (uint32_t)q_container_len[lib], LIBNAME(s) + 0x10 * lib, CFM_LOAD_REFERENCE };
		const uint32_t cid = CELL(s, CELL_CID1 + lib), mainv = CELL(s, CELL_MAIN1 + lib);

		w[n++] = 0x4267;  /* CLR.W -(A7): the result slot */
		for (k = 0; k < 4; k++) {
			w[n++] = 0x2F3C; w[n++] = HI(imm[k]); w[n++] = LO(imm[k]);  /* MOVE.L #imm,-(A7) */
		}
		w[n++] = 0x4879; w[n++] = HI(cid); w[n++] = LO(cid);        /* PEA the ConnectionID's variable */
		w[n++] = 0x4879; w[n++] = HI(mainv); w[n++] = LO(mainv);    /* PEA the main vector's variable */
		w[n++] = 0x2F3C; w[n++] = 0; w[n++] = 0;                    /* the error message buffer: none */
		w[n++] = 0x3F3C; w[n++] = 3; w[n++] = 0xAA5A;               /* selector 3: GetMemFragment, _CodeFragmentDispatch */
		w[n++] = 0x544F;                                            /* ADDQ.W #2,A7: the OSErr is dropped */
	}
	for (k = 0; k < nend; k++)
		w[n++] = ending[k];
	return n;
}

/* Replaces the first run of the words `from` in a container by `to` (the same length); 0 if it is not there */
static int patch(uint8_t *file, size_t len, const uint16_t *from, const uint16_t *to, size_t n)
{
	for (size_t at = 0; at + 2 * n <= len; at++) {
		size_t i;

		for (i = 0; i < n && file[at + 2 * i] == (from[i] >> 8) && file[at + 2 * i + 1] == (from[i] & 0xFF); i++)
			;
		if (i == n) {
			for (i = 0; i < n; i++) {
				file[at + 2 * i] = (uint8_t)(to[i] >> 8);
				file[at + 2 * i + 1] = (uint8_t)to[i];
			}
			return 1;
		}
	}
	return 0;
}

/* the application's term: count, and copy the first library's marker (the long 8 below its main vector) as it is now */
static size_t saw_term(struct sc *s, uint16_t *w)
{
	const uint32_t terms = CELL(s, CELL_TERMS), main1 = CELL(s, CELL_MAIN1), saw = CELL(s, CELL_SAW);
	const uint16_t code[] = { ADDQ_1_ABS, HI(terms), LO(terms), 0x2079, HI(main1), LO(main1), 0x2828, 0xFFF8, 0x23C4, HI(saw), LO(saw), RTS };

	memcpy(w, code, sizeof code);
	return sizeof code / 2;
}

static void quit_paths(const char *gen, const char *prebuilt)
{
	const uint16_t ok_init[] = { 0x7000, RTS };  /* MOVEQ #0,D0 */
	const uint16_t main0[] = { 0x7000, RTS };
	const uint16_t exit_[] = { EXIT_TO_SHELL };
	const uint16_t crash[] = { JMP_ABS, 0, 0 };
	const uint16_t term[] = { ADDQ_1_ABS, 0, 0, RTS };
	const uint16_t term_exit[] = { ADDQ_1_ABS, 0, 0, EXIT_TO_SHELL };
	uint16_t tm[sizeof term / 2], te[sizeof term_exit / 2];
	unsigned terms;
	int returned, st;

	/* the term's counter cell address is the child's own; the same in every child, so it is known here from a dry setup */
	static struct sc s;
	static struct sc view;
	uint32_t cell;

	if (!setup(&s, gen, prebuilt, "rseg1_noimports.bin"))
		return;
	cell = CELL(&s, CELL_TERMS);
	view.e.w = REGS(&s);  /* the addresses of the cells, which teardown clears */
	teardown(&s);
	memcpy(tm, term, sizeof tm);
	memcpy(te, term_exit, sizeof te);
	tm[1] = te[1] = HI(cell);
	tm[2] = te[2] = LO(cell);

	st = quit_case(gen, prebuilt, ok_init, 2, main0, 2, tm, 4, &terms, &returned);
	CHECK("main returns: classic_run returns, status 0, and the term ran once", st == 0 && returned == 1 && terms == 1);
	st = quit_case(gen, prebuilt, ok_init, 2, exit_, 1, tm, 4, &terms, &returned);
	CHECK("ExitToShell in main: the process exits with 0 and the term ran once", st == 0 && returned == 0 && terms == 1);
	setenv("DARLING_CLASSIC_IDLE_TRACE", "1", 1);
	st = quit_case(gen, prebuilt, ok_init, 2, exit_, 1, tm, 4, &terms, &returned);
	unsetenv("DARLING_CLASSIC_IDLE_TRACE");
	CHECK("ExitToShell in main: the idle trace prints its last report", st == 0 && returned == 0 && strstr(q_said, "classic-idle:") != NULL);
	st = quit_case(gen, prebuilt, exit_, 1, main0, 2, tm, 4, &terms, &returned);
	CHECK("ExitToShell during init: exit 0 and no term ran, none being registered yet", st == 0 && returned == 0 && terms == 0);
	st = quit_case(gen, prebuilt, ok_init, 2, main0, 2, te, 4, &terms, &returned);
	CHECK("a term that calls ExitToShell: it ran once, not again", st == 0 && returned == 0 && terms == 1);
	st = quit_case(gen, prebuilt, ok_init, 2, crash, 3, tm, 4, &terms, &returned);
	CHECK("a crash in main exits with CLASSIC_EXIT_FAILURE and runs no term", st == CLASSIC_EXIT_FAILURE && returned == 0 && terms == 0);

	/* the program's own connection (GetMemFragment, C7): released with its term at the quit, after the application's term (RT 1-36) */
	{
		uint8_t file[FX68_MAX];
		uint16_t m[160], t[16], ret[2] = { 0x7000, RTS }, shell[1] = { EXIT_TO_SHELL }, jump[3] = { JMP_ABS, 0, 0 };
		size_t flen = fx68_build(file, sizeof file, FX68_APP | FX68_TERM), nm, nt;

		q_container[0] = file;
		q_container_len[0] = flen;
		nt = saw_term(&view, t);
		nm = get_mem_main(&view, m, 1, ret, 2);
		st = quit_case(gen, prebuilt, ok_init, 2, m, nm, t, nt, &terms, &returned);
		CHECK("main returns with a library open: the application's term ran once, before the library's", st == 0 && returned == 1 && terms == 1
			&& q_saw != FX68_TERM_MARK && q_saw != 0);
		CHECK("and the library's term ran at the quit", q_m1 == FX68_TERM_MARK);
		nm = get_mem_main(&view, m, 1, shell, 1);
		st = quit_case(gen, prebuilt, ok_init, 2, m, nm, t, nt, &terms, &returned);
		CHECK("ExitToShell with a library open: the application's term first, then the library's", st == 0 && returned == 0 && terms == 1
			&& q_saw != FX68_TERM_MARK && q_saw != 0 && q_m1 == FX68_TERM_MARK);
		nm = get_mem_main(&view, m, 1, jump, 3);
		st = quit_case(gen, prebuilt, ok_init, 2, m, nm, t, nt, &terms, &returned);
		CHECK("a crash releases nothing: the library's term did not run", st == CLASSIC_EXIT_FAILURE && terms == 0 && q_m1 != FX68_TERM_MARK && q_m1 != 0);

		/* the library's own routines are replaced to make the order and the absence of a release observable (the term writes where the test can see) */
		{
			const uint16_t term_old[6] = { 0x2A51, 0x2B7C, 0x7E57, 0xC0DE, 0x0008, 0x2B4F }, init_old[6] = { 0x2A51, 0x2B6F, 0x0004, 0x0008, 0x7000, RTS };
			const uint16_t init_exit[6] = { EXIT_TO_SHELL, 0x2B6F, 0x0004, 0x0008, 0x7000, RTS };
			const uint32_t last = CELL(&view, CELL_LAST), seen = CELL(&view, CELL_SEEN);
			/* the first library's term sets LAST to 1, the second's copies LAST to SEEN: SEEN is 1 only if the first one's term ran first */
			const uint16_t term_a[6] = { 0x23FC, 0, 1, HI(last), LO(last), RTS }, term_b[6] = { 0x23F9, HI(last), LO(last), HI(seen), LO(seen), RTS };
			uint8_t a[FX68_MAX], b[FX68_MAX];

			memcpy(a, file, flen);
			memcpy(b, file, flen);
			CHECK("the fixture's init and term routines are found to be replaced", patch(a, flen, term_old, term_a, 6) && patch(b, flen, term_old, term_b, 6));
			q_container[0] = a;
			q_container[1] = b;
			q_container_len[0] = q_container_len[1] = flen;
			nm = get_mem_main(&view, m, 2, ret, 2);
			st = quit_case(gen, prebuilt, ok_init, 2, m, nm, tm, 4, &terms, &returned);
			CHECK("two libraries open at the quit: the first one's term runs before the second's", st == 0 && returned == 1 && terms == 1 && q_last == 1 && q_seen == 1);
			/* a library whose init calls ExitToShell: the quit finds the table busy, and releases nothing */
			CHECK("the init to replace is found", patch(a, flen, init_old, init_exit, 6));
			q_container[1] = NULL;
			nm = get_mem_main(&view, m, 1, ret, 2);
			st = quit_case(gen, prebuilt, ok_init, 2, m, nm, tm, 4, &terms, &returned);
			CHECK("ExitToShell in a library's init: exit 0, the application's term once, no library term and no hang", st == 0 && returned == 0 && terms == 1
				&& q_last == 0);
			/* the application's term calls ExitToShell with a library open: the nested quit skips the term but still releases the library,
			   whose term (counting into SEEN) runs once */
			{
				const uint16_t term_cnt[6] = { ADDQ_1_ABS, HI(seen), LO(seen), RTS, 0x4E71, 0x4E71 };

				memcpy(a, file, flen);
				CHECK("the library's term to replace is found", patch(a, flen, term_old, term_cnt, 6));
				nm = get_mem_main(&view, m, 1, ret, 2);
				st = quit_case(gen, prebuilt, ok_init, 2, m, nm, te, 4, &terms, &returned);
				CHECK("a term that calls ExitToShell with a library open: the application's term once, the library's term once", st == 0
					&& returned == 0 && terms == 1 && q_seen == 1);
			}
			q_container[1] = NULL;
		}
		q_container[0] = NULL;
	}
}

/* The whole container, with its ten imports: main's nineteen checks all hold and it returns 0x7FFFF (one bit each: _BitXor; the jump table
   to segment 2 and back; the vector twice; the callback through CallUniversalProc with A5 cleared and its own A5; the selector function's A5, NewGestalt
   and Gestalt; a window from NewWindow, RegisterAppearanceClient and SetThemeWindowBackground; GetThemeMenuBarHeight, IsThemeInColor and DrawThemeFocusRect; NavLibraryVersion, NavGetDefaultDialogOptions and NavDisposeReply on a zero reply). The run returns, so it is in this process; the status is
   the low 8 bits of main's D0. */
#define PASS_ALL 0x7FFFFu
static void full_container(const char *gen, const char *prebuilt)
{
	static struct sc s;
	char out[2048] = "";
	int fds[2], status = 0;
	unsigned run_status = 0, main_ = 0, windows = 0, registers = 0, backgrounds = 0, update = 0, same_window = 0, a5_cleared = 0, heights = 0, in_colors = 0, focus_rects = 0, color = 0, focus = 0, disposes = 0, reply_zeros = 0;
	unsigned rect[4] = { 0 };
	int brush = 0, depth = 0;
	const char *p;
	ssize_t n;
	size_t len = 0;
	pid_t pid;

	if (pipe(fds) != 0)
		return;
	fflush(stdout);
	pid = fork();
	if (pid == 0) {
		char line[320];
		int rc, k;

		close(fds[0]);
		if (!setup(&s, gen, prebuilt, "rseg1.bin") || classic_gestalt_init(CLASSIC_KIND_CFM68K, CLASSIC_MODEL_68030) != CLASSIC_OK)
			_exit(98);
		appearance.first_map = s.e.host.nmaps;
		rc = run(&s);
		k = snprintf(line, sizeof line, "DONE status=%d main=%x windows=%u registers=%u backgrounds=%u same=%u brush=%d update=%u a5=%u heights=%u in_colors=%u depth=%d color=%u focus_rects=%u rect=%u,%u,%u,%u focus=%u disposes=%u reply_zeros=%u\n", rc,
			s.l.main_result, appearance.new_windows, appearance.registers, appearance.backgrounds,
			appearance.window != NULL && appearance.seen_window == appearance.window, appearance.brush, appearance.update, appearance.a5_cleared,
			appearance.heights, appearance.in_colors, appearance.depth, appearance.color, appearance.focus_rects, appearance.rect[0], appearance.rect[1],
			appearance.rect[2], appearance.rect[3], appearance.focus, appearance.disposes, appearance.reply_zeros);
		if (write(fds[1], line, (size_t)k) < 0 || (s.msglen > 0 && write(fds[1], s.msg, s.msglen) < 0))
			_exit(99);
		_exit(0);
	}
	close(fds[1]);
	while ((n = read(fds[0], out + len, sizeof out - 1 - len)) > 0)
		len += (size_t)n;
	close(fds[0]);
	waitpid(pid, &status, 0);
	out[len] = 0;
	p = strstr(out, "DONE ");
	/* a run that ends the process before returning (ExitToShell's exit(0) in a nested call) writes no DONE line, so it cannot pass */
	CHECK("the run returned to its caller, which reports it", WIFEXITED(status) && WEXITSTATUS(status) == 0 && p != NULL);
	if (p)
		sscanf(p, "DONE status=%u main=%x windows=%u registers=%u backgrounds=%u same=%u brush=%d update=%u a5=%u heights=%u in_colors=%u depth=%d color=%u focus_rects=%u rect=%u,%u,%u,%u focus=%u disposes=%u reply_zeros=%u",
			&run_status, &main_, &windows, &registers, &backgrounds, &same_window, &brush, &update, &a5_cleared, &heights, &in_colors, &depth, &color,
			&focus_rects, &rect[0], &rect[1], &rect[2], &rect[3], &focus, &disposes, &reply_zeros);
	CHECK("the run's status is main's 0x7FFFF & 0xFF = 255", p != NULL && run_status == 255);
	CHECK("main returned 0x7FFFF: every check of the fixture's main passed", p != NULL && main_ == PASS_ALL);
	CHECK("and the run says so", strstr(out, "LaunchCFMApp: app: main returned 0x0007ffff\n") != NULL);
	CHECK("NewWindow, RegisterAppearanceClient and SetThemeWindowBackground were each called once", windows == 1 && registers == 1 && backgrounds == 1);
	CHECK("all five Appearance calls and the one Navigation call that reaches Darling were entered with A5 cleared, as the fixture's other imports are", a5_cleared == 6);
	CHECK("SetThemeWindowBackground got the window NewWindow made, brush 1 and update true", same_window == 1 && brush == 1 && update == 1);
	CHECK("GetThemeMenuBarHeight, IsThemeInColor and DrawThemeFocusRect were each called once", heights == 1 && in_colors == 1 && focus_rects == 1);
	CHECK("IsThemeInColor got depth 8 and a true Boolean, and its Boolean result reached the program", depth == 8 && color == 1);
	CHECK("DrawThemeFocusRect got the window's rectangle (100, 100, 300, 300) and a true Boolean",
		rect[0] == 100 && rect[1] == 100 && rect[2] == 300 && rect[3] == 300 && focus == 1);
	CHECK("Darling's NavDisposeReply was called once, with the reply of zeros main made (NavLibraryVersion and the default options need no Darling call)",
		disposes == 1 && reply_zeros == 1);
	if (failures)
		printf("  the child said: %s", out);
}

int main(int argc, char **argv)
{
	if (argc != 3) {
		fprintf(stderr, "usage: check_cfm68k_start GENERATED_DIR PREBUILT_DIR\n");
		return 2;
	}
	fixture_runs(argv[1], argv[2]);
	hand_coded(argv[1], argv[2]);
	quit_paths(argv[1], argv[2]);
	full_container(argv[1], argv[2]);
	printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
	return failures != 0;
}
