/* SPDX-License-Identifier: GPL-3.0-only */
/* The hostlib bridge in ppcg_host (B3): every line ppcg_host.c needs is one of the macros below, and without
 * HL_BRIDGE or HL_BRIDGE_TEST they are empty statements, so a host built without the flag has no bridge code and
 * a guest that traps 0x4442xxxx gets the unsupported-syscall death it always had.
 *   PPCG_BRIDGE_VERIFY(guest, img)   after a dylib is bound: a stub whose hash is not the table's is refused, and so is a library
 *                                    with the table's install name and no hash, or with the table's hash under another name.
 *   PPCG_BRIDGE_VERIFY_MAIN(path, img)  the same for the main program, which is never a stub: any stub datum in it is refused.
 * The table's numbers are the bridge's only after a library of the table (its install name, its hash) was verified;
 * before that a trap with one of them is the unsupported-syscall death, loud, not a call that nobody checked. What is
 * not covered: once a library is verified, a trap with one of the numbers from any code of the process is a bridge call:
 * from another library without a hash, from a stub that was changed at run time, from a stub in the main program whose hash
 * symbol is not exported (VERIFY_MAIN refuses any exported stub datum, not any stub). Such code can reach every function of
 * the table with any numbers. Every pointer it passes is checked, so it gets a wrong call at worst: a wrong function can
 * overwrite what the guest itself may write, never memory outside the guest's window or that the guest may not write.
 *   PPCG_BRIDGE_OPEN(base, size)     once the guest window exists, before the first guest instruction.
 *   PPCG_BRIDGE_HOOK(cpu, no)        directly before switch (no): returns for a bridge number, falls through otherwise.
 * The trap never goes through succeed() or fail(): the stub is `sc; trap; blr`, the result is r3, pc moves past the
 * sc whatever it is, and CR (its SO bit too) is not written. */
#ifndef PPCG_BRIDGE_H
#define PPCG_BRIDGE_H
#if defined(HL_BRIDGE) || defined(HL_BRIDGE_TEST)
#include <stdio.h>
#include <string.h>
#include "hostlib/hl_bind.h"
#include "hostlib/hl_host.h"
#include "hostlib/hl_pin.h"

/* One guest thread and one host thread: the pin record of the call in progress is this one. */
static struct hl_pin g_bridge_pin;

static int bridge_check(const void *host, uint64_t len, int acc) { return hl_pin_check(&g_bridge_pin, host, len, acc); }

/* NULL, or why the bridge could not open. */
static const char *ppcg_bridge_open(uint8_t *base, uint64_t size)
{
	static char err[160];
	const struct hl_win w = { base, size, bridge_check };
	if (hl_win_set(&w) || hl_register_engine(EMU_HL_ABI_PPC32, &hl_abi_ppc32)) return "cannot install the window or the ppc engine";
	extern const struct emu_hl_library HL_LIB_SYM;
	if (hl_provider_open(&HL_LIB_SYM, EMU_HL_ABI_PPC32, NULL, err, sizeof err)) return err;
	hl_host_seal();
	return NULL;
}

/* Set when the library with the table's install name carried the table's hash: only then are the table's numbers the bridge's. */
static int g_bridge_verified;

/* 1: the library is the table's stub. 0: it is not a stub and not the table's name. -1: its hash is another table's or unreadable.
 * -2: it has the table's install name and no hash. -3: it has the table's hash under another name, or is the main program. */
static int ppcg_bridge_verify(const struct macho_image *img, const char *guest, int is_main)
{
	extern const struct emu_hl_library HL_LIB_SYM;
	const char *slash = strrchr(guest, '/'), *leaf = slash ? slash + 1 : guest;
	const int own = !is_main && !strcmp(leaf, HL_LIB_SYM.soname), r = hl_stub_verify(img, &HL_LIB_SYM);
	if (own && r == 0) return -2;
	if (r == 1 && !own) return -3;
	if (is_main && r != 0) return -3;
	if (own && r == 1) g_bridge_verified = 1;
	return r;
}
static const char *ppcg_bridge_why(int r)
{
	return r == -2 ? "it has the table's install name and no hash" : r == -3 ? "a stub of the table outside a library of its install name" :
	       "its hostlib stub does not match this host's table (hash)";
}

static enum emu_ppc_next ppcg_bridge_trap(struct emu_ppc_cpu *cpu, uint32_t no)
{
	struct hl_ppc_frame f;
	memset(&f, 0, sizeof f);
	for (int i = 3; i <= 10; i++) f.r[i] = cpu->gpr[i];
	hl_trap(no, &f);
	hl_pin_release(&g_bridge_pin);
	cpu->gpr[3] = f.r[3];
	cpu->pc += 4;
	return EMU_PPC_CONTINUE;
}

#define PPCG_BRIDGE_VERIFY_AS(guest, img, main_) \
	do { int r_ = ppcg_bridge_verify(img, guest, main_); if (r_ < 0) die("%s: %s", guest, ppcg_bridge_why(r_)); } while (0)
#define PPCG_BRIDGE_VERIFY(guest, img) PPCG_BRIDGE_VERIFY_AS(guest, img, 0)
#define PPCG_BRIDGE_VERIFY_MAIN(path, img) PPCG_BRIDGE_VERIFY_AS(path, img, 1)
#define PPCG_BRIDGE_OPEN(base, size) \
	do { const char *e_ = ppcg_bridge_open(base, size); if (e_) die("hostlib bridge: %s", e_); } while (0)
#define PPCG_BRIDGE_HOOK(cpu, no) \
	do { if (hl_nr_in_range(no) && g_bridge_verified) return ppcg_bridge_trap(cpu, no); } while (0)
#else
#define PPCG_BRIDGE_VERIFY(guest, img) ((void)0)
#define PPCG_BRIDGE_VERIFY_MAIN(path, img) ((void)0)
#define PPCG_BRIDGE_OPEN(base, size) ((void)0)
#define PPCG_BRIDGE_HOOK(cpu, no) ((void)0)
#endif
#endif
