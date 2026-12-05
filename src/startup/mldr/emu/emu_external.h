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

#ifndef _MLDR_EMU_EXTERNAL_H_
#define _MLDR_EMU_EXTERNAL_H_

// The external emulator backend of the emulation layer.
//
// Where neither the host nor an in-process backend (emu_engine) runs a guest architecture, mldr can replace
// itself with an emulator process that runs Darling's loader built for that architecture (a Linux ELF of the
// guest architecture: mldr32 for i386, an mldr of another architecture, ...). The emulator, its arguments and
// the loader come from the environment, per guest architecture:
//
//   DARLING_EMULATOR_<ARCH>                 the emulator's absolute path, then its own arguments, separated
//                                           by blanks (no quoting)
//   DARLING_EMULATOR_<ARCH>_LOADER          absolute path of the loader to run under it; see
//                                           emu_external_default_loader() for the default
//   DARLING_EMULATOR_<ARCH>_REPLACE_NATIVE  "1": use the emulator even for an architecture the host runs
//                                           itself (for example i386 on an x86_64 kernel without its 32-bit
//                                           compatibility layer)
//
// <ARCH> is one of the names emu_external_arch_name() returns. mldr executes
//
//   <emulator> <emulator arguments...> <loader> <the program's argv[0]> <the program's arguments...>
//
// in place of itself (same process, same file descriptors), with the environment it was given plus
// EMU_EXTERNAL_GUEST_ENV (the guest architecture's name) and, when the program path is not the program's
// argv[0], EMU_EXTERNAL_EXEC_PATH_ENV (the host path of the program). The loader takes both out of the
// environment before the program runs, and never hands the program to another emulator.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EMU_EXTERNAL_ENV_PREFIX "DARLING_EMULATOR_"
#define EMU_EXTERNAL_GUEST_ENV "__mldr_emulated_arch"
#define EMU_EXTERNAL_EXEC_PATH_ENV "__mldr_exec_path"

// The most words DARLING_EMULATOR_<ARCH> may have
#define EMU_EXTERNAL_MAX_WORDS 32
#define EMU_EXTERNAL_PATH_MAX 4096

// The configuration name of a Mach-O cputype ("X86_64", "I386", "ARM64", "ARM", "PPC", "PPC64"), or NULL for
// a cputype the backend has no name for.
const char* emu_external_arch_name(uint32_t cputype);

// The cputype of a configuration name, or 0.
uint32_t emu_external_arch_cputype(const char* name);

// The architectures looked for, in this order, in a universal file that has no slice the host or an
// in-process backend runs: 64-bit before 32-bit. The list ends with a 0.
extern const uint32_t emu_external_arch_order[];

struct emu_external_config
{
	char command[EMU_EXTERNAL_PATH_MAX];  // DARLING_EMULATOR_<ARCH>
	char loader[EMU_EXTERNAL_PATH_MAX];   // DARLING_EMULATOR_<ARCH>_LOADER, or the default
	bool replace_native;                  // DARLING_EMULATOR_<ARCH>_REPLACE_NATIVE=1
};

enum emu_external_config_result
{
	EMU_EXTERNAL_NOT_CONFIGURED = 0, // DARLING_EMULATOR_<ARCH> is unset or empty, or the cputype has no name
	EMU_EXTERNAL_CONFIGURED,
	EMU_EXTERNAL_INVALID,            // configured, but unusable; the reason is in the error buffer
};

typedef const char* (*emu_external_getenv_fn)(const char* name);

// Whether DARLING_EMULATOR_<ARCH> is set to something other than blanks for `cputype`: a cheap first check,
// so that programs of unconfigured architectures cost nothing more.
bool emu_external_is_set(uint32_t cputype, emu_external_getenv_fn get);

// Reads the configuration for `cputype` through `get` (getenv in mldr). `default_loader` is used when
// DARLING_EMULATOR_<ARCH>_LOADER is unset or empty; it may be NULL or empty when there is none.
// `out->replace_native` is set for every result, so that an invalid configuration can be ignored where the
// external backend would not be used anyway.
enum emu_external_config_result emu_external_config_get(uint32_t cputype, emu_external_getenv_fn get,
		const char* default_loader, struct emu_external_config* out, char* error, size_t error_size);

// The loader used when DARLING_EMULATOR_<ARCH>_LOADER is not set: `self` (this mldr's own path) for the
// architecture it is built for (`self_cputype`), and `mldr32` next to a 64-bit mldr for i386. Writes an empty
// string (and returns false) where there is no default.
bool emu_external_default_loader(const char* self, uint32_t self_cputype, uint32_t cputype, char* out,
		size_t out_size);

// Whether an image of a guest architecture goes to the external backend. `native`: the host runs it itself;
// `in_process`: an in-process backend of this build runs it (that always wins); `configured` and
// `replace_native` as read by emu_external_config_get(); `under_emulator`: this mldr is itself the loader an
// external emulator runs, which never hands the program on again.
bool emu_external_wanted(bool native, bool in_process, bool configured, bool replace_native, bool under_emulator);

// Splits `config->command` in place and fills `out` with the emulator's words, the loader, then
// argv[1..argc-1] and a NULL. Returns the number of pointers before the NULL, or -1 if the command is empty,
// has too many words, or `out` (room for `out_size` pointers) is too small.
int emu_external_argv(struct emu_external_config* config, int argc, char* const* argv, char** out,
		size_t out_size);

#endif
