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

#ifndef _MLDR_EMU_M68K_WINDOW_H_
#define _MLDR_EMU_M68K_WINDOW_H_

#include "emu_m68k.h"

#ifdef __cplusplus
extern "C" {
#endif

// The engine with its guest memory in a window of the host's address space, for hosts where the guest's low 4 GiB cannot be
// mapped (macOS on arm64). This is not in emu_m68k.h, which the i386 host-library bridge is generated from
// (emu/hostlib/m68k.hostlib allows 32-bit arguments only).

// Like m68k_create, with the guest address a at the host address base + a. The window is the range from base up, `size` bytes:
// it is the caller's, reserved and never unmapped inside (a page that holds nothing is PROT_NONE, not a hole), because the
// engine takes a fault for a guest access only in a mapping of the window.
// - `base` is a multiple of the host's page size, and base + size does not wrap around the address space.
// - `size` is at least 4 GiB and a host page: the 4 GiB that 32-bit guest addresses reach, for every CPU model (a 68000's
//   24-bit addresses are masked inside them), and a page after them, which is PROT_NONE like the rest.
// - `lowmem` (the guest address of the block that stands for the addresses below M68K_LOWMEM_SIZE), `stubs` and `nstubs` as
//   in m68k_create: guest addresses, not host ones. The host address of the block is base + lowmem.
// All the guest addresses of the engine's interface (m68k_run's `regs`, m68k_fault_address, the tables of the trace calls) are
// guest addresses. A fault ends a run only when its address is in [base + 0x10000, base + 4 GiB) of the innermost run on the
// thread; m68k_create is m68k_create_window with base 0.
// - A context with a window (base other than 0) never has the JIT: compiled code reads and writes guest memory at the bare guest
//   address (emu_m68k_jit_emit.h, emu_m68k_jit.cpp), which is the host's only at base 0. That is decided in the engine, in one
//   place (m68k_ctx::CreateJit), and neither DARLING_M68K_JIT=1 nor =eager changes it; a hand-set variable is answered by one
//   line on stderr. Only base 0, m68k_create, can have the JIT.
// Returns NULL, after a message on stderr, for an unknown model, a window or an address that is not valid.
m68k_ctx* m68k_create_window(uint32_t model, uint64_t base, uint64_t size, uint32_t lowmem, uint32_t stubs, uint32_t nstubs);

// Like m68k_create_window, for a host that must not call the C library's time zone code (localtime_r binds a special reply
// port of the calling thread on macOS, which a guest's next synchronous Mach call then trips over): the engine never calls
// localtime_r for this context, in create, on a read of Time with an old stamp, or in m68k_clock_sync. The zone is
// `zone_seconds` east of UTC (tm_gmtoff) until m68k_set_time_zone says another. Everything else is as for m68k_create_window.
m68k_ctx* m68k_create_window_zone(uint32_t model, uint64_t base, uint64_t size, uint32_t lowmem, uint32_t stubs, uint32_t nstubs,
	int32_t zone_seconds);

// For a context made by m68k_create_window_zone: the zone is now `zone_seconds` east of UTC. It touches no guest memory: the
// context keeps it, and the block of low memory gets it (and a renewed stamp) at the start of the next m68k_run and in the next
// clock sync, under the fault guard. A context made without a zone is left alone.
void m68k_set_time_zone(m68k_ctx* ctx, int32_t zone_seconds);

// The calls of emu_m68k.h that read or write guest memory outside a run, for a window, with the fault guard armed: they return 0, or
// 1 if a guest memory access faulted (the block of low memory, a table, a name that a descriptor points to is not mapped or does not
// allow the access); a NULL ctx, or tracing off for the trace calls, is 0 and nothing done. m68k_create_window_zone is the same
// for the stores of its create: NULL if the block of low memory cannot be written.
uint32_t m68k_clock_sync_w(const m68k_ctx* ctx);
uint32_t m68k_trace_set_lowmem_map_w(m68k_ctx* ctx, uint32_t bitmap_addr, uint32_t bitmap_bytes);
uint32_t m68k_trace_set_traps_w(m68k_ctx* ctx, uint32_t entries_addr, uint32_t count);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_WINDOW_H_
