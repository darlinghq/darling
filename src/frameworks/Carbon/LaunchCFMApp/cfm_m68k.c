/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "cfm_m68k_internal.h"

#include "cfm_bridge.h"
#include "emu_m68k_window.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The region, from its lowest address. The pieces that need their own protection are multiples of 64 KiB, so that they
   are whole pages whatever the host's page size is (4, 16 or 64 KiB). */
#define PIECE CFM_M68K_PIECE
#define GUARD_AT 0u
#define STACK_AT (GUARD_AT + PIECE)
#define ILLEGAL 0x4AFCu
#define SR_SUPERVISOR 0x2000u  /* classic Mac OS ran its programs in supervisor mode */
#define VECTOR_COUNT 256u
#define ENTRY_OFF 0x400u
#define ENTRY_BYTES 8u

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v;
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static uint16_t get16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] << 8 | p[1]);
}

static uint32_t get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static uint64_t get64(const uint8_t *p)
{
	return (uint64_t)get32(p) << 32 | get32(p + 4);
}

static void put64(uint8_t *p, uint64_t v)
{
	put32(p, (uint32_t)(v >> 32));
	put32(p + 4, (uint32_t)v);
}

/* the host address of the guest address a, which lies in the region */
static uint8_t *guest(const struct cfm_m68k *m, uint32_t a)
{
	return m->region + (a - m->region_address);
}

/* the host address of any guest address a */
static uint8_t *host_address(const struct cfm_host *host, uint32_t a)
{
	return (uint8_t *)(host->guest_base + a);
}

static m68k_ctx *create_engine(const struct cfm_host *host, uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs)
{
#if UINTPTR_MAX > UINT32_MAX  /* in the PowerPC process a guest address is a host address, and cfm_m68k_dyn.c has no m68k_create_window */
	if (host->guest_base != 0)
		return m68k_create_window(model, host->guest_base, host->guest_reserved, lowmem, stubs, nstubs);
#else
	(void)host;
#endif
	return m68k_create(model, lowmem, stubs, nstubs);
}

static enum cfm_m68k_status fail(struct cfm_m68k_error *err, enum cfm_m68k_status st, uint32_t pc, uint32_t address,
	uint32_t value)
{
	err->status = st;
	err->pc = pc; err->address = address; err->value = value;
	err->text[0] = 0;
	err->library = NULL; err->symbol = NULL;
	err->library_buf[0] = '\0'; err->symbol_buf[0] = '\0'; err->detail[0] = '\0';
	return st;
}

static enum cfm_m68k_status fail_dispatch(struct cfm_m68k_error *err, enum cfm_m68k_status st, uint32_t pc,
	uint32_t address, uint32_t value, const char *library, const char *symbol, const char *detail)
{
	char detail_buf[sizeof err->detail];

	if (detail != NULL)
		snprintf(detail_buf, sizeof detail_buf, "%s", detail);
	else
		detail_buf[0] = '\0';
	fail(err, st, pc, address, value);
	if (library != NULL) {
		snprintf(err->library_buf, sizeof err->library_buf, "%s", library);
		err->library = err->library_buf;
	}
	if (symbol != NULL) {
		snprintf(err->symbol_buf, sizeof err->symbol_buf, "%s", symbol);
		err->symbol = err->symbol_buf;
	}
	if (detail_buf[0] != '\0')
		snprintf(err->detail, sizeof err->detail, "%s", detail_buf);
	return st;
}

/* An address that the open cannot use, and why; the message names the address as an address (the older refusals gave it where a size goes) */
static enum cfm_m68k_status fail_address(struct cfm_m68k_error *err, uint32_t address, const char *why)
{
	return fail_dispatch(err, CFM_M68K_ERR_ADDRESS, 0, address, address, NULL, NULL, why);
}

static uint32_t round_up(uint32_t n, uint32_t to)
{
	return (n + to - 1) / to * to;
}

/* MOVEA.L (A1),A5; JMP ([-4,A1]): reads both words of {code, A5} inside m68k_run's fault guard and leaves A0..A4, A6, D0..D7, CCR alone */
static void write_entry(uint8_t *p)
{
	put16(p, 0x2A51u); put16(p + 2, 0x4EF1u); put16(p + 4, 0x0161u); put16(p + 6, 0xFFFCu);
}

/* [start, start + length) lies inside the 32-bit guest space; the sum is made in 64 bits, as uint32 arithmetic wraps near the top */
static int range_ok(uint32_t start, uint64_t length)
{
	return (uint64_t)start + length <= (uint64_t)UINT32_MAX + 1u;
}

enum cfm_m68k_status cfm_m68k_open_config(struct cfm_m68k *m, const struct cfm_host *host, const struct cfm_m68k_config *c,
	struct cfm_m68k_error *err)
{
	uint32_t stack_len, lowmem_at, stubs_at, ro_at, regs_at, length, i, lowmem, nstubs, extra, shift, map_address;

	memset(m, 0, sizeof *m);
	m->probe_pipe[0] = -1;
	m->probe_pipe[1] = -1;
	if (c->model == M68K_MODEL_68000 || c->model == M68K_MODEL_68010)
		return fail(err, CFM_M68K_ERR_MODEL, 0, 0, c->model);
	if (c->stack_size == 0 || c->stack_size % CFM_PAGE_SIZE != 0 || c->stack_size > 0x40000000u
		|| (c->stubs != 0 && (c->nstubs <= CFM_M68K_FIRST_NATIVE || (c->stubs & 1u) != 0)))
		return fail(err, CFM_M68K_ERR_MEMORY, 0, 0, c->stack_size);
	/* a guest address is any 32-bit number, and the stubs are written below, before the engine can refuse its window */
	/* a host with a guest base says CFM_M68K_ERR_CREATE for this (reserve, stubs past 4 GiB); every other refusal, and the same stubs on a host with no
	   guest base, say CFM_M68K_ERR_ADDRESS below */
	if (host->guest_base != 0 && (host->guest_reserved <= UINT32_MAX
		|| (uint64_t)c->stubs + 2 * ((uint64_t)c->nstubs + 1) > (uint64_t)UINT32_MAX + 1))
		return fail(err, CFM_M68K_ERR_CREATE, 0, 0, c->model);
	/* the caller's own memory must end below 4 GiB: its low memory and its stubs, one word each and the word after the last; refused before
	   anything is mapped or pinned. The vector table's 256 entries (stubs + 2 * n) are inside this range: nstubs is above 256 */
	if (c->lowmem != 0 && c->lowmem < M68K_LOWMEM_SIZE)
		return fail_address(err, c->lowmem, "the low memory lies below 0x10000, where the engine keeps its own");
	if (c->stubs != 0 && c->stubs < M68K_LOWMEM_SIZE)
		return fail_address(err, c->stubs, "the stubs lie below 0x10000, where the engine keeps its own");
	if (c->lowmem != 0 && !range_ok(c->lowmem, M68K_LOWMEM_SIZE))
		return fail_address(err, c->lowmem, "the low memory does not end below 4 GiB");
	if (c->stubs != 0 && !range_ok(c->stubs, 2u * ((uint64_t)c->nstubs + 1u)))
		return fail_address(err, c->stubs, "the stubs, and the word after the last, do not end below 4 GiB");
	stack_len = round_up(c->stack_size, PIECE);
	lowmem_at = STACK_AT + stack_len;
	stubs_at = lowmem_at + (c->lowmem != 0 ? 0 : PIECE);
	ro_at = stubs_at + (c->stubs != 0 ? 0 : PIECE);
	regs_at = ro_at + PIECE;
	m->host = host;
	length = round_up(regs_at + CFM_PAGE_SIZE, CFM_M68K_REGION_ALIGN);
	m->region_length = length;
	/* a host that gives 4 KiB pieces at any multiple of 4 KiB gets a map longer by what an aligned region can be moved inside it */
	extra = CFM_M68K_REGION_ALIGN > CFM_PAGE_SIZE ? CFM_M68K_REGION_ALIGN - CFM_PAGE_SIZE : 0;
	if (!host->map(host->ctx, length + extra, &m->region_map, &map_address)) {
		m->region_map = NULL;
		return fail(err, CFM_M68K_ERR_MEMORY, 0, 0, length);
	}
	m->region_map_length = length + extra;
	/* The address and length are kept before the close, which clears m. */
	if (CFM_M68K_REGION_ALIGN > 1 && map_address % CFM_PAGE_SIZE != 0) {  /* the host's contract: its own pages, at least 4 KiB (also where the alignment is 4 KiB, when the map needs no extra) */
		cfm_m68k_close(m);
		return fail_address(err, map_address, "the host's map does not start on a 4 KiB page");
	}
	shift = CFM_M68K_REGION_ALIGN > 1 ? (CFM_M68K_REGION_ALIGN - map_address % CFM_M68K_REGION_ALIGN) % CFM_M68K_REGION_ALIGN : 0;
	m->region = m->region_map + shift;
	m->region_address = map_address + shift;
	/* the caller's own low memory and stubs are pinned by pages too: they are a check, the caller maps them (CFM_M68K_REGION_ALIGN) */
	if ((c->lowmem != 0 && c->lowmem % CFM_M68K_REGION_ALIGN != 0) || (c->stubs != 0 && c->stubs % CFM_M68K_REGION_ALIGN != 0)) {
		const int low = c->lowmem % CFM_M68K_REGION_ALIGN != 0;
		const uint32_t bad = low ? c->lowmem : c->stubs;
		char why[sizeof err->detail];

		snprintf(why, sizeof why, "the %s is not a multiple of %u, the host's page", low ? "low memory" : "stubs", (unsigned)CFM_M68K_REGION_ALIGN);
		cfm_m68k_close(m);
		return fail_address(err, bad, why);
	}
	if ((uint64_t)map_address + m->region_map_length > UINT32_MAX) {  /* stack_top would be 0 (the whole map, not only the region) */
		cfm_m68k_close(m);
		return fail_address(err, map_address, "the host's map does not end below 4 GiB");
	}
	m->model = c->model;
	m->stack_top = m->region_address + lowmem_at;
	m->stubs = c->stubs != 0 ? c->stubs : m->region_address + stubs_at;
	nstubs = c->stubs != 0 ? c->nstubs : PIECE / 2;
	m->nstubs = nstubs;
	lowmem = c->lowmem != 0 ? c->lowmem : m->region_address + lowmem_at;
	m->vectors = m->region_address + ro_at;
	m->entry = m->vectors + ENTRY_OFF;
	m->regs = m->region_address + regs_at;
	/* every stub is a native routine's entry, stub 0 the return; vector n of the read-only table goes to stub n */
	{
		uint8_t *stub_host = c->stubs == 0 ? m->region + stubs_at : c->stubs_host != NULL ? c->stubs_host : host_address(host, c->stubs);

		for (i = 0; i < nstubs; i++)
			put16(stub_host + 2 * i, ILLEGAL);
		put16(stub_host + 2 * nstubs, ILLEGAL);  /* the word the engine's prefetch reads past the last stub */
	}
	for (i = 2; i < VECTOR_COUNT; i++)
		put32(m->region + ro_at + 4 * i, m->stubs + 2 * i);
	write_entry(guest(m, m->entry));
	/* the guard page faults on stack underflow; the stubs, VBR table and entry trampoline are read-only even to supervisor code */
	if (!host->protect(host->ctx, m->region + GUARD_AT, PIECE, 0)
		|| !host->protect(host->ctx, m->region + ro_at, PIECE, CFM_PROT_READ)
		|| (c->stubs == 0 && !host->protect(host->ctx, m->region + stubs_at, PIECE, CFM_PROT_READ))) {
		cfm_m68k_close(m);
		return fail(err, CFM_M68K_ERR_PROTECT, 0, 0, length);
	}
	m->ctx = create_engine(host, c->model, lowmem, m->stubs, nstubs);
	if (m->ctx == NULL) {
		cfm_m68k_close(m);
		return fail(err, CFM_M68K_ERR_CREATE, 0, 0, c->model);
	}
	return CFM_M68K_OK;
}

enum cfm_m68k_status cfm_m68k_open(struct cfm_m68k *m, const struct cfm_host *host, uint32_t model, uint32_t stack_size,
	struct cfm_m68k_error *err)
{
	struct cfm_m68k_config c = { .model = model, .stack_size = stack_size };

	return cfm_m68k_open_config(m, host, &c, err);
}

void cfm_m68k_close(struct cfm_m68k *m)
{
	if (m->ctx != NULL)
		m68k_destroy(m->ctx);
	if (m->region_map != NULL && m->host != NULL && m->host->unmap != NULL)
		m->host->unmap(m->host->ctx, m->region_map, m->region_map_length);
	cfm_m68k_free_stubs(m);
	if (m->probe_pipe_open) {
		close(m->probe_pipe[0]);
		close(m->probe_pipe[1]);
	}
	memset(m, 0, sizeof *m);
}

void cfm_m68k_set_dispatch(struct cfm_m68k *m, cfm_m68k_dispatch_fn fn, void *ctx)
{
	m->dispatch = fn;
	m->dispatch_ctx = ctx;
}

void cfm_m68k_set_bridge_env(struct cfm_m68k *m, const struct cfm_bridge_env *env)
{
	m->bridge_env = env;
}

enum cfm_m68k_stub_status cfm_m68k_host_stub(void *ctx, const char *library, const char *symbol,
	uint32_t target, const struct cfm_bridge_routine *routine, uint32_t *stub_out)
{
	struct cfm_m68k *m = ctx;

	if (m == NULL || m->ctx == NULL)
		return CFM_M68K_STUB_UNKNOWN;
	return cfm_m68k_alloc_stub(m, library, symbol, target, routine, stub_out);
}

/* Probes one guest byte per 4 KiB page via kernel copy_to_user/copy_from_user to reject unmapped or read-only pages safely. */
static int probe_external_page(struct cfm_m68k *m, uint32_t addr, int want_write)
{
	uint8_t *p = host_address(m->host, addr);
	uint8_t b;

	if (!m->probe_pipe_open) {
		if (pipe(m->probe_pipe) != 0)
			return 0;
		m->probe_pipe_open = 1;
	}
	if (write(m->probe_pipe[1], p, 1) != 1 || read(m->probe_pipe[0], &b, 1) != 1)
		return 0;
	if (want_write) {
		if (write(m->probe_pipe[1], &b, 1) != 1)
			return 0;
		if (read(m->probe_pipe[0], p, 1) != 1) {
			(void)read(m->probe_pipe[0], &b, 1);
			return 0;
		}
	}
	return 1;
}

static enum cfm_m68k_status check_guest_access(struct cfm_m68k *m, uint32_t addr, uint32_t len, int want_write,
	void **host_ptr, struct cfm_m68k_error *err)
{
	uint32_t sz = len > 4u ? 4u : len;
	uint32_t flags = want_write ? sz | M68K_FAULT_WRITE : sz;
	uint32_t end, off, stack_base;

	if (len == 0) {
		*host_ptr = NULL;
		return CFM_M68K_OK;
	}
	if (addr < M68K_LOWMEM_SIZE || addr > UINT32_MAX - (len - 1u))
		return fail(err, CFM_M68K_ERR_FAULT, 0, addr, flags);
	end = addr + (len - 1u);
	stack_base = m->region_address + STACK_AT;
	if (addr <= m->region_address + m->region_length - 1u && end >= m->region_address) {
		if (addr < stack_base || end >= m->stack_top)
			return fail(err, CFM_M68K_ERR_FAULT, 0, addr, flags);
		*host_ptr = guest(m, addr);
		return CFM_M68K_OK;
	}
	for (off = 0;; off = (off == 0 ? (CFM_PAGE_SIZE - (addr & (CFM_PAGE_SIZE - 1u))) : off + CFM_PAGE_SIZE)) {
		if (off >= len)
			break;
		if (!probe_external_page(m, addr + off, want_write))
			return fail(err, CFM_M68K_ERR_FAULT, 0, addr + off, flags);
		if (off > len - 1u - CFM_PAGE_SIZE)
			break;
	}
	if ((addr & ~(CFM_PAGE_SIZE - 1u)) != (end & ~(CFM_PAGE_SIZE - 1u)) && !probe_external_page(m, end, want_write))
		return fail(err, CFM_M68K_ERR_FAULT, 0, end, flags);
	*host_ptr = host_address(m->host, addr);
	return CFM_M68K_OK;
}

enum cfm_m68k_status cfm_m68k_read_guest(struct cfm_m68k *m, uint32_t addr, void *dst, uint32_t len,
	struct cfm_m68k_error *err)
{
	void *src = NULL;
	enum cfm_m68k_status st;

	if (len == 0)
		return CFM_M68K_OK;
	if (dst == NULL)
		return fail(err, CFM_M68K_ERR_FAULT, 0, addr, len > 4u ? 4u : len);
	st = check_guest_access(m, addr, len, 0, &src, err);
	if (st == CFM_M68K_OK)
		memcpy(dst, src, len);
	return st;
}

enum cfm_m68k_status cfm_m68k_write_guest(struct cfm_m68k *m, uint32_t addr, const void *src, uint32_t len,
	struct cfm_m68k_error *err)
{
	void *dst = NULL;
	enum cfm_m68k_status st;

	if (len == 0)
		return CFM_M68K_OK;
	if (src == NULL)
		return fail(err, CFM_M68K_ERR_FAULT, 0, addr, (len > 4u ? 4u : len) | M68K_FAULT_WRITE);
	st = check_guest_access(m, addr, len, 1, &dst, err);
	if (st == CFM_M68K_OK)
		memcpy(dst, src, len);
	return st;
}

/* the registers block of run number depth, one after the other in the register page */
static uint32_t regs_at(const struct cfm_m68k *m, unsigned depth)
{
	return m->regs + depth * (uint32_t)sizeof(struct m68k_regs);
}

/* the registers that struct cfm_m68k_cpu has */
static void put_cpu(uint8_t *r, const struct cfm_m68k_cpu *cpu)
{
	unsigned i;

	for (i = 0; i < 8; i++) {
		put32(r + offsetof(struct m68k_regs, d) + 4 * i, cpu->d[i]);
		put32(r + offsetof(struct m68k_regs, a) + 4 * i, cpu->a[i]);
	}
	put32(r + offsetof(struct m68k_regs, pc), cpu->pc);
	put16(r + offsetof(struct m68k_regs, sr), cpu->sr);
}

/* the block of a new run */
static void store_cpu(struct cfm_m68k *m, unsigned depth, const struct cfm_m68k_cpu *cpu)
{
	uint8_t *r = guest(m, regs_at(m, depth));

	memset(r, 0, sizeof(struct m68k_regs));
	put_cpu(r, cpu);
	put32(r + offsetof(struct m68k_regs, ssp), cpu->a[7]);
	put32(r + offsetof(struct m68k_regs, vbr), m->vectors);
}

/* the block of a run that goes on after a serve hook: what cpu does not have, the FPU's registers and its pending exception among it, stays the
   run's. A hook that takes the frame of an exception off the stack and goes back to user mode does what RTE does: cpu->a[7] is the supervisor
   stack pointer then, and A7 the user's. */
static void resume_cpu(struct cfm_m68k *m, unsigned depth, const struct cfm_m68k_cpu *cpu)
{
	uint8_t *r = guest(m, regs_at(m, depth));
	int was_supervisor = (get16(r + offsetof(struct m68k_regs, sr)) & SR_SUPERVISOR) != 0;

	put_cpu(r, cpu);
	if (was_supervisor || (cpu->sr & SR_SUPERVISOR) != 0)
		put32(r + offsetof(struct m68k_regs, ssp), cpu->a[7]);
	else
		put32(r + offsetof(struct m68k_regs, usp), cpu->a[7]);
	if (was_supervisor && (cpu->sr & SR_SUPERVISOR) == 0)
		put32(r + offsetof(struct m68k_regs, a) + 4 * 7, get32(r + offsetof(struct m68k_regs, usp)));
}

static void load_cpu(const struct cfm_m68k *m, unsigned depth, struct cfm_m68k_cpu *cpu)
{
	const uint8_t *r = guest(m, regs_at(m, depth));
	unsigned i;

	for (i = 0; i < 8; i++) {
		cpu->d[i] = get32(r + offsetof(struct m68k_regs, d) + 4 * i);
		cpu->a[i] = get32(r + offsetof(struct m68k_regs, a) + 4 * i);
	}
	cpu->pc = get32(r + offsetof(struct m68k_regs, pc));
	cpu->sr = get16(r + offsetof(struct m68k_regs, sr));
}

/* the registers of a fresh routine call: all zero but SR, A7, A1 (tvect + 4), VBR and pc (the entry trampoline) */
static void load_registers(struct cfm_m68k *m, uint32_t sp, uint32_t tvect)
{
	struct cfm_m68k_cpu cpu;

	memset(&cpu, 0, sizeof cpu);
	cpu.a[1] = tvect + 4;
	cpu.a[7] = sp;
	cpu.pc = m->entry;
	cpu.sr = SR_SUPERVISOR;
	store_cpu(m, m->depth, &cpu);
}

/* The pc in the 6-byte exception frame on the stack (SR, then pc), or 0 if [sp, sp + 6) does not lie inside the stack */
static uint32_t exception_pc(const struct cfm_m68k *m, unsigned depth)
{
	uint32_t sp = get32(guest(m, regs_at(m, depth)) + offsetof(struct m68k_regs, a) + 4 * 7);
	uint32_t stack_base = m->region_address + STACK_AT;

	if (sp < stack_base || sp > m->stack_top - 6u)
		return 0;
	return get32(guest(m, sp + 2));
}

static void unmarshal_args(const struct cfm_m68k *m, uint32_t sp, const struct cfm_m68k_marshal_view *v,
	struct cfm_m68k_arg args[CFM_M68K_MAX_ARGS])
{
	uint16_t i;

	memset(args, 0, CFM_M68K_MAX_ARGS * sizeof args[0]);
	for (i = 0; i < v->imp.nslots; i++) {
		const struct cfm_m68k_slot_desc *s = &v->slots[i];
		const uint8_t *p = guest(m, sp + 4u + s->offset + s->value_offset);

		args[i].kind = s->kind;
		args[i].by_pointer = (uint8_t)s->by_pointer;
		args[i].size = s->value_size;
		if (s->by_pointer == 1u) {
			args[i].scalar = get32(guest(m, sp + 4u + s->offset));
			continue;
		}
		if (s->kind == CFM_M68K_KIND_FLOAT) {
			memcpy(args[i].bytes, p, 4);
			args[i].scalar = get32(p);
			args[i].f64 = args[i].scalar;
		} else if (s->kind == CFM_M68K_KIND_DOUBLE) {
			memcpy(args[i].bytes, p, 8);
			args[i].f64 = get64(p);
		} else {
			memcpy(args[i].bytes, p, s->value_size);
			if (s->value_size == 1u)
				args[i].scalar = p[0];
			else if (s->value_size == 2u)
				args[i].scalar = get16(p);
			else if (s->value_size == 4u)
				args[i].scalar = get32(p);
		}
	}
}

static void encode_result_bytes(const struct cfm_m68k_marshal_view *v, const struct cfm_m68k_result *res, uint8_t *out)
{
	memset(out, 0, v->imp.result_size);
	if (res->size >= v->imp.result_size)
		memcpy(out, res->bytes, v->imp.result_size);
	else if (v->imp.result_size == 1u)
		out[0] = (uint8_t)res->scalar;
	else if (v->imp.result_size == 2u)
		put16(out, (uint16_t)res->scalar);
	else if (v->imp.result_size == 4u)
		put32(out, res->scalar);
	else if (v->imp.result_size == 8u && res->size == 0)
		put64(out, res->f64);
	else
		memcpy(out, res->bytes, v->imp.result_size);
}

static enum cfm_m68k_status store_result(struct cfm_m68k *m, uint8_t *regs, uint32_t sp, uint32_t caller_pc,
	const struct cfm_m68k_stub_entry *e, uint32_t hidden_ptr, const struct cfm_m68k_result *res,
	struct cfm_m68k_error *err)
{
	uint8_t buf[CFM_M68K_MAX_RESULT_BYTES];

	switch (e->marshal.imp.result) {
	case CFM_M68K_RES_NONE:
		return CFM_M68K_OK;
	case CFM_M68K_RES_D0: {
		uint32_t d0 = res->scalar;

		if (res->size > 0 && res->size <= 4u) {
			uint16_t k;

			d0 = 0;
			for (k = 0; k < res->size; k++)
				d0 = (d0 << 8) | res->bytes[k];
		}
		put32(regs + offsetof(struct m68k_regs, d), d0);
		return CFM_M68K_OK;
	}
	case CFM_M68K_RES_HIDDEN: {
		enum cfm_m68k_status st;

		encode_result_bytes(&e->marshal, res, buf);
		st = cfm_m68k_write_guest(m, hidden_ptr, buf, e->marshal.imp.result_size, err);
		if (st != CFM_M68K_OK) {
			err->pc = caller_pc;
			return st;
		}
		put32(regs + offsetof(struct m68k_regs, d), hidden_ptr);
		return CFM_M68K_OK;
	}
	case CFM_M68K_RES_STACK:
		encode_result_bytes(&e->marshal, res, buf);
		if (e->marshal.imp.result_by_pointer == 1u) {
			uint32_t rptr = get32(guest(m, sp + 4u + e->marshal.imp.result_offset));
			enum cfm_m68k_status st = cfm_m68k_write_guest(m, rptr, buf, e->marshal.imp.result_size, err);

			if (st != CFM_M68K_OK) {
				err->pc = caller_pc;
				return st;
			}
		} else {
			uint8_t *slot_p = guest(m, sp + 4u + e->marshal.imp.result_offset);

			memset(slot_p, 0, e->marshal.imp.result_slot_size);
			memcpy(slot_p + e->marshal.imp.result_value_offset, buf, e->marshal.imp.result_size);
		}
		return CFM_M68K_OK;
	}
	return CFM_M68K_OK;
}

#if defined(__powerpc__) || defined(__ppc__)
static enum cfm_m68k_status ppc_native_dispatch(const struct cfm_m68k_stub_entry *e,
	const struct cfm_m68k_arg *args, uint32_t ret_pc, uint32_t stub_id,
	struct cfm_m68k_result *res, struct cfm_m68k_error *err)
{
	const struct cfm_m68k_import_desc *imp = &e->marshal.imp;
	typedef uint32_t (*ppc_fn)(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
	uint32_t p[8] = { 0 };
	uint16_t j;

	if (e->target == 0)
		return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id,
			e->library, e->symbol, "null native target address");
	if (imp->nslots > 8u || imp->variadic)
		return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id,
			e->library, e->symbol, "unsupported native PPC argument count or variadic signature");
	if (imp->result != CFM_M68K_RES_NONE && imp->result != CFM_M68K_RES_D0
		&& !(imp->result == CFM_M68K_RES_STACK && imp->result_by_pointer == 0 && imp->result_size <= 4u))
		return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id,
			e->library, e->symbol, "unsupported native PPC return convention");
	for (j = 0; j < imp->nslots; j++) {
		if (e->marshal.slots[j].kind != CFM_M68K_KIND_INT || e->marshal.slots[j].by_pointer != 0)
			return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id,
				e->library, e->symbol, "unsupported non-scalar native PPC argument");
		p[j] = args[j].scalar;
	}
	res->scalar = ((ppc_fn)(uintptr_t)e->target)(p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7]);
	return CFM_M68K_OK;
}
#endif

static enum cfm_m68k_status handle_native_stub(struct cfm_m68k *m, unsigned depth, const struct cfm_m68k_stub_entry *e,
	uint32_t stub_id, uint32_t pc, struct cfm_m68k_error *err)
{
	uint8_t *regs = guest(m, regs_at(m, depth));
	uint32_t sp, ret_pc, hidden_ptr = 0, stack_base = m->region_address + STACK_AT, new_sp;
	struct cfm_m68k_arg args[CFM_M68K_MAX_ARGS];
	struct cfm_m68k_result res;
	enum cfm_m68k_status st;
	uint16_t sr;

	sp = get32(regs + offsetof(struct m68k_regs, a) + 4 * 7);
	if (sp < stack_base || sp > m->stack_top || m->stack_top - sp < 4u)
		return fail(err, CFM_M68K_ERR_FAULT, pc, sp, 4u);
	if (m->stack_top - sp - 4u < e->marshal.imp.arg_bytes)
		return fail(err, CFM_M68K_ERR_FAULT, pc, m->stack_top, 4u);
	m->serving_sp[depth] = sp;
	ret_pc = get32(guest(m, sp));
	unmarshal_args(m, sp, &e->marshal, args);
	if (e->marshal.imp.result == CFM_M68K_RES_HIDDEN) {
		void *dummy;

		hidden_ptr = get32(guest(m, sp + 4u));
		st = check_guest_access(m, hidden_ptr, e->marshal.imp.result_size, 1, &dummy, err);
		if (st != CFM_M68K_OK) {
			err->pc = ret_pc;
			return st;
		}
	} else if (e->marshal.imp.result == CFM_M68K_RES_STACK && e->marshal.imp.result_by_pointer == 1u) {
		void *dummy;
		uint32_t rptr = get32(guest(m, sp + 4u + e->marshal.imp.result_offset));

		st = check_guest_access(m, rptr, e->marshal.imp.result_size, 1, &dummy, err);
		if (st != CFM_M68K_OK) {
			err->pc = ret_pc;
			return st;
		}
	}
	memset(&res, 0, sizeof res);
	if (e->routine != NULL) {
		uint32_t bargs[CFM_BRIDGE_ARGS];
		uint32_t bres = 0;
		const char *bmsg;
		unsigned j;

		memset(bargs, 0, sizeof bargs);
		for (j = 0; j < e->marshal.imp.nslots; j++)
			bargs[j] = args[j].scalar;
		if (e->marshal.imp.variadic) {
			uint32_t extra = sp + 4u + e->marshal.imp.arg_bytes;
			for (; j < CFM_BRIDGE_ARGS && m->stack_top - extra >= 4u; j++, extra += 4u)
				bargs[j] = get32(guest(m, extra));
		}
		if (m->bridge_env == NULL)
			return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id, e->library, e->symbol,
				"no bridge environment");
		bmsg = cfm_bridge_call(m->bridge_env, e->routine, bargs, &bres);
		if (bmsg != NULL)
			return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id, e->library, e->symbol,
				bmsg);
		res.scalar = bres;
	} else if (m->dispatch == NULL) {
#if defined(__powerpc__) || defined(__ppc__)
		st = ppc_native_dispatch(e, args, ret_pc, stub_id, &res, err);
		if (st != CFM_M68K_OK)
			return st;
#else
		return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, ret_pc, e->target, stub_id, e->library, e->symbol,
			"no import dispatcher attached");
#endif
	} else {
		fail(err, CFM_M68K_OK, ret_pc, 0, stub_id);
		st = m->dispatch(m->dispatch_ctx, e->library, e->symbol, e->target, args, e->marshal.imp.nslots,
			sp + 4u + e->marshal.imp.arg_bytes, hidden_ptr, &res, err);
		if (st != CFM_M68K_OK) {
			if (err->pc == 0)
				err->pc = ret_pc;
			if (err->library == NULL || err->symbol == NULL)
				fail_dispatch(err, st, err->pc, err->address, stub_id, e->library, e->symbol,
					err->detail[0] ? err->detail : "dispatcher failed");
			else
				err->status = st;
			return st;
		}
	}
	st = store_result(m, regs, sp, ret_pc, e, hidden_ptr, &res, err);
	if (st != CFM_M68K_OK)
		return st;
	new_sp = sp + 4u + e->marshal.imp.callee_pops;
	put32(regs + offsetof(struct m68k_regs, a) + 4 * 7, new_sp);
	sr = get16(regs + offsetof(struct m68k_regs, sr));
	put32(regs + (sr & SR_SUPERVISOR ? offsetof(struct m68k_regs, ssp) : offsetof(struct m68k_regs, usp)), new_sp);
	put32(regs + offsetof(struct m68k_regs, pc), ret_pc);
	return CFM_M68K_OK;
}

uint32_t cfm_m68k_stack(const struct cfm_m68k *m)
{
	return m->depth == 0 ? m->stack_top : m->serving_sp[m->depth - 1];
}

uint32_t cfm_m68k_return_address(const struct cfm_m68k *m)
{
	return m->stubs;
}

uint32_t cfm_m68k_native_address(const struct cfm_m68k *m, uint32_t n)
{
	return m->stubs + 2 * n;
}

/* Runs the registers block of run number m->depth - 1 until the run returns; the registers are left in the block */
static enum cfm_m68k_status run_block(struct cfm_m68k *m, struct cfm_m68k_error *err)
{
	unsigned depth = m->depth - 1;

	for (;;) {
		uint32_t event;

		if (m->halted)  /* a nested run of a serve hook halted the CPU, and the hook went on: the outer run does not */
			return fail(err, CFM_M68K_ERR_CPU_HALTED, m->halted_pc, m->halted_pc, 0);
		event = m68k_run(m->ctx, regs_at(m, depth), 0);
		uint32_t pc = get32(guest(m, regs_at(m, depth)) + offsetof(struct m68k_regs, pc));

		if (pc >= m->entry && pc < m->entry + ENTRY_BYTES)
			pc = 0;
		switch (M68K_EVENT_KIND(event)) {
		case M68K_EVENT_RETURN:
			return CFM_M68K_OK;
		case M68K_EVENT_FAULT:
			return fail(err, CFM_M68K_ERR_FAULT, pc, m68k_fault_address(m->ctx), M68K_EVENT_ARG(event));
		case M68K_EVENT_NATIVE: {
			uint32_t stub = M68K_EVENT_ARG(event);
			const struct cfm_m68k_stub_entry *import = stub >= CFM_M68K_FIRST_NATIVE ? cfm_m68k_find_stub(m, stub) : NULL;

			if (import != NULL) {
				if (handle_native_stub(m, depth, import, stub, pc, err) != CFM_M68K_OK)
					return err->status;
			} else if (m->hooks.serve == NULL) {
				if (stub < CFM_M68K_FIRST_NATIVE)
					return fail(err, CFM_M68K_ERR_EXCEPTION, exception_pc(m, depth), 0, stub);
				return fail(err, CFM_M68K_ERR_NATIVE, pc, 0, stub);
			} else {
				struct cfm_m68k_cpu cpu;
				const char *why = NULL;
				int r;

				load_cpu(m, depth, &cpu);
				m->serving_sp[depth] = cpu.a[7];
				r = m->hooks.serve(m->hooks.ctx, m, stub, &cpu, &why);
				if (r != CFM_M68K_SERVE_RESUME) {
					fail(err, CFM_M68K_ERR_STOPPED, pc, 0, stub);
					snprintf(err->text, sizeof err->text, "%s", why != NULL ? why : "stopped");
					return CFM_M68K_ERR_STOPPED;
				}
				resume_cpu(m, depth, &cpu);
			}
			break;
		}
		case M68K_EVENT_HALT:
			return fail(err, CFM_M68K_ERR_HALT, pc, pc, 0);
		case M68K_EVENT_POLL:  /* a run with no budget gives POLL only for a CPU that a double bus fault halted: it is never run again */
			m->halted = 1;
			m->halted_pc = pc;
			return fail(err, CFM_M68K_ERR_CPU_HALTED, pc, pc, 0);
		default:
			return fail(err, CFM_M68K_ERR_EVENT, pc, 0, event);
		}
	}
}

/* Import stubs and hooks.serve both number native stubs from CFM_M68K_FIRST_NATIVE: an engine has one or the other */
static int import_stubs_meet_hook(const struct cfm_m68k *m)
{
	return m->nimport_stubs != 0 && m->hooks.serve != NULL;
}

enum cfm_m68k_status cfm_m68k_exec(struct cfm_m68k *m, struct cfm_m68k_cpu *cpu, struct cfm_m68k_error *err)
{
	enum cfm_m68k_status st;

	if (m->depth >= CFM_M68K_MAX_DEPTH)
		return fail(err, CFM_M68K_ERR_DEPTH, 0, 0, m->depth);
	if (import_stubs_meet_hook(m))
		return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, 0, 0, 0, NULL, NULL, "import stubs and a serve hook on one engine");
	if (m->halted)
		return fail(err, CFM_M68K_ERR_CPU_HALTED, m->halted_pc, m->halted_pc, 0);
	store_cpu(m, m->depth, cpu);
	m->depth++;
	st = run_block(m, err);
	if (st == CFM_M68K_OK)
		load_cpu(m, m->depth - 1, cpu);
	m->depth--;
	return st;
}

enum cfm_m68k_status cfm_m68k_call(struct cfm_m68k *m, uint32_t tvect, const uint32_t *args, unsigned nargs,
	uint32_t result_ptr, uint32_t *d0, struct cfm_m68k_error *err)
{
	uint32_t sp = cfm_m68k_stack(m);
	unsigned i;
	enum cfm_m68k_status st;
	struct cfm_m68k_cpu cpu;

	if (nargs > CFM_M68K_MAX_ARGS)
		return fail(err, CFM_M68K_ERR_ARGS, 0, 0, nargs);
	if (tvect < M68K_LOWMEM_SIZE || tvect > UINT32_MAX - 7u
		|| (tvect < m->region_address + m->region_length && tvect + 8u > m->region_address))
		return fail(err, CFM_M68K_ERR_FAULT, 0, tvect, 4);
	if (m->depth >= CFM_M68K_MAX_DEPTH)
		return fail(err, CFM_M68K_ERR_DEPTH, 0, 0, m->depth);
	if (import_stubs_meet_hook(m))
		return fail_dispatch(err, CFM_M68K_ERR_DISPATCH, 0, 0, 0, NULL, NULL, "import stubs and a serve hook on one engine");
	if (m->halted)
		return fail(err, CFM_M68K_ERR_CPU_HALTED, m->halted_pc, m->halted_pc, 0);
	/* p. 5-5, 5-7: right to left, the hidden result pointer after every visible argument, the return address last */
	for (i = nargs; i > 0; i--) {
		sp -= 4;
		put32(guest(m, sp), args[i - 1]);
	}
	if (result_ptr != 0) {
		sp -= 4;
		put32(guest(m, sp), result_ptr);
	}
	sp -= 4;
	put32(guest(m, sp), m->stubs);
	load_registers(m, sp, tvect);
	m->depth++;
	st = run_block(m, err);
	if (st == CFM_M68K_OK) {
		load_cpu(m, m->depth - 1, &cpu);
		*d0 = cpu.d[0];
	}
	m->depth--;
	return st;
}

static const char *vector_name(uint32_t v)
{
	switch (v) {
	case 2: return "bus error";
	case 3: return "address error";
	case 4: return "illegal instruction";
	case 5: return "zero divide";
	case 6: return "CHK";
	case 7: return "TRAPcc";
	case 8: return "privilege violation";
	case 9: return "trace";
	case 10: return "line 1010, a trap word";
	case 11: return "line 1111";
	}
	return v >= 32 && v < 48 ? "TRAP #n" : "other";
}

int cfm_m68k_error_message(const struct cfm_m68k_error *e, char *buf, size_t cap)
{
	switch (e->status) {
	case CFM_M68K_OK:
		return snprintf(buf, cap, "no error");
	case CFM_M68K_ERR_MODEL:
		return snprintf(buf, cap, "CFM-68K fragments need a 68020 or later (Mac OS Runtime Architectures, p. 3-10), "
			"and CPU model %u is a 68000 or a 68010", (unsigned)e->value);
	case CFM_M68K_ERR_MEMORY:
		return snprintf(buf, cap, "cannot map %u bytes for the 68k engine", (unsigned)e->value);
	case CFM_M68K_ERR_ADDRESS:
		return snprintf(buf, cap, "cannot use the address 0x%08X for the 68k engine: %s", (unsigned)e->value, e->detail);
	case CFM_M68K_ERR_PROTECT:
		return snprintf(buf, cap, "cannot protect the guard page and the stubs of the %u bytes of the 68k engine",
			(unsigned)e->value);
	case CFM_M68K_ERR_CREATE:
		return snprintf(buf, cap, "cannot create the 68k engine for CPU model %u", (unsigned)e->value);
	case CFM_M68K_ERR_ARGS:
		return snprintf(buf, cap, "%u arguments, more than the %u that a call takes", (unsigned)e->value, CFM_M68K_MAX_ARGS);
	case CFM_M68K_ERR_DEPTH:
		return snprintf(buf, cap, "calls of 68k code are nested %u deep, no more are served", (unsigned)e->value);
	case CFM_M68K_ERR_FAULT:
		if ((e->value & 0xFF) == 0 && e->address == 0)  /* the bridged engine's refusal (cfm_m68k_stub.c): no guest access */
			return snprintf(buf, cap, "the 68k engine refused to run the code at 0x%08x (its reason is on stderr)", (unsigned)e->pc);
		return snprintf(buf, cap, "68k code at 0x%08x made a %u-byte %s at 0x%08x, which is not mapped or not accessible",
			(unsigned)e->pc, (unsigned)(e->value & 0xFF), (e->value & M68K_FAULT_WRITE) ? "write" : "read",
			(unsigned)e->address);
	case CFM_M68K_ERR_EXCEPTION:
		return snprintf(buf, cap, "68k code at 0x%08x raised exception vector %u (%s)", (unsigned)e->pc, (unsigned)e->value,
			vector_name(e->value));
	case CFM_M68K_ERR_NATIVE:
		return snprintf(buf, cap, "68k code at 0x%08x called native routine %u, which is not served", (unsigned)e->pc,
			(unsigned)e->value);
	case CFM_M68K_ERR_HALT:
		return snprintf(buf, cap, "68k code executed STOP at 0x%08x and nothing can wake it", (unsigned)e->address);
	case CFM_M68K_ERR_CPU_HALTED:
		return snprintf(buf, cap, "68k code halted its CPU with a double bus fault at 0x%08x (the MMU was on); nothing can run after that",
			(unsigned)e->address);
	case CFM_M68K_ERR_STOPPED:
		return snprintf(buf, cap, "68k code at 0x%08x: %s", (unsigned)e->pc, e->text);
	case CFM_M68K_ERR_EVENT:
		return snprintf(buf, cap, "the 68k engine ended the run with the unexpected event 0x%08x", (unsigned)e->value);
	case CFM_M68K_ERR_DISPATCH:
		return snprintf(buf, cap, "68k code at 0x%08x failed calling \"%s\" in \"%s\"%s%s",
			(unsigned)e->pc, e->symbol != NULL ? e->symbol : "?", e->library != NULL ? e->library : "?",
			e->detail[0] ? ": " : "", e->detail);
	}
	return snprintf(buf, cap, "unknown error");
}

void cfm_m68k_attach(struct cfm_m68k *m, struct cfm_host *host)
{
	host->runs_m68k = 1;
	host->m68k_ctx = m;
	host->m68k_call = cfm_m68k_host_call;
	host->m68k_call0 = cfm_m68k_host_call0;
	host->m68k_stub = cfm_m68k_host_stub;
}

void cfm_m68k_attach_dual(struct cfm_host *host, struct cfm_m68k *m)
{
	host->runs_m68k = 0;
	host->m68k_ctx = m;
	host->m68k_call = cfm_m68k_host_call;
	host->m68k_call0 = cfm_m68k_host_call0;
	host->m68k_stub = cfm_m68k_host_stub;
}

static uint32_t host_call(void *ctx, uint32_t tvect, const uint32_t *args, unsigned nargs)
{
	struct cfm_m68k *m = ctx;
	struct cfm_m68k_error err;
	char msg[256];
	uint32_t d0 = 0;

	if (m == NULL || m->ctx == NULL) {
		fprintf(stderr, "LaunchCFMApp: a CFM-68K routine was called with no 68k engine attached\n");
		exit(1);
	}
	if (cfm_m68k_call(m, tvect, args, nargs, 0, &d0, &err) != CFM_M68K_OK) {
		cfm_m68k_error_message(&err, msg, sizeof msg);
		fprintf(stderr, "LaunchCFMApp: %s\n", msg);
		exit(1);
	}
	return d0;
}

uint32_t cfm_m68k_host_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	return host_call(ctx, tvect, &arg, 1);
}

uint32_t cfm_m68k_host_call0(void *ctx, uint32_t tvect)
{
	return host_call(ctx, tvect, NULL, 0);
}
