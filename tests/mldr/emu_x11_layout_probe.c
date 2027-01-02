// Compiled, never run, by emu-x11-layout-probe.sh: -DPROBE_GUEST for --target=i386-linux-gnu, nothing for the host.
#define XLIB_ILLEGAL_ACCESS
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <stddef.h>
#include "emu/emu_x11_layout.h"

#ifdef PROBE_GUEST
#define OFF(h, g) g
#define SZ(kind) EMU_X11_GSZ_##kind
#define STRUCT_SIZE(name) EMU_X11_##name##_GUEST_SIZE
#else
#define OFF(h, g) h
#define SZ(kind) EMU_X11_HSZ_##kind
#define STRUCT_SIZE(name) EMU_X11_##name##_HOST_SIZE
#endif

#ifndef PROBE_GUEST
_Static_assert(offsetof(struct _XDisplay, nscreens) == EMU_X11_HOFF_DISPLAY_NSCREENS, "struct _XDisplay.nscreens offset");
#endif

#define CHECK(type, member, kind, host_off, guest_off, refreshed) \
	_Static_assert(offsetof(type, member) == OFF(host_off, guest_off), #type "." #member " offset"); \
	_Static_assert(sizeof(((type*)0)->member) == SZ(kind), #type "." #member " size");

EMU_X11_DISPLAY_FIELDS(CHECK)
EMU_X11_SCREEN_FIELDS(CHECK)
EMU_X11_VISUAL_FIELDS(CHECK)
_Static_assert(sizeof(struct _XDisplay) == STRUCT_SIZE(DISPLAY), "struct _XDisplay size");
_Static_assert(sizeof(Screen) == STRUCT_SIZE(SCREEN), "Screen size");
_Static_assert(sizeof(Visual) == STRUCT_SIZE(VISUAL), "Visual size");
