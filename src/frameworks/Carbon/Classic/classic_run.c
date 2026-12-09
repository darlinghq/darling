/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_run.h"

#include <stddef.h>
#include <string.h>

#include "classic_be.h"
#include "classic_events.h"
#include "classic_internal.h"
#include "classic_trapaddr.h"
#include "emu_m68k.h"

enum { REG_BLOCK_BYTES = CLASSIC_PAGE_SIZE };

struct run {
	struct classic_launch *l;
	m68k_ctx *ctx;
	uint8_t *regs;      /* the register block in guest memory (struct m68k_regs, big-endian) */
	uint32_t regs_at;
	FILE *err;
	const char *path;
};

static uint32_t engine_model(enum classic_model m)
{
	switch (m) {
	case CLASSIC_MODEL_68000: return M68K_MODEL_68000;
	case CLASSIC_MODEL_68010: return M68K_MODEL_68010;
	case CLASSIC_MODEL_68020: return M68K_MODEL_68020;
	case CLASSIC_MODEL_68040: return M68K_MODEL_68040;
	default: return M68K_MODEL_68030;
	}
}

static uint32_t reg32(const struct run *r, uint32_t off)
{
	return classic_get32(r->regs + off);
}

static int stop(struct run *r, const char *what, uint32_t pc)
{
	fprintf(r->err, "LaunchCFMApp: %s: %s at pc 0x%08x\n", r->path, what, pc);
	return CLASSIC_EXIT_FAILURE;
}

/* The trap word of a Toolbox stub is the stub's; an OS trap's is in the low half of D1, which the dispatcher sets
   (Operating System Utilities, Trap Manager) */
static uint16_t trap_word(const struct run *r, const struct classic_stub *st)
{
	return st->kind == CLASSIC_STUB_TOOLBOX ? st->word : (uint16_t)reg32(r, offsetof(struct m68k_regs, d) + 4);
}

static int is_trapaddr(const struct classic_stub *st)
{
	static const char *const names[] = { "GetTrapAddress", "GetOSTrapAddress", "GetToolTrapAddress", "SetTrapAddress",
		"SetOSTrapAddress", "SetToolTrapAddress" };
	size_t i;

	for (i = 0; st->kind == CLASSIC_STUB_OS && st->name != NULL && i < sizeof names / sizeof names[0]; i++)
		if (!strcmp(st->name, names[i]))
			return 1;
	return 0;
}

/* The Trap Manager's address calls (GetTrapAddress, SetTrapAddress and their newOS and newTool variants) read and write the trap
   tables of the image; the registers are D0, D1 and A0 (classic_trapaddr.h). 1 when served, 0 when the call cannot be (reported). */
static int serve_trapaddr(struct run *r, const struct classic_stub *st)
{
	struct classic_regs *regs = (struct classic_regs *)r->regs;
	const struct classic_glue_env env = r->l->env;
	struct classic_trapaddr_regs t = { cg_d(regs, 0), cg_d(regs, 1), cg_a(regs, 0) };
	enum classic_trapaddr_result res = classic_trapaddr(&r->l->img, &t);

	if (res != CLASSIC_TRAPADDR_OK) {
		fprintf(r->err, "LaunchCFMApp: %s: %s with the trap word 0x%04x is not a call the Trap Manager documents\n", r->path, st->name,
			t.d1 & 0xFFFFu);
		return -2;
	}
	cg_set_d(regs, 0, t.d0);
	cg_set_a(regs, 0, t.a0);
	cg_rts(&env, regs, 0);
	return 1;
}

/* 1 when the stub was served, 0 when nothing serves it (reported by the caller), -1 for an exit, -2 for a failure already reported */
static int serve_native(struct run *r, uint32_t n)
{
	struct classic_launch *l = r->l;
	const struct classic_stub *st;
	struct classic_error e;
	const struct classic_glue *g;
	const struct classic_glue_env env = l->env;

	if (n >= l->img.nstubs)
		return 0;
	st = &l->img.stubs[n];
	switch (classic_segload_serve(&l->seg, st, r->regs, &e)) {
	case CLASSIC_NATIVE_DONE:
		return 1;
	case CLASSIC_NATIVE_EXIT:
		return -1;
	case CLASSIC_NATIVE_FAILED:
		fprintf(r->err, "LaunchCFMApp: %s: %s\n", r->path, e.message);
		return -2;
	case CLASSIC_NATIVE_UNHANDLED:
		break;
	}
	if (st->kind != CLASSIC_STUB_TOOLBOX && st->kind != CLASSIC_STUB_OS)
		return 0;
	if (is_trapaddr(st))
		return serve_trapaddr(r, st);
	if (st->kind == CLASSIC_STUB_TOOLBOX && !strcmp(st->name, "InitDialogs")) {
		/* nothing to start in Darling; the one parameter, the resume procedure, is never called: it is popped */
		cg_rts(&env, (struct classic_regs *)r->regs, 4);
		return 1;
	}
	g = classic_mirror_call(&l->mirror, &env, trap_word(r, st), (struct classic_regs *)r->regs);
	return g != NULL;
}

static void report_stub(struct run *r, uint32_t n)
{
	const struct classic_launch *l = r->l;
	const struct classic_stub *st = n < l->img.nstubs ? &l->img.stubs[n] : NULL;
	uint32_t pc = reg32(r, offsetof(struct m68k_regs, pc));

	if (st != NULL && st->kind == CLASSIC_STUB_VECTOR)
		fprintf(r->err, "LaunchCFMApp: %s: the application took exception vector %u at pc 0x%08x, which nothing handles\n",
			r->path, st->index, pc);
	else if (st != NULL && st->name != NULL)
		fprintf(r->err, "LaunchCFMApp: %s: the trap %s is not served yet (pc 0x%08x)\n", r->path, st->name, pc);
	else
		fprintf(r->err, "LaunchCFMApp: %s: native stub %u has no routine (pc 0x%08x)\n", r->path, n, pc);
}

static void start_registers(struct run *r)
{
	const struct classic_image *img = &r->l->img;
	uint32_t sp = img->a7 - 4;

	memset(r->regs, 0, sizeof(struct m68k_regs));
	/* the return address under the entry point is the return stub: a return from the application ends the run */
	classic_put32(classic_image_at(img, sp, 4), classic_stub_address(img, 0));
	classic_put32(r->regs + offsetof(struct m68k_regs, a) + 4 * 5, img->a5);
	classic_put32(r->regs + offsetof(struct m68k_regs, a) + 4 * 7, sp);
	classic_put32(r->regs + offsetof(struct m68k_regs, pc), img->pc);
	classic_put16(r->regs + offsetof(struct m68k_regs, sr), img->sr);
	classic_put32(r->regs + offsetof(struct m68k_regs, ssp), sp);
	classic_put32(r->regs + offsetof(struct m68k_regs, vbr), 0);
}

int classic_run(struct classic_launch *l, const struct classic_host *host, const char *path, FILE *err)
{
	struct run r = { .l = l, .err = err, .path = path };
	struct classic_error e;
	int status;

	if (!host->map(host->ctx, REG_BLOCK_BYTES, &r.regs, &r.regs_at)) {
		fprintf(err, "LaunchCFMApp: %s: no memory for the engine's registers\n", path);
		return CLASSIC_EXIT_FAILURE;
	}
	if (classic_events_init(l->img.lowmem.host, &e) != CLASSIC_OK) {
		fprintf(err, "LaunchCFMApp: %s: %s\n", path, e.message);
		return CLASSIC_EXIT_FAILURE;
	}
	r.ctx = m68k_create(engine_model(l->model), l->img.lowmem.address, l->img.native_base, l->img.nstubs);
	if (r.ctx == NULL) {
		fprintf(err, "LaunchCFMApp: %s: the 68k engine could not be created\n", path);
		return CLASSIC_EXIT_FAILURE;
	}
	if (l->img.addr24 && !m68k_set_address_bits(r.ctx, 24)) {
		fprintf(err, "LaunchCFMApp: %s: the 68k engine cannot run with 24-bit addressing\n", path);
		m68k_destroy(r.ctx);
		return CLASSIC_EXIT_FAILURE;
	}
	start_registers(&r);
	for (;;) {
		uint32_t event = m68k_run(r.ctx, r.regs_at, CLASSIC_RUN_BUDGET);
		uint32_t pc = reg32(&r, offsetof(struct m68k_regs, pc));

		switch (M68K_EVENT_KIND(event)) {
		case M68K_EVENT_NATIVE: {
			int served = serve_native(&r, M68K_EVENT_ARG(event));

			if (served == 1)
				continue;
			if (served == -1) {
				status = 0;
				goto done;
			}
			if (served == 0)
				report_stub(&r, M68K_EVENT_ARG(event));
			status = CLASSIC_EXIT_FAILURE;
			goto done;
		}
		case M68K_EVENT_RETURN:
			status = 0;
			goto done;
		case M68K_EVENT_POLL:
			classic_events_refresh_keymap();
			continue;
		case M68K_EVENT_HALT:
			status = stop(&r, "the application executed STOP with nothing to wake it", pc);
			goto done;
		case M68K_EVENT_FAULT:
			fprintf(err, "LaunchCFMApp: %s: memory fault accessing 0x%08x (%s, %u bytes) at pc 0x%08x\n", path,
				m68k_fault_address(r.ctx), (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE) ? "write" : "read",
				M68K_EVENT_ARG(event) & 0xFFu, pc);
			status = CLASSIC_EXIT_FAILURE;
			goto done;
		default:
			status = stop(&r, "the engine ended the run unexpectedly", pc);
			goto done;
		}
	}
done:
	m68k_destroy(r.ctx);
	return status;
}
