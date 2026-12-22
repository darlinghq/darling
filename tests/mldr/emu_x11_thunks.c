#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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
// The described host-library calls linked in with emu_dlsym32.c run guest callbacks through the engine, which this test
// does not have; none of its calls makes one.
uint32_t emu_invoke_guest_callback32(uint32_t guest_fn, const uint32_t* args, size_t nargs)
{
	(void)guest_fn; (void)args; (void)nargs;
	abort();
}

static int thunks_well_formed(const struct emu_dlsym32_thunk* t, size_t n)
{
	for (size_t i = 0; i < n; i++)
		if (!t[i].name || !t[i].fn || (i > 0 && strcmp(t[i - 1].name, t[i].name) >= 0))
			return 0;
	return 1;
}

static int h_ok(struct emu_i386_state* st, void* target) { (void)st; (void)target; return 0; }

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

static uint64_t g_hdisplay[EMU_X11_DISPLAY_HOST_SIZE / 8], g_hscreen[EMU_X11_SCREEN_HOST_SIZE / 8], g_hvisual[8];
static void* g_open_result;
static char g_open_name[32];
static int g_close_calls;
static void* g_closed;

static void* host_open(const char* name)
{
	snprintf(g_open_name, sizeof(g_open_name), "%s", name ? name : "(null)");
	return g_open_result;
}

static int host_close(void* display)
{
	g_close_calls++;
	g_closed = display;
	return 9;
}

static void put(void* base, size_t off, uint64_t v, size_t len) { memcpy((uint8_t*)base + off, &v, len); }

// A host that has `nscreens` screens; every field the guest reads is nonzero, so a zeroed copy cannot pass.
static void host_display(int default_screen, int nscreens)
{
	put(g_hdisplay, 16, 7, 4);
	put(g_hdisplay, 152, 0x1234, 8);
	put(g_hdisplay, 224, (uint32_t)default_screen, 4);
	put(g_hdisplay, 228, (uint32_t)nscreens, 4);
	put(g_hdisplay, 232, (uintptr_t)g_hscreen, 8);
	put(g_hscreen, 16, 0x4a0, 8);
	put(g_hscreen, 24, 1920, 4);
	put(g_hscreen, 28, 1080, 4);
	put(g_hscreen, 32, 508, 4);
	put(g_hscreen, 36, 285, 4);
	put(g_hscreen, 56, 24, 4);
	put(g_hscreen, 64, (uintptr_t)g_hvisual, 8);
	put(g_hvisual, 8, 0x21, 8);
	put(g_hvisual, 16, 4, 4);
	put(g_hvisual, 24, 0xff0000, 8);
	put(g_hvisual, 48, 8, 4);
	put(g_hvisual, 52, 256, 4);
	g_open_result = g_hdisplay;
}

static uint32_t u32at(uint32_t addr, size_t off)
{
	uint32_t v;
	memcpy(&v, (const uint8_t*)(uintptr_t)addr + off, 4);
	return v;
}

// Dispatches the thunk behind `stub` with one guest argument; returns eax, or the negative errno in rc.
// Everything the thunk wrote to stderr is copied into `log`.
static long call_thunk_log(uint32_t stub, uint32_t arg, uint32_t* eax, char* log, size_t cap)
{
	uint32_t* stack = (uint32_t*)(uintptr_t)emu_arena32_alloc(16, 0);
	stack[1] = arg;
	struct emu_i386_state st = { .esp = (uint32_t)(uintptr_t)stack };
	FILE* capture = tmpfile();
	const int saved = dup(2);
	dup2(fileno(capture), 2);
	const long rc = emu_dlsym32_dispatch(slot_of(stub), &st);
	dup2(saved, 2);
	close(saved);
	rewind(capture);
	log[fread(log, 1, cap - 1, capture)] = '\0';
	fclose(capture);
	*eax = st.eax;
	emu_arena32_free((uint32_t)(uintptr_t)stack, false);
	return rc;
}

static long call_thunk(uint32_t stub, uint32_t arg, uint32_t* eax)
{
	char log[256];
	return call_thunk_log(stub, arg, eax, log, sizeof(log));
}

static uint32_t guest_str(const char* s)
{
	const uint32_t a = emu_arena32_alloc(strlen(s) + 1u, 0);
	memcpy((void*)(uintptr_t)a, s, strlen(s) + 1u);
	return a;
}

static void test_open_close(void)
{
	char err[64];
	const uint32_t open_stub = emu_dlsym32_wrap((void*)(uintptr_t)host_open, "XOpenDisplay", err, sizeof(err));
	const uint32_t close_stub = emu_dlsym32_wrap((void*)(uintptr_t)host_close, "XCloseDisplay", err, sizeof(err));
	uint32_t d = 0, eax;
	host_display(0, 1);
	check(call_thunk(open_stub, guest_str(":9"), &d) == (long)d && d != 0 && strcmp(g_open_name, ":9") == 0,
		"XOpenDisplay calls the host with the guest's display name and returns a guest Display");
	void* hv;
	const uint32_t s = u32at(d, 140), tok = u32at(s, 40);
	check(u32at(d, 8) == 7 && u32at(d, 96) == 0x1234 && u32at(d, 132) == 0 && s != 0 && s != d,
		"the guest Display shows the host's nonzero fd and request counter at the i386 offsets, and its screens pointer");
	check(u32at(s, 8) == 0x4a0 && u32at(s, 12) == 1920 && u32at(s, 16) == 1080 && u32at(s, 20) == 508 && u32at(s, 24) == 285 &&
		u32at(s, 36) == 24 && emu_arena32_shadow_get(tok, EMU_SHADOW_X11_VISUAL, &hv, NULL) && hv == g_hvisual,
		"the guest Screen shows the host's root window, size, size in mm and depth, and a root_visual that is the shadow of the host Visual");
	check(u32at(tok, 4) == 0x21 && u32at(tok, 8) == 4 && u32at(tok, 12) == 0xff0000 && u32at(tok, 24) == 8 &&
		u32at(tok, 28) == 256, "the guest Visual shows the host's visualid, class, red mask, bits per rgb and map entries");

	uint32_t* stack = (uint32_t*)(uintptr_t)emu_arena32_alloc(16, 0);
	struct emu_i386_state st = { .esp = (uint32_t)(uintptr_t)stack };
	stack[1] = d;
	stack[2] = 5;
	check(emu_dlsym32_marshal_call((void*)(uintptr_t)host_bump, "host_bump", "i:Di", &st, NULL) == 0 && st.eax == 7u &&
		u32at(d, 96) == 0x1239u, "D resolves the shadow XOpenDisplay built and refreshes its request after a host call");

	check(call_thunk(close_stub, tok, &eax) == -EFAULT && call_thunk(close_stub, s, &eax) == -EFAULT &&
		call_thunk(close_stub, d + 16u, &eax) == -EFAULT && g_close_calls == 0,
		"XCloseDisplay refuses the Visual shadow, the Screen shadow and an inner pointer without calling the host");
	check(call_thunk(close_stub, d, &eax) == 9 && eax == 9u && g_close_calls == 1 && g_closed == g_hdisplay &&
		emu_arena32_free(d, true) == EMU_ARENA32_DOUBLE_FREE && emu_arena32_free(s, true) == EMU_ARENA32_DOUBLE_FREE &&
		emu_arena32_free(tok, true) == EMU_ARENA32_DOUBLE_FREE,
		"XCloseDisplay closes the host display and frees the Display, Screen and Visual shadow blocks");
	const int calls = g_fake_calls;
	check(call_thunk(close_stub, d, &eax) == -EFAULT && g_close_calls == 1 &&
		emu_dlsym32_marshal_call((void*)(uintptr_t)host_bump, "host_bump", "i:Di", &st, NULL) == -EFAULT && g_fake_calls == calls,
		"a second XCloseDisplay is refused without a second host close, and D refuses the closed Display");

	host_display(0, 1);
	check(call_thunk(open_stub, 0, &d) == (long)d && d != 0 && strcmp(g_open_name, "(null)") == 0 &&
		call_thunk(close_stub, d, &eax) == 9, "XOpenDisplay(NULL) passes NULL to the host");

	char log[256];
	g_open_result = NULL;
	check(call_thunk_log(open_stub, 0, &d, log, sizeof(log)) == 0 && d == 0 && log[0] == '\0',
		"a host NULL is returned as NULL, quietly");
	static const int refused[][2] = { { 1, 1 }, { 0, 2 }, { 0, 0 } };
	int refusal_ok = 1;
	for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
		host_display(refused[i][0], refused[i][1]);
		refusal_ok &= call_thunk_log(open_stub, 0, &d, log, sizeof(log)) == 0 && d == 0 && strstr(log, "left open") != NULL;
	}
	check(refusal_ok, "a default screen other than 0, or a screen count other than 1, returns NULL and logs that the host connection is left open");

	check(emu_dlsym32_wrap(NULL, "XOpenDisplay", err, sizeof(err)) == 0 && strstr(err, "XOpenDisplay not found") != NULL &&
		emu_dlsym32_wrap(NULL, "XCloseDisplay", err, sizeof(err)) == 0,
		"XOpenDisplay and XCloseDisplay are refused when the host library has no such function, so the guest's dlsym returns 0");
}

int main(void)
{
	size_t n = 0;
	const struct emu_dlsym32_thunk* tab = emu_x11_thunks(&n);
	const struct emu_dlsym32_thunk unsorted[] = { { "b", h_ok }, { "a", h_ok } };
	const struct emu_dlsym32_thunk dup[] = { { "a", h_ok }, { "a", h_ok } };
	check(n == 7 && thunks_well_formed(tab, n), "the thunk table is strictly sorted with a function in every row");
	check(!thunks_well_formed(unsorted, 2) && !thunks_well_formed(dup, 2), "an unsorted or duplicated thunk row fails the table check");

	int found = 1;
	for (size_t i = 0; i < n; i++)
		found &= emu_x11_thunk_lookup(tab[i].name) == tab[i].fn;
	int hidden = 0;
	for (size_t i = 0; i < n; i++)
		hidden |= emu_dlsym32_lookup_sig(tab[i].name) != NULL;
	check(!hidden, "no thunk name also has a signature descriptor, so a thunk cannot hide a descriptor");
	check(found && emu_x11_thunk_lookup("XMapWindow") == NULL && emu_x11_thunk_lookup("") == NULL &&
		emu_x11_thunk_lookup(NULL) == NULL, "every row is found by name and an unrelated name is not");
	check(emu_x11_thunk_find("XOpenDisplay")->needs_host && emu_x11_thunk_find("XCloseDisplay")->needs_host &&
		!emu_x11_thunk_find("XOpenIM")->needs_host && emu_x11_thunk_find("XMapWindow") == NULL,
		"XOpenDisplay and XCloseDisplay need a host function, the constant stubs do not");

	static const char* const stubs[] = { "XOpenIM", "XRRQueryExtension", "XSetLocaleModifiers", "XShapeQueryExtension", "XkbLibraryVersion" };
	for (size_t i = 0; i < sizeof(stubs) / sizeof(stubs[0]); i++) {
		char err[128];
		const uint32_t stub = emu_dlsym32_wrap(NULL, stubs[i], err, sizeof(err));
		struct emu_i386_state st = { .eax = 0xdeadbeefu, .edx = 0xfeedfaceu, .esp = 0xffffffffu, .ret_flags = 0xffu,
			.fpu_ret_bits = 0x123456789abcdefULL };
		const long rc = stub ? emu_dlsym32_dispatch(slot_of(stub), &st) : -1;
		check(stub != 0 && rc == 0 && st.eax == 0 && st.ret_flags == 0 && st.fpu_ret_bits == 0 &&
			emu_dlsym32_wrap(NULL, stubs[i], err, sizeof(err)) == stub,
			stubs[i]);
	}

	char err[128] = "";
	check(emu_dlsym32_wrap(NULL, "XNoSuchFunction", err, sizeof(err)) == 0 &&
		emu_dlsym32_wrap((void*)(uintptr_t)getpid, "getpid", err, sizeof(err)) == 0 && strstr(err, "no i386 ABI signature") != NULL,
		"a name that is neither a descriptor nor a thunk is refused, with or without a host symbol");

	const char* sig = emu_dlsym32_lookup_sig("XInitThreads");
	const uint32_t init = emu_dlsym32_wrap((void*)(uintptr_t)host_init_threads, "XInitThreads", err, sizeof(err));
	struct emu_i386_state ist = { .eax = 0, .esp = 0xffffff00u };
	check(sig && strcmp(sig, "i:") == 0 && emu_dlsym32_sig_valid(sig) && init != 0 &&
		emu_dlsym32_dispatch(slot_of(init), &ist) == 1 && ist.eax == 1u,
		"XInitThreads resolves with signature i: and forwards to the host function");

	test_display_arg();
	test_open_close();

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("all checks passed\n");
	return 0;
}
