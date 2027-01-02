#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

// Regression test for i386 under FEX on aarch64 (emu_lowheap32 disabled):
// host libwayland-client and libxkbcommon allocate opaque handles above 4 GiB.
// Verifies that emu_hostlib32_wayland.c unwraps handles via emu_hostlib32_host_of
// and wraps returned/dispatched proxies via emu_hostlib32_host_object, while
// passing < 4 GiB pointers straight through.

#include <stdint.h>
#include <stddef.h>

struct host_msg { const char* name; const char* signature; const struct host_iface** types; };
struct host_iface { const char* name; int version, method_count; const struct host_msg* methods; int event_count; const struct host_msg* events; };

#ifdef MOCK_WL_LIB
// Built as a shared library so emu_hostlib32_wayland.c's sibling() dladdr+dlopen(RTLD_NOLOAD) path matches production.
static void *s_disp, *s_reg, *s_seen_proxy, *s_seen_obj;
static const struct host_iface* s_iface;

void mock_wl_configure(void* disp, void* reg, const struct host_iface* iface)
{
	s_disp = disp; s_reg = reg; s_iface = iface; s_seen_proxy = NULL; s_seen_obj = NULL;
}

const struct host_iface* wl_proxy_get_interface(void* proxy)
{
	return (proxy == s_disp || proxy == s_reg) ? s_iface : NULL;
}

void* mock_wl_marshal(void* proxy, uint32_t op, const struct host_iface* iface, uint32_t ver, uint32_t flags, uint64_t* args)
{
	(void)op; (void)iface; (void)ver; (void)flags;
	s_seen_proxy = proxy;
	s_seen_obj = args ? (void*)(uintptr_t)args[1] : NULL;
	return s_reg;
}

void mock_wl_seen(void** proxy, void** obj)
{
	*proxy = s_seen_proxy; *obj = s_seen_obj;
}
#else
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "emu/emu_dlsym32.h"
#include "emu/emu_guest_alloc32.h"
#include "emu/emu_hostlib32.h"
#include "emu/emu_hostobj32.h"
#include "emu/emu_lowheap32.h"
#include "emu/emu_x11_thunks.h"

extern const struct emu_hl_library emu_hl_lib_wayland_client;
extern const struct emu_hl_library emu_hl_lib_xkbcommon;
extern const struct emu_dlsym32_thunk emu_hostlib32_wayland_thunks[];

extern void mock_wl_configure(void* disp, void* reg, const struct host_iface* iface);
extern void* mock_wl_marshal(void* proxy, uint32_t op, const struct host_iface* iface, uint32_t ver, uint32_t flags, uint64_t* args);
extern void mock_wl_seen(void** proxy, void** obj);

static int failures;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int emu_copy_from_guest(void* dst, const void* guest, size_t len) { memcpy(dst, guest, len); return 0; }
int emu_copy_to_guest(void* guest, const void* src, size_t len) { memcpy(guest, src, len); return 0; }

struct guest_msg { uint32_t name, signature, types; };
struct guest_iface { uint32_t name; int32_t version, method_count; uint32_t methods; int32_t event_count; uint32_t events; };

typedef int (*wl_disp_fn)(const void*, void*, uint32_t, const struct host_msg*, uint64_t*);

static void *g_host_disp, *g_host_reg, *g_host_surf, *g_host_offer, *g_host_km, *g_host_st;
static void *g_seen_d_proxy, *g_seen_destroy, *g_seen_km, *g_seen_st;
static wl_disp_fn g_saved_disp;
static const void* g_saved_user;
static struct host_msg g_host_ev_msg = { "event", "on", NULL };
static struct host_msg g_host_req_msg = { "get_registry", "no", NULL };
static struct host_iface g_host_iface = { "wl_test", 1, 1, &g_host_req_msg, 1, &g_host_ev_msg };

static uint32_t g_cb_data, g_cb_target, g_cb_op, g_cb_arg0, g_cb_arg1;
static int g_cb_calls;
static uint32_t g_keysym = 0x0041U;

static void* fake_display_connect(const char* name) { (void)name; return g_host_disp; }

static int fake_add_disp(void* proxy, wl_disp_fn fn, const void* user, void* data)
{
	(void)data;
	g_seen_d_proxy = proxy; g_saved_disp = fn; g_saved_user = user;
	return 0;
}

static void fake_destroy(void* proxy) { g_seen_destroy = proxy; }

static int fake_km_syms(void* km, uint32_t k, uint32_t l, uint32_t lvl, const uint32_t** out)
{
	(void)k; (void)l; (void)lvl;
	g_seen_km = km; *out = &g_keysym;
	return 1;
}

static int fake_st_syms(void* st, uint32_t k, const uint32_t** out)
{
	(void)k;
	g_seen_st = st; *out = &g_keysym;
	return 1;
}

static struct emu_hl_guest_result fake_guest_invoke(const struct emu_hl_guest_call* call)
{
	struct emu_hl_guest_result r = { 0 };
	if (call->fn == 0x1234U && call->nwords == 5) {
		g_cb_calls++;
		g_cb_data = call->words[0]; g_cb_target = call->words[1]; g_cb_op = call->words[2];
		const uint32_t* args = (const uint32_t*)(uintptr_t)call->words[4];
		g_cb_arg0 = args[0]; g_cb_arg1 = args[1];
		r.integer = 7;
	}
	return r;
}

uint32_t emu_invoke_guest_callback32(uint32_t fn, const uint32_t* args, size_t n) { (void)fn; (void)args; (void)n; abort(); }

static const struct emu_dlsym32_thunk* find_thunk(const char* name)
{
	for (size_t i = 0; emu_hostlib32_wayland_thunks[i].name != NULL; i++)
		if (strcmp(emu_hostlib32_wayland_thunks[i].name, name) == 0)
			return &emu_hostlib32_wayland_thunks[i];
	return NULL;
}

static uint8_t* map_above_4g(size_t size)
{
	static const uintptr_t hints[] = { 0x200000000ULL, 0x400000000ULL, 0x1000000000ULL, 0x2000000000ULL };
	for (size_t i = 0; i < sizeof(hints) / sizeof(hints[0]); i++) {
		void* p = mmap((void*)hints[i], size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (p != MAP_FAILED) {
			if ((uintptr_t)p >= EMU_GUEST32_TOP)
				return (uint8_t*)p;
			munmap(p, size);
		}
	}
	return NULL;
}

static uint32_t rd32(uint32_t addr) { uint32_t v; memcpy(&v, (const void*)(uintptr_t)addr, 4); return v; }

int main(void)
{
	int ret = 1;
	uint8_t* high = map_above_4g(4096);
	if (high == NULL) {
		fprintf(stderr, "FAIL: could not mmap above 4 GiB\n");
		return 1;
	}
	g_host_disp = high + 0x00; g_host_reg = high + 0x40; g_host_surf = high + 0x80;
	g_host_offer = high + 0xc0; g_host_km = high + 0x100; g_host_st = high + 0x140;
	mock_wl_configure(g_host_disp, g_host_reg, &g_host_iface);

	check(!emu_lowheap32_enabled(), "emu_lowheap32 is disabled");
	check((uintptr_t)high >= EMU_GUEST32_TOP, "mock Wayland/xkb objects mapped above 4 GiB");

	emu_hostlib32_set_guest(EMU_HL_ABI_I386, fake_guest_invoke);

	uint32_t gstack = emu_arena32_alloc(64, 0);
	uint32_t garg_arr = emu_arena32_alloc(16, 0);
	uint32_t gsyms_out = emu_arena32_alloc(8, 0);
	uint32_t glow_proxy = emu_arena32_alloc(16, 0);
	uint32_t giface_mem = emu_arena32_alloc(64, 0);
	if (!gstack || !garg_arr || !gsyms_out || !glow_proxy || !giface_mem)
		goto out;

	const struct emu_hl_library* wlib = NULL;
	const struct emu_hl_func* cfn = emu_hl_find("wl_display_connect", &wlib);
	check(cfn != NULL && wlib == &emu_hl_lib_wayland_client, "found wl_display_connect");
	if (cfn == NULL)
		goto out;

	struct emu_i386_state st;
	uint32_t cargs[2] = { 0, 0 };
	memcpy((void*)(uintptr_t)gstack, cargs, sizeof(cargs));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	int rc = emu_hostlib32_call(wlib, cfn->type, NULL, 0, "wl_display_connect", (void*)fake_display_connect, &st);
	uint32_t g_disp = st.eax;
	check(rc == 0 && g_disp != 0 && emu_hostlib32_host_of(wlib, g_disp) == g_host_disp,
		"wl_display_connect wrapped >= 4 GiB wl_display*");

	uint32_t g_surf = emu_hostlib32_host_object(wlib, "struct wl_proxy", g_host_surf);
	uint32_t g_km = emu_hostlib32_host_object(&emu_hl_lib_xkbcommon, "struct xkb_keymap", g_host_km);
	uint32_t g_st = emu_hostlib32_host_object(&emu_hl_lib_xkbcommon, "struct xkb_state", g_host_st);
	check(g_surf != 0 && g_km != 0 && g_st != 0, "wrapped surface/keymap/state opaque handles");
	check(emu_hostlib32_host_object(wlib, "struct wl_proxy", g_host_disp) == g_disp,
		"wl_display and wl_proxy share the same opaque handle");
	check(emu_hostlib32_host_object(wlib, "struct wl_proxy", (void*)(uintptr_t)glow_proxy) == glow_proxy,
		"< 4 GiB opaque proxy passes through unchanged");

	void* host_reused = high + 0x180;
	uint32_t g_stale = emu_hostlib32_host_object(wlib, "struct wl_array", host_reused);
	uint32_t g_h1 = emu_hostlib32_host_object(wlib, "struct wl_proxy", host_reused);
	uint32_t g_h2 = emu_hostlib32_host_object(wlib, "struct wl_proxy", host_reused);
	check(g_stale != 0 && g_h1 != 0 && g_h1 != g_stale && g_h1 == g_h2 &&
		emu_hostlib32_host_of(wlib, g_h1) == host_reused,
		"opaque handle stays stable despite non-handle twin at same host address");

	uint32_t gname = emu_arena32_alloc(16, 0), gsig = emu_arena32_alloc(16, 0), gmsg = emu_arena32_alloc(16, 0);
	strcpy((char*)(uintptr_t)gname, "wl_test");
	strcpy((char*)(uintptr_t)gsig, "no");
	struct guest_msg gm = { gname, gsig, 0 };
	struct guest_iface gi = { gname, 1, 1, gmsg, 0, 0 };
	memcpy((void*)(uintptr_t)gmsg, &gm, sizeof(gm));
	memcpy((void*)(uintptr_t)giface_mem, &gi, sizeof(gi));

	uint32_t m_wl_args[2] = { 0, g_surf };
	memcpy((void*)(uintptr_t)garg_arr, m_wl_args, sizeof(m_wl_args));
	uint32_t margs[7] = { 0, g_disp, 0, giface_mem, 1, 0, garg_arr };
	memcpy((void*)(uintptr_t)gstack, margs, sizeof(margs));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	rc = find_thunk("wl_proxy_marshal_array_flags")->fn(&st, (void*)mock_wl_marshal);
	uint32_t g_reg = st.eax;
	void *seen_proxy = NULL, *seen_obj = NULL;
	mock_wl_seen(&seen_proxy, &seen_obj);
	check(rc == 0 && seen_proxy == g_host_disp && seen_obj == g_host_surf,
		"marshal_array_flags unwrapped proxy and 'o' arg to host pointers");
	check(g_reg != 0 && emu_hostlib32_host_of(wlib, g_reg) == g_host_reg,
		"marshal_array_flags wrapped >= 4 GiB return proxy");

	uint32_t dargs[5] = { 0, g_reg, 0x1234U, 0x5678U, 0 };
	memcpy((void*)(uintptr_t)gstack, dargs, sizeof(dargs));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	rc = find_thunk("wl_proxy_add_dispatcher")->fn(&st, (void*)fake_add_disp);
	check(rc == 0 && g_seen_d_proxy == g_host_reg && g_saved_disp != NULL,
		"add_dispatcher unwrapped proxy and registered host_dispatch");

	if (g_saved_disp != NULL) {
		uint64_t ev_args[2] = { (uint64_t)(uintptr_t)g_host_surf, (uint64_t)(uintptr_t)g_host_offer };
		int dr = g_saved_disp(g_saved_user, g_host_reg, 0, &g_host_ev_msg, ev_args);
		check(dr == 7 && g_cb_calls == 1 && g_cb_data == 0x5678U && g_cb_target == g_reg && g_cb_op == 0,
			"host_dispatch wrapped target proxy to matching guest handle");
		check(g_cb_arg0 == g_surf && g_cb_arg1 != 0 && emu_hostlib32_host_of(wlib, g_cb_arg1) == g_host_offer,
			"host_dispatch wrapped 'o' (reused handle) and 'n' event args");
	}

	uint32_t m_null_args[2] = { 0, 0 };
	memcpy((void*)(uintptr_t)garg_arr, m_null_args, sizeof(m_null_args));
	uint32_t margs_destroy[7] = { 0, g_reg, 0, giface_mem, 1, 1, garg_arr };
	memcpy((void*)(uintptr_t)gstack, margs_destroy, sizeof(margs_destroy));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	rc = find_thunk("wl_proxy_marshal_array_flags")->fn(&st, (void*)mock_wl_marshal);
	seen_proxy = NULL; seen_obj = (void*)(uintptr_t)1;
	mock_wl_seen(&seen_proxy, &seen_obj);
	check(rc == 0 && seen_proxy == g_host_reg && seen_obj == NULL,
		"marshal_array_flags handles NULL 'o' arg and WL_MARSHAL_FLAG_DESTROY");

	uint32_t rargs[2] = { 0, g_reg };
	memcpy((void*)(uintptr_t)gstack, rargs, sizeof(rargs));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	rc = find_thunk("wl_proxy_destroy")->fn(&st, (void*)fake_destroy);
	check(rc == 0 && g_seen_destroy == g_host_reg, "proxy_destroy unwrapped proxy to host pointer");

	// Another thread can destroy a proxy while libwayland is about to call host_dispatch for an event of it.
	if (g_saved_disp != NULL) {
		uint64_t ev_args[2] = { (uint64_t)(uintptr_t)g_host_surf, (uint64_t)(uintptr_t)g_host_offer };
		g_cb_calls = 0; g_cb_data = 0;
		int dr = g_saved_disp(g_saved_user, g_host_reg, 0, &g_host_ev_msg, ev_args);
		check(dr == 7 && g_cb_calls == 1 && g_cb_data == 0x5678U, "an event under way when its proxy is destroyed");
	}

	uint32_t kargs[6] = { 0, g_km, 38, 0, 0, gsyms_out };
	memcpy((void*)(uintptr_t)gstack, kargs, sizeof(kargs));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	rc = find_thunk("xkb_keymap_key_get_syms_by_level")->fn(&st, (void*)fake_km_syms);
	uint32_t syms_ptr = rd32(gsyms_out);
	check(rc == 0 && st.eax == 1 && g_seen_km == g_host_km && syms_ptr != 0 && rd32(syms_ptr) == g_keysym,
		"xkb_keymap_key_get_syms_by_level unwrapped handle and published keysym");

	uint32_t sargs[4] = { 0, g_st, 38, gsyms_out };
	memcpy((void*)(uintptr_t)gstack, sargs, sizeof(sargs));
	memset(&st, 0, sizeof(st)); st.esp = gstack;
	rc = find_thunk("xkb_state_key_get_syms")->fn(&st, (void*)fake_st_syms);
	syms_ptr = rd32(gsyms_out);
	check(rc == 0 && st.eax == 1 && g_seen_st == g_host_st && syms_ptr != 0 && rd32(syms_ptr) == g_keysym,
		"xkb_state_key_get_syms unwrapped handle and published keysym");

	ret = failures ? 1 : 0;
out:
	munmap(high, 4096);
	printf("%d failure(s)\n", failures);
	return ret;
}
#endif
