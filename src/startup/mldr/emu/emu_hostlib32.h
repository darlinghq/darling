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

// The i386 side of the host-library bridge: an i386 guest calls a function of a wrapped host library whose description
// (emu_hostlib.h) mldr has, and the arguments and the result are converted between the i386 and the host's ABI.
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
//   Only the fields one side changed since the last update are written to the other side; bitfields are copied bit
//   by bit.
// - A guest function pointer becomes a host function that calls it (a callback), a host function pointer an i386
//   stub; each turns back into the original when it comes back. Host memory above 4 GiB passed to a callback (a
//   buffer on the host stack) is lent to the guest as a copy.
//
// Not supported yet: a callback that leaves through longjmp (libpng and libjpeg error handlers do, on bad data) does not
// unwind the host frames it skips; a callback cannot return a floating-point value.

// Why a function cannot be called from i386 code; NULL when it can.
const char* emu_hostlib32_unsupported(const struct emu_hl_library* lib, uint16_t fn_type);

// Calls host function `fn` of type `fn_type` (a FUNCTION of lib) with the guest's arguments on its stack, as
// emu_dlsym32_marshal_call does. `anns` are the function's annotations (may be NULL).
int emu_hostlib32_call(const struct emu_hl_library* lib, uint16_t fn_type, const struct emu_hl_ann* anns,
	size_t nanns, const char* name, const void* fn, struct emu_i386_state* st);

// For thunks: the guest address of a guest copy of host object `host`, of the type named `type_name` (a typedef the
// description names, or a type's spelling, e.g. "struct TT_OS2_"), made or brought up to date now; it stays until the
// host frees the object or the guest frees it through the library. 0 on failure.
uint32_t emu_hostlib32_host_object(const struct emu_hl_library* lib, const char* type_name, void* host);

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
