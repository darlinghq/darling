/* SPDX-License-Identifier: GPL-3.0-only */
/* The host-neutral binding core of the hostlib bridge: which traps are the bridge's, the check of a loaded stub against
 * the table the host links, the bind of that table to the provider's symbols, and the trap itself. fex_host and
 * ppcg_host only wire these in (a hook per trap, hl_stub_verify per loaded image, one hl_provider_open at start-up). */
#ifndef HL_BIND_H
#define HL_BIND_H
#include "hl_flat.h"
#include "../binder.h"

#if defined(HL_BRIDGE) && defined(HL_BRIDGE_TEST)
#error "HL_BRIDGE (production) and HL_BRIDGE_TEST (tests) select different tables and providers: define one"
#endif
/* The table a host links: only the flag names it, so a host without a flag has no bridge code to link. */
#if defined(HL_BRIDGE_TEST)
#define HL_LIB_SYM emu_hl_lib_trivial
#elif defined(HL_BRIDGE)
#define HL_LIB_SYM emu_hl_lib_libdarlinghost
#endif

#define HL_NR_BASE 0x44420000u
#define HL_NR_LAST 0x4442ffffu

/* nr is the whole 64-bit register: a set high half is not in range. */
static inline int hl_nr_in_range(uint64_t nr) { return nr >= HL_NR_BASE && nr <= HL_NR_LAST; }

/* Looks for the stub's ___dh_abi_hash in img (a mapped dylib). The read raises no pages, so call it before
 * gmem_set_strict(1), right after binding. 0: it has none. 1: it matches hl_abi_hash(lib).
 * -1: it differs, or its bytes are not readable guest memory. */
int hl_stub_verify(const struct macho_image *img, const struct emu_hl_library *lib);

/* Binds every function of lib for guest ABI abi to the symbol of its name in the host executable and installs the
 * table for hl_trap. resolve, if set, runs first, once; a nonzero status stops the open. It may be NULL only in a
 * HL_BRIDGE_TEST build. 0, or -1 with "name: reason" in err (nothing is installed). One open per process. */
int hl_provider_open(const struct emu_hl_library *lib, int abi, int32_t (*resolve)(void), char *err, size_t errlen);

/* A trap with nr in range: calls slot nr - HL_NR_BASE with the guest's arguments from frame and stores the result in
 * it. A slot past the table is HL_E_FAULT. Needs the engine of the opened ABI (hl_register_engine). */
int32_t hl_trap(uint32_t nr, void *frame);

#ifdef HL_TEST
void hl_bind_reset(void); /* forgets the installed table */
#endif
#endif
