/* SPDX-License-Identifier: GPL-3.0-only */
/* The 68k trap dispatcher (classic_dispatch.s) on the real engine: an image built by the image builder, hand-encoded 68k
   programs, 68k patches in the trap tables, and native routines served from this file the way Launch68kApp will serve
   them. Run for a 68000 (6-byte exception frame), a 68010 and a 68030 (8-byte frames). The guest's addresses are the
   host's: every region is mmap'ed below 16 MiB, where all three models reach.

   Inside Macintosh: Operating System Utilities, Trap Manager, is the specification: the OS trap's register rules, D1, the
   condition codes from D0.W; the Toolbox trap's stack; the auto-pop bit. */
#define _GNU_SOURCE
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>

#include "classic_internal.h"
#include "classic_test.h"
#include "emu_m68k.h"

/* ---- the host: real memory at guest = host addresses ---- */

struct rhost {
	uint32_t next;
	struct { void *p; size_t n; } maps[16];
	unsigned nmaps;
};

static int real_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	struct rhost *h = ctx;
	size_t page = (size_t)sysconf(_SC_PAGESIZE), n = (length + page - 1) / page * page;

	for (; h->next + n <= 0x00F00000u && h->nmaps < sizeof h->maps / sizeof h->maps[0]; h->next += (uint32_t)page) {
		void *p = mmap((void *)(uintptr_t)h->next, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);

		if (p == (void *)(uintptr_t)h->next) {
			h->maps[h->nmaps].p = p;
			h->maps[h->nmaps++].n = n;
			*host = p;
			*address = h->next;
			h->next += (uint32_t)n;
			return 1;
		}
		if (p != MAP_FAILED)
			munmap(p, n);
	}
	return 0;
}

static void real_warn(void *ctx, const char *message)
{
	(void)ctx;
	printf("warning from the builder: %s\n", message);
	failures++;
}

/* ---- one scenario: a fresh image, engine and work region ---- */

#define MAX_LOG 8
struct nat {  /* a native routine as it was entered */
	const char *name;
	uint32_t d[3], a[3], ret, sp;
	uint16_t w[2];  /* the two words above the return address */
};

struct sc {
	struct rhost host;
	struct classic_image img;
	m68k_ctx *ctx;
	enum classic_model model;
	uint8_t *work;
	uint32_t w;
	struct nat log[MAX_LOG];
	unsigned nlog;
	uint32_t os_d0;       /* what the native OS routine returns in D0 */
	uint32_t stopped;     /* the stub a run ended at without a native routine for it */
	uint32_t event;
	uint32_t init_d[8], init_a[8];
};

#define WORK_SIZE 0x10000u
#define REGS(s) ((s)->w)
#define CELL(s, i) ((s)->w + 0x100 + 4 * (i))
#define APP(s) ((s)->w + 0x1000)
#define PATCH(s) ((s)->w + 0x1200)
#define GLUE(s) ((s)->w + 0x1400)
#define HANDLER(s) ((s)->w + 0x1600)
#define SSP_TOP(s) ((s)->w + 0x9000)

static uint8_t *at(struct sc *s, uint32_t a, uint32_t n)
{
	if (a >= s->w && n <= WORK_SIZE && a - s->w <= WORK_SIZE - n)
		return s->work + (a - s->w);
	uint8_t *p = classic_image_at(&s->img, a, n);

	if (!p) {
		printf("FAIL: test bug, 0x%08x is not guest memory\n", a);
		exit(2);
	}
	return p;
}
static uint16_t rd16(struct sc *s, uint32_t a) { return classic_get16(at(s, a, 2)); }
static uint32_t rd32(struct sc *s, uint32_t a) { return classic_get32(at(s, a, 4)); }
static void wr16(struct sc *s, uint32_t a, uint16_t v) { classic_put16(at(s, a, 2), v); }
static void wr32(struct sc *s, uint32_t a, uint32_t v) { classic_put32(at(s, a, 4), v); }
#define HI(a) ((uint16_t)((a) >> 16))
#define LO(a) ((uint16_t)(a))
#define PUT(s, where, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; \
	for (unsigned i_ = 0; i_ < sizeof w_ / 2; i_++) wr16(s, (where) + 2 * i_, w_[i_]); } while (0)

/* the registers block of m68k_run */
#define R_D(n) (4 * (n))
#define R_A(n) (32 + 4 * (n))
#define R_PC 64
#define R_SR 68
#define R_USP 72
#define R_SSP 76
static uint32_t reg32(struct sc *s, uint32_t off) { return rd32(s, REGS(s) + off); }
static void set32(struct sc *s, uint32_t off, uint32_t v) { wr32(s, REGS(s) + off, v); }

static uint32_t engine_model(enum classic_model m)
{
	return m == CLASSIC_MODEL_68000 ? M68K_MODEL_68000 : m == CLASSIC_MODEL_68010 ? M68K_MODEL_68010 : M68K_MODEL_68030;
}

static void teardown(struct sc *s)
{
	unsigned i;

	if (s->ctx)
		m68k_destroy(s->ctx);
	classic_image_free(&s->img);
	for (i = 0; i < s->host.nmaps; i++)
		munmap(s->host.maps[i].p, s->host.maps[i].n);
	memset(s, 0, sizeof *s);
}

/* The image of the fixture application for `model`, the engine over it and a zeroed work region; false if that failed. */
static int setup(struct sc *s, enum classic_model model)
{
	static struct fx x;
	struct classic_host h = { &s->host, real_map, real_warn };
	struct classic_error err;
	uint32_t w;

	memset(s, 0, sizeof *s);
	s->host.next = 0x00800000u;
	s->model = model;
	fx_init(&x);
	x.opt.model = model;
	x.opt.stack_size = 64 * KB;
	if (classic_build_image(&h, &x.opt, &s->img, &err) != CLASSIC_OK) {
		printf("FAIL: build for %d: %s\n", (int)model, err.message);
		failures++;
		return 0;
	}
	if (!real_map(&s->host, WORK_SIZE, &s->work, &w)) {
		printf("FAIL: no memory for the work region\n");
		failures++;
		return 0;
	}
	s->w = w;
	s->ctx = m68k_create(engine_model(model), s->img.lowmem.address, s->img.native_base, s->img.nstubs);
	CHECK("the engine is created over the image", s->ctx != NULL);
	return s->ctx != NULL;
}

/* Registers for a run: supervisor mode, the condition codes `ccr`, a distinct value in every data and address register but
   A7, which is the top of the application's stack under a return address that ends the run. */
static void start(struct sc *s, uint32_t pc, uint16_t ccr)
{
	unsigned i;
	uint32_t sp = s->img.a7 - 4;

	memset(at(s, REGS(s), sizeof(struct m68k_regs)), 0, sizeof(struct m68k_regs));
	wr32(s, sp, classic_stub_address(&s->img, 0));
	for (i = 0; i < 8; i++) {
		s->init_d[i] = 0x01010101u * (i + 1);
		s->init_a[i] = i == 7 ? sp : 0xA0000000u + 0x01010101u * i;
		set32(s, R_D(i), s->init_d[i]);
		set32(s, R_A(i), s->init_a[i]);
	}
	set32(s, R_PC, pc);
	wr16(s, REGS(s) + R_SR, (uint16_t)(0x2000 | ccr));
	set32(s, R_SSP, sp);
	memset(at(s, CELL(s, 0), 4 * 32), 0, 4 * 32);
	s->nlog = 0;
}

/* ---- the native routines: what Launch68kApp's glue will be, for the three traps the tests call ---- */

static void log_entry(struct sc *s, const char *name)
{
	struct nat *n = &s->log[s->nlog < MAX_LOG ? s->nlog++ : MAX_LOG - 1];
	uint32_t sp = reg32(s, R_A(7));
	unsigned i;

	n->name = name;
	for (i = 0; i < 3; i++) {
		n->d[i] = reg32(s, R_D(i));
		n->a[i] = reg32(s, R_A(i));
	}
	n->sp = sp;
	n->ret = rd32(s, sp);
	n->w[0] = rd16(s, sp + 4);
	n->w[1] = rd16(s, sp + 6);
}

/* Serves the native stub n if this file has a routine for its name; false if it is one of the reporting stubs. */
static int serve(struct sc *s, uint32_t n)
{
	const struct classic_stub *st = &s->img.stubs[n];
	uint32_t sp = reg32(s, R_A(7));

	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "MoveTo")) {  /* PROCEDURE MoveTo(h, v: INTEGER) */
		log_entry(s, "MoveTo");
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 8);  /* the return address and the two arguments */
		return 1;
	}
	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "Random")) {  /* FUNCTION Random: INTEGER */
		log_entry(s, "Random");
		wr16(s, sp + 4, 0x1234);
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 4);
		return 1;
	}
	if (st->kind == CLASSIC_STUB_OS && !strcmp(st->name, "GetPtrSize")) {  /* register-based: A0 the pointer, D0 the size */
		log_entry(s, "GetPtrSize");
		set32(s, R_D(0), s->os_d0);
		set32(s, R_D(1), 0xD1D1D1D1u);  /* clobbers what the dispatcher must restore */
		set32(s, R_D(2), 0xD2D2D2D2u);
		set32(s, R_A(0), 0xA0A0A0A0u);
		set32(s, R_A(1), 0xA1A1A1A1u);
		set32(s, R_PC, rd32(s, sp));
		set32(s, R_A(7), sp + 4);
		return 1;
	}
	return 0;
}

/* Runs until the application returns to stub 0 or reaches a stub nobody serves; s->event and s->stopped say which. */
static void run(struct sc *s)
{
	for (;;) {
		s->event = m68k_run(s->ctx, REGS(s), 100000);
		if (M68K_EVENT_KIND(s->event) == M68K_EVENT_NATIVE && serve(s, M68K_EVENT_ARG(s->event)))
			continue;
		s->stopped = M68K_EVENT_KIND(s->event) == M68K_EVENT_NATIVE ? M68K_EVENT_ARG(s->event) : 0;
		return;
	}
}

static int returned(const struct sc *s) { return s->event == M68K_EVENT(M68K_EVENT_RETURN, 0); }

/* every register as start() set it, the stack balanced */
static int regs_kept(struct sc *s, unsigned skip_mask)
{
	unsigned i;

	for (i = 0; i < 8; i++) {
		if (!(skip_mask & 1u << i) && reg32(s, R_D(i)) != s->init_d[i])
			return 0;
		if (!(skip_mask & 1u << (8 + i)) && reg32(s, R_A(i)) != (i == 7 ? s->img.a7 : s->init_a[i]))
			return 0;
	}
	return 1;
}
#define SKIP_D(n) (1u << (n))
#define SKIP_A(n) (1u << (8 + (n)))

#define MOVEQ_D0_ZERO 0x7000
#define RTS 0x4E75

/* ---- Toolbox traps ---- */

#define MOVETO 0xA893
#define RANDOM 0xA861
#define CCR_X_Z_C 0x15

/* MoveTo(3, 4) and Random through the native routines: the arguments, the result, every register and the condition codes,
   which the dispatcher restores (IM-TM discards them; we restore them, see classic_dispatch.s). */
static void toolbox_native_ccr(struct sc *s, uint16_t ccr)
{
	start(s, APP(s), ccr);
	PUT(s, APP(s), 0x3F3C, 3, 0x3F3C, 4, 0x44FC, ccr, MOVETO, 0x40F9, HI(CELL(s, 0)), LO(CELL(s, 0)),  /* move #ccr,ccr; the trap */
		0x554F, RANDOM, 0x33DF, HI(CELL(s, 1)), LO(CELL(s, 1)), RTS);
	run(s);
	CHECK("a Toolbox trap to a native routine: the run ends where the application returned", returned(s));
	CHECK("Toolbox: MoveTo then Random were served", s->nlog == 2 && !strcmp(s->log[0].name, "MoveTo") && !strcmp(s->log[1].name, "Random"));
	CHECK("Toolbox: the return address is the instruction after the trap word", s->log[0].ret == APP(s) + 14);
	CHECK("Toolbox: the arguments are on the stack, last one on top", s->log[0].w[0] == 4 && s->log[0].w[1] == 3);
	CHECK("Toolbox: every register is as the caller had it at the routine", s->log[0].d[0] == s->init_d[0] && s->log[0].d[1] == s->init_d[1]
		&& s->log[0].d[2] == s->init_d[2] && s->log[0].a[0] == s->init_a[0] && s->log[0].a[1] == s->init_a[1] && s->log[0].a[2] == s->init_a[2]);
	CHECK("Toolbox: the status register is as the caller had it", rd16(s, CELL(s, 0)) == (0x2000 | ccr));
	CHECK("Toolbox: the function result is on the stack where the caller left room", rd16(s, CELL(s, 1)) == 0x1234);
	CHECK("Toolbox: no register changed and the stack is balanced", regs_kept(s, 0));
}

static void toolbox_native(struct sc *s)
{
	toolbox_native_ccr(s, CCR_X_Z_C);
	toolbox_native_ccr(s, 0x0A);  /* X clear, N and V set */
}

static void (*const scenarios[])(struct sc *) = {
	toolbox_native,
};

int main(void)
{
	static const enum classic_model models[] = { CLASSIC_MODEL_68000, CLASSIC_MODEL_68010, CLASSIC_MODEL_68030 };
	static struct sc s;
	unsigned m, i;
	int before = 0;

	setvbuf(stdout, NULL, _IONBF, 0);

	for (m = 0; m < sizeof models / sizeof models[0]; m++)
		for (i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
			if (!setup(&s, models[m]))
				return 1;
			scenarios[i](&s);
			if (failures != before)
				printf("  (CPU model %d, scenario %u)\n", (int)models[m], i);
			before = failures;
			teardown(&s);
		}
	if (failures)
		printf("%d of %d checks failed\n", failures, checks);
	return failures != 0;
}
