/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_m68k.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The region, from its lowest address. The pieces that need their own protection are multiples of 64 KiB, so that they
   are whole pages whatever the host's page size is (4, 16 or 64 KiB). */
#define PIECE 0x10000u
#define GUARD_AT 0u
#define STACK_AT (GUARD_AT + PIECE)
#define ILLEGAL 0x4AFCu
#define SR_SUPERVISOR 0x2000u  /* classic Mac OS ran its programs in supervisor mode */
#define VECTOR_COUNT 256u
#define ENTRY_OFF 0x400u
#define ENTRY_BYTES 8u

static struct cfm_m68k *host_engine;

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

enum cfm_m68k_status cfm_m68k_open(struct cfm_m68k *m, const struct cfm_host *host, uint32_t model, uint32_t stack_size,
	struct cfm_m68k_error *err)
{
	uint32_t stack_len, lowmem_at, stubs_at, ro_at, regs_at, length, i;

	memset(m, 0, sizeof *m);
	if (model == M68K_MODEL_68000 || model == M68K_MODEL_68010)
		return fail(err, CFM_M68K_ERR_MODEL, 0, 0, model);
	if (stack_size == 0 || stack_size % CFM_PAGE_SIZE != 0 || stack_size > 0x40000000u)
		return fail(err, CFM_M68K_ERR_MEMORY, 0, 0, stack_size);
	stack_len = round_up(stack_size, PIECE);
	lowmem_at = STACK_AT + stack_len;
	stubs_at = lowmem_at + PIECE;
	ro_at = stubs_at + PIECE;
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
	m->model = model;
	m->stack_top = m->region_address + lowmem_at;
	m->stubs = m->region_address + stubs_at;
	m->vectors = m->region_address + ro_at;
	m->entry = m->vectors + ENTRY_OFF;
	m->regs = m->region_address + regs_at;
	/* every stub is a native routine's entry, stub 0 the return; vector n of the read-only table goes to stub n */
	for (i = 0; i < PIECE / 2; i++)
		put16(m->region + stubs_at + 2 * i, ILLEGAL);
	for (i = 2; i < VECTOR_COUNT; i++)
		put32(m->region + ro_at + 4 * i, m->stubs + 2 * i);
	write_entry(guest(m, m->entry));
	/* the guard page faults on stack underflow; the stubs, VBR table and entry trampoline are read-only even to supervisor code */
	if (!host->protect(host->ctx, m->region + GUARD_AT, PIECE, 0)
		|| !host->protect(host->ctx, m->region + stubs_at, 2 * PIECE, CFM_PROT_READ)) {
		cfm_m68k_close(m);
		return fail(err, CFM_M68K_ERR_PROTECT, 0, 0, length);
	}
	m->ctx = m68k_create(model, m->region_address + lowmem_at, m->stubs, PIECE / 2);
	if (m->ctx == NULL) {
		cfm_m68k_close(m);
		return fail(err, CFM_M68K_ERR_CREATE, 0, 0, model);
	}
	return CFM_M68K_OK;
}

void cfm_m68k_close(struct cfm_m68k *m)
{
	if (m->ctx != NULL)
		m68k_destroy(m->ctx);
	if (m->region != NULL && m->host->unmap != NULL)
		m->host->unmap(m->host->ctx, m->region, m->region_length);
	if (host_engine == m)
		host_engine = NULL;
	memset(m, 0, sizeof *m);
}

/* the registers of a fresh routine call: all zero but SR, A7, A1 (tvect + 4), VBR and pc (the entry trampoline) */
static void load_registers(struct cfm_m68k *m, uint32_t sp, uint32_t tvect)
{
	uint8_t *r = guest(m, m->regs);

	memset(r, 0, sizeof(struct m68k_regs));
	put32(r + offsetof(struct m68k_regs, a) + 4 * 1, tvect + 4);
	put32(r + offsetof(struct m68k_regs, a) + 4 * 7, sp);
	put32(r + offsetof(struct m68k_regs, pc), m->entry);
	put16(r + offsetof(struct m68k_regs, sr), SR_SUPERVISOR);
	put32(r + offsetof(struct m68k_regs, ssp), sp);
	put32(r + offsetof(struct m68k_regs, vbr), m->vectors);
}

/* The pc in the 6-byte exception frame on the stack (SR, then pc), or 0 if [sp, sp + 6) does not lie inside the stack */
static uint32_t exception_pc(const struct cfm_m68k *m)
{
	uint32_t sp = get32(guest(m, m->regs) + offsetof(struct m68k_regs, a) + 4 * 7);
	uint32_t stack_base = m->region_address + STACK_AT;

	if (sp < stack_base || sp > m->stack_top - 6u)
		return 0;
	return get32(guest(m, sp + 2));
}

enum cfm_m68k_status cfm_m68k_call(struct cfm_m68k *m, uint32_t tvect, const uint32_t *args, unsigned nargs,
	uint32_t result_ptr, uint32_t *d0, struct cfm_m68k_error *err)
{
	uint32_t sp = m->stack_top, event, pc;
	unsigned i;

	if (nargs > CFM_M68K_MAX_ARGS)
		return fail(err, CFM_M68K_ERR_ARGS, 0, 0, nargs);
	if (tvect < M68K_LOWMEM_SIZE || tvect > UINT32_MAX - 7u
		|| (tvect < m->region_address + m->region_length && tvect + 8u > m->region_address))
		return fail(err, CFM_M68K_ERR_FAULT, 0, tvect, 4);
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
	event = m68k_run(m->ctx, m->regs, 0);
	pc = get32(guest(m, m->regs) + offsetof(struct m68k_regs, pc));
	if (pc >= m->entry && pc < m->entry + ENTRY_BYTES)
		pc = 0;
	switch (M68K_EVENT_KIND(event)) {
	case M68K_EVENT_RETURN:
		*d0 = get32(guest(m, m->regs) + offsetof(struct m68k_regs, d));
		return CFM_M68K_OK;
	case M68K_EVENT_FAULT:
		return fail(err, CFM_M68K_ERR_FAULT, pc, m68k_fault_address(m->ctx), M68K_EVENT_ARG(event));
	case M68K_EVENT_NATIVE:
		if (M68K_EVENT_ARG(event) < CFM_M68K_FIRST_NATIVE)
			return fail(err, CFM_M68K_ERR_EXCEPTION, exception_pc(m), 0, M68K_EVENT_ARG(event));
		return fail(err, CFM_M68K_ERR_NATIVE, pc, 0, M68K_EVENT_ARG(event));
	case M68K_EVENT_HALT:
		return fail(err, CFM_M68K_ERR_HALT, pc, pc, 0);
	default:
		return fail(err, CFM_M68K_ERR_EVENT, pc, 0, event);
	}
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
	case CFM_M68K_ERR_EVENT:
		return snprintf(buf, cap, "the 68k engine ended the run with the unexpected event 0x%08x", (unsigned)e->value);
	}
	return snprintf(buf, cap, "unknown error");
}

void cfm_m68k_attach(struct cfm_m68k *m, struct cfm_host *host)
{
	host_engine = m;
	host->runs_m68k = 1;
}

uint32_t cfm_m68k_host_call(uint32_t tvect, uint32_t arg)
{
	struct cfm_m68k_error err;
	char msg[256];
	uint32_t d0 = 0;

	if (host_engine == NULL) {
		fprintf(stderr, "LaunchCFMApp: a CFM-68K routine was called with no 68k engine attached\n");
		exit(1);
	}
	if (cfm_m68k_call(host_engine, tvect, &arg, 1, 0, &d0, &err) != CFM_M68K_OK) {
		cfm_m68k_error_message(&err, msg, sizeof msg);
		fprintf(stderr, "LaunchCFMApp: %s\n", msg);
		exit(1);
	}
	return d0;
}
