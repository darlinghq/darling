#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "emu/emu_dlsym32.h"
#include "emu/emu_x11_thunks.h"

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

// emu_dlsym32.c copies guest strings through these; this test never resolves one.
int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }

static int thunks_well_formed(const struct emu_dlsym32_thunk* t, size_t n)
{
	for (size_t i = 0; i < n; i++)
		if (!t[i].name || !t[i].fn || (i > 0 && strcmp(t[i - 1].name, t[i].name) >= 0))
			return 0;
	return 1;
}

static int h_ok(struct emu_i386_state* st) { (void)st; return 0; }

static uint32_t slot_of(uint32_t stub)
{
	uint32_t nr;
	memcpy(&nr, (const uint8_t*)(uintptr_t)stub + 1, sizeof(nr));
	return nr - DARLING_EMU_DLSYM_SYSCALL_BASE;
}

static int host_init_threads(void) { return 1; }

int main(void)
{
	size_t n = 0;
	const struct emu_dlsym32_thunk* tab = emu_x11_thunks(&n);
	const struct emu_dlsym32_thunk unsorted[] = { { "b", h_ok }, { "a", h_ok } };
	const struct emu_dlsym32_thunk dup[] = { { "a", h_ok }, { "a", h_ok } };
	check(n == 5 && thunks_well_formed(tab, n), "the thunk table is strictly sorted with a function in every row");
	check(!thunks_well_formed(unsorted, 2) && !thunks_well_formed(dup, 2), "an unsorted or duplicated thunk row fails the table check");

	int found = 1;
	for (size_t i = 0; i < n; i++)
		found &= emu_x11_thunk_lookup(tab[i].name) == tab[i].fn;
	int hidden = 0;
	for (size_t i = 0; i < n; i++)
		hidden |= emu_dlsym32_lookup_sig(tab[i].name) != NULL;
	check(!hidden, "no thunk name also has a signature descriptor, so a thunk cannot hide a descriptor");
	check(found && emu_x11_thunk_lookup("XOpenDisplay") == NULL && emu_x11_thunk_lookup("") == NULL &&
		emu_x11_thunk_lookup(NULL) == NULL, "every row is found by name and an unrelated name is not");

	static const char* const stubs[] = { "XOpenIM", "XRRQueryExtension", "XSetLocaleModifiers", "XShapeQueryExtension", "XkbLibraryVersion" };
	for (size_t i = 0; i < sizeof(stubs) / sizeof(stubs[0]); i++) {
		char err[128];
		const uint32_t stub = emu_dlsym32_wrap(NULL, stubs[i], err, sizeof(err));
		struct emu_i386_state st = { .eax = 0xdeadbeefu, .edx = 0xfeedfaceu, .esp = 0xffffffffu, .ret_flags = 0xffu,
			.fpu_ret_bits = 0x123456789abcdefULL };
		const long rc = stub ? emu_dlsym32_dispatch(slot_of(stub), &st) : -1;
		check(stub != 0 && rc == 0 && st.eax == 0 && st.ret_flags == 0 && st.fpu_ret_bits == 0 &&
			emu_dlsym32_wrap((void*)(uintptr_t)getpid, stubs[i], err, sizeof(err)) == stub,
			stubs[i]);
	}

	char err[128] = "";
	check(emu_dlsym32_wrap(NULL, "XOpenDisplay", err, sizeof(err)) == 0 &&
		emu_dlsym32_wrap((void*)(uintptr_t)getpid, "getpid", err, sizeof(err)) == 0 && strstr(err, "no i386 ABI signature") != NULL,
		"a name that is neither a descriptor nor a thunk is refused, with or without a host symbol");

	const char* sig = emu_dlsym32_lookup_sig("XInitThreads");
	const uint32_t init = emu_dlsym32_wrap((void*)(uintptr_t)host_init_threads, "XInitThreads", err, sizeof(err));
	struct emu_i386_state ist = { .eax = 0, .esp = 0xffffff00u };
	check(sig && strcmp(sig, "i:") == 0 && emu_dlsym32_sig_valid(sig) && init != 0 &&
		emu_dlsym32_dispatch(slot_of(init), &ist) == 1 && ist.eax == 1u,
		"XInitThreads resolves with signature i: and forwards to the host function");

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
