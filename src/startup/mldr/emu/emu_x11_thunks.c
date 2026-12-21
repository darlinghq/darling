#include "emu_x11_thunks.h"
#include "emu_guest_alloc32.h"
#include "emu_hostobj32.h"
#include "emu_x11_layout.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// A capability downgrade: each stub reports its feature absent (0, False or NULL), so the caller skips that feature.
// Arguments are never read.
static int thunk_absent(struct emu_i386_state* st, void* host_target)
{
	(void)host_target;
	st->eax = 0;
	return 0;
}

typedef void* (*xopen_display_fn)(const char* name);
typedef int (*xclose_display_fn)(void* display);

static int guest_arg(const struct emu_i386_state* st, uint32_t* w)
{
	const uint64_t at = (uint64_t)st->esp + 4u;
	return at + 4u > EMU_GUEST32_TOP ? -EFAULT : emu_copy_from_guest(w, (const void*)(uintptr_t)at, 4u) ? -EFAULT : 0;
}

// Frees the Screen shadow and the root Visual's token (get returns the live one: tokens are deduped by host pointer).
static void screen_shadow_free(uint32_t screen32, const void* root_visual)
{
	(void)emu_arena32_free(screen32, true);
	const uint32_t token = emu_handle32_get(root_visual);
	if (token)
		(void)emu_handle32_release(token);
}

// The host connection is left open: no host XCloseDisplay is reachable from here, and the guest aborts on NULL anyway.
static int open_refused(struct emu_i386_state* st, const char* why)
{
	dprintf(2, "[mldr/emu32] XOpenDisplay: %s, returning NULL (the host connection is left open)\n", why);
	st->eax = 0;
	return 0;
}

// The guest dereferences Display and Screen through Xlib.h macros, so it gets i386-layout copies below 4 GiB. The shadow
// holds one Screen: a host with another default screen or more screens is refused, not mapped partially.
static int thunk_open_display(struct emu_i386_state* st, void* host_open)
{
	uint32_t name32;
	char name[256];
	if (guest_arg(st, &name32) != 0)
		return -EFAULT;
	st->eax = 0;
	if (name32 && emu_dlsym32_copy_cstr(name32, name, sizeof(name)) != 0) {
		dprintf(2, "[mldr/emu32] XOpenDisplay: unreadable or over-long display name, returning NULL\n");
		return 0;
	}
	void* host = ((xopen_display_fn)host_open)(name32 ? name : NULL);
	if (!host)
		return 0;
	struct emu_x11_host_screens hs;
	if (emu_x11_host_screens(host, &hs) != 0)
		return open_refused(st, "cannot read the host screens");
	if (hs.default_screen != 0 || hs.nscreens != 1) {
		char why[96];
		snprintf(why, sizeof(why), "default screen %d of %d screens, only screen 0 of 1 is supported", hs.default_screen, hs.nscreens);
		return open_refused(st, why);
	}
	const uint32_t token = emu_handle32_get(hs.root_visual);
	const uint32_t screen32 = token ? emu_arena32_alloc_shadow(EMU_X11_SCREEN_GUEST_SIZE, EMU_SHADOW_X11_SCREEN, (void*)hs.screen0, 0) : 0;
	const uint32_t display32 = screen32 ? emu_arena32_alloc_shadow(EMU_X11_DISPLAY_GUEST_SIZE, EMU_SHADOW_X11_DISPLAY, host, screen32) : 0;
	if (!display32 || emu_x11_screen_to_guest(hs.screen0, (void*)(uintptr_t)screen32, token) != 0 ||
	    emu_x11_display_to_guest(host, (void*)(uintptr_t)display32, screen32) != 0) {
		if (display32)
			(void)emu_arena32_free(display32, true);
		if (screen32)
			screen_shadow_free(screen32, hs.root_visual);
		else if (token)
			(void)emu_handle32_release(token);
		return open_refused(st, "cannot build the guest Display shadow");
	}
	st->eax = display32;
	return 0;
}

static int thunk_close_display(struct emu_i386_state* st, void* host_close)
{
	uint32_t display32, screen32;
	void* host;
	struct emu_x11_host_screens hs;
	if (guest_arg(st, &display32) != 0)
		return -EFAULT;
	// Taking the block is the one-close gate: a second close, or a racing one, finds it gone and never reaches the host.
	if (!emu_arena32_shadow_get(display32, EMU_SHADOW_X11_DISPLAY, &host, &screen32) ||
	    emu_arena32_free(display32, true) != EMU_ARENA32_FREED) {
		dprintf(2, "[mldr/emu32] XCloseDisplay: 0x%x is not a live guest Display\n", display32);
		return -EFAULT;
	}
	if (emu_x11_host_screens(host, &hs) != 0) { // not reachable for a shadow XOpenDisplay built
		dprintf(2, "[mldr/emu32] XCloseDisplay: the host display has no screen, its Visual token is not released\n");
		hs.root_visual = NULL;
	}
	screen_shadow_free(screen32, hs.root_visual);
	st->eax = (uint32_t)((xclose_display_fn)host_close)(host);
	return 0;
}

static const struct emu_dlsym32_thunk g_x11_thunks[] = {
	{ "XCloseDisplay", thunk_close_display, true },
	{ "XOpenDisplay", thunk_open_display, true },
	{ "XOpenIM", thunk_absent },              // -[CGSX11InputMethod xim]: no input method
	{ "XRRQueryExtension", thunk_absent },    // CGSConnectionX11 init and setMode:forScreen:, X11MonitorsCopy: no XRandR
	{ "XSetLocaleModifiers", thunk_absent },  // -[CGSX11InputMethod xim]: NULL modifiers
	{ "XShapeQueryExtension", thunk_absent }, // X11WindowSetIgnoresMouseEvents in X11InputShape.h: no XShape
	{ "XkbLibraryVersion", thunk_absent },    // CGSConnectionX11 init and -_doCreateKeyboardLayout: no Xkb
};

static int cmp_thunk(const void* key, const void* elem)
{
	return strcmp((const char*)key, ((const struct emu_dlsym32_thunk*)elem)->name);
}

const struct emu_dlsym32_thunk* emu_x11_thunks(size_t* count)
{
	if (count) *count = sizeof(g_x11_thunks) / sizeof(g_x11_thunks[0]);
	return g_x11_thunks;
}

const struct emu_dlsym32_thunk* emu_x11_thunk_find(const char* name)
{
	if (!name || !name[0]) return NULL;
	return bsearch(name, g_x11_thunks, sizeof(g_x11_thunks) / sizeof(g_x11_thunks[0]), sizeof(g_x11_thunks[0]), cmp_thunk);
}

emu_dlsym32_thunk_fn emu_x11_thunk_lookup(const char* name)
{
	const struct emu_dlsym32_thunk* hit = emu_x11_thunk_find(name);
	return hit ? hit->fn : NULL;
}
