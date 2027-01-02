/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef _MLDR_EMU_HOSTLIB32_H_
#define _MLDR_EMU_HOSTLIB32_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "emu_bridge.h"
#include "emu_hostlib.h"

#ifdef __cplusplus
extern "C" {
#endif

// The host-library bridge of the 32-bit guests: a guest calls a function of a wrapped host library whose description
// (emu_hostlib.h) mldr has, and the arguments and the result are converted between the guest's and the host's ABI. The
// guest is i386, or 32-bit PowerPC (emu_hostlib32_set_guest): a ppc guest's data is converted between the ppc32 layouts
// and the host's, with every multi-byte value byte-swapped. Its backend turns the ppc calling convention into the i386
// one for the call (emu/ppc/emu_ppc_hostlib.c), so the arguments arrive as an i386 caller pushes them.
//
// - Integers and floating-point values are widened or narrowed; long double and structs passed or returned by value
//   are not supported, nor are variadic functions (they need a thunk of their own).
// - A pointer to data with the same layout in both ABIs (bytes, strings, ints, structs of those), and a pointer to a
//   struct the library never defines (a handle), is passed as it is: the guest and the host share the address space,
//   and the host heap is below 4 GiB (emu_lowheap32.h). A string the host returns from above 4 GiB is copied, and a
//   handle above 4 GiB (an object in memory the library mapped itself) is given a guest address that stands for it.
// - Data whose layout differs (pointers, long, ...) has a twin: a copy in the other layout. A guest struct passed to the
//   host gets a host copy for the call (or for longer, when the function keeps it: the "keep" annotation), a host struct
//   the guest gets a guest copy that stays until the guest passes it to a function that frees it ("release"). Twins
//   are brought up to date around each call that is passed them (or a pointer into them), through the pointers they
//   contain; twins the guest owns and the library keeps are brought up to date around every call into the library.
//   An array argument whose length only the library knows ("upto") is the exception: the library gets a plain copy of
//   what is readable from its start, which stands for nothing in the guest's memory and goes with the call.
//   Only the fields one side changed since the last update are written to the other side; bitfields are copied bit
//   by bit.
// - A guest function pointer becomes a host function that calls it (a callback), a host function pointer an i386
//   stub; each turns back into the original when it comes back. Host memory above 4 GiB passed to a callback (a
//   buffer on the host stack) is lent to the guest as a copy.
//
// Not supported yet: a callback that leaves through longjmp (libpng and libjpeg error handlers do, on bad data) does not
// unwind the host frames it skips; a callback into i386 code cannot return a floating-point value; a ppc guest cannot
// pass or get a struct by value.

// A call of a guest function by the bridge (a callback the guest passed to a host library). The arguments are as an
// i386 caller pushes them: a word each, two (the low one first) for a 64-bit integer or a double; arg_words says how
// many words each argument takes, and bit i of fp_args that argument i is floating-point (a float's bits in one word).
struct emu_hl_guest_call {
	uint32_t fn;
	const uint32_t* words;
	size_t nwords;
	const uint8_t* arg_words;
	size_t nargs;
	uint64_t fp_args;
	bool wide_result;   // the result is a 64-bit integer
	bool fp_result;     // the result is floating-point
};

struct emu_hl_guest_result {
	uint64_t integer;   // the integer or pointer result (all 64 bits of a wide one)
	double fp;          // a floating-point result, if has_fp
	bool has_fp;
};

typedef struct emu_hl_guest_result (*emu_hl_guest_invoke_fn)(const struct emu_hl_guest_call* call);

// The guest's ABI (EMU_HL_ABI_I386, the default, or EMU_HL_ABI_PPC32), and how its functions are called. The backend
// sets it before the guest runs.
void emu_hostlib32_set_guest(int abi, emu_hl_guest_invoke_fn invoke);
int emu_hostlib32_guest_abi(void);

// A 32-bit or 16-bit value in guest memory, in the guest's byte order (for thunks)
uint32_t emu_hostlib32_load32(const void* guest);
void emu_hostlib32_store32(void* guest, uint32_t value);
uint16_t emu_hostlib32_load16(const void* guest);
void emu_hostlib32_store16(void* guest, uint16_t value);

// Reads or writes a 32-bit value in guest memory in the guest's byte order, the access being checked (for thunks):
// 0, or -EFAULT when the memory cannot be accessed
int emu_hostlib32_read_u32(uint32_t guest, uint32_t* value);
int emu_hostlib32_write_u32(uint32_t guest, uint32_t value);

// Calls guest function `fn` with `nargs` integer or pointer arguments (for thunks); returns its integer result
uint32_t emu_hostlib32_invoke_guest(uint32_t fn, const uint32_t* args, size_t nargs);

// Why a function cannot be called from the guest's code; NULL when it can.
const char* emu_hostlib32_unsupported(const struct emu_hl_library* lib, uint16_t fn_type);

// Calls host function `fn` of type `fn_type` (a FUNCTION of lib) with the guest's arguments on its stack, as
// emu_dlsym32_marshal_call does. `anns` are the function's annotations (may be NULL).
int emu_hostlib32_call(const struct emu_hl_library* lib, uint16_t fn_type, const struct emu_hl_ann* anns,
	size_t nanns, const char* name, const void* fn, struct emu_i386_state* st);

// For thunks: the guest address of a guest copy of host object `host`, of the type named `type_name` (a typedef the
// description names, or a type's spelling, e.g. "struct TT_OS2_"), made or brought up to date now; it stays until the
// host frees the object or the guest frees it through the library. For opaque types, returns `host` directly when
// below 4 GiB or a stable opaque handle otherwise. 0 on failure.
uint32_t emu_hostlib32_host_object(const struct emu_hl_library* lib, const char* type_name, void* host);

// For thunks: carries what the guest changed in its copy of host data at `guest` over to the host. The conversion of a
// call does not reach a copy behind a pointer in a struct the guest left as it was. Nothing when there is no such copy.
int emu_hostlib32_push_guest_copy(const struct emu_hl_library* lib, uint32_t guest);

// For thunks: a host function of the function pointer type `type_name` of lib (a typedef the description names) that
// calls guest function `guest_fn`. NULL on failure.
void* emu_hostlib32_host_callback(const struct emu_hl_library* lib, const char* type_name, uint32_t guest_fn);

// For thunks: the host address a guest pointer to data of lib stands for: the host data a guest copy is of, or the
// guest address itself. Does not bring anything up to date.
void* emu_hostlib32_host_of(const struct emu_hl_library* lib, uint32_t guest);

// The thunks of functions the descriptions cannot cover (emu_hostlib32_thunks.c)
struct emu_dlsym32_thunk;
const struct emu_dlsym32_thunk* emu_hostlib32_thunk_find(const char* name);

void emu_hostlib32_fork_lock(void);
void emu_hostlib32_fork_unlock(bool is_child);

// The same for the libdbus iterator thunks' table (emu_hostlib32_dbus.c)
void emu_hostlib32_dbus_fork_lock(void);
void emu_hostlib32_dbus_fork_unlock(bool is_child);
// ... and for the libwayland-client thunks' tables (emu_hostlib32_wayland.c)
void emu_hostlib32_wayland_fork_lock(void);
void emu_hostlib32_wayland_fork_unlock(bool is_child);
// ... and for the libpulse buffer thunks' table (emu_hostlib32_pulse.c)
void emu_hostlib32_pulse_fork_lock(void);
void emu_hostlib32_pulse_fork_unlock(bool is_child);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_HOSTLIB32_H_
