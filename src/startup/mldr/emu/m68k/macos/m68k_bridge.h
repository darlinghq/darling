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
// Do not call it from a signal handler; from any thread is fine. The engine takes a mutex and allocates in create and destroy, and a run can throw a
// C++ exception, which allocates too: in a handler that interrupted malloc or create on the same thread the call can wait for ever.
// On the alternate signal stack there is one more reason: on macOS a guest fault inside the run leaves the guard by a jump
// that clears the thread's "on the alternate stack" flag, although the thread is still on that stack, and the next handler that uses
// that stack then starts at its top and overwrites the live frames (reproduced with the real engine on arm64). No caller runs the
// engine in a handler today.
//
// m68k_bridge_flat.h holds the names and codes of the flat functions, this one the rest. The functions are not tied to a table: they work as a table of their
// own, as rows of another table, or called directly. The shim holds no lock, installs no signal handler (the engine does, and
// chains: emu_m68k.h) and does not allocate per call.

#include <stddef.h>
#include <stdint.h>
#include "emu_m68k.h"
#include "m68k_bridge_flat.h" // the codes, the handle rules and the eleven flat functions: the part the host-library bridge reads

#ifdef __cplusplus
extern "C" {
#endif

M68K_STATIC_ASSERT((1U << M68KB_HANDLE_INDEX_BITS) == M68KB_MAX_HANDLES);

// The register block is the engine's, 4-byte aligned; each side that names its size keeps its own copy of these asserts, so that
// a drift fails that side's build. No code writes a literal size.
M68K_STATIC_ASSERT(offsetof(struct m68k_regs, trace_address) + sizeof(uint32_t) == sizeof(struct m68k_regs));
// the value itself, 196, so that a change of the engine's block is noticed here and the guest side's copy is changed with it
M68K_STATIC_ASSERT(sizeof(struct m68k_regs) == 196);
#define M68KB_REGS_SIZE ((uint32_t) sizeof(struct m68k_regs))

// What the host gives the shim, once, before the first guest instruction (the table's open step). The guest never sees it.
// The engine reads and writes guest memory without any check of the bridge's. Its own accesses (the register block, the block of low
// memory, the trace tables and the names) are under a fault guard, so a page that the host took away is a FAULT event or a refused
// call, never a crash; the shim still pins what it uses, so that a page cannot change under a call, and what this says must be true:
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
// The generation that follows `generation` in a slot: 28 bits, never 0. Public so that a test can reach the wrap, which takes 2^28 creates.
uint32_t m68kb_next_generation(uint32_t generation);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_M68K_BRIDGE_H_
