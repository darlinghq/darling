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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// A big-endian (ppc) guest may call a host function whose pointer arguments only point to bytes (a NUL-terminated
// string or a byte buffer, signature letter s), because those read the same in either byte order. A function whose
// pointers point to other data (letter p) is refused for it, since the pointees would need converting. The i386 guest
// gets both.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "emu/emu_bridge.h"
#include "emu/emu_dlsym32.h"
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"

static int failures;

// the bridge's copies to and from the guest, which share the address space here
int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }
// no guest code runs in this test
uint32_t emu_invoke_guest_callback32(uint32_t fn, const uint32_t* args, size_t nargs) { (void)fn; (void)args; (void)nargs; return 0; }

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

static int sig_is(const char* name, const char* sig)
{
	const char* got = emu_dlsym32_lookup_sig(name);
	return got != NULL && strcmp(got, sig) == 0;
}

static uint32_t wrap(void* fn, const char* name, char* err, size_t cap)
{
	return emu_dlsym32_wrap(fn, name, err, cap);
}

static void run(const char* abi_name, int abi, int string_functions_wrap)
{
	char what[160], err[160];
	emu_hostlib32_set_guest(abi, NULL);
	const int strings = wrap((void*)setenv, "setenv", err, sizeof(err)) != 0 &&
		wrap((void*)unsetenv, "unsetenv", err, sizeof(err)) != 0 &&
		wrap((void*)access, "access", err, sizeof(err)) != 0 &&
		wrap((void*)strlen, "strlen", err, sizeof(err)) != 0 &&
		wrap((void*)memcpy, "memcpy", err, sizeof(err)) != 0;
	snprintf(what, sizeof(what), "%s: setenv, unsetenv, access, strlen and memcpy get stubs", abi_name);
	check(strings == string_functions_wrap, what);
	err[0] = '\0';
	const uint32_t sincos_stub = wrap((void*)sincos, "sincos", err, sizeof(err));
	snprintf(what, sizeof(what), "%s: sincos (pointers to doubles) %s", abi_name,
		abi == EMU_HL_ABI_PPC32 ? "is refused with a reason" : "gets a stub");
	check(abi == EMU_HL_ABI_PPC32 ? sincos_stub == 0 && strstr(err, "pointer arguments") != NULL : sincos_stub != 0, what);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	check(sig_is("setenv", "i:ssi") && sig_is("unsetenv", "i:s") && sig_is("access", "i:si") && sig_is("strlen", "U:s") &&
		sig_is("sincos", "v:dpp"), "string arguments are s, pointers to other data stay p");
	check(emu_dlsym32_sig_valid("i:ssi") && emu_dlsym32_sig_valid("p:siU") && !emu_dlsym32_sig_valid("i:xs") &&
		!emu_dlsym32_sig_valid("s:i"), "s is a valid argument letter and not a result letter");
	run("i386", EMU_HL_ABI_I386, 1);
	run("ppc32", EMU_HL_ABI_PPC32, 1);
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("all passed\n");
	return 0;
}
