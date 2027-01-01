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

#ifndef _MLDR_EMU_M68K_BRIDGE_FLAT_H_
#define _MLDR_EMU_M68K_BRIDGE_FLAT_H_

// The eleven flat functions of the 68k provider shim and their codes, and nothing else: no engine header, no struct, no pointer but
// a pointer to one uint32. This is the part that crosses the host-library bridge (every argument a uint32 value, or a uint32 out), so
// that the bridge's checker (hostlib_gen_check.py) can read it as it is; m68k_bridge.h includes it and adds what only the host sees
// (the window it gives, m68kb_open and m68kb_close). The annotations of the table's description (m68k.hostlib), found to pass the
// checker for i386, x86_64 and ppc32 (the counts rule does not apply: m68kb_trace_set_traps has a uint32 count and no pointer):
//   fn m68kb_create 6:out
//   fn m68kb_run 4:out
//   fn m68kb_fault_address 2:out
//   fn m68kb_set_address_bits 3:out
//   fn m68kb_set_stub 4:out
//   fn m68kb_trace_enabled 2:out
// and a plain `fn` line, no annotation, for m68kb_destroy, m68kb_set_time_zone, m68kb_trace_set_lowmem_map, m68kb_trace_set_traps and
// m68kb_clock_sync. Checked with hostlib_gen_check.py --model on this file as it is (11 functions, i386, x86_64 and ppc32).

#include <stdint.h>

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

// A budget is a count of instructions: one run is one host call, and a request to stop is seen when it
// returns (it does not wait for a budget to be used up). 0 is no limit in the engine, so it is
// refused here, and so is anything above this: at about 20 to 50 million instructions a second, a million is some 20 to 50 ms.
#define M68KB_BUDGET_MAX 1000000U

// A slot is ONE atomic word: the generation and a state (FREE, CREATING, IDLE, BUSY). Every call, not only run and destroy, moves it
// with one compare-exchange from {this handle's generation, IDLE} to {same, BUSY} and gives it back, so it never waits and holds no
// lock, and a handle of another life, a freed slot or a generation 0 is refused without a write: a stale call cannot make a live
// handle's calls fail. A live handle in use is BUSY, not HANDLE. m68kb_close is declared in m68k_bridge.h, not here.
#define M68KB_MAX_HANDLES 16U
// A handle is never 0: the slot index in the low bits, the generation above.
#define M68KB_HANDLE_INDEX_BITS 4U

// model is M68K_MODEL_*; lowmem, stubs, nstubs as in m68k_create. The guest addresses are checked against the 4 GiB (and the 24
// bits of a 68000 or 68010) before the engine sees them, and the block of low memory is pinned for the call. The time zone is
// `zone_seconds` east of UTC (signed, as a uint32) as the guest knows it: the engine never asks the host's C library (localtime_r binds a special reply
// port of the thread, which breaks the guest's next synchronous Mach call). On success *handle is not 0.
int32_t m68kb_create(uint32_t model, uint32_t lowmem, uint32_t stubs, uint32_t nstubs, uint32_t zone_seconds, uint32_t* handle);
// The zone changes (daylight saving time): the guest wrapper calls this at most once a minute, between budgets. It touches no
// guest memory: the engine keeps the value, and stores it in the block of low memory at the start of the next run (under its fault guard: a run
// pins only its register block) and in the next clock sync (pinned), so nothing is pinned here.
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
// The engine reads these tables, and the names that the descriptors point to, under its own fault guard: a page it cannot read is a
// refused call (M68KB_E_INVAL), not a crash, and a host need not keep the names mapped. The tables are pinned for the call all the same.
int32_t m68kb_trace_set_lowmem_map(uint32_t handle, uint32_t bitmap, uint32_t bytes);
// A table of more than M68K_TRACE_MAX_TRAPS entries is M68KB_E_INVAL, and pins nothing (the engine would only ignore it).
int32_t m68kb_trace_set_traps(uint32_t handle, uint32_t entries, uint32_t count);
int32_t m68kb_clock_sync(uint32_t handle);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_BRIDGE_FLAT_H_
