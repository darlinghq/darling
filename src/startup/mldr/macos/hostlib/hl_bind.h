/* SPDX-License-Identifier: GPL-3.0-only */
/* The host-neutral binding core of the hostlib bridge: which traps are the bridge's, the check of a loaded stub against
 * the table the host links, the bind of that table to the provider's symbols, and the trap itself. fex_host and
 * ppcg_host only wire these in (a hook per trap, hl_stub_verify per loaded image, one hl_provider_open at start-up). */
#ifndef HL_BIND_H
#define HL_BIND_H
#include "hl_flat.h"
#include "hl_slots.h"
#include "../binder.h"

#if defined(HL_BRIDGE) && defined(HL_BRIDGE_TEST)
#error "HL_BRIDGE (production) and HL_BRIDGE_TEST (tests) select different tables and providers: define one"
#endif
/* nr is the whole 64-bit register: a set high half is not in range. */
static inline int hl_nr_in_range(uint64_t nr) { return nr >= HL_NR_BASE && nr <= HL_NR_LAST; }

/* What the host gives a table's open step, once, before the guest runs (the guest never sees it). guest_size bytes
 * from base are the guest's address space, guard_after inaccessible bytes follow them. pin makes the guest range
 * [guest_addr, guest_addr + len) safe for the provider to read (access HL_ACC_R) or read and write (HL_ACC_W set) until unpin
 * with the same range: 0, or not 0 (and nothing pinned) if a page is unmapped or denies the access. Both may be called
 * from any thread, inside a bridge call. The struct lives for the whole run, so a table may keep the pointer. */
struct hl_host_env {
	void *base;
	uint64_t guest_size;
	uint64_t guard_after;
	int (*pin)(uint64_t guest_addr, uint64_t len, unsigned access);
	void (*unpin)(uint64_t guest_addr, uint64_t len);
};

/* One bridged library: its name (the table's own), its index (its slots start at HL_LIB_BASE(index)), its table and
 * the provider's open step. open runs before the seal, so it must not use hl_g2h: base and guest_size are its view of the
 * guest. It returns 0, or a nonzero status that stops the open. It may be NULL only in a HL_BRIDGE_TEST build. */
struct hl_table {
	unsigned index;
	const struct emu_hl_library *lib;
	int32_t (*open)(const struct hl_host_env *env);
};

/* Looks for the stub's ___dh_abi_hash in img (a mapped dylib). The read raises no pages, so call it before
 * gmem_set_strict(1), right after binding. 0: it has none. 1: it matches hl_abi_hash(t->lib, the base of t->index).
 * -1: it differs, or its bytes are not readable guest memory, or t is NULL (a stub of no table of this host). */
int hl_stub_verify(const struct macho_image *img, const struct hl_table *t);

/* Binds every function of every table of tabs[0..n) for guest ABI abi to the symbol of its name in the host executable
 * and installs them for hl_trap. Every table is checked and bound first (an index below HL_LIB_COUNT that no other has, at most
 * HL_LIB_SLOTS functions, an open step, every symbol); only then the open step of each runs, with env, in the order given, and a
 * nonzero status stops the open and names the library. 0, or -1 with "name: reason" in err (nothing is installed). An open step
 * that succeeded is not undone (there is no close step): a later table's failing open step must end the process. One open per
 * process. */
int hl_provider_open(const struct hl_table *const *tabs, size_t n, int abi, const struct hl_host_env *env, char *err, size_t errlen);

/* A trap with nr in range: calls the function of the library that owns nr with the guest's arguments from frame and
 * stores the result in it. A number no table owns (a library that is not opened, or a slot past its functions) is
 * HL_E_FAULT and nothing runs. Needs the engine of the opened ABI (hl_register_engine). */
int32_t hl_trap(uint32_t nr, void *frame);

#ifdef HL_TEST
void hl_bind_reset(void); /* forgets the installed table */
#endif
#endif
