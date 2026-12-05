#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "emu/emu_dlsym32.h"
#include "emu/emu_hostobj32.h"
#include "emu/emu_x11_layout.h"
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

// A host Display as the LP64 layout has it: fd at 16, request at 152. The fake host call bumps request and returns fd.
static int g_fake_calls;
static int host_bump(void* display, int add)
{
	uint64_t request;
	g_fake_calls++;
	memcpy(&request, (uint8_t*)display + 152, 8);
	request += (uint64_t)add;
	memcpy((uint8_t*)display + 152, &request, 8);
	return *(int*)((uint8_t*)display + 16);
}

static uint32_t guest_request(uint32_t shadow)
{
	uint32_t v;
	memcpy(&v, (const uint8_t*)(uintptr_t)shadow + 96, 4);
	return v;
}

static void test_display_arg(void)
{
	static uint64_t host_dpy[EMU_X11_DISPLAY_HOST_SIZE / 8];
	const int fd = 7;
	memcpy((uint8_t*)host_dpy + 16, &fd, 4);
	const uint64_t request = 100;
	memcpy((uint8_t*)host_dpy + 152, &request, 8);
	const uint32_t shadow = emu_arena32_alloc_shadow(EMU_X11_DISPLAY_GUEST_SIZE, EMU_SHADOW_X11_DISPLAY, host_dpy, 0);
	emu_x11_display_to_guest(host_dpy, (void*)(uintptr_t)shadow, 0);
	uint32_t* stack = (uint32_t*)(uintptr_t)emu_arena32_alloc(16, 0);
	struct emu_i386_state st = { .esp = (uint32_t)(uintptr_t)stack };
	stack[1] = shadow;
	stack[2] = 5;
	check(emu_dlsym32_sig_valid("i:Di") && emu_dlsym32_sig_valid("v:D") && !emu_dlsym32_sig_valid("i:DD") &&
		!emu_dlsym32_sig_valid("D:i") && !emu_dlsym32_sig_valid("P:D"), "D is a valid argument code, at most once, and not a return code");
	check(guest_request(shadow) == 100u && emu_dlsym32_marshal_call((void*)(uintptr_t)host_bump, "host_bump", "i:Di", &st, NULL) == 0 &&
		st.eax == 7u && guest_request(shadow) == 105u,
		"D passes the host Display (the host reads fd 7, not the guest copy) and refreshes the guest request after the call");

	const uint32_t token = emu_handle32_get(host_dpy);
	const uint32_t plain = emu_arena32_alloc(EMU_X11_DISPLAY_GUEST_SIZE, 0);
	const uint32_t other_kind = emu_arena32_alloc_shadow(EMU_X11_DISPLAY_GUEST_SIZE, (enum emu_shadow_kind)2, host_dpy, 0);
	const uint32_t dead = emu_arena32_alloc_shadow(EMU_X11_DISPLAY_GUEST_SIZE, EMU_SHADOW_X11_DISPLAY, host_dpy, 0);
	emu_arena32_free(dead, true);
	const uint32_t bad[] = { token, shadow + 16u, plain, dead, 0, other_kind };
	int loud = 1;
	const int calls = g_fake_calls;
	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
		stack[1] = bad[i];
		loud &= emu_dlsym32_marshal_call((void*)(uintptr_t)host_bump, "host_bump", "i:Di", &st, NULL) == -EFAULT;
	}
	check(loud && g_fake_calls == calls && guest_request(shadow) == 105u,
		"a handle token, inner pointer, plain block, freed shadow, shadow of another kind or 0 as D fails with -EFAULT and never reaches the host");
	emu_handle32_release(token);
}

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

	test_display_arg();

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
