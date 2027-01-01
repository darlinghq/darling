/*
This file is part of Darling.

Copyright (C) 2026 Darling contributors

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _MLDR_EMU_M68K_BRIDGE_H_
#define _MLDR_EMU_M68K_BRIDGE_H_

// The provider shim between the macOS host-library bridge and the 68k engine (emu_m68k.h, emu_m68k_window.h). The engine's own
// interface cannot cross the bridge (pointer results, a pointer as the first argument, 64-bit window arguments), so this is the
// flat form of it: every function returns an int32 (0 or one of the M68KB_E_ codes) and passes values back through pointers to
// one uint32; a context is a uint32 handle, and the window base is the host's, never the guest's.
//
// This one header holds all the names, types and codes. The functions are not tied to a table: they work as a table of their
// own, as rows of another table, or called directly. The shim holds no lock, installs no signal handler (the engine does, and
// chains: emu_m68k.h) and does not allocate per call.

#include <stddef.h>
#include <stdint.h>
#include "emu_m68k.h"

#ifdef __cplusplus
extern "C" {
#endif

#define M68KB_OK 0
// The error codes are -64 and below, outside the range of the bridge's own HL_E_ codes (-1 to -8), so that a caller can tell who
// refused. Every out value (a uint32 pointed to) is set to 0 first, whatever the result: the bridge writes them back either way.
#define M68KB_E_INVAL (-64)  // a bad argument: unknown model, a guest address or length outside the 4 GiB, NULL out, bad bits, a budget
                             // of 0 or over M68KB_BUDGET_MAX, or memory the shim needs to touch that the host refused to pin
#define M68KB_E_HANDLE (-65) // 0, unknown, free, stale generation, foreign
#define M68KB_E_WINDOW (-66) // not opened, opened twice, or the window is not valid
#define M68KB_E_BUSY (-67)   // the handle is not idle (by any call, on any thread, or in a signal handler of the calling thread)
#define M68KB_E_TABLE (-68)  // all M68KB_MAX_HANDLES slots are in use
// An allocation failure in the engine ends the process (emu_m68k_alloc.cpp), so there is no code for it; a create that the engine
// refuses after the shim's own checks (it has no other reason) is M68KB_E_INVAL.

// A budget is a count of instructions: one run is one host call, and a stop waits for it. 0 is no limit in the engine, so it is
// refused here, and so is anything above this: at about 20 to 50 million instructions a second, a million is some 20 to 50 ms.
#define M68KB_BUDGET_MAX 1000000U

// Handle states differ from the first plan (one atomic word of generation and state): a slot has a state (FREE, CREATING, LIVE,
// DESTROYING), a generation and a `busy` flag, each its own atomic. Every call, not only run and destroy, takes the handle with a
// compare-exchange of `busy` from 0 to 1 and gives it back, so it never waits and never holds a lock, and destroy frees the
// context only while it holds `busy` and no call is in the slot. The generation changes only while the slot is not LIVE, so
// a stale handle is refused whatever the state of the slot is now, and a live handle that is in use is BUSY, not HANDLE. The
// words are separate so that the answer for a stale handle does not depend on who else is running (HANDLE, never BUSY); the
// price is a few more atomic operations per call, of no weight next to a run.
#define M68KB_MAX_HANDLES 16U
// A handle is never 0: the slot index in the low bits, the generation above.
#define M68KB_HANDLE_INDEX_BITS 4U
M68K_STATIC_ASSERT((1U << M68KB_HANDLE_INDEX_BITS) == M68KB_MAX_HANDLES);

// The register block is the engine's, 4-byte aligned; each side that names its size keeps its own copy of these asserts, so that
// a drift fails that side's build. No code writes a literal size.
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, trace_address) + sizeof(uint32_t) == sizeof(struct m68k_regs));
#define M68KB_REGS_SIZE ((uint32_t) sizeof(struct m68k_regs))

// What the host gives the shim, once, before the first guest instruction (the table's open step). The guest never sees it.
// The engine reads and writes guest memory without any check of the bridge's, and a few of its accesses are outside its fault
// guard (it stores to low memory at create, in m68kb_clock_sync and at the start of a run, and reads the trace tables), so what this
// says must be true:
// - `base` is the host address of guest address 0, a multiple of the host page size and not 0 (a base of 0 is the engine's own mode
//   for the host's low 4 GiB, which a bridged host does not have: `M68KB_E_WINDOW`);
// - the guest's 4 GiB are [base, base + guest_size): `guest_size` is exactly 4 GiB. Every page of it is a mapping of the host's (a
//   PROT_NONE one where the guest has nothing, never a hole: the engine takes a fault only in a mapping);
// - `guard_after` bytes follow at base + guest_size: at least one host page, a multiple of it, inaccessible and also a mapping. A 4-byte
//   access at the last guest address, and the word after the last stub, end in it, and the engine wants the window it is given
//   to hold a page more than the 4 GiB (emu_m68k_window.h), so it gets guest_size + guard_after. Guest addresses are bounded by
//   guest_size, never by that sum. What the host keeps below `base` is its own: nothing reaches it;
// - `pin` makes the guest range [address, address + length) safe for the engine to read (write == 0) or read and write
//   (access includes M68KB_W) until `unpin`, with the same range: it returns 0, or not 0 if any page of it is unmapped or denies
//   the access, and then pins nothing. A pin lives inside one call, every exit of it unpins. The shim calls them around every
//   create, run, clock sync and trace table call, for
//   the register block, the block of low memory and the tables, and around nothing else. Both may be called on any thread, at the
//   same time, and are called with no shim lock held (there is none).
// (the types of pin and unpin are core's gmem ones and may change until that branch lands: they are only here)
#define M68KB_R 1U
#define M68KB_W 2U
struct m68kb_host {
	void* base;
	uint64_t guest_size;
	uint64_t guard_after;
	int (*pin)(uint64_t guest_addr, uint64_t len, unsigned access);
	void (*unpin)(uint64_t guest_addr, uint64_t len);
};

// Host only (not in any table). Returns M68KB_E_INVAL for NULL or a NULL pin or unpin, M68KB_E_WINDOW for a second open and for a
// window that breaks the rules above; every other function, before an open, returns M68KB_E_WINDOW. m68kb_close undoes the
// open, for a host that shuts down and for tests: M68KB_E_BUSY while a handle is live.
int32_t m68kb_open(const struct m68kb_host* host);
int32_t m68kb_close(void);

// model is M68K_MODEL_*; lowmem, stubs, nstubs as in m68k_create. The guest addresses are checked against the 4 GiB (and the 24
// bits of a 68000 or 68010) before the engine sees them, and the block of low memory is pinned for the call. The time zone is
// `zone_seconds` east of UTC (signed, as a uint32) as the guest knows it: the engine never asks the host's C library (localtime_r binds a special reply
// port of the thread, which breaks the guest's next synchronous Mach call). On success *handle is not 0.
int32_t m68kb_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs, uint32_t zone_seconds, uint32_t* handle);
// The zone changes (daylight saving time): the guest wrapper calls this at most once a minute, between budgets. It touches no
// guest memory: the engine keeps the value, and stores it in the block of low memory at the start of the next run and in the next
// clock sync (which are pinned), so nothing is pinned here.
int32_t m68kb_set_time_zone(uint32_t handle, uint32_t seconds_east);
// Runs at most `budget` instructions, 1 to M68KB_BUDGET_MAX, and puts the engine's event word in *event unchanged: a guest fault is
// M68KB_OK with M68K_EVENT_FAULT (also when the registers cannot be stored, a write at the block: the block is then partly stored).
// `regs` is a guest address: 4-aligned, from M68K_LOWMEM_SIZE, the block inside the 4 GiB, pinned for the call. Only this call
// blocks. Every call on a handle, of any kind, is refused with M68KB_E_BUSY while another is in progress on it, whichever thread
// it is on; one engine may be used by several threads one at a time (under the caller's own lock).
int32_t m68kb_run(uint32_t handle, uint32_t regs, uint32_t budget, uint32_t* event);
int32_t m68kb_destroy(uint32_t handle);
int32_t m68kb_fault_address(uint32_t handle, uint32_t* address);
// *ok is the engine's 0 or 1 (a 68000 does not take 32 bits); bits other than 24 and 32 are M68KB_E_INVAL.
int32_t m68kb_set_address_bits(uint32_t handle, uint32_t bits, uint32_t* ok);
// stub is 1 to nstubs - 1, kind a M68K_STUB_*; otherwise M68KB_E_INVAL.
int32_t m68kb_set_stub(uint32_t handle, uint32_t stub, uint32_t kind, uint32_t* ok);
int32_t m68kb_trace_enabled(uint32_t handle, uint32_t* on);
// The engine reads these tables, outside any fault guard, while the call runs: they are pinned for it. The names that the
// descriptors point to are not: a host that turns tracing on keeps them mapped.
int32_t m68kb_trace_set_lowmem_map(uint32_t handle, uint32_t bitmap, uint32_t bytes);
int32_t m68kb_trace_set_traps(uint32_t handle, uint32_t entries, uint32_t count);
int32_t m68kb_clock_sync(uint32_t handle);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_BRIDGE_H_
