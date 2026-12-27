/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Lubos Dolezel */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// A host library may hand out a string from a file it has mapped, which is above 4 GiB also when the host heap is below it:
// fontconfig's strings are in its cache files, and FcPatternGetString stores a pointer to one, of the type unsigned char *.
// The guest gets a copy below 4 GiB. A fake function stands in for fontconfig's; the description is the real one.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_hostobj32.h"
#include "emu/emu_lowheap32.h"

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }
uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	(void)guest_fn; (void)args; (void)nargs;
	abort();
}

static unsigned char* g_string;

static int fake_get_string(const void* pattern, const char* object, int n, unsigned char** s)
{
	(void)pattern;
	*s = g_string;
	return strcmp(object, "family") == 0 && n == 0 ? 0 : 1;
}

int main(void)
{
	void* high = mmap((void*)0x200000000ULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (high == MAP_FAILED || (uintptr_t)high < EMU_GUEST32_TOP) {
		fprintf(stderr, "FAIL: no page above 4 GiB\n");
		return 1;
	}
	g_string = high;
	strcpy((char*)g_string, "Liberation Sans");

	emu_lowheap32_enable();
	check(emu_lowheap32_enabled(), "the host heap is below 4 GiB");
	emu_hostlib32_set_guest(EMU_HL_ABI_I386, NULL);
	const struct emu_hl_library* lib = NULL;
	const struct emu_hl_func* fn = emu_hl_find("FcPatternGetString", &lib);
	check(fn != NULL, "FcPatternGetString is described");
	const uint32_t slot = emu_arena32_alloc(4, 0), stack = emu_arena32_alloc(64, 0), object = emu_arena32_alloc(16, 0);
	check(slot != 0 && stack != 0 && object != 0, "guest memory");
	if (fn == NULL || slot == 0 || stack == 0 || object == 0)
		return 1;
	strcpy((char*)(uintptr_t)object, "family");
	memset((void*)(uintptr_t)slot, 0, 4);

	const uint32_t args[5] = { 0, 0, object, 0, slot };	// the return address first
	memcpy((void*)(uintptr_t)stack, args, sizeof(args));
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.esp = stack;
	const int rc = emu_hostlib32_call(lib, fn->type, &lib->anns[fn->ann_first], fn->ann_count, "FcPatternGetString",
		(void*)fake_get_string, &st);
	uint32_t got = 0;
	memcpy(&got, (const void*)(uintptr_t)slot, sizeof(got));
	check(rc == 0 && st.eax == 0, "the call succeeds");
	check(got != 0 && strcmp((const char*)(uintptr_t)got, "Liberation Sans") == 0, "the guest reads the string");
	printf("%d failure(s)\n", failures);
	return failures != 0;
}
