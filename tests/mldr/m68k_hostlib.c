// Copyright (C) 2026 Darling contributors
//
// The 68k engine (libdarling-m68k.so) through the host-library bridge of a 32-bit guest, in one process and with no guest:
// the guest's memory is the process's own below 4 GiB, a call is an i386 frame of words that emu_dlsym32_dispatch reads,
// as the PowerPC backend lays one out for a ppc guest (emu/ppc/emu_ppc_hostlib.c), and the host function is the library's,
// found by dlopen. It checks that the generated description (emu/hostlib/gen/m68k.c) names the engine's functions and
// converts their arguments and results, in both guest ABIs: the context, which the engine allocates above 4 GiB, reaches the
// guest as a handle that comes back as the context, the addresses and events pass as they are, and m68k_destroy releases the
// handle (a guest that uses it afterwards is as wrong as a C program that uses a freed pointer). tests/ppc-m68k does the same from a PowerPC program.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <dlfcn.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emu/emu_dlsym32.h"
#include "emu/emu_hostlib.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_hostobj32.h"
#include "emu_m68k.h"

static int failures;
static void check(int ok, const char* what)
{
	if (!ok)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

// emu_dlsym32.c copies guest strings through these; the guest's memory is the process's own.
int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }
uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	(void) guest_fn; (void) args; (void) nargs;
	abort();
}

// The guest memory of the 68k: 64 KiB of low-memory globals, a stub page, registers, code and a stack, at the first of
// these addresses that the process has free
#define GUEST_SIZE 0x100000u
static const uint32_t bases[] = { 0x00C00000u, 0x00A00000u, 0x00800000u, 0x00D00000u };
static uint32_t base;
#define LOWMEM (base)
#define REGS (base + 0x10000u)
#define STUBS (base + 0x11000u)
#define NSTUBS 4u
#define CODE (base + 0x20000u)
#define STACK (base + 0x80000u)

static uint16_t rd16(uint32_t a) { uint16_t v; memcpy(&v, (void*) (uintptr_t) a, 2); return __builtin_bswap16(v); }
static uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, (void*) (uintptr_t) a, 4); return __builtin_bswap32(v); }
static void wr16(uint32_t a, uint16_t v) { v = __builtin_bswap16(v); memcpy((void*) (uintptr_t) a, &v, 2); }
static void wr32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy((void*) (uintptr_t) a, &v, 4); }
static void put(uint32_t at, const uint16_t* words, size_t n)
{
	for (size_t i = 0; i < n; i++)
		wr16(at + 2 * (uint32_t) i, words[i]);
}
#define PUT(at, ...) do { const uint16_t w_[] = { __VA_ARGS__ }; put(at, w_, sizeof(w_) / 2); } while (0)
#define HI(a) ((uint16_t) ((a) >> 16))
#define LO(a) ((uint16_t) (a))
#define JMPL 0x4EF9

static void regs_init(uint32_t at)
{
	memset((void*) (uintptr_t) REGS, 0, sizeof(struct m68k_regs));
	wr32(REGS + offsetof(struct m68k_regs, a) + 4 * 7, STACK);
	wr32(REGS + offsetof(struct m68k_regs, pc), at);
	wr16(REGS + offsetof(struct m68k_regs, sr), 0x2000);
	wr32(REGS + offsetof(struct m68k_regs, ssp), STACK);
}

static uint32_t slot_of(uint32_t stub)
{
	uint32_t nr;
	memcpy(&nr, (const uint8_t*) (uintptr_t) stub + 1, sizeof(nr));
	return nr - DARLING_EMU_DLSYM_SYSCALL_BASE;
}

// a function of the library: its stub as the guest has it, and the host's address
struct fn
{
	const char* name;
	void* host;
	uint32_t stub;
};
static struct fn f_create = { "m68k_create" }, f_run = { "m68k_run" }, f_destroy = { "m68k_destroy" },
	f_fault_address = { "m68k_fault_address" }, f_clock_sync = { "m68k_clock_sync" };

static int wrap(void* lib, struct fn* f)
{
	char err[128] = "";
	f->host = dlsym(lib, f->name);
	if (f->host == NULL)
		return 0;
	f->stub = emu_dlsym32_wrap(f->host, f->name, err, sizeof(err));
	if (f->stub == 0)
		printf("FAIL: %s is not described: %s\n", f->name, err);
	return f->stub != 0;
}

// Calls the stub with word arguments, as the guest's backend lays them out; returns the result word (eax). *rc is what the
// dispatcher returns: the result for a call that went through, a negative errno for one that did not.
static uint32_t call(const struct fn* f, long* rc, size_t n, ...)
{
	uint32_t* stack = (uint32_t*) (uintptr_t) emu_arena32_alloc(4 * (n + 2), 0);
	__builtin_va_list ap;
	__builtin_va_start(ap, n);
	for (size_t i = 0; i < n; i++)
		stack[1 + i] = __builtin_va_arg(ap, uint32_t);
	__builtin_va_end(ap);
	struct emu_i386_state st = { .esp = (uint32_t) (uintptr_t) stack };
	*rc = emu_dlsym32_dispatch(slot_of(f->stub), &st);
	emu_arena32_free((uint32_t) (uintptr_t) stack, false);
	return st.eax;
}

static void stub_info(const struct fn* f, const char* what)
{
	struct emu_dlsym32_slot_info info;
	char msg[160];
	snprintf(msg, sizeof(msg), "%s is a described function of the library m68k (%s)", f->name, what);
	check(emu_dlsym32_slot_info(slot_of(f->stub), &info) && info.hl_lib != NULL && strcmp(info.hl_lib->name, "m68k") == 0, msg);
}

static void scenario(const char* abi)
{
	char what[160];
	long rc;
#define CHK(cond, text) do { snprintf(what, sizeof(what), "%s: %s", abi, text); check(cond, what); } while (0)

	for (uint32_t i = 0; i < NSTUBS; i++)
		wr16(STUBS + 2 * i, 0x4AFC);

	// the context is allocated above 4 GiB; the guest gets a handle that stands for it
	uint32_t ctx = call(&f_create, &rc, 4, M68K_MODEL_68030, LOWMEM, STUBS, NSTUBS);
	CHK(rc >= 0 && ctx != 0, "m68k_create returns a handle");
	if (ctx == 0)
		return;
	uint32_t again = call(&f_create, &rc, 4, 0xFFu, LOWMEM, STUBS, NSTUBS);
	CHK(rc >= 0 && again == 0, "an unknown model is a NULL result, not a handle");

	// MOVEQ #42,D0; MOVEQ #7,D1; ADD.L D1,D0; JMP stub 1
	PUT(CODE, 0x702A, 0x7207, 0xD081, JMPL, HI(STUBS + 2), LO(STUBS + 2));
	regs_init(CODE);
	uint32_t ev = call(&f_run, &rc, 3, ctx, REGS, 0);
	CHK(rc >= 0 && ev == M68K_EVENT(M68K_EVENT_NATIVE, 1), "m68k_run: a run to stub 1 is NATIVE 1");
	CHK(rd32(REGS) == 49 && rd32(REGS + 4) == 7 && rd32(REGS + 64) == STUBS + 4, "the registers in the guest's memory: D0, D1, pc");

	// a budget: BRA.S to itself
	PUT(CODE, 0x60FE);
	wr32(REGS + 64, CODE);
	ev = call(&f_run, &rc, 3, ctx, REGS, 10);
	CHK(rc >= 0 && ev == M68K_EVENT(M68K_EVENT_POLL, 0), "a budget ends the run with POLL");

	// a fault, and its address
	const uint32_t bad = base + 0xE0000u;
	CHK(mprotect((void*) (uintptr_t) bad, 0x10000, PROT_NONE) == 0, "a range of the guest memory with no access");
	PUT(CODE, 0x2039, HI(bad), LO(bad));
	wr32(REGS + 64, CODE);
	ev = call(&f_run, &rc, 3, ctx, REGS, 0);
	CHK(rc >= 0 && ev == M68K_EVENT(M68K_EVENT_FAULT, 4), "a read of an inaccessible page is FAULT, size 4");
	CHK(call(&f_fault_address, &rc, 1, ctx) == bad && rc >= 0, "m68k_fault_address takes the handle and returns the address");
	mprotect((void*) (uintptr_t) bad, 0x10000, PROT_READ | PROT_WRITE);

	// the clock in the block of low memory
	call(&f_clock_sync, &rc, 1, ctx);
	CHK(rc >= 0 && rd32(LOWMEM + M68K_LM_TIME) > 3500000000u, "m68k_clock_sync: Time in the block is seconds since 1904");

	// destroy releases the handle (and a later engine, which may be at the same address, gets one again, in the next call
	// of this function)
	call(&f_destroy, &rc, 1, ctx);
	CHK(rc >= 0, "m68k_destroy");
}

int main(void)
{
	for (size_t i = 0; i < sizeof(bases) / sizeof(bases[0]) && base == 0; i++)
		if (mmap((void*) (uintptr_t) bases[i], GUEST_SIZE, PROT_READ | PROT_WRITE,
				MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != MAP_FAILED)
			base = bases[i];
	if (base == 0)
	{
		printf("SKIP: no free address range for the guest memory\n");
		return 77;
	}

	void* lib = dlopen(M68K_SO, RTLD_NOW);
	if (lib == NULL)
	{
		printf("FAIL: dlopen %s: %s\n", M68K_SO, dlerror());
		return 1;
	}
	int wrapped = wrap(lib, &f_create) & wrap(lib, &f_run) & wrap(lib, &f_destroy) & wrap(lib, &f_fault_address) &
		wrap(lib, &f_clock_sync);
	check(wrapped, "every function of the engine's interface is in the library and described");
	if (!wrapped)
		return 1;
	stub_info(&f_create, "mldr finds it by name");
	stub_info(&f_run, "mldr finds it by name");

	// the engine's counters for its own tests are not described: a guest cannot call them
	char err[128];
	check(emu_dlsym32_wrap(dlsym(lib, "m68k_alloc_count"), "m68k_alloc_count", err, sizeof(err)) == 0,
		"the engine's test counters are not offered to a guest");

	// the types of the description, as the header has them
	const struct emu_hl_library* l = NULL;
	const struct emu_hl_func* fn = emu_hl_find("m68k_run", &l);
	check(fn != NULL && l != NULL && strcmp(l->name, "m68k") == 0 && strcmp(l->soname, "libdarling-m68k.so") == 0,
		"emu_hl_find: m68k_run is in the library m68k, soname libdarling-m68k.so");
	if (fn != NULL)
	{
		const struct emu_hl_type* t = &l->types[fn->type];
		check(t->kind == EMU_HL_FUNCTION && t->count == 3 && l->types[t->ref].kind == EMU_HL_UINT &&
			l->types[t->ref].size[0] == 4 && l->types[l->params[t->first]].kind == EMU_HL_POINTER &&
			l->types[l->types[l->params[t->first]].ref].kind == EMU_HL_OPAQUE &&
			l->types[l->params[t->first + 1]].kind == EMU_HL_UINT && l->types[l->params[t->first + 2]].kind == EMU_HL_UINT,
			"m68k_run: uint32_t (opaque handle, uint32_t, uint32_t)");
	}
	fn = emu_hl_find("m68k_destroy", &l);
	check(fn != NULL && fn->ann_count == 1 && l->anns[fn->ann_first].arg == 1 && l->anns[fn->ann_first].kind == EMU_HL_A_RELEASE,
		"m68k_destroy releases its argument");
	check(emu_hl_find("m68k_alloc_lowest", &l) == NULL && emu_hl_find("m68k_alloc_count", &l) == NULL,
		"the engine's test counters are not in the description");

	emu_hostlib32_set_guest(EMU_HL_ABI_I386, NULL);
	scenario("i386");
	emu_hostlib32_set_guest(EMU_HL_ABI_PPC32, NULL);
	scenario("ppc32");

	if (failures)
	{
		printf("%d failures\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
