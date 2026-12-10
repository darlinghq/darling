/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
#include "classic_run.h"

#include <pthread.h>
#include <stddef.h>
#include <string.h>

#include <stdlib.h>

#include "../LaunchCFMApp/cfm_mixedmode.h"
#include "classic_be.h"
#include "classic_callback.h"
#include "classic_events.h"
#include "classic_internal.h"
#include "classic_trapaddr.h"
#include "emu_m68k.h"

enum { REG_BLOCK_BYTES = CLASSIC_PAGE_SIZE };
enum { NEST_MAX = 8 };  /* 68k routines that Toolbox calls have called back at once (a filter procedure that opens an alert, ...) */

struct run {
	struct classic_launch *l;
	const struct classic_host *host;
	m68k_ctx *ctx;
	uint8_t *regs;      /* the register block in guest memory (struct m68k_regs, big-endian) that m68k_run runs: the nested call's while one runs */
	uint32_t regs_at;
	FILE *err;
	const char *path;
	pthread_t thread;   /* the thread that runs the engine: the only one that may call 68k routines back (run_call68k) */
	unsigned depth;     /* nested calls of 68k routines in progress (run_call68k) */
	struct {
		uint8_t *regs;
		uint32_t regs_at;
	} nest[NEST_MAX];   /* their register blocks, mapped when first needed */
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

/* The ways the engine's run ends */
enum { PUMP_RETURN, PUMP_EXIT, PUMP_FAIL };

/* Runs the engine on the register block of r until the 68k code returns to the return stub (PUMP_RETURN: the end of the application's
   entry point, or of a routine called back from the Toolbox), calls ExitToShell (PUMP_EXIT) or stops (PUMP_FAIL, reported on r->err) */
static int pump(struct run *r)
{
	for (;;) {
		uint32_t event = m68k_run(r->ctx, r->regs_at, CLASSIC_RUN_BUDGET);
		uint32_t pc = reg32(r, offsetof(struct m68k_regs, pc));

		switch (M68K_EVENT_KIND(event)) {
		case M68K_EVENT_NATIVE: {
			int served = serve_native(r, M68K_EVENT_ARG(event));

			if (served == 1)
				continue;
			if (served == -1)
				return PUMP_EXIT;
			if (served == 0)
				report_stub(r, M68K_EVENT_ARG(event));
			return PUMP_FAIL;
		}
		case M68K_EVENT_RETURN:
			return PUMP_RETURN;
		case M68K_EVENT_POLL:
			classic_events_refresh_keymap();
			continue;
		case M68K_EVENT_HALT:
			stop(r, "the application executed STOP with nothing to wake it", pc);
			return PUMP_FAIL;
		case M68K_EVENT_FAULT:
			fprintf(r->err, "LaunchCFMApp: %s: memory fault accessing 0x%08x (%s, %u bytes) at pc 0x%08x\n", r->path,
				m68k_fault_address(r->ctx), (M68K_EVENT_ARG(event) & M68K_FAULT_WRITE) ? "write" : "read",
				M68K_EVENT_ARG(event) & 0xFFu, pc);
			return PUMP_FAIL;
		default:
			stop(r, "the engine ended the run unexpectedly", pc);
			return PUMP_FAIL;
		}
	}
}

/* ---- 68k routines called by the Toolbox (classic_callback.h) ---- */

/* The stack slot of a Pascal parameter or result: a byte or a word takes a word (Inside Macintosh volume I, "Using Assembly Language";
   Mixed Mode Manager, the 68k stack-based convention), a long takes 4 bytes; a byte is the high-order one of its word. */
static unsigned slot_of(unsigned size)
{
	return size <= 2 ? 2 : 4;
}

static void put_sized(const struct classic_glue_env *env, uint32_t at, unsigned size, uint32_t v)
{
	uint8_t *p = cg_host(env, at);

	if (size == 1)
		*p = (uint8_t)v;
	else if (size == 2)
		classic_put16(p, (uint16_t)v);
	else
		classic_put32(p, v);
}

static uint32_t get_sized(const struct classic_glue_env *env, uint32_t at, unsigned size)
{
	const uint8_t *p = cg_host(env, at);

	return size == 1 ? *p : size == 2 ? classic_get16(p) : classic_get32(p);
}

static uint32_t narrow(uint32_t v, unsigned size)
{
	return size == 1 ? v & 0xFFu : size == 2 ? v & 0xFFFFu : v;
}

/* Runs the 68k routine at proc, which the Toolbox called through a procedure pointer the application gave, on the engine again
   (m68k_run takes another register block for a nested run): the registers of the trap that is being served are the starting point, the
   parameters are laid out as the procInfo says (Pascal: result space first, then the parameters left to right; C: right to left as
   longs; register-based: in the registers it names), and a return from the routine ends the nested run. Blocks the routine reads or fills
   go on its stack, so that it reaches them with 24-bit addressing too. */
static const char *run_call68k(void *ctx, uint32_t proc, uint32_t proc_info, const uint32_t *args, const struct classic_cb_buf *bufs,
	unsigned nbufs, uint32_t *result)
{
	struct run *r = ctx;
	const struct classic_glue_env *env = &r->l->env;
	struct cfm_procinfo info;
	struct m68k_regs *regs;
	uint8_t *saved_regs = r->regs;
	uint32_t saved_at = r->regs_at, sp, result_at = 0, words[CFM_MM_MAX_PARAMS] = { 0 }, copies[CFM_MM_MAX_PARAMS] = { 0 };
	unsigned i, k;
	int st;

	if (cfm_procinfo_decode(proc_info, &info) != CFM_MM_OK)
		return "the procedure information of the routine is not one that is served";
	/* the engine and its register blocks are the launcher's thread's: a Toolbox function that calls a routine from a thread of its own (the Sound
	   Manager's completion routines) would run the engine on a second thread, so such a call is refused */
	if (!pthread_equal(pthread_self(), r->thread))
		return "a 68k routine was called back from a thread other than the one that runs the 68k engine, which a 68k launch does not serve";
	if (r->depth >= NEST_MAX)
		return "68k routines are called back from the Toolbox too deeply nested";
	if (r->nest[r->depth].regs == NULL
		&& !r->host->map(r->host->ctx, REG_BLOCK_BYTES, &r->nest[r->depth].regs, &r->nest[r->depth].regs_at))
		return "no memory for the engine's registers";
	regs = (struct m68k_regs *)r->nest[r->depth].regs;
	memcpy(regs, saved_regs, sizeof *regs);
	sp = classic_get32((const uint8_t *)&regs->a[7]);
	for (i = 0; i < info.count && i < CFM_MM_MAX_PARAMS; i++)
		words[i] = args[i];
	for (k = 0; k < nbufs; k++) {
		sp = (sp - bufs[k].size) & ~1u;
		memcpy(cg_host(env, sp), bufs[k].host, bufs[k].size);
		words[bufs[k].arg] = copies[k] = sp;
	}
	switch (info.convention) {
	case CFM_CONV_PASCAL:
		if (info.result_size != 0) {
			sp -= slot_of(info.result_size);
			put_sized(env, sp, slot_of(info.result_size), 0);
			result_at = sp;
		}
		for (i = 0; i < info.count; i++) {
			sp -= slot_of(info.size[i]);
			if (info.size[i] == 1)
				*cg_host(env, sp) = (uint8_t)words[i];
			else
				put_sized(env, sp, info.size[i], narrow(words[i], info.size[i]));
		}
		break;
	case CFM_CONV_C:
	case CFM_CONV_THINK_C:
		for (i = info.count; i > 0; i--) {
			sp -= 4;
			classic_put32(cg_host(env, sp), narrow(words[i - 1], info.size[i - 1]));
		}
		break;
	case CFM_CONV_REGISTER:
		for (i = 0; i < info.count; i++)
			classic_put32((uint8_t *)(info.reg[i] < 4 ? &regs->d[info.reg[i]] : &regs->a[info.reg[i] - 4]), narrow(words[i], info.size[i]));
		break;
	default:
		return "the procedure information is not a convention that a 68k routine takes";
	}
	sp -= 4;
	classic_put32(cg_host(env, sp), classic_stub_address(&r->l->img, 0));
	classic_put32((uint8_t *)&regs->a[7], sp);
	classic_put32((uint8_t *)&regs->pc, proc);
	r->regs = (uint8_t *)regs;
	r->regs_at = r->nest[r->depth].regs_at;
	r->depth++;
	st = pump(r);
	r->depth--;
	r->regs = saved_regs;
	r->regs_at = saved_at;
	if (st == PUMP_EXIT)
		exit(0);  /* ExitToShell ends the process, from inside a routine called back as from the application itself */
	if (st != PUMP_RETURN)
		exit(CLASSIC_EXIT_FAILURE);  /* already reported */
	for (k = 0; k < nbufs; k++)
		if (!bufs[k].read_only)
			memcpy(bufs[k].host, cg_host(env, copies[k]), bufs[k].size);
	*result = 0;
	if (info.result_size != 0) {
		if (info.convention == CFM_CONV_PASCAL)
			*result = get_sized(env, result_at, info.result_size == 1 ? 1 : info.result_size);
		else if (info.convention == CFM_CONV_REGISTER)
			*result = narrow(classic_get32((const uint8_t *)(info.result_reg < 4 ? &regs->d[info.result_reg] : &regs->a[info.result_reg - 4])),
				info.result_size);
		else
			*result = narrow(classic_get32((const uint8_t *)&regs->d[0]), info.result_size);
	}
	return NULL;
}

int classic_run(struct classic_launch *l, const struct classic_host *host, const char *path, FILE *err)
{
	struct run r = { .l = l, .host = host, .err = err, .path = path, .thread = pthread_self() };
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
	l->env.call68k = run_call68k;
	l->env.call_ctx = &r;
	switch (pump(&r)) {
	case PUMP_FAIL:
		status = CLASSIC_EXIT_FAILURE;
		break;
	default:
		status = 0;
	}
	l->env.call68k = NULL;
	l->env.call_ctx = NULL;
	m68k_destroy(r.ctx);
	return status;
}
