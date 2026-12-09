/* SPDX-License-Identifier: GPL-3.0-only */
/* What the tests that run an image of the classic image builder on the 68k engine share (check_dispatch.c,
   check_segload.c): real guest memory, one scenario's image, engine and work region, the register block and the guest-memory
   accessors. Every region is mmap'ed below 16 MiB, where all the CPU models reach, at the guest address that is its host
   address. A test's own scenario struct starts with `struct eng e;`, so a pointer to it converts to `struct eng *` (C11
   6.7.2.1p15), which the helpers here take through the macros; its fields are reached as s->e.img, s->e.ctx and so on. */
#ifndef CLASSIC_ENGINE_TEST_H
#define CLASSIC_ENGINE_TEST_H

#include <sys/mman.h>
#include <unistd.h>

#include "classic_test.h"
#include "emu_m68k.h"
#include "classic_trace.h"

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

/* One scenario: a fresh image, engine and work region. */
struct eng {
	struct rhost host;
	struct classic_image img;
	m68k_ctx *ctx;
	enum classic_model model;
	uint8_t *work;
	uint32_t w;
	uint32_t event;       /* what the last run ended with */
	uint32_t stopped;     /* the native stub it ended at, 0 if none */
	uint32_t init_d[8], init_a[8];
};

#define WORK_SIZE 0x10000u
#define REGS(s) (((struct eng *)(s))->w)
#define CELL(s, i) (REGS(s) + 0x100 + 4 * (i))
#define HI(a) ((uint16_t)((a) >> 16))
#define LO(a) ((uint16_t)(a))

/* the registers block of m68k_run */
#define R_D(n) (4 * (n))
#define R_A(n) (32 + 4 * (n))
#define R_PC 64
#define R_SR 68
#define R_USP 72
#define R_SSP 76

/* The host pointer of [address, address + length) of any region the scenario mapped, or of the low-memory block; NULL if none. */
static uint8_t *eng_at(struct eng *e, uint32_t address, uint32_t length)
{
	unsigned i;

	if (address < CLASSIC_LOWMEM_SIZE)
		return classic_image_at(&e->img, address, length);
	for (i = 0; i < e->host.nmaps; i++) {
		uint32_t base = (uint32_t)(uintptr_t)e->host.maps[i].p;

		if (address >= base && length <= e->host.maps[i].n && address - base <= e->host.maps[i].n - length)
			return (uint8_t *)(uintptr_t)address;
	}
	return NULL;
}

/* The same, for the scenario's own reads and writes: an address that is not guest memory is a bug of the test. */
static uint8_t *eng_must_at(struct eng *e, uint32_t address, uint32_t length)
{
	uint8_t *p = eng_at(e, address, length);

	if (!p) {
		printf("FAIL: test bug, 0x%08x is not guest memory\n", address);
		exit(2);
	}
	return p;
}

static inline uint16_t eng_rd16(struct eng *e, uint32_t a) { return classic_get16(eng_must_at(e, a, 2)); }
static inline uint32_t eng_rd32(struct eng *e, uint32_t a) { return classic_get32(eng_must_at(e, a, 4)); }
static inline void eng_wr16(struct eng *e, uint32_t a, uint16_t v) { classic_put16(eng_must_at(e, a, 2), v); }
static inline void eng_wr32(struct eng *e, uint32_t a, uint32_t v) { classic_put32(eng_must_at(e, a, 4), v); }
#define at(s, a, n) eng_must_at((struct eng *)(s), a, n)
#define rd16(s, a) eng_rd16((struct eng *)(s), a)
#define rd32(s, a) eng_rd32((struct eng *)(s), a)
#define wr16(s, a, v) eng_wr16((struct eng *)(s), a, v)
#define wr32(s, a, v) eng_wr32((struct eng *)(s), a, v)
#define PUT(s, where, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; \
	for (unsigned i_ = 0; i_ < sizeof w_ / 2; i_++) wr16(s, (where) + 2 * i_, w_[i_]); } while (0)

#define reg32(s, off) rd32(s, REGS(s) + (off))
#define set32(s, off, v) wr32(s, REGS(s) + (off), v)

static uint32_t engine_model(enum classic_model m)
{
	return m == CLASSIC_MODEL_68000 ? M68K_MODEL_68000 : m == CLASSIC_MODEL_68010 ? M68K_MODEL_68010 : M68K_MODEL_68030;
}

/* Destroys the engine, frees the image's host side and unmaps every region. The caller zeroes the scenario. */
static void eng_release_(struct eng *e)
{
	unsigned i;

	if (e->ctx)
		m68k_destroy(e->ctx);
	classic_image_free(&e->img);
	for (i = 0; i < e->host.nmaps; i++)
		munmap(e->host.maps[i].p, e->host.maps[i].n);
}

/* The work region and the engine over an image already built into e->img; false if either failed. */
static int eng_create_(struct eng *e, enum classic_model model)
{
	uint32_t w;
	struct classic_host h = { &e->host, real_map, real_warn };
	struct classic_error err;

	e->model = model;
	if (!real_map(&e->host, WORK_SIZE, &e->work, &w)) {
		printf("FAIL: no memory for the work region\n");
		failures++;
		return 0;
	}
	e->w = w;
	e->ctx = m68k_create(engine_model(model), e->img.lowmem.address, e->img.native_base, e->img.nstubs);
	CHECK("the engine is created over the image", e->ctx != NULL);
	if (e->ctx && classic_trace_attach(&h, &e->img, e->ctx, &err) != CLASSIC_OK) {
		printf("FAIL: classic_trace_attach: %s\n", err.message);
		failures++;
		return 0;
	}
	return e->ctx != NULL;
}

/* Registers for a run: supervisor mode, the condition codes `ccr`, a distinct value in every data and address register but A7,
   which is the top of the application's stack under a return address that ends the run. The result cells are cleared. */
static void eng_start_(struct eng *e, uint32_t pc, uint16_t ccr)
{
	unsigned i;
	uint32_t sp = e->img.a7 - 4;

	memset(eng_must_at(e, REGS(e), sizeof(struct m68k_regs)), 0, sizeof(struct m68k_regs));
	eng_wr32(e, sp, classic_stub_address(&e->img, 0));
	for (i = 0; i < 8; i++) {
		e->init_d[i] = 0x01010101u * (i + 1);
		e->init_a[i] = i == 7 ? sp : 0xA0000000u + 0x01010101u * i;
		set32(e, R_D(i), e->init_d[i]);
		set32(e, R_A(i), e->init_a[i]);
	}
	set32(e, R_PC, pc);
	eng_wr16(e, REGS(e) + R_SR, (uint16_t)(0x2000 | ccr));
	set32(e, R_SSP, sp);
	memset(eng_must_at(e, CELL(e, 0), 4 * 32), 0, 4 * 32);
}

#define eng_release(s) eng_release_((struct eng *)(s))
#define eng_create(s, model) eng_create_((struct eng *)(s), model)
#define eng_start(s, pc, ccr) eng_start_((struct eng *)(s), pc, ccr)

static int eng_returned(const struct eng *e) { return e->event == M68K_EVENT(M68K_EVENT_RETURN, 0); }
#define returned(s) eng_returned((const struct eng *)(s))

#endif
