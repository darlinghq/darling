/* SPDX-License-Identifier: GPL-3.0-only */
/* The bridge's only place for host facts, built on the seam headers in ../host/ (never a second copy of a fact they
 * hold). It carries the guest window the host process runs the guest in, and the engine reader table each host fills.
 * Portable C: no FEX or Dolphin header; the hosts (fex_host, ppcg_host) call hl_win_set and hl_register_engine once,
 * on the main thread, before the guest starts. */
#ifndef HL_HOST_H
#define HL_HOST_H
#include "../../emu/emu_hostlib.h"
#include "../host/ha_page.h"

/* Provider shared buffers come in 16 KiB multiples (libdarlinghost.md, the region-size rule; A2): a protocol fact, not a
 * host one. A host with larger pages widens it, so one rule serves 4 KiB Intel and 16 KiB Apple silicon hosts. It is
 * NOT the window allocator's unit (GMEM_PAGE). Once darlinghost.h is on the base this becomes its DH_ constant. */
#define HL_PROTO_UNIT (4096UL * 4UL)
#define HL_SHARED_UNIT (HA_PAGE_SIZE > HL_PROTO_UNIT ? HA_PAGE_SIZE : HL_PROTO_UNIT)

#define HL_ACC_R 1
#define HL_ACC_W 2

/* Guest memory is [base, base + size). check, when set, says whether the host range may be accessed (gmem_check). */
struct hl_win {
	uint8_t *base;
	uint64_t size;
	int (*check)(const void *host, uint64_t len, int acc);
};

/* Until the seal the window reads as empty (fail closed). Start-up is single-threaded and ends at hl_host_seal(): the host installs the window and registers its engine(s) on
 * the main thread, then seals, before the first guest thread exists. After the seal both are immutable, so guest
 * threads read them without a lock (acquire loads). hl_win_set copies the window and refuses a second one; set and
 * register return -1 once sealed. */
int hl_win_set(const struct hl_win *w);
void hl_host_seal(void);
uint8_t *hl_win_base(void);
uint64_t hl_win_size(void);

/* The host address of guest [g, g + len), or NULL: overflow, outside the window, or refused by the check. Never dies. */
void *hl_g2h(uint64_t g, uint64_t len, int acc);

/* How one guest engine hands over its arguments and takes the result. frame is the engine's register file (or, for
 * i386, the stack pointer). A read that fails (an unreadable stack) returns -1. */
struct hl_engine_ops {
	int (*read_arg32)(const void *frame, unsigned i, uint32_t *out);
	int (*read_arg_ptr)(const void *frame, unsigned i, uint64_t *out);
	void (*set_result)(void *frame, int32_t r);
};

/* Registers the engine that runs guest_arch (an EMU_HL_ABI_* value). 0, or -1 for an unknown arch, an incomplete ops,
 * an arch that already has an engine (a compare-exchange from NULL, so also under concurrency) or a sealed host. */
int hl_register_engine(int guest_arch, const struct hl_engine_ops *ops);
const struct hl_engine_ops *hl_engine(int guest_arch);

#ifdef HL_TEST /* unit tests only: the real hosts never un-set or un-register */
void hl_win_reset(void); /* forgets the window and the seal */
void hl_engines_reset(void); /* forgets every engine and the seal */
#endif
#endif
