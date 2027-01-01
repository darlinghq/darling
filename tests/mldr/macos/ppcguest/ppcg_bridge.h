/* SPDX-License-Identifier: GPL-3.0-only */
/* The hostlib bridge in ppcg_host (B3): every line ppcg_host.c needs is one of the macros below, and without
 * HL_BRIDGE or HL_BRIDGE_TEST they are empty statements, so a host built without the flag has no bridge code and
 * a guest that traps 0x4442xxxx gets the unsupported-syscall death it always had.
 *   PPCG_BRIDGE_VERIFY(guest, img)   after a dylib is bound: a stub whose hash is not the table's is refused, and so is a library
 *                                    with the table's install name and no hash, or with the table's hash under another name.
 *   PPCG_BRIDGE_VERIFY_MAIN(path, img)  the same for the main program, which is never a stub: any stub datum in it is refused.
 * The table's numbers are the bridge's only after a library of the table (its install name, its hash) was verified;
 * before that a trap with one of them is the unsupported-syscall death, loud, not a call that nobody checked. As long as no
 * table is verified that holds for the whole range of 16 libraries; after the first one, a number of a library that no table
 * is for is HL_E_FAULT and nothing runs. What is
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
#if defined(HL_BRIDGE) || defined(HL_BRIDGE_TEST) || defined(HL_BRIDGE_M68K)
#include <stdio.h>
#include <string.h>
#include "hostlib/hl_bind.h"
#include "hostlib/hl_host.h"
#include "hostlib/hl_pin.h"
#include "ppcg_window_check.h"
#ifdef HL_BRIDGE_M68K
#include "m68k_bridge.h" /* the classic lane's: m68kb_open, struct m68kb_host */
#endif

/* One guest thread and one host thread: the pin record of the call in progress is this one. */
static struct hl_pin g_bridge_pin;

static int bridge_check(const void *host, uint64_t len, int acc) { return hl_pin_check(&g_bridge_pin, host, len, acc); }

/* The open step of a table that does not bring its own: the window must be what a provider may rely on (ppcg_window_check.h). */
static int32_t ppcg_open_check(const struct hl_host_env *e)
{
	const char *why = ppcg_window_rules(e);
	if (why) fprintf(stderr, "hostlib bridge: the guest window breaks a rule of the provider: %s\n", why);
	return why != NULL;
}

#ifdef HL_BRIDGE_M68K
/* classic's provider: struct m68kb_host is struct hl_host_env, field for field (same types, same order), and its access bits are ours. */
#define PPCG_SAME(f) (__builtin_types_compatible_p(__typeof__(((struct hl_host_env *)0)->f), __typeof__(((struct m68kb_host *)0)->f)) && \
		      offsetof(struct hl_host_env, f) == offsetof(struct m68kb_host, f))
_Static_assert(PPCG_SAME(base) && PPCG_SAME(guest_size) && PPCG_SAME(guard_after) && PPCG_SAME(pin) && PPCG_SAME(unpin) &&
	       sizeof(struct hl_host_env) == sizeof(struct m68kb_host), "struct hl_host_env and struct m68kb_host differ");
_Static_assert(M68KB_R == HL_ACC_R && M68KB_W == HL_ACC_W, "the access bits of pin differ");
static int32_t ppcg_m68k_open(const struct hl_host_env *e)
{
	if (ppcg_open_check(e)) return -66; /* M68KB_E_WINDOW */
	struct m68kb_host h = { e->base, e->guest_size, e->guard_after, e->pin, e->unpin };
	return m68kb_open(&h);
}
#define PPCG_M68K_OPEN ppcg_m68k_open
#else
#define PPCG_M68K_OPEN NULL /* the stand-in of the tests answers the table */
#endif

/* The tables this host opens (the only place that knows how many there are): the test table (HL_BRIDGE_TEST) or the production one
 * (HL_BRIDGE, no open step yet), and m68k_bridge with classic's provider (HL_BRIDGE_M68K) or, in a test host, its stand-in. */
#if defined(HL_BRIDGE_TEST)
extern const struct emu_hl_library emu_hl_lib_trivial;
#elif defined(HL_BRIDGE)
extern const struct emu_hl_library emu_hl_lib_libdarlinghost;
#endif
extern const struct emu_hl_library emu_hl_lib_m68k_bridge;
static const struct hl_table g_tables[] = {
#if defined(HL_BRIDGE_TEST)
	{ HL_LIB_TEST_TRIVIAL, &emu_hl_lib_trivial, ppcg_open_check },
#elif defined(HL_BRIDGE)
	{ HL_LIB_LIBDARLINGHOST, &emu_hl_lib_libdarlinghost, NULL },
#endif
#if defined(HL_BRIDGE_TEST) || defined(HL_BRIDGE_M68K)
	{ HL_LIB_M68K_BRIDGE, &emu_hl_lib_m68k_bridge, PPCG_M68K_OPEN },
#endif
};
#define PPCG_NTABLES (sizeof g_tables / sizeof g_tables[0])

/* NULL, or why the bridge could not open. What the tables get is the window: after it the reservation is PROT_NONE. */
static const char *ppcg_bridge_open(uint8_t *base, uint64_t size)
{
	static char err[160];
	static struct hl_host_env env;
	const struct hl_win w = { base, size, bridge_check };
	const struct hl_table *tabs[PPCG_NTABLES];
	env = (struct hl_host_env){ base, size, HA_PAGE_SIZE, hl_env_pin, hl_env_unpin };
	if (hl_win_set(&w) || hl_register_engine(EMU_HL_ABI_PPC32, &hl_abi_ppc32)) return "cannot install the window or the ppc engine";
	for (size_t i = 0; i < PPCG_NTABLES; i++) tabs[i] = &g_tables[i];
	if (hl_provider_open(tabs, PPCG_NTABLES, EMU_HL_ABI_PPC32, &env, err, sizeof err)) return err;
	hl_host_seal();
#ifdef HL_BRIDGE_TEST /* a host that opens only the classic provider has no use for the probes of pin: its own tests pin */
	const char *why = ppcg_pin_rules(&env);
	if (why) { snprintf(err, sizeof err, "the guest window breaks a rule of the provider: %s", why); return err; }
#endif
	return NULL;
}

/* Bit k is set when a library with the install name of the table of library index k carried that table's hash: only then are the
 * table's numbers the bridge's. With no bit set no number of the range is (the unsupported-syscall death, for all of them); after
 * that a number of a library no table is for is nobody's: hl_trap answers HL_E_FAULT and nothing runs. */
static unsigned g_bridge_verified;

static int ppcg_bridge_accepts(uint32_t no)
{
	const unsigned k = (no - HL_NR_BASE) / HL_LIB_SLOTS;
	if (!g_bridge_verified) return 0;
	for (size_t i = 0; i < PPCG_NTABLES; i++)
		if (g_tables[i].index == k) return g_bridge_verified >> k & 1;
	return 1;
}

/* 1: the library is a table's stub. 0: it is not a stub and not a table's name. -1: its hash is not its table's, or is of a table this
 * host has not. -2: it has a table's install name and no hash. -3: it has a table's hash under another name, or is the main program.
 * The table is the one whose soname is the image's file name. */
static int ppcg_bridge_verify(const struct macho_image *img, const char *guest, int is_main)
{
	const char *slash = strrchr(guest, '/'), *leaf = slash ? slash + 1 : guest;
	const struct hl_table *own = NULL;
	for (size_t i = 0; i < PPCG_NTABLES && !is_main; i++)
		if (!strcmp(leaf, g_tables[i].lib->soname)) own = &g_tables[i];
	int r = hl_stub_verify(img, own); /* no table: a stub datum is -1, none is 0 */
	if (own && r == 0) return -2;
	if (is_main && r != 0) return -3;
	if (!own && r == -1) {
		for (size_t i = 0; i < PPCG_NTABLES; i++)
			if (hl_stub_verify(img, &g_tables[i]) == 1) return -3; /* the hash of a table, under the name of none */
	}
	if (own && r == 1) g_bridge_verified |= 1u << own->index;
	return r;
}
static const char *ppcg_bridge_why(int r)
{
	return r == -2 ? "it has a table's install name and no hash" : r == -3 ? "a stub of a table outside a library of its install name" :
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
	do { if (hl_nr_in_range(no) && ppcg_bridge_accepts(no)) return ppcg_bridge_trap(cpu, no); } while (0)
#else
#define PPCG_BRIDGE_VERIFY(guest, img) ((void)0)
#define PPCG_BRIDGE_VERIFY_MAIN(path, img) ((void)0)
#define PPCG_BRIDGE_OPEN(base, size) ((void)0)
#define PPCG_BRIDGE_HOOK(cpu, no) ((void)0)
#endif
#endif
