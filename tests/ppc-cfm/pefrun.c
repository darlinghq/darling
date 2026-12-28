/* SPDX-License-Identifier: GPL-3.0-only */
/* The PEF run harness's cfm_host; see pefrun.h.

   Calls follow "Mac OS Runtime Architectures" ch. 2 and 4: a routine is reached through its transition vector
   {entry, TOC base}; the caller loads r2 from the vector's second word, enters at the first, and LR returns to a
   trap. An import is a stub, `li r0,id; sc; blr`, whose sc the harness handles (write goes into a buffer); the
   core gives it the vector {stub, 0}, so r2 is 0 after the call and only the fixture's own restore from 20(SP),
   the CFM caller's duty, puts it back.

   The real LaunchCFMApp differs from this host in three places: dlsym of libSystem instead of the stub, mmap
   instead of the arena, and cfm_call.s (which also builds the fragment initialization block) instead of
   host_call. */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "pefrun.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include "cfm_bridge.h"
#include "cfm_gate.h"
#include "cfm_libmap.h"
#include "cfm_low_probe.h"
#include "emu/ppc/emu_ppc_backend.h"

#define PEFRUN_WINDOW_BYTES ((uint64_t)1 << 32)

uint32_t darling_ppc_abi_version(void);
void darling_ppc_run(struct emu_ppc_cpu *cpu, const struct emu_ppc_host_ops *ops);
void darling_ppc_invalidate(uint64_t start, uint64_t length);
void darling_ppc_protect(uint64_t start, uint64_t length, int prot);

/* One flat arena at a fixed guest address (a guest address is a host address): the return trap, the stubs and
   vectors, the sections, and the stack at the top. */
#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"

enum {
	ARENA_BASE = 0x30000000u, STACK_SIZE = 0x10000u,
	RETURN_TRAP = ARENA_BASE, STUBS_AT = ARENA_BASE + 0x100, TVECTS_AT = ARENA_BASE + 0x4000,  /* 1008 stubs, 2048 vectors */
	SECTIONS_AT = ARENA_BASE + 0x8000,
	TRAP_WRITE = 1, TRAP_QSORT = 2, TRAP_NOWHERE = 3, TRAP_RETURN = 0x100,  /* the r0 of the harness's sc; unrelated to Darwin's numbers */
	TRAP_BRIDGE = 0x200,  /* + the index of the bridge routine in bridges */
	TRAP_NATIVE = 0x300,  /* + the index of the entry in natives */
	INSN_LI_R0 = 0x38000000, INSN_LI_R2_0 = 0x38400000, INSN_SC = 0x44000002, INSN_BLR = 0x4E800020,
	SENTINEL = 0x5E5E5E5Eu,  /* what r4 to r11 hold on entry, to see that the guest ran */
	MACHO_R2 = ARENA_BASE + 0x80, MACHO_R12 = 0x3AD0C012u,  /* what a Mach-O caller leaves in r2 (an address, in no
		section) and r12: nobody's vector */
};

#define NATIVE_JUNK 0xDEADC0DEu  /* what a native function leaves in the volatile registers */

struct pefrun pefrun;
static uint8_t *arena;
static uintptr_t window_base;
static uint32_t arena_size;
static uint32_t stub_next, tvect_next, section_next, host_page, resets;
static int returned;
static char fault[160];
static const struct cfm_bridge_routine *bridges[PEFRUN_MAX_BRIDGES];
static unsigned bridge_count;
static struct cfm_bridge_env *bridge_env;
static uint32_t bridge_r1;  /* r1 of the guest call that is inside a bridge routine */
static struct { pefrun_native fn; void *ctx; } natives[PEFRUN_MAX_BRIDGES];
static unsigned native_count;

uint32_t pefrun_be32(const uint8_t *p)
{
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

void pefrun_put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

static uint32_t round_up(uint32_t n, uint32_t to)
{
	return (n + to - 1) / to * to;
}

static int in_arena(uint32_t guest, uint32_t len)
{
	return guest >= ARENA_BASE && len <= arena_size && guest - ARENA_BASE <= arena_size - len;
}

uint8_t *pefrun_host(uint32_t guest)
{
	return arena + (guest - ARENA_BASE);
}

/* the top of the stack: 16-byte aligned, with a 64 byte frame above it */
static uint32_t stack_top(void)
{
	return ARENA_BASE + arena_size - 64;
}

/* $PEFRUN_WINDOW: 1 for a guest that must be in a window, 0 for none asked for, -1 for a value that is neither */
static int window_asked(void)
{
	const char *env = getenv("PEFRUN_WINDOW");

	if (env == NULL || *env == 0 || strcmp(env, "0") == 0)
		return 0;
	if (strcmp(env, "1") == 0)
		return 1;
	fprintf(stderr, "pefrun: PEFRUN_WINDOW is not 0 or 1: %s\n", env);
	return -1;
}

int pefrun_init_size(uint32_t arena_bytes)
{
	void *mem = MAP_FAILED;
	int window = window_asked();

	host_page = (uint32_t)sysconf(_SC_PAGESIZE);
	if (arena != NULL || arena_bytes < PEFRUN_MIN_ARENA || arena_bytes > PEFRUN_MAX_ARENA || arena_bytes % host_page != 0)
		return 0;
	if (window < 0)
		return 0;
	if (darling_ppc_abi_version() != EMU_PPC_BACKEND_ABI_VERSION)
		return 0;
#ifdef MAP_FIXED_NOREPLACE
	if (!window && cfm_test_probe_low_space(ARENA_BASE)) {
		mem = mmap((void *)(uintptr_t)ARENA_BASE, arena_bytes, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANON | MAP_FIXED_NOREPLACE, -1, 0);
		if (mem != (void *)(uintptr_t)ARENA_BASE) {
			if (mem != MAP_FAILED)
				munmap(mem, arena_bytes);
			mem = MAP_FAILED;
		}
	}
#endif
	if (mem == MAP_FAILED) {
		size_t win_bytes;
		void *win;
		uintptr_t base;

		if (PEFRUN_WINDOW_BYTES > SIZE_MAX - host_page)
			return 0;
		win_bytes = (size_t)(PEFRUN_WINDOW_BYTES + host_page);
		win = mmap(NULL, win_bytes, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
		if (win == MAP_FAILED)
			return 0;
		base = (uintptr_t)win;
		if (base <= UINT32_MAX || (base & 4095u) != 0
			|| UINTPTR_MAX - base < PEFRUN_WINDOW_BYTES + 4095u
			|| !darling_ppc_set_guest_base(base, 1)
			|| darling_ppc_guest_base() != base) {
			munmap(win, win_bytes);
			return 0;
		}
		mem = mmap((void *)(base + ARENA_BASE), arena_bytes, PROT_READ | PROT_WRITE,
			MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
		if (mem != (void *)(base + ARENA_BASE)) {
			darling_ppc_set_guest_base(0, 0);
			munmap(win, win_bytes);
			return 0;
		}
		window_base = base;
	}
	arena = mem;
	arena_size = arena_bytes;
	pefrun_reset();
	return 1;
}

int pefrun_init(void)
{
	const char *env = getenv("PEFRUN_ARENA_BYTES");
	char *end;
	unsigned long n;

	if (env == NULL || *env == 0)
		return pefrun_init_size(PEFRUN_DEFAULT_ARENA);
	n = strtoul(env, &end, 10);
	if (*end != 0 || n > UINT32_MAX) {
		fprintf(stderr, "pefrun: PEFRUN_ARENA_BYTES is not a number of bytes: %s\n", env);
		return 0;
	}
	return pefrun_init_size((uint32_t)n);
}

void pefrun_reset(void)
{
	unsigned i;

	for (i = 0; i < pefrun.region_count; i++)  /* the last fragment's regions were protected */
		mprotect(pefrun.regions[i].host, round_up(pefrun.regions[i].length, host_page), PROT_READ | PROT_WRITE);
	darling_ppc_protect((uint64_t)(uintptr_t)arena, arena_size, PROT_READ | PROT_WRITE);
	memset(arena, 0, arena_size);
	memset(&pefrun, 0, sizeof pefrun);
	bridge_count = 0;
	native_count = 0;
	bridge_env = NULL;
	stub_next = STUBS_AT;
	tvect_next = TVECTS_AT;
	/* each fragment starts its sections elsewhere, so that no check can pass on a constant r2 */
	section_next = SECTIONS_AT + (resets++ % 16) * 0x2000;
	pefrun_put32(pefrun_host(RETURN_TRAP), INSN_LI_R0 | TRAP_RETURN);
	pefrun_put32(pefrun_host(RETURN_TRAP + 4), INSN_SC);
	darling_ppc_invalidate((uint64_t)(uintptr_t)arena, arena_size);
}

/* The record has room for the fixtures; running out is the harness's bug, not a result */
static void full(const char *what)
{
	fprintf(stderr, "pefrun: too many %s\n", what);
	exit(2);
}

/* ---- the backend's callbacks ---- */

/* Any address in the arena, read-only regions included: a routine that writes into one dies of the host's fault, as
   the real launcher would of the guest's */
static uint8_t *bridge_guest(void *ctx, uint32_t address, uint32_t length)
{
	(void)ctx;
	return in_arena(address, length) ? pefrun_host(address) : NULL;
}

void pefrun_set_bridge_env(struct cfm_bridge_env *env)
{
	bridge_env = env;
	env->guest = bridge_guest;
}

/* A bridge routine is called as the PowerPC calling convention says: arguments in r3 to r10, the result in r3 */
static enum emu_ppc_next on_bridge_call(struct emu_ppc_cpu *cpu, unsigned index)
{
	uint32_t args[CFM_BRIDGE_ARGS], result;
	const char *message;
	unsigned i;

	if (bridge_env == NULL) {
		snprintf(fault, sizeof fault, "bridge routine %s called with no environment", bridges[index]->name);
		return EMU_PPC_STOP;
	}
	if (pefrun.bridge_call_count == PEFRUN_MAX_BRIDGE_CALLS)
		full("bridge calls");
	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		args[i] = cpu->gpr[3 + i];
	pefrun.bridge_calls[pefrun.bridge_call_count] = bridges[index];
	pefrun.bridge_args[pefrun.bridge_call_count++] = args[0];
	result = args[0];
	bridge_r1 = cpu->gpr[1];
	message = cfm_bridge_call(bridge_env, bridges[index], args, &result);
	if (message != NULL) {
		snprintf(fault, sizeof fault, "%s", message);
		return EMU_PPC_STOP;
	}
	cpu->gpr[3] = result;
	return EMU_PPC_CONTINUE;
}

/* A native entry: the guest's r3 to r10 and r1 go to its function, and r3 comes back */
static enum emu_ppc_next on_native_call(struct emu_ppc_cpu *cpu, unsigned index)
{
	uint32_t regs[CFM_BRIDGE_ARGS], result;
	const char *message;
	unsigned i;

	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		regs[i] = cpu->gpr[3 + i];
	result = regs[0];
	bridge_r1 = cpu->gpr[1];
	message = natives[index].fn(natives[index].ctx, regs, &result);
	/* a Mach-O callee may use r0, r2 and r4 to r12 as it likes (ABI, volatile registers): the caller must not rely on them */
	cpu->gpr[0] = cpu->gpr[2] = NATIVE_JUNK;
	for (i = 4; i < 13; i++)
		cpu->gpr[i] = NATIVE_JUNK;
	if (message != NULL) {
		snprintf(fault, sizeof fault, "%s", message);
		return EMU_PPC_STOP;
	}
	cpu->gpr[3] = result;
	return EMU_PPC_CONTINUE;
}

static uint32_t run_guest(uint32_t address, int macho, const uint32_t *args, unsigned nargs, uint32_t r1);

/* qsort(base, n, size, compar) of libSystem, as an insertion sort that calls compar as a Mach-O caller would: the pointer is
   code. Each comparison is a nested guest call below this one's stack. A range outside the arena stops the guest. */
static enum emu_ppc_next on_qsort(struct emu_ppc_cpu *cpu)
{
	uint32_t base = cpu->gpr[3], n = cpu->gpr[4], size = cpu->gpr[5], compar = cpu->gpr[6], r1 = (cpu->gpr[1] - 256) & ~15u;
	uint32_t i, j, k, args[2], result;
	unsigned call;
	uint8_t tmp[64];

	if (size == 0 || size > sizeof tmp || n > 0x10000 || !in_arena(base, n * size)) {
		snprintf(fault, sizeof fault, "qsort of %u elements of %u bytes at 0x%08x is not in the arena", n, size, base);
		return EMU_PPC_STOP;
	}
	for (i = 1; i < n; i++)
		for (j = i; j > 0; j--) {
			args[0] = base + (j - 1) * size;
			args[1] = base + j * size;
			call = pefrun.call_count;
			result = run_guest(compar, 1, args, 2, r1);
			if (!pefrun.calls[call].returned) {  /* run_guest has said why */
				snprintf(fault, sizeof fault, "the comparator of qsort did not return");
				return EMU_PPC_STOP;
			}
			if ((int32_t)result <= 0)
				break;
			for (k = 0; k < size; k++) {
				tmp[k] = pefrun_host(args[0])[k];
				pefrun_host(args[0])[k] = pefrun_host(args[1])[k];
				pefrun_host(args[1])[k] = tmp[k];
			}
		}
	return EMU_PPC_CONTINUE;
}

static enum emu_ppc_next on_system_call(struct emu_ppc_cpu *cpu, uint32_t inst)
{
	uint32_t fd = cpu->gpr[3], buf = cpu->gpr[4], len = cpu->gpr[5];

	(void)inst;
	if (cpu->gpr[0] == TRAP_RETURN) {
		returned = 1;
		return EMU_PPC_STOP;
	}
	if (cpu->gpr[0] >= TRAP_BRIDGE && cpu->gpr[0] - TRAP_BRIDGE < bridge_count)
		return on_bridge_call(cpu, cpu->gpr[0] - TRAP_BRIDGE);
	if (cpu->gpr[0] >= TRAP_NATIVE && cpu->gpr[0] - TRAP_NATIVE < native_count)
		return on_native_call(cpu, cpu->gpr[0] - TRAP_NATIVE);
	if (cpu->gpr[0] == TRAP_QSORT)
		return on_qsort(cpu);
	if (cpu->gpr[0] != TRAP_WRITE) {
		snprintf(fault, sizeof fault, "sc with unknown trap number %u at pc 0x%08x", cpu->gpr[0], cpu->pc);
		return EMU_PPC_STOP;
	}
	/* write(fd, buf, len): the bytes go into pefrun.out; anything else is -1 */
	if ((fd == 1 || fd == 2) && in_arena(buf, len) && len <= sizeof pefrun.out - pefrun.out_len) {
		memcpy(pefrun.out + pefrun.out_len, pefrun_host(buf), len);
		pefrun.out_len += len;
		cpu->gpr[3] = len;
	} else {
		cpu->gpr[3] = 0xFFFFFFFFu;
	}
	return EMU_PPC_CONTINUE;
}

static enum emu_ppc_next on_exception(struct emu_ppc_cpu *cpu, enum emu_ppc_exception kind, uint32_t cause,
	uint32_t address)
{
	snprintf(fault, sizeof fault, "exception %d (cause 0x%x, address 0x%08x) at pc 0x%08x", (int)kind, cause,
		address, cpu->pc);
	return EMU_PPC_STOP;
}

static uint64_t time_base(void)
{
	return 0;
}

static const struct emu_ppc_host_ops ops = { on_system_call, on_exception, time_base };

/* ---- the host ---- */

/* Every region gets host pages of its own, so that protecting one never touches another. The guest page of
   cfm_host.h is 4 KiB and a host's can be 16 KiB. */
static int host_map(void *ctx, uint32_t length, uint8_t **host, uint32_t *address)
{
	uint32_t at = round_up(section_next, host_page), size = round_up(length, host_page);

	(void)ctx;
	if (length == 0 || length % CFM_PAGE_SIZE != 0) {
		fprintf(stderr, "pefrun: map of %u bytes is not a nonzero multiple of the guest page\n", length);
		exit(2);
	}
	if (pefrun.region_count == PEFRUN_MAX_REGIONS)
		full("regions");
	if (!in_arena(at, size) || at + size > ARENA_BASE + arena_size - STACK_SIZE)
		return 0;
	*host = pefrun_host(at);
	*address = at;
	pefrun.regions[pefrun.region_count].host = *host;
	pefrun.regions[pefrun.region_count].length = length;
	pefrun.regions[pefrun.region_count++].prot = CFM_PROT_READ | CFM_PROT_WRITE;
	section_next = at + size;
	return 1;
}

static int to_posix_prot(unsigned prot)
{
	return (prot & CFM_PROT_READ ? PROT_READ : 0) | (prot & CFM_PROT_WRITE ? PROT_WRITE : 0)
		| (prot & CFM_PROT_EXEC ? PROT_EXEC : 0);
}

static int to_host_prot(unsigned prot)
{
	int mprot = to_posix_prot(prot);

#if defined(__APPLE__) && defined(__arm64__)
	/* Apple Silicon W^X forbids RWX on non-MAP_JIT anon pages; emulated guest code is data. */
	if (window_base != 0 && (prot & (CFM_PROT_WRITE | CFM_PROT_EXEC)) == (CFM_PROT_WRITE | CFM_PROT_EXEC))
		mprot &= ~PROT_EXEC;
#endif
	return mprot;
}

/* A real mprotect, so that a core that protects a section before relocating it dies writing the relocations */
static int host_protect(void *ctx, uint8_t *host, uint32_t length, unsigned prot)
{
	unsigned i;
	uint32_t aligned = round_up(length, host_page);
	int guest_prot = to_posix_prot(prot), host_prot = to_host_prot(prot);

	(void)ctx;
	for (i = 0; i < pefrun.region_count; i++) {
		uint8_t *r = pefrun.regions[i].host;

		if (r == host && pefrun.regions[i].length == length) {
			if (mprotect(host, aligned, host_prot) != 0)
				return 0;
			pefrun.regions[i].prot = prot;
			darling_ppc_protect((uint64_t)(uintptr_t)host, aligned, guest_prot);
			return 1;
		}
		/* some pages inside a region (cfm_m68k.c protects a guard page and its stub page that way); the record keeps the
		   protection of the region as a whole */
		if (host >= r && host + length <= r + round_up(pefrun.regions[i].length, host_page)) {
			if (mprotect(host, aligned, host_prot) != 0)
				return 0;
			darling_ppc_protect((uint64_t)(uintptr_t)host, aligned, guest_prot);
			return 1;
		}
	}
	return 0;
}

const char *pefrun_fault(void)
{
	return fault;
}

uint32_t pefrun_guest(const uint8_t *host)
{
	return ARENA_BASE + (uint32_t)(host - arena);
}

void pefrun_patch(uint32_t guest, uint32_t word)
{
	unsigned i;

	for (i = 0; i < pefrun.region_count; i++) {
		uint8_t *r = pefrun.regions[i].host;

		if (pefrun_host(guest) >= r && pefrun_host(guest) + 4 <= r + pefrun.regions[i].length) {
			uint32_t aligned = round_up(pefrun.regions[i].length, host_page);
			int guest_prot = to_posix_prot(pefrun.regions[i].prot);
			int orig_prot = to_host_prot(pefrun.regions[i].prot);

			mprotect(r, aligned, PROT_READ | PROT_WRITE);
			darling_ppc_protect((uint64_t)(uintptr_t)r, aligned, PROT_READ | PROT_WRITE);
			pefrun_put32(pefrun_host(guest), word);
			darling_ppc_invalidate((uint64_t)(uintptr_t)pefrun_host(guest), 4);
			mprotect(r, aligned, orig_prot);
			darling_ppc_protect((uint64_t)(uintptr_t)r, aligned, guest_prot);
			return;
		}
	}
	fprintf(stderr, "pefrun: 0x%08x is in no region\n", guest);
	exit(2);
}

/* Opens libSystem and the images of InterfaceLib's group, the libraries that the fixtures import from. Only
   libSystem's write is served by host_lookup: the toolbox images are there to be opened, as the core's library
   table requires, and have no symbols (the classic fixtures' Toolbox calls are bridge routines). */
static int host_open_library(void *ctx, const char *path)
{
	const struct cfm_library_group *group = cfm_library_group("InterfaceLib");
	unsigned i;

	(void)ctx;
	for (i = 0; group != NULL && i < group->image_count; i++)
		if (strcmp(path, group->images[i]) == 0)
			return 1;
	return strcmp(path, LIBSYSTEM) == 0;
}

/* The functions of libSystem that the fixtures import, each a stub: code `li r0,id; sc; li r2,0; blr`. write goes into a
   buffer and qsort is sorted by the harness, which calls its comparator as a Mach-O caller does. lfind and pthread_create are
   there to be found and never run, so that a fixture can import a function that has no adapter (TRAP_NOWHERE stops a call).
   Like any Darwin callee a stub may use r2 as a scratch register (ABI Table 6, "available for general use"), so r2 is 0 on
   return whatever the vector said. The core makes the transition vector. */
static int host_lookup(void *ctx, const char *path, const char *name, uint32_t *address)
{
	static const struct { const char *name; unsigned trap; } known[] = { { "write", TRAP_WRITE }, { "qsort", TRAP_QSORT },
		{ "lfind", TRAP_NOWHERE }, { "pthread_create", TRAP_NOWHERE } };
	unsigned i;
	uint8_t *p;

	(void)ctx;
	if (path == NULL || strcmp(path, LIBSYSTEM) != 0 || stub_next + 16 > TVECTS_AT)
		return 0;
	for (i = 0; i < sizeof known / sizeof known[0]; i++)
		if (strcmp(name, known[i].name) == 0)
			break;
	if (i == sizeof known / sizeof known[0])
		return 0;
	p = pefrun_host(stub_next);
	pefrun_put32(p, INSN_LI_R0 | known[i].trap);
	pefrun_put32(p + 4, INSN_SC);
	pefrun_put32(p + 8, INSN_LI_R2_0);
	pefrun_put32(p + 12, INSN_BLR);
	*address = stub_next;
	stub_next += 16;
	return 1;
}

/* Like write: `li r0,id; sc; li r2,0; blr` with an id of its own per routine. Asking again for a routine gives
   another stub, as the core asks once per import. */
static int host_bridge(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address)
{
	uint8_t *p;

	(void)ctx;
	if (bridge_count == PEFRUN_MAX_BRIDGES || stub_next + 16 > TVECTS_AT)
		return 0;
	p = pefrun_host(stub_next);
	pefrun_put32(p, INSN_LI_R0 | (TRAP_BRIDGE + bridge_count));
	pefrun_put32(p + 4, INSN_SC);
	pefrun_put32(p + 8, INSN_LI_R2_0);
	pefrun_put32(p + 12, INSN_BLR);
	bridges[bridge_count++] = routine;
	*address = stub_next;
	stub_next += 16;
	return 1;
}

int pefrun_native_entry(pefrun_native fn, void *ctx, uint32_t *address)
{
	uint8_t *p;

	if (native_count == PEFRUN_MAX_BRIDGES || stub_next + 16 > TVECTS_AT)
		return 0;
	p = pefrun_host(stub_next);
	pefrun_put32(p, INSN_LI_R0 | (TRAP_NATIVE + native_count));
	pefrun_put32(p + 4, INSN_SC);
	pefrun_put32(p + 8, INSN_BLR);
	natives[native_count].fn = fn;
	natives[native_count++].ctx = ctx;
	*address = stub_next;
	stub_next += 16;
	return 1;
}

/* What the entry of the gate calls: the eight words it stored are in guest memory at r4 */
static const char *gate_dispatch(void *ctx, const uint32_t regs[CFM_BRIDGE_ARGS], uint32_t *r3)
{
	uint32_t args[CFM_BRIDGE_ARGS];
	unsigned i;

	(void)ctx;
	if (!in_arena(regs[1], 4 * CFM_BRIDGE_ARGS))
		return "the entry of the gate gave the dispatch an array outside guest memory";
	for (i = 0; i < CFM_BRIDGE_ARGS; i++)
		args[i] = pefrun_be32(pefrun_host(regs[1]) + 4 * i);
	if (cfm_bridge_at(regs[0]) != NULL) {
		if (pefrun.bridge_call_count == PEFRUN_MAX_BRIDGES)
			full("bridge calls");
		pefrun.bridge_calls[pefrun.bridge_call_count] = cfm_bridge_at(regs[0]);
		pefrun.bridge_args[pefrun.bridge_call_count++] = args[0];
	}
	return cfm_gate_run(regs[0], args, r3);
}

static int gate_bridge(void *ctx, const struct cfm_bridge_routine *routine, uint32_t *address)
{
	return cfm_gate_routine(ctx, routine, address);
}

int pefrun_use_gate(struct cfm_host *host, struct cfm_gate *gate, struct cfm_bridge_env *env, uint32_t *dispatch)
{
	if (!pefrun_native_entry(gate_dispatch, NULL, dispatch))
		return 0;
	pefrun_set_bridge_env(env);
	cfm_gate_init(gate, host, env, *dispatch);
	host->ctx = gate;
	host->bridge = gate_bridge;
	return 1;
}

static int host_alloc_tvect(void *ctx, uint8_t **host, uint32_t *address)
{
	(void)ctx;
	if (tvect_next + 8 > SECTIONS_AT)
		return 0;
	*host = pefrun_host(tvect_next);
	*address = tvect_next;
	tvect_next += 8;
	return 1;
}

/* Runs the guest and records the call, with LR at the return trap and r1 16-byte aligned. Through a vector (host.call)
   the entry is the vector's first word, r2 its second and r12 its address; as a Mach-O caller (pefrun_call_macho,
   pefrun_invoke) the entry is the address and r2 and r12 are junk. r3 up are the nargs words of args. A guest that does
   not come back is recorded and gives 0xFFFFFFFF. */
static uint32_t run_guest(uint32_t address, int macho, const uint32_t *args, unsigned nargs, uint32_t r1)
{
	struct emu_ppc_cpu cpu;
	struct pefrun_call *c;
	uint32_t start[12];
	int i, touched = 0, came_back, outer_returned = returned;  /* a nested run must not leave the outer one's flag set */

	if (pefrun.call_count == PEFRUN_MAX_CALLS)
		full("calls");
	c = &pefrun.calls[pefrun.call_count++];
	memset(c, 0, sizeof *c);
	c->tvect = address;
	if (!macho && !in_arena(address, 8))
		return 0xFFFFFFFFu;
	memset(&cpu, 0, sizeof cpu);
	cpu.pc = macho ? address : pefrun_be32(pefrun_host(address));
	cpu.gpr[2] = macho ? MACHO_R2 : pefrun_be32(pefrun_host(address + 4));
	for (i = 4; i < 12; i++)
		cpu.gpr[i] = SENTINEL;
	cpu.gpr[12] = macho ? MACHO_R12 : address;
	for (i = 0; i < (int)nargs; i++)
		cpu.gpr[3 + i] = args[i];
	cpu.gpr[1] = r1;
	memcpy(start, cpu.gpr, sizeof start);
	cpu.lr = RETURN_TRAP;
	memset(pefrun_host(r1), 0, 8);  /* back chain */
	c->r1_in = cpu.gpr[1];
	c->r2_in = cpu.gpr[2];
	returned = 0;
	fault[0] = 0;
	darling_ppc_run(&cpu, &ops);
	came_back = returned;
	returned = outer_returned;
	if (!came_back) {
		printf("  guest did not return: %s\n", fault[0] ? fault : "stopped for no reason");
		return 0xFFFFFFFFu;
	}
	for (i = 4; i < 12; i++)
		touched |= cpu.gpr[i] != start[i];
	c->returned = 1;
	c->ran = touched || cpu.gpr[12] != (macho ? MACHO_R12 : address) || cpu.gpr[3] != args[0];
	c->r3 = cpu.gpr[3];
	c->r2 = cpu.gpr[2];
	c->r1 = cpu.gpr[1];
	return c->r3;
}

static uint32_t host_call(void *ctx, uint32_t tvect, uint32_t arg)
{
	(void)ctx;
	return run_guest(tvect, 0, &arg, 1, stack_top());
}

uint32_t pefrun_call_macho(uint32_t entry, uint32_t arg)
{
	return run_guest(entry, 1, &arg, 1, stack_top());
}

uint32_t pefrun_call_macho_n(uint32_t entry, const uint32_t *args, unsigned nargs)
{
	return run_guest(entry, 1, args, nargs, stack_top());
}

/* From a bridge routine, which runs inside a guest call: the stack of the nested call starts below the red zone of
   that guest's r1. A nested darling_ppc_run runs on the outer one's context, which reloads its registers from its own cpu when the call returns. */
uint32_t pefrun_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS])
{
	(void)ctx;
	return run_guest(code, 1, args, CFM_INVOKE_ARGS, (bridge_r1 - 256) & ~15u);
}

uint32_t pefrun_checksum(uint32_t address, uint32_t length)
{
	uint32_t sum = 2166136261u, i;  /* FNV-1a */

	for (i = 0; i < length; i++)
		sum = (sum ^ pefrun_host(address)[i]) * 16777619u;
	return sum;
}

/* Nothing to do on an interpreter, which fetches what was stored; the core's calls are recorded instead */
static void host_flush(void *ctx, uint32_t address, uint32_t length)
{
	unsigned i, k = pefrun.flush_count;

	(void)ctx;
	if (k == PEFRUN_MAX_FLUSHES)
		full("flushes");
	if (!in_arena(address, length)) {
		fprintf(stderr, "pefrun: flush of 0x%08x + %u is outside the arena\n", address, length);
		exit(2);
	}
	pefrun.flushes[k].address = address;
	pefrun.flushes[k].length = length;
	pefrun.flushes[k].checksum = pefrun_checksum(address, length);
	for (i = 0; i < pefrun.region_count; i++)
		if (pefrun_host(address) >= pefrun.regions[i].host
			&& pefrun_host(address) < pefrun.regions[i].host + pefrun.regions[i].length)
			pefrun.flushes[k].prot = pefrun.regions[i].prot;
	pefrun.flush_count++;
	darling_ppc_invalidate((uint64_t)(uintptr_t)pefrun_host(address), length);
}

static void host_at_exit(void *ctx, uint32_t tvect)
{
	(void)ctx;
	if (pefrun.exit_handler_count == PEFRUN_MAX_CALLS)
		full("exit handlers");
	pefrun.exit_handlers[pefrun.exit_handler_count++] = tvect;
}

void pefrun_run_exit_handlers(void)
{
	unsigned i;

	for (i = 0; i < pefrun.exit_handler_count; i++)
		host_call(NULL, pefrun.exit_handlers[i], 0);
}

const struct cfm_host *pefrun_cfm_host(void)
{
	static const struct cfm_host host = { .map = host_map, .protect = host_protect, .open_library = host_open_library,
		.lookup = host_lookup, .alloc_tvect = host_alloc_tvect, .call = host_call, .at_exit = host_at_exit,
		.bridge = host_bridge, .flush = host_flush };

	return &host;
}
