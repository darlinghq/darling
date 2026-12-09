/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "cfm_m68k_internal.h"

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

static uint32_t get32(const uint8_t *p)
{
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* the host address of the guest address a, which lies in the region */
static uint8_t *guest(const struct cfm_m68k *m, uint32_t a)
{
	return m->region + (a - m->region_address);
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

static uint32_t round_up(uint32_t n, uint32_t to)
{
	return (n + to - 1) / to * to;
}

/* MOVEA.L (A1),A5; JMP ([-4,A1]): reads both words of {code, A5} inside m68k_run's fault guard and leaves A0..A4, A6, D0..D7, CCR alone */
static void write_entry(uint8_t *p)
{
	put16(p, 0x2A51u); put16(p + 2, 0x4EF1u); put16(p + 4, 0x0161u); put16(p + 6, 0xFFFCu);
}

static uint16_t get16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] << 8 | p[1]);
}

enum cfm_m68k_status cfm_m68k_open_config(struct cfm_m68k *m, const struct cfm_host *host, const struct cfm_m68k_config *c,
	struct cfm_m68k_error *err)
{
	uint32_t stack_len, lowmem_at, stubs_at, ro_at, regs_at, length, i, lowmem, nstubs;

	memset(m, 0, sizeof *m);
	m->probe_pipe[0] = -1;
	m->probe_pipe[1] = -1;
	if (c->model == M68K_MODEL_68000 || c->model == M68K_MODEL_68010)
		return fail(err, CFM_M68K_ERR_MODEL, 0, 0, c->model);
	if (c->stack_size == 0 || c->stack_size % CFM_PAGE_SIZE != 0 || c->stack_size > 0x40000000u
		|| (c->stubs != 0 && (c->nstubs <= CFM_M68K_FIRST_NATIVE || (c->stubs & 1u) != 0)))
		return fail(err, CFM_M68K_ERR_MEMORY, 0, 0, c->stack_size);
	stack_len = round_up(c->stack_size, PIECE);
	lowmem_at = STACK_AT + stack_len;
	stubs_at = lowmem_at + (c->lowmem != 0 ? 0 : PIECE);
	ro_at = stubs_at + (c->stubs != 0 ? 0 : PIECE);
	regs_at = ro_at + PIECE;
	m->host = host;
	length = regs_at + CFM_PAGE_SIZE;
	m->region_length = length;
	if (!host->map(host->ctx, length, &m->region, &m->region_address)) {
		m->region = NULL;
		return fail(err, CFM_M68K_ERR_MEMORY, 0, 0, length);
	}
	if ((uint64_t)m->region_address + m->region_length > UINT32_MAX) {  /* stack_top would be 0 */
		cfm_m68k_close(m);
		return fail(err, CFM_M68K_ERR_MEMORY, 0, 0, length);
	}
	m->model = c->model;
	m->stack_top = m->region_address + lowmem_at;
	m->stubs = c->stubs != 0 ? c->stubs : m->region_address + stubs_at;
	nstubs = c->stubs != 0 ? c->nstubs : PIECE / 2;
	lowmem = c->lowmem != 0 ? c->lowmem : m->region_address + lowmem_at;
	m->vectors = m->region_address + ro_at;
	m->entry = m->vectors + ENTRY_OFF;
	m->regs = m->region_address + regs_at;
	/* every stub is a native routine's entry, stub 0 the return; vector n of the read-only table goes to stub n */
	{
		uint8_t *stub_host = c->stubs == 0 ? m->region + stubs_at : c->stubs_host != NULL ? c->stubs_host : (uint8_t *)(uintptr_t)c->stubs;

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
	m->ctx = m68k_create(c->model, lowmem, m->stubs, nstubs);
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
	if (m->region != NULL && m->host != NULL && m->host->unmap != NULL)
		m->host->unmap(m->host->ctx, m->region, m->region_length);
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
	(void)ctx; (void)library; (void)symbol; (void)target; (void)routine; (void)stub_out;
	return CFM_M68K_STUB_UNKNOWN;
}

/* Probes one guest byte per 4 KiB page via kernel copy_to_user/copy_from_user to reject unmapped or read-only pages safely. */
static int probe_external_page(struct cfm_m68k *m, uint32_t addr, int want_write)
{
	uint8_t *p = (uint8_t *)(uintptr_t)addr;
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
	*host_ptr = (void *)(uintptr_t)addr;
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

/* the registers block of run number depth: 192 bytes each, in the register page */
static uint32_t regs_at(const struct cfm_m68k *m, unsigned depth)
{
	return m->regs + depth * (uint32_t)sizeof(struct m68k_regs);
}

static void store_cpu(struct cfm_m68k *m, unsigned depth, const struct cfm_m68k_cpu *cpu)
{
	uint8_t *r = guest(m, regs_at(m, depth));
	unsigned i;

	memset(r, 0, sizeof(struct m68k_regs));
	for (i = 0; i < 8; i++) {
		put32(r + offsetof(struct m68k_regs, d) + 4 * i, cpu->d[i]);
		put32(r + offsetof(struct m68k_regs, a) + 4 * i, cpu->a[i]);
	}
	put32(r + offsetof(struct m68k_regs, pc), cpu->pc);
	put16(r + offsetof(struct m68k_regs, sr), cpu->sr);
	put32(r + offsetof(struct m68k_regs, ssp), cpu->a[7]);
	put32(r + offsetof(struct m68k_regs, vbr), m->vectors);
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
		uint32_t event = m68k_run(m->ctx, regs_at(m, depth), 0);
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

			if (m->hooks.serve == NULL) {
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
				store_cpu(m, depth, &cpu);
			}
			break;
		}
		case M68K_EVENT_HALT:
			return fail(err, CFM_M68K_ERR_HALT, pc, pc, 0);
		default:
			return fail(err, CFM_M68K_ERR_EVENT, pc, 0, event);
		}
	}
}

enum cfm_m68k_status cfm_m68k_exec(struct cfm_m68k *m, struct cfm_m68k_cpu *cpu, struct cfm_m68k_error *err)
{
	enum cfm_m68k_status st;

	if (m->depth >= CFM_M68K_MAX_DEPTH)
		return fail(err, CFM_M68K_ERR_ARGS, 0, 0, m->depth);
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
		return fail(err, CFM_M68K_ERR_ARGS, 0, 0, m->depth);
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
	case CFM_M68K_ERR_PROTECT:
		return snprintf(buf, cap, "cannot protect the guard page and the stubs of the %u bytes of the 68k engine",
			(unsigned)e->value);
	case CFM_M68K_ERR_CREATE:
		return snprintf(buf, cap, "cannot create the 68k engine for CPU model %u", (unsigned)e->value);
	case CFM_M68K_ERR_ARGS:
		return snprintf(buf, cap, "%u arguments, more than the %u that a call takes", (unsigned)e->value, CFM_M68K_MAX_ARGS);
	case CFM_M68K_ERR_FAULT:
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
	host->m68k_stub = cfm_m68k_host_stub;
}

void cfm_m68k_attach_dual(struct cfm_host *host, struct cfm_m68k *m)
{
	host->runs_m68k = 0;
	host->m68k_ctx = m;
	host->m68k_call = cfm_m68k_host_call;
	host->m68k_stub = cfm_m68k_host_stub;
}

uint32_t cfm_m68k_host_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	struct cfm_m68k *m = ctx;
	struct cfm_m68k_error err;
	char msg[256];
	uint32_t d0 = 0;

	if (m == NULL || m->ctx == NULL) {
		fprintf(stderr, "LaunchCFMApp: a CFM-68K routine was called with no 68k engine attached\n");
		exit(1);
	}
	if (cfm_m68k_call(m, tvect, &arg, 1, 0, &d0, &err) != CFM_M68K_OK) {
		cfm_m68k_error_message(&err, msg, sizeof msg);
		fprintf(stderr, "LaunchCFMApp: %s\n", msg);
		exit(1);
	}
	return d0;
}
