/* SPDX-License-Identifier: GPL-3.0-only */
/* The PEF run harness: a struct cfm_host (the seam of LaunchCFMApp's core, src/frameworks/Carbon/LaunchCFMApp/
   cfm_host.h) whose guest is Dolphin's PowerPC interpreter, driven through the backend interface mldr uses
   (src/startup/mldr/emu/ppc/emu_ppc_backend.h, darling_ppc_run). The core therefore prepares and starts the
   fixtures for real; only the machine under it is the harness's. The scenarios are in run_fixture.c. */
#ifndef PEFRUN_H
#define PEFRUN_H

#include <stddef.h>
#include <stdint.h>

#include "cfm_bridge.h"
#include "cfm_gate.h"
#include "cfm_host.h"

/* PEFRUN_MAX_BRIDGES is the number of bridge routine entries the host hands out (a real application imports about 30; each
   import is an entry), PEFRUN_MAX_BRIDGE_CALLS the number of calls to them that are recorded. The default arena fits files of a few
   megabytes (the real samples are 230 to 750 KB, and the file, its sections and the stack share the arena). */
enum { PEFRUN_MAX_CALLS = 16, PEFRUN_MAX_REGIONS = 32, PEFRUN_MAX_BRIDGES = 160, PEFRUN_MAX_BRIDGE_CALLS = 4096,
	PEFRUN_MAX_FLUSHES = 16, PEFRUN_DEFAULT_ARENA = 0x800000, PEFRUN_MIN_ARENA = 0x40000, PEFRUN_MAX_ARENA = 0x40000000 };

/* One guest call, as the harness saw it: what the callee got in r1 and r2, what it left, and whether the guest
   ran at all (a register it may change did change) and came back to the return trap. */
struct pefrun_call {
	uint32_t tvect, r1_in, r2_in, r3, r2, r1;
	int returned, ran;
};

/* Everything the guest did since pefrun_reset */
struct pefrun {
	uint8_t out[4096];  /* the bytes of its write() calls */
	size_t out_len;
	struct pefrun_call calls[PEFRUN_MAX_CALLS];
	unsigned call_count;
	uint32_t exit_handlers[PEFRUN_MAX_CALLS];  /* at_exit vectors, in the order registered */
	unsigned exit_handler_count;
	struct { uint8_t *host; uint32_t length; unsigned prot; } regions[PEFRUN_MAX_REGIONS];
	unsigned region_count;
	/* each flush the core asked for, in order: the range, the protection of the region that holds its first byte when
	   asked (0 if none does) and a checksum of the range's bytes at that moment (pefrun_checksum) */
	struct { uint32_t address, length; unsigned prot; uint32_t checksum; } flushes[PEFRUN_MAX_FLUSHES];
	unsigned flush_count;
	/* the bridge routines the guest called, in order, and the r3 each was called with */
	const struct cfm_bridge_routine *bridge_calls[PEFRUN_MAX_BRIDGE_CALLS];
	uint32_t bridge_args[PEFRUN_MAX_BRIDGE_CALLS];
	unsigned bridge_call_count;
};

extern struct pefrun pefrun;

/* Maps the guest memory, PEFRUN_DEFAULT_ARENA bytes or the decimal number in $PEFRUN_ARENA_BYTES; 0 if that is not a whole number
   of pages between PEFRUN_MIN_ARENA and PEFRUN_MAX_ARENA, or the mapping or the backend fails. */
int pefrun_init(void);
/* The same with an arena of the given size, which has to be a whole number of pages in that range. With PEFRUN_WINDOW=1 in the
   environment the guest is always in a window (darling_ppc_set_guest_base), as on a host with no low addresses, so guest addresses are
   not host addresses; 0, empty or unset takes the low addresses if they are free, and any other value fails. */
int pefrun_init_size(uint32_t arena_bytes);
/* Clears the guest memory and the record above, ready for the next fragment. */
void pefrun_reset(void);
/* The environment the bridge routines run in. The harness fills in guest, so that a routine can reach the arena; the
   caller supplies the rest and keeps it valid until the next call to this function. */
void pefrun_set_bridge_env(struct cfm_bridge_env *env);
/* The host that maps from the arena, resolves libSystem's write to a trap stub and calls through the interpreter. */
const struct cfm_host *pefrun_cfm_host(void);
/* A function of this process that the guest can call as a Mach-O function: *address is guest code (`li r0,n; sc; blr`) that
   runs fn with the guest's r3 to r10 and gives back the r3 that fn stores in *r3, which is regs[0] first. A message from fn
   stops the guest, as a bridge routine's does. Inside fn, pefrun_invoke runs guest code nested in this call. Cleared by
   pefrun_reset. Nonzero on success. */
typedef const char *(*pefrun_native)(void *ctx, const uint32_t regs[CFM_BRIDGE_ARGS], uint32_t *r3);
int pefrun_native_entry(pefrun_native fn, void *ctx, uint32_t *address);
/* Makes *host serve the bridge routines through the gate of cfm_gate.h, as the PowerPC LaunchCFMApp does: *gate is made over
   host and env (which gets its guest accessor, as pefrun_set_bridge_env gives it), its entries and thunks are guest code,
   and its dispatch, stored in *dispatch, is a native entry that runs cfm_gate_run on the words the entry stored and records
   each call in pefrun.bridge_calls and bridge_args. host->ctx becomes gate; everything else of *host is kept, so *host
   keeps its call (a thunk, for one) and its flush (which a mutant may wrap). Call after pefrun_reset. Nonzero on success. */
int pefrun_use_gate(struct cfm_host *host, struct cfm_gate *gate, struct cfm_bridge_env *env, uint32_t *dispatch);
/* Calls the code at entry the way a Mach-O caller does: pc = entry, r3 = arg, r2 and r12 hold values that are no
   vector's, LR at the return trap. Recorded in pefrun.calls like host.call, with entry in the tvect field, but r2 is
   not expected back as it was. Returns r3. */
uint32_t pefrun_call_macho(uint32_t entry, uint32_t arg);
/* The same with args as r3 up (nargs of them, at least 1): a Mach-O function with several parameters, such as cfm_call.s */
uint32_t pefrun_call_macho_n(uint32_t entry, const uint32_t *args, unsigned nargs);
/* The same for a bridge routine to call a guest routine with r3 to r10 = args (a cfm_invoke, cfm_mixedmode.h): runs the
   guest nested inside the call that reached the routine. Returns r3. */
uint32_t pefrun_invoke(void *ctx, uint32_t code, const uint32_t args[CFM_INVOKE_ARGS]);
/* Calls the vectors registered with at_exit, in the order registered (cfm_host.h says no more) */
void pefrun_run_exit_handlers(void);

uint32_t pefrun_be32(const uint8_t *p);
void pefrun_put32(uint8_t *p, uint32_t v);
/* A checksum of the length bytes at a guest address in the arena (what a flush recorded, for comparison) */
uint32_t pefrun_checksum(uint32_t address, uint32_t length);
/* The host address of a guest address in the arena */
uint8_t *pefrun_host(uint32_t guest);
/* Why the last guest call that did not come back stopped (empty if it did) */
const char *pefrun_fault(void);
/* The guest address of a host address in the arena */
uint32_t pefrun_guest(const uint8_t *host);
/* Writes one instruction into a region the core has protected: a mutant patches the code it prepared */
void pefrun_patch(uint32_t guest, uint32_t word);

#endif
