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
#include "classic_trapaddr.h"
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
	enum classic_trapaddr_result ta;  /* what the last _GetTrapAddress or _SetTrapAddress got */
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

/* ---- the native routines: what Launch68kApp's glue will be, for the traps the tests call ---- */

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
	if (st->kind == CLASSIC_STUB_OS && (!strcmp(st->name, "GetTrapAddress") || !strcmp(st->name, "SetTrapAddress"))) {
		/* D1's high word is whatever the caller had: the handler must read only the low word, the trap word */
		struct classic_trapaddr_regs r = { reg32(s, R_D(0)), reg32(s, R_D(1)), reg32(s, R_A(0)) };

		log_entry(s, st->name);
		s->ta = classic_trapaddr(&s->img, &r);
		if (s->ta != CLASSIC_TRAPADDR_OK)
			return 0;
		set32(s, R_D(0), r.d0);
		set32(s, R_A(0), r.a0);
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

/* The slot of a trap word in its table, as an address. */
static uint32_t slot(uint16_t word)
{
	return word & 0x0800 ? CLASSIC_TOOLBOX_TABLE + 4 * (word & 0x3FFu) : CLASSIC_OS_TABLE + 4 * (word & 0xFFu);
}

static uint32_t table_get(struct sc *s, uint16_t word) { return rd32(s, slot(word)); }
static void table_set(struct sc *s, uint16_t word, uint32_t routine) { wr32(s, slot(word), routine); }

static const struct classic_stub *stub_at(struct sc *s, uint32_t address)
{
	if (address < s->img.native_base || (address - s->img.native_base) % 2 || (address - s->img.native_base) / 2 >= s->img.nstubs)
		return NULL;
	return &s->img.stubs[(address - s->img.native_base) / 2];
}

/* A head patch that pops the Pascal arguments itself and returns: the native MoveTo never runs. */
static void toolbox_head_patch_pops(struct sc *s)
{
	table_set(s, MOVETO, PATCH(s));
	PUT(s, PATCH(s), 0x33EF, 4, HI(CELL(s, 2)), LO(CELL(s, 2)), 0x33EF, 6, HI(CELL(s, 3)), LO(CELL(s, 3)),  /* move.w 4(sp),v; 6(sp),h */
		0x205F, 0x584F, 0x4ED0);                                                                         /* move.l (sp)+,a0; addq #4,sp; jmp (a0) */
	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0x3F3C, 3, 0x3F3C, 4, MOVETO, RTS);
	run(s);
	CHECK("a Toolbox head patch pops its arguments and returns to the caller", returned(s) && s->nlog == 0);
	CHECK("the patch saw the arguments, last one on top", rd16(s, CELL(s, 2)) == 4 && rd16(s, CELL(s, 3)) == 3);
	CHECK("the patch's return left the stack as it was", regs_kept(s, SKIP_A(0)));
}

/* A head patch that looks at the arguments and jumps to the original entry, which is a native stub. */
static void toolbox_head_patch_chains(struct sc *s)
{
	uint32_t original = table_get(s, MOVETO);

	CHECK("MoveTo's entry is a native stub", stub_at(s, original) && stub_at(s, original)->kind == CLASSIC_STUB_TOOLBOX);
	table_set(s, MOVETO, PATCH(s));
	PUT(s, PATCH(s), 0x33EF, 4, HI(CELL(s, 2)), LO(CELL(s, 2)), 0x33EF, 6, HI(CELL(s, 3)), LO(CELL(s, 3)),
		0x2F3C, HI(original), LO(original), RTS);                                       /* move.l #original,-(sp); rts */
	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0x3F3C, 3, 0x3F3C, 4, MOVETO, RTS);
	run(s);
	CHECK("a Toolbox head patch chains to the native stub, which returns to the caller", returned(s) && s->nlog == 1
		&& !strcmp(s->log[0].name, "MoveTo") && s->log[0].ret == APP(s) + 10);
	CHECK("both the patch and the native routine saw the arguments", rd16(s, CELL(s, 2)) == 4 && rd16(s, CELL(s, 3)) == 3
		&& s->log[0].w[0] == 4 && s->log[0].w[1] == 3);
	CHECK("a patch that changes nothing leaves every register", regs_kept(s, 0));
}

/* ---- Operating System traps ---- */

#define GETPTRSIZE 0xA021
#define CCR_ALL 0x1F
#define CCR_X 0x10
#define CCR_N 0x08
#define CCR_Z 0x04

/* The condition codes IM-TM says come out of an OS trap: X as it was, N and Z from D0.W, V and C clear. */
static uint16_t ccr_after(uint32_t d0, uint16_t ccr_in)
{
	return (uint16_t)((ccr_in & CCR_X) | ((d0 & 0xFFFF) == 0 ? CCR_Z : 0) | (d0 & 0x8000 ? CCR_N : 0));
}

static int in_dispatcher(const struct sc *s, uint32_t address)
{
	return address >= s->img.support.address && address < s->img.support.address + CLASSIC_DISPATCH_SIZE;
}

/* The program that records what an OS trap left: the status register, A0, A1, A2, D0, D1 and D2, in cells 0 to 6.
   With `skipped` set, a MOVEQ #1,D0 follows the trap word, which a patch that moves the return address on never lets run. */
static void app_os(struct sc *s, uint16_t trap, int skipped)
{
	uint32_t at = APP(s) + (skipped ? 4 : 2);

	wr16(s, APP(s), trap);
	if (skipped)
		wr16(s, APP(s) + 2, 0x7001);
	PUT(s, at, 0x40F9, HI(CELL(s, 0)), LO(CELL(s, 0)), 0x23C8, HI(CELL(s, 1)), LO(CELL(s, 1)),
		0x23C9, HI(CELL(s, 2)), LO(CELL(s, 2)), 0x23CA, HI(CELL(s, 3)), LO(CELL(s, 3)), 0x23C0, HI(CELL(s, 4)), LO(CELL(s, 4)),
		0x23C1, HI(CELL(s, 5)), LO(CELL(s, 5)), 0x23C2, HI(CELL(s, 6)), LO(CELL(s, 6)), RTS);
}

/* What the dispatcher must give back after the native routine, which clobbered D1, D2, A0 and A1 and set D0. */
static int os_results(struct sc *s, uint16_t trap, uint16_t ccr_in)
{
	return rd32(s, CELL(s, 1)) == (trap & 0x100 ? 0xA0A0A0A0u : s->init_a[0]) && rd32(s, CELL(s, 2)) == s->init_a[1]
		&& rd32(s, CELL(s, 3)) == s->init_a[2] && rd32(s, CELL(s, 4)) == s->os_d0 && rd32(s, CELL(s, 5)) == s->init_d[1]
		&& rd32(s, CELL(s, 6)) == s->init_d[2] && rd16(s, CELL(s, 0)) == (0x2000 | ccr_after(s->os_d0, ccr_in));
}

static void os_native(struct sc *s)
{
	static const struct { uint16_t trap; uint32_t d0; } cases[] = {
		{ GETPTRSIZE, 0 }, { GETPTRSIZE, 0x00010000 }, { GETPTRSIZE, 0xFFFF0000u }, { 0xA121, 0x00008000 },
		{ 0xA621, 0x0000FFFE }, { GETPTRSIZE, 7 }, { 0xA121, 0xFFFF0007u },
	};
	static const uint16_t ccrs[] = { CCR_ALL, 0x0F };  /* X set, X clear */
	const unsigned n = sizeof cases / sizeof cases[0];
	unsigned i, bad_run = 0, bad_entry = 0, bad_after = 0, bad_regs = 0;

	for (i = 0; i < 2 * n; i++) {
		const uint16_t ccr = ccrs[i / n], trap = cases[i % n].trap;

		s->os_d0 = cases[i % n].d0;
		start(s, APP(s), ccr);
		app_os(s, trap, 0);
		run(s);
		bad_run += !(returned(s) && s->nlog == 1 && !strcmp(s->log[0].name, "GetPtrSize"));
		bad_entry += !(s->nlog == 1 && (s->log[0].d[1] & 0xFFFF) == trap && s->log[0].d[0] == s->init_d[0]
			&& s->log[0].a[0] == s->init_a[0] && s->log[0].a[1] == s->init_a[1] && in_dispatcher(s, s->log[0].ret));
		bad_after += !os_results(s, trap, ccr);
		bad_regs += !regs_kept(s, SKIP_D(0) | (trap & 0x100 ? SKIP_A(0) : 0));
	}
	CHECK("an OS trap reaches the native routine and returns", bad_run == 0);
	CHECK("the routine gets D0, A0 and A1 as the caller had them, D1 = the trap word with its flag bits, and RTS returns into the dispatcher", bad_entry == 0);
	CHECK("after it: D1, D2, A1, A2 restored; A0 restored unless bit 8; D0 as returned; condition codes from D0.W, X unchanged either way, V and C clear", bad_after == 0);
	CHECK("no other register changed, the stack is balanced", bad_regs == 0);
}

/* A head patch on an OS trap sees the registers the routine would, and chains by jumping to the original entry. */
static void os_head_patch(struct sc *s)
{
	uint32_t original = table_get(s, GETPTRSIZE);

	table_set(s, GETPTRSIZE, PATCH(s));
	PUT(s, PATCH(s), 0x23C0, HI(CELL(s, 8)), LO(CELL(s, 8)), 0x23C1, HI(CELL(s, 9)), LO(CELL(s, 9)),
		0x23C8, HI(CELL(s, 10)), LO(CELL(s, 10)), 0x23C9, HI(CELL(s, 11)), LO(CELL(s, 11)), 0x23D7, HI(CELL(s, 12)), LO(CELL(s, 12)),
		0x2F3C, HI(original), LO(original), RTS);  /* D0, D1, A0, A1 and the top of the stack; then move.l #original,-(sp); rts */
	s->os_d0 = 7;
	start(s, APP(s), CCR_ALL);
	app_os(s, 0xA621, 0);
	run(s);
	CHECK("an OS head patch is entered with D0, A0, A1 as the caller had them", rd32(s, CELL(s, 8)) == s->init_d[0]
		&& rd32(s, CELL(s, 10)) == s->init_a[0] && rd32(s, CELL(s, 11)) == s->init_a[1]);
	CHECK("an OS head patch gets the trap word, flag bits included, in D1", (rd32(s, CELL(s, 9)) & 0xFFFF) == 0xA621);
	CHECK("an OS head patch returns into the dispatcher, and so does the native routine it chains to", in_dispatcher(s, rd32(s, CELL(s, 12)))
		&& s->nlog == 1 && s->log[0].ret == rd32(s, CELL(s, 12)));
	CHECK("the chained trap finishes as an unpatched one", returned(s) && os_results(s, 0xA621, CCR_ALL) && regs_kept(s, SKIP_D(0)));
}

/* A tail patch calls the original and changes D0 afterwards: the condition codes come from the final D0.W. */
static void os_tail_patch(struct sc *s)
{
	uint32_t original = table_get(s, GETPTRSIZE);

	table_set(s, GETPTRSIZE, PATCH(s));
	PUT(s, PATCH(s), 0x4EB9, HI(original), LO(original), MOVEQ_D0_ZERO, RTS);  /* jsr original; moveq #0,d0; rts */
	s->os_d0 = 5;
	start(s, APP(s), CCR_ALL);
	app_os(s, GETPTRSIZE, 0);
	run(s);
	CHECK("an OS tail patch regains control after the native routine, inside the patch", returned(s) && s->nlog == 1
		&& s->log[0].ret >= PATCH(s) && s->log[0].ret < PATCH(s) + 16);
	CHECK("the condition codes come from D0.W as the patch left it", rd32(s, CELL(s, 4)) == 0 && rd16(s, CELL(s, 0)) == (0x2000 | ccr_after(0, CCR_ALL)));
	CHECK("and the registers are restored as for an unpatched trap", rd32(s, CELL(s, 5)) == s->init_d[1] && rd32(s, CELL(s, 1)) == s->init_a[0]);
}

/* An OS patch that executes a Toolbox trap itself: the dispatcher nests. */
static void os_nested(struct sc *s)
{
	uint32_t original = table_get(s, GETPTRSIZE);

	table_set(s, GETPTRSIZE, PATCH(s));
	PUT(s, PATCH(s), 0x3F3C, 7, 0x3F3C, 8, MOVETO, 0x2F3C, HI(original), LO(original), RTS);
	s->os_d0 = 0x8000;
	start(s, APP(s), CCR_ALL);
	app_os(s, GETPTRSIZE, 0);
	run(s);
	CHECK("a Toolbox trap inside an OS routine runs, then the OS routine", returned(s) && s->nlog == 2 && !strcmp(s->log[0].name, "MoveTo")
		&& s->log[0].w[0] == 8 && s->log[0].w[1] == 7 && !strcmp(s->log[1].name, "GetPtrSize"));
	CHECK("both traps finish as unpatched ones", os_results(s, GETPTRSIZE, CCR_ALL) && regs_kept(s, SKIP_D(0)));
}

/* A patch moves the caller's return address on, so that the instruction after the trap word is skipped. Whether A0 comes
   back from the routine is still decided by the trap word as the caller wrote it (bit 8 set here), not by what is before the
   moved return address. */
static void os_patch_moves_return(struct sc *s)
{
	uint32_t original = table_get(s, GETPTRSIZE);

	table_set(s, GETPTRSIZE, PATCH(s));
	PUT(s, PATCH(s), 0x54AF, 28, 0x2F3C, HI(original), LO(original), RTS);  /* addq.l #2,28(sp); push original; rts */
	s->os_d0 = 7;
	start(s, APP(s), CCR_ALL);
	app_os(s, 0xA121, 1);
	run(s);
	CHECK("an OS patch finds the caller's return address at 28(sp) (IM-TM Figure 8-8) and can move it", returned(s) && s->nlog == 1);
	CHECK("the skipped instruction did not run, and A0 is the routine's: bit 8 is read from the trap word as called",
		os_results(s, 0xA121, CCR_ALL) && regs_kept(s, SKIP_D(0) | SKIP_A(0)));
}

/* ---- auto-pop, reports and the application's own vector ---- */

#define MOVETO_AUTOPOP 0xAC93

/* A glue routine executes the trap, and the application JSRs to it with the arguments pushed: the glue's return address sits
   between the routine's return address and its arguments. With the auto-pop bit the dispatcher drops the trap's return
   address, so the routine pops the arguments from the right place and returns to the glue's caller (IM-TM "The Auto-Pop
   Bit"). The glue's own instructions after the trap never run. */
static void autopop(struct sc *s)
{
	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0x3F3C, 3, 0x3F3C, 4, 0x44FC, CCR_X_Z_C, 0x4EB9, HI(GLUE(s)), LO(GLUE(s)),  /* move #ccr,ccr; jsr glue */
		0x40F9, HI(CELL(s, 2)), LO(CELL(s, 2)), 0x33FC, 1, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);  /* move.w sr,cell 2; move.w #1,cell 0; rts */
	PUT(s, GLUE(s), MOVETO_AUTOPOP, 0x33FC, 0xBEEF, HI(CELL(s, 1)), LO(CELL(s, 1)), RTS);  /* the trap; move.w #$BEEF,cell 1; rts */
	run(s);
	CHECK("a trap with the auto-pop bit set pops the arguments from above the glue's return address", returned(s) && s->nlog == 1
		&& !strcmp(s->log[0].name, "MoveTo") && s->log[0].w[0] == 4 && s->log[0].w[1] == 3);
	CHECK("auto-pop: the routine returns to the glue's caller, and the glue's tail is skipped",
		s->log[0].ret == APP(s) + 18 && rd16(s, CELL(s, 0)) == 1 && rd16(s, CELL(s, 1)) == 0);
	CHECK("auto-pop: the status register, every register and the stack are as they were", rd16(s, CELL(s, 2)) == (0x2000 | CCR_X_Z_C)
		&& regs_kept(s, 0));
}

/* A trap Darling does not serve yet ends the run at a stub that names it, with the stack as the routine would find it. */
static void reporting(struct sc *s)
{
	const struct classic_stub *st, *unmapped = NULL;
	uint32_t sp, i;

	/* Whichever OS trap has no line in trap-status.tsv now: a trap named here would stop being one when it is mapped. */
	for (i = 0; i < s->img.nstubs && !unmapped; i++)
		if (s->img.stubs[i].kind == CLASSIC_STUB_OS && s->img.stubs[i].status == CLASSIC_STATUS_UNMAPPED)
			unmapped = &s->img.stubs[i];
	CHECK("trap-status.tsv leaves at least one OS trap unmapped, for the unmapped-trap check below", unmapped != NULL);
	if (!unmapped)
		return;

	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0xA913, RTS);  /* _NewWindow: todo */
	run(s);
	st = s->stopped ? &s->img.stubs[s->stopped] : NULL;
	sp = reg32(s, R_A(7));
	CHECK("a todo Toolbox trap ends the run at its stub", !returned(s) && st && st->kind == CLASSIC_STUB_TOOLBOX
		&& st->status == CLASSIC_STATUS_TODO && !strcmp(st->name, "NewWindow"));
	CHECK("the caller's return address is on the stack and no register changed", rd32(s, sp) == APP(s) + 2 && regs_kept(s, SKIP_A(7)));

	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), unmapped->word, RTS);
	run(s);
	st = s->stopped ? &s->img.stubs[s->stopped] : NULL;
	sp = reg32(s, R_A(7));
	CHECK("an unmapped OS trap ends the run at its stub", !returned(s) && st && st->kind == CLASSIC_STUB_OS
		&& st->status == CLASSIC_STATUS_UNMAPPED && st == unmapped);
	CHECK("its stack is IM-TM Figure 8-8: the dispatcher's return address, five registers, an unspecified long word (our SR) "
		"and the caller's return address at 28(sp)",
		in_dispatcher(s, rd32(s, sp)) && rd32(s, sp + 20) == s->init_a[0] && rd16(s, sp + 24) == 0x2000 + CCR_X_Z_C
		&& rd32(s, sp + 28) == APP(s) + 2);

	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0xAA5A, RTS);  /* absent from the reported System: shares _Unimplemented */
	run(s);
	st = s->stopped ? &s->img.stubs[s->stopped] : NULL;
	CHECK("an absent trap ends at _Unimplemented's stub", st && !strcmp(st->name, "Unimplemented"));
}

/* An application that rewrites vector 10 takes over A-line dispatch; its handler can still jump to the original. */
static void vector_takeover(struct sc *s)
{
	uint32_t original = rd32(s, 0x28);

	CHECK("vector 10 starts at the image's dispatcher", original == s->img.dispatcher);
	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0x21FC, HI(HANDLER(s)), LO(HANDLER(s)), 0x0028, MOVETO, RTS);  /* move.l #handler,(0x28).w; the trap; rts */
	PUT(s, HANDLER(s), 0x54AF, 2, 0x33FC, 0xC0DE, HI(CELL(s, 0)), LO(CELL(s, 0)), 0x4E73);  /* addq.l #2,2(sp); move.w #$C0DE,cell 0; rte */
	run(s);
	CHECK("the application's handler gets the A-line exception, not the dispatcher", returned(s) && s->nlog == 0
		&& rd16(s, CELL(s, 0)) == 0xC0DE && rd32(s, 0x28) == HANDLER(s) && regs_kept(s, 0));

	start(s, APP(s), CCR_X_Z_C);
	PUT(s, APP(s), 0x21FC, HI(HANDLER(s)), LO(HANDLER(s)), 0x0028, 0x3F3C, 3, 0x3F3C, 4, MOVETO, RTS);
	PUT(s, HANDLER(s), 0x33FC, 0xC0DE, HI(CELL(s, 0)), LO(CELL(s, 0)), 0x4EF9, HI(original), LO(original));  /* ...; jmp original */
	run(s);
	CHECK("a handler that jumps to the original dispatcher gets the trap served as before", returned(s) && s->nlog == 1
		&& rd16(s, CELL(s, 0)) == 0xC0DE && s->log[0].w[0] == 4 && s->log[0].w[1] == 3 && regs_kept(s, 0));
}

/* S = 0: the arguments are on the user stack and the frame on the supervisor stack, so the dispatcher ends with a report. */
static void user_mode(struct sc *s)
{
	const struct classic_stub *st;
	uint32_t sp;

	start(s, APP(s), CCR_X_Z_C);
	set32(s, R_A(7), SSP_TOP(s));
	set32(s, R_SSP, SSP_TOP(s));
	set32(s, R_USP, s->img.a7 - 4);
	PUT(s, APP(s), 0x46FC, 0, MOVETO, RTS);  /* move.w #0,sr; the trap */
	run(s);
	st = s->stopped ? &s->img.stubs[s->stopped] : NULL;
	sp = reg32(s, R_A(7));
	CHECK("a trap in user mode ends the run at vector 10's stub, which no native routine serves", s->nlog == 0 && st
		&& st->kind == CLASSIC_STUB_VECTOR && st->index == CLASSIC_LINE_A_VECTOR);
	CHECK("the supervisor stack holds the frame, the same 8 bytes for every model: SR with S clear, a word, the address of the trap",
		sp == SSP_TOP(s) - 8 && !(rd16(s, sp) & 0x2000) && rd32(s, sp + 4) == APP(s) + 4);
}

/* The dispatcher gives the status register back whole. The application runs with T set, an interrupt mask of 2 and some
   condition codes; the trace exception after the first instruction that follows the dispatcher's restore (vector 9, a
   handler that counts, records the stacked status register and pc and clears T) shows what was restored. Each of the three
   paths ends with its own restore, and none of them may restore only the condition codes. */
static void sr_restore(struct sc *s)
{
	const uint16_t sr = 0xA200 | CCR_X_Z_C;
	unsigned i;

	for (i = 0; i < 3; i++) {
		uint32_t pc;

		start(s, APP(s), 0);
		s->os_d0 = 5;
		wr32(s, 0x24, HANDLER(s));
		PUT(s, HANDLER(s), 0x33D7, HI(CELL(s, 5)), LO(CELL(s, 5)), 0x23EF, 2, HI(CELL(s, 7)), LO(CELL(s, 7)),  /* move.w (sp),c5; move.l 2(sp),c7 */
			0x0897, 7, 0x5279, HI(CELL(s, 6)), LO(CELL(s, 6)), 0x4E73);                                    /* bclr #7,(sp); addq.w #1,c6; rte */
		if (i == 0)
			PUT(s, APP(s), 0x3F3C, 3, 0x3F3C, 4, 0x46FC, sr, MOVETO, RTS);
		else if (i == 1)
			PUT(s, APP(s), 0x46FC, sr, GETPTRSIZE, RTS);
		else {
			PUT(s, APP(s), 0x3F3C, 3, 0x3F3C, 4, 0x4EB9, HI(GLUE(s)), LO(GLUE(s)), RTS);
			PUT(s, GLUE(s), 0x46FC, sr, MOVETO_AUTOPOP, RTS);
		}
		run(s);
		pc = rd32(s, CELL(s, 7));
		CHECK("the traced run (Toolbox, OS and auto-pop paths in turn) finishes with exactly one trace exception", returned(s) && rd16(s, CELL(s, 6)) == 1);
		CHECK("the one trace exception comes after the dispatcher's restore, not before the trap",
			pc >= s->img.support.address && pc < s->img.native_base + 2 * s->img.nstubs);
		CHECK("and shows T, S, the interrupt mask and the condition codes as the caller had them", rd16(s, CELL(s, 5)) == sr);
	}
}

/* ---- the Trap Manager's address calls (plan task L4b) ---- */

#define GETTRAP 0xA146      /* old style: bit 9 clear */
#define GETTRAP_OS 0xA346   /* GetOSTrapAddress: newOS = bit 9 */
#define GETTRAP_TOOL 0xA746 /* GetToolTrapAddress and NGetTrapAddress(.., ToolTrap): newTool = bits 10 and 9 */
#define SETTRAP 0xA047
#define SETTRAP_OS 0xA247
#define SETTRAP_TOOL 0xA647
#define UNIMPLEMENTED 0xA89F
#define ABSENT_TOOLBOX 0xAA5A   /* CFM's _CodeFragmentDispatch slot: marked absent in trap-status.tsv */
#define UNNAMED_TOOLBOX 0xA819  /* no generated name has Toolbox slot 0x19 */
#define UNNAMED_OS 0xA037       /* nor OS slot 0x37 */
#define NEWWINDOW 0xA913        /* todo */
#define NEWHANDLE 0xA122        /* darling */

static const char *stub_name(struct sc *s, uint32_t address)
{
	const struct classic_stub *st = stub_at(s, address);

	return st && st->name ? st->name : "";
}

static int stub_kind(struct sc *s, uint32_t address)
{
	const struct classic_stub *st = stub_at(s, address);

	return st ? st->kind : -1;
}

/* move.w #d0,d0; the trap; move.l a0,cell: _GetTrapAddress with a trap word in D0, the answer in a cell. */
static uint32_t emit_get(struct sc *s, uint32_t at, uint16_t d0, uint16_t trap, unsigned cell)
{
	PUT(s, at, 0x303C, d0, trap, 0x23C8, HI(CELL(s, cell)), LO(CELL(s, cell)));
	return at + 12;
}

/* lea address,a0; move.w #d0,d0; the trap: _SetTrapAddress. */
static uint32_t emit_set(struct sc *s, uint32_t at, uint32_t address, uint16_t d0, uint16_t trap)
{
	PUT(s, at, 0x41F9, HI(address), LO(address), 0x303C, d0, trap);
	return at + 12;
}

/* The availability check of IM-TM Listing 8-1: a routine is there when its address is not _Unimplemented's. */
static void get_availability(struct sc *s)
{
	uint32_t unimpl, a = APP(s);

	a = emit_get(s, a, UNIMPLEMENTED, GETTRAP_TOOL, 0);
	a = emit_get(s, a, ABSENT_TOOLBOX, GETTRAP_TOOL, 1);
	a = emit_get(s, a, UNNAMED_TOOLBOX, GETTRAP_TOOL, 2);
	a = emit_get(s, a, NEWWINDOW, GETTRAP_TOOL, 3);
	a = emit_get(s, a, MOVETO, GETTRAP_TOOL, 4);
	a = emit_get(s, a, UNNAMED_OS, GETTRAP_OS, 5);
	PUT(s, a, 0x303C, NEWHANDLE, GETTRAP_OS, 0x40F9, HI(CELL(s, 7)), LO(CELL(s, 7)), 0x23C8, HI(CELL(s, 6)), LO(CELL(s, 6)),
		0x23C0, HI(CELL(s, 8)), LO(CELL(s, 8)), RTS);  /* the last get, with SR and D0 recorded right after the trap */
	start(s, APP(s), CCR_ALL);
	run(s);
	unimpl = rd32(s, CELL(s, 0));
	CHECK("the address calls run and return to the caller, every register but D0 and A0 as it was", returned(s) && s->ta == CLASSIC_TRAPADDR_OK
		&& s->nlog == 7 && regs_kept(s, SKIP_D(0) | SKIP_A(0)));
	CHECK("NGetTrapAddress(_Unimplemented) is _Unimplemented's own stub", !strcmp(stub_name(s, unimpl), "Unimplemented"));
	CHECK("an absent Toolbox trap has _Unimplemented's address", rd32(s, CELL(s, 1)) == unimpl);
	CHECK("so has a Toolbox slot nothing names", rd32(s, CELL(s, 2)) == unimpl);
	CHECK("so has an OS slot nothing names, the check being the same for both tables", rd32(s, CELL(s, 5)) == unimpl);
	CHECK("a trap that exists but is not served yet differs from _Unimplemented's address", rd32(s, CELL(s, 3)) != unimpl
		&& !strcmp(stub_name(s, rd32(s, CELL(s, 3))), "NewWindow"));
	CHECK("a served Toolbox trap and a served OS trap are each their own stub", !strcmp(stub_name(s, rd32(s, CELL(s, 4))), "MoveTo")
		&& !strcmp(stub_name(s, rd32(s, CELL(s, 6))), "NewHandle"));
	CHECK("D0 is 0 on exit and the condition codes come from it: Z set, N and V and C clear, X kept", rd32(s, CELL(s, 8)) == 0
		&& rd16(s, CELL(s, 7)) == (0x2000 | ccr_after(0, CCR_ALL)));
}

/* GetOSTrapAddress and GetToolTrapAddress return the entry of their table, which is the native stub of the routine. */
static void get_returns_native_stub(struct sc *s)
{
	uint32_t a = APP(s);

	a = emit_get(s, a, GETPTRSIZE, GETTRAP_OS, 0);
	PUT(s, a, 0x303C, MOVETO, GETTRAP_TOOL, 0x40F9, HI(CELL(s, 3)), LO(CELL(s, 3)), 0x23C8, HI(CELL(s, 1)), LO(CELL(s, 1)),
		0x23C0, HI(CELL(s, 4)), LO(CELL(s, 4)), RTS);  /* the last get, with SR and D0 recorded right after the trap */
	start(s, APP(s), CCR_ALL);
	run(s);
	CHECK("GetOSTrapAddress returns the OS table's entry, the native stub of the routine", returned(s)
		&& rd32(s, CELL(s, 0)) == rd32(s, CLASSIC_OS_TABLE + 4 * 0x21) && stub_kind(s, rd32(s, CELL(s, 0))) == CLASSIC_STUB_OS
		&& !strcmp(stub_name(s, rd32(s, CELL(s, 0))), "GetPtrSize"));
	CHECK("GetToolTrapAddress returns the Toolbox table's entry, the native stub of the routine", rd32(s, CELL(s, 1)) == rd32(s, CLASSIC_TOOLBOX_TABLE + 4 * 0x93)
		&& stub_kind(s, rd32(s, CELL(s, 1))) == CLASSIC_STUB_TOOLBOX && !strcmp(stub_name(s, rd32(s, CELL(s, 1))), "MoveTo"));
	CHECK("the same OS trap number in the other table is a different stub", rd32(s, CLASSIC_TOOLBOX_TABLE + 4 * 0x21) != rd32(s, CELL(s, 0)));
	CHECK("D0 is 0 on exit and the condition codes come from it", rd32(s, CELL(s, 4)) == 0 && rd16(s, CELL(s, 3)) == (0x2000 | ccr_after(0, CCR_ALL)));
}

/* SetToolTrapAddress puts a patch in the Toolbox table; calling the trap reaches it, and it chains to the address that
   NGetTrapAddress returned before. */
static void set_reaches_patch(struct sc *s)
{
	uint32_t a = APP(s), os_before = table_get(s, 0xA093);

	PUT(s, PATCH(s), 0x33EF, 4, HI(CELL(s, 2)), LO(CELL(s, 2)), 0x33EF, 6, HI(CELL(s, 3)), LO(CELL(s, 3)),
		0x2F39, HI(CELL(s, 5)), LO(CELL(s, 5)), RTS);  /* record the arguments; move.l original,-(sp); rts */
	a = emit_get(s, a, MOVETO, GETTRAP_TOOL, 5);
	a = emit_set(s, a, PATCH(s), MOVETO, SETTRAP_TOOL);
	PUT(s, a, 0x3F3C, 3, 0x3F3C, 4, MOVETO);
	a = emit_get(s, a + 10, MOVETO, GETTRAP_TOOL, 6);
	PUT(s, a, RTS);
	start(s, APP(s), CCR_X_Z_C);
	run(s);
	CHECK("a Toolbox trap after SetToolTrapAddress runs the patch, which chains to the stub it replaced", returned(s) && s->nlog == 4
		&& !strcmp(s->log[2].name, "MoveTo") && rd16(s, CELL(s, 2)) == 4 && rd16(s, CELL(s, 3)) == 3 && s->log[2].w[0] == 4 && s->log[2].w[1] == 3);
	CHECK("the table holds the patch, and a later get returns it", table_get(s, MOVETO) == PATCH(s) && rd32(s, CELL(s, 6)) == PATCH(s)
		&& !strcmp(stub_name(s, rd32(s, CELL(s, 5))), "MoveTo"));
	CHECK("the OS table's slot of the same number is untouched", table_get(s, 0xA093) == os_before);
	CHECK("every register is as it was", regs_kept(s, SKIP_D(0) | SKIP_A(0)));
}

/* A trap that does not exist on the reported System can be given a routine, and then the availability check says it exists. */
static void set_patches_an_absent_trap(struct sc *s)
{
	uint32_t a = APP(s);

	PUT(s, PATCH(s), 0x33EF, 4, HI(CELL(s, 2)), LO(CELL(s, 2)), 0x33EF, 6, HI(CELL(s, 3)), LO(CELL(s, 3)),
		0x205F, 0x584F, 0x4ED0);  /* record the arguments, pop them and return */
	a = emit_set(s, a, PATCH(s), ABSENT_TOOLBOX, SETTRAP_TOOL);
	PUT(s, a, 0x3F3C, 3, 0x3F3C, 4, ABSENT_TOOLBOX);
	a = emit_get(s, a + 10, ABSENT_TOOLBOX, GETTRAP_TOOL, 5);
	a = emit_get(s, a, UNIMPLEMENTED, GETTRAP_TOOL, 6);
	PUT(s, a, RTS);
	start(s, APP(s), CCR_X_Z_C);
	run(s);
	CHECK("a trap that was absent reaches the routine installed for it", returned(s) && s->nlog == 3 && rd16(s, CELL(s, 2)) == 4 && rd16(s, CELL(s, 3)) == 3);
	CHECK("and is no longer _Unimplemented's address", rd32(s, CELL(s, 5)) == PATCH(s) && rd32(s, CELL(s, 6)) != PATCH(s));
}

/* SetOSTrapAddress patches the OS table: the trap reaches the patch with the registers an OS routine gets, and the
   Toolbox slot of the same number is untouched. */
static void set_os_patch(struct sc *s)
{
	uint32_t a = APP(s), tool_before = table_get(s, 0xA821);

	PUT(s, PATCH(s), 0x33FC, 0xBEEF, HI(CELL(s, 9)), LO(CELL(s, 9)), 0x23C1, HI(CELL(s, 8)), LO(CELL(s, 8)),
		0x2F39, HI(CELL(s, 10)), LO(CELL(s, 10)), RTS);  /* mark it, record D1; move.l original,-(sp); rts */
	a = emit_get(s, a, GETPTRSIZE, GETTRAP_OS, 10);
	a = emit_set(s, a, PATCH(s), GETPTRSIZE, SETTRAP_OS);
	PUT(s, a, GETPTRSIZE, RTS);
	s->os_d0 = 6;
	start(s, APP(s), CCR_ALL);
	run(s);
	CHECK("an OS trap after SetOSTrapAddress runs the patch, then the routine it replaced", returned(s) && rd16(s, CELL(s, 9)) == 0xBEEF
		&& !strcmp(s->log[s->nlog - 1].name, "GetPtrSize") && (rd32(s, CELL(s, 8)) & 0xFFFF) == GETPTRSIZE);
	CHECK("the OS table holds the patch and the Toolbox slot of the same number is untouched", table_get(s, GETPTRSIZE) == PATCH(s)
		&& table_get(s, 0xA821) == tool_before);
}

/* ---- which table, which entry, and what the bits of D0 and of the trap word decide ---- */

/* The two OS slots the calls under test are dispatched through: they keep their routines. */
#define OWN_SLOT(i) ((i) == 0x46 || (i) == 0x47)

/* Tags every other entry so that each table and slot reads back as its own: OS entries 0x1000nnnn, Toolbox 0x2000nnnn. */
static void tag_tables(struct sc *s)
{
	uint32_t i;

	for (i = 0; i < CLASSIC_OS_SLOTS; i++)
		if (!OWN_SLOT(i))
			wr32(s, CLASSIC_OS_TABLE + 4 * i, 0x10000000u | i);
	for (i = 0; i < CLASSIC_TOOLBOX_SLOTS; i++)
		wr32(s, CLASSIC_TOOLBOX_TABLE + 4 * i, 0x20000000u | i);
}

/* The address of the table entry a tag stands for. */
static uint32_t tag_address(uint32_t tag)
{
	return (tag >> 28) == 1 ? CLASSIC_OS_TABLE + 4 * (tag & 0xFFFF) : CLASSIC_TOOLBOX_TABLE + 4 * (tag & 0xFFFF);
}

/* How many table entries differ from the tags, and the tag of the first one that does. */
static unsigned changed(struct sc *s, uint32_t *first)
{
	uint32_t i, tag;
	unsigned n = 0;

	for (i = 0; i < CLASSIC_OS_SLOTS + CLASSIC_TOOLBOX_SLOTS; i++) {
		tag = i < CLASSIC_OS_SLOTS ? 0x10000000u | i : 0x20000000u | (i - CLASSIC_OS_SLOTS);
		if (i < CLASSIC_OS_SLOTS && OWN_SLOT(i))
			continue;
		if (rd32(s, tag_address(tag)) != tag && !n++)
			*first = tag;
	}
	return n;
}

#define TOOL(n) (0x20000000u | (n))
#define OSE(n) (0x10000000u | (n))

/* One call: the trap word `get` with D0 = d0 must return `expect`; the trap word that sets, with the same D0, must change that entry only. */
static const struct { uint16_t get, set; uint32_t d0, expect; const char *what; } slots_cases[] = {
	/* old style, bit 9 clear: $00-$4F, $54 and $57 are OS, everything else Toolbox (IM-TM p. 8-33) */
	{ GETTRAP, SETTRAP, 0x00, OSE(0x00), "old: number 0 is OS" },
	{ GETTRAP, SETTRAP, 0x21, OSE(0x21), "old: GetPtrSize's number is OS" },
	{ GETTRAP, SETTRAP, 0x4F, OSE(0x4F), "old: $4F is the last of the OS range" },
	{ GETTRAP, SETTRAP, 0x50, TOOL(0x50), "old: $50 is Toolbox" },
	{ GETTRAP, SETTRAP, 0x53, TOOL(0x53), "old: $53 is Toolbox" },
	{ GETTRAP, SETTRAP, 0x54, OSE(0x54), "old: $54 is OS" },
	{ GETTRAP, SETTRAP, 0x55, TOOL(0x55), "old: $55 is Toolbox" },
	{ GETTRAP, SETTRAP, 0x56, TOOL(0x56), "old: $56 is Toolbox" },
	{ GETTRAP, SETTRAP, 0x57, OSE(0x57), "old: $57 is OS" },
	{ GETTRAP, SETTRAP, 0x58, TOOL(0x58), "old: $58 is Toolbox" },
	{ GETTRAP, SETTRAP, 0x93, TOOL(0x93), "old: MoveTo's number is Toolbox" },
	{ GETTRAP, SETTRAP, 0x1FF, TOOL(0x1FF), "old: the top of the combined table" },
	{ GETTRAP, SETTRAP, 0xA021, OSE(0x21), "old: a trap word is cut to 9 bits (OS)" },
	{ GETTRAP, SETTRAP, 0xA893, TOOL(0x93), "old: a Toolbox trap word is cut to 9 bits" },
	{ GETTRAP, SETTRAP, 0xFFFF0021u, OSE(0x21), "old: the high word of D0 is ignored" },
	{ GETTRAP, SETTRAP, 0x0293, TOOL(0x93), "old: a Toolbox number over 9 bits aliases (GUESS C20)" },
	/* new style, newOS: bits 0-7 of an OS table, whatever the number */
	{ GETTRAP_OS, SETTRAP_OS, 0x21, OSE(0x21), "newOS: number 0x21" },
	{ GETTRAP_OS, SETTRAP_OS, 0x93, OSE(0x93), "newOS: a number above $4F is still OS" },
	{ GETTRAP_OS, SETTRAP_OS, 0xA021, OSE(0x21), "newOS: an OS trap word is cut to 8 bits" },
	{ GETTRAP_OS, SETTRAP_OS, 0xA921, OSE(0x21), "newOS: so is a Toolbox word" },
	{ GETTRAP_OS, SETTRAP_OS, 0x0321, OSE(0x21), "newOS: bits 8 and 9 are cut" },
	{ GETTRAP_OS, SETTRAP_OS, 0xFFFF00FFu, OSE(0xFF), "newOS: the last entry, the high word ignored" },
	/* new style, newTool: bits 0-9 of the Toolbox table */
	{ GETTRAP_TOOL, SETTRAP_TOOL, 0x21, TOOL(0x21), "newTool: number 0x21" },
	{ GETTRAP_TOOL, SETTRAP_TOOL, 0xA893, TOOL(0x93), "newTool: a Toolbox trap word is cut to 10 bits" },
	{ GETTRAP_TOOL, SETTRAP_TOOL, 0xAA5A, TOOL(0x25A), "newTool: bit 9 is a number bit here" },
	{ GETTRAP_TOOL, SETTRAP_TOOL, 0x0693, TOOL(0x293), "newTool: bit 10 is cut" },
	{ GETTRAP_TOOL, SETTRAP_TOOL, 0xA021, TOOL(0x21), "newTool: an OS trap word picks the Toolbox slot of its number" },
	{ GETTRAP_TOOL, SETTRAP_TOOL, 0xFFFFFFFFu, TOOL(0x3FF), "newTool: the last entry" },
};

static void run_one(struct sc *s, uint16_t trap, uint32_t d0, uint32_t a0)
{
	PUT(s, APP(s), trap, 0x23C8, HI(CELL(s, 0)), LO(CELL(s, 0)), RTS);
	start(s, APP(s), CCR_ALL);
	set32(s, R_D(0), d0);
	set32(s, R_A(0), a0);
	run(s);
}

static void slots_and_masks(struct sc *s)
{
	unsigned i;
	char what[160];

	for (i = 0; i < sizeof slots_cases / sizeof slots_cases[0]; i++) {
		uint32_t first = 0, a0 = 0x30000000u + i;

		tag_tables(s);
		run_one(s, slots_cases[i].get, slots_cases[i].d0, 0xDEADBEEFu);
		snprintf(what, sizeof what, "get, %s", slots_cases[i].what);
		CHECK(what, returned(s) && s->ta == CLASSIC_TRAPADDR_OK && rd32(s, CELL(s, 0)) == slots_cases[i].expect && changed(s, &first) == 0);
		run_one(s, slots_cases[i].set, slots_cases[i].d0, a0);
		snprintf(what, sizeof what, "set, %s", slots_cases[i].what);
		CHECK(what, returned(s) && s->ta == CLASSIC_TRAPADDR_OK && changed(s, &first) == 1 && first == slots_cases[i].expect
			&& rd32(s, tag_address(first)) == a0);
	}
}

/* Bit 10 without bit 9 has no table: nothing changes and the run ends at the trap's stub, whose name and trap word are what
   Launch68kApp reports. */
static void bad_variant(struct sc *s)
{
	static const struct { uint16_t word; const char *stub; } cases[] = { { 0xA546, "GetTrapAddress" }, { 0xA447, "SetTrapAddress" } };
	unsigned i;

	for (i = 0; i < 2; i++) {
		uint32_t first;
		const struct classic_stub *st;

		tag_tables(s);
		run_one(s, cases[i].word, 0x21, 0x40000000u);
		st = s->stopped ? &s->img.stubs[s->stopped] : NULL;
		CHECK("bit 10 without bit 9 is refused: the run ends at the trap's stub", !returned(s) && s->ta == CLASSIC_TRAPADDR_BAD_VARIANT
			&& st && st->kind == CLASSIC_STUB_OS && !strcmp(st->name, cases[i].stub));
		CHECK("and the trap word is in D1 for the report, with nothing changed", (reg32(s, R_D(1)) & 0xFFFF) == cases[i].word && changed(s, &first) == 0);
	}
}

/* A trap word that is not one of the six reaches the handler when the application points another slot at its stub: refused
   with nothing changed, and the run ends at the stub. Once through the OS table and once through the Toolbox table. */
static void not_mine(struct sc *s)
{
	static const struct { uint16_t word; } cases[] = { { 0xA021 }, { 0xA893 } };
	uint32_t get_stub = table_get(s, GETTRAP);
	unsigned i;

	for (i = 0; i < 2; i++) {
		uint32_t first;
		const struct classic_stub *st;

		tag_tables(s);
		table_set(s, cases[i].word, get_stub);
		PUT(s, APP(s), cases[i].word, RTS);
		start(s, APP(s), CCR_ALL);
		set32(s, R_A(0), 0x40000000u);
		run(s);
		st = s->stopped ? &s->img.stubs[s->stopped] : NULL;
		CHECK("a trap word that is not a trap-address call is refused and ends the run at the stub", !returned(s) && s->ta == CLASSIC_TRAPADDR_NOT_MINE
			&& st && !strcmp(st->name, "GetTrapAddress"));
		CHECK("and nothing in either table changed, but the entry the application redirected", changed(s, &first) == 1 && first == (cases[i].word & 0x0800 ? 0x20000093u : 0x10000021u));
	}
}

static void (*const scenarios[])(struct sc *) = {
	toolbox_native, toolbox_head_patch_pops, toolbox_head_patch_chains, os_native, os_head_patch, os_tail_patch, os_nested, os_patch_moves_return,
	autopop, sr_restore, reporting, vector_takeover, user_mode,
	get_availability, get_returns_native_stub, set_reaches_patch, set_patches_an_absent_trap, set_os_patch, slots_and_masks, bad_variant, not_mine,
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
