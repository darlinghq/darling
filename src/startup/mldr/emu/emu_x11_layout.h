#ifndef _MLDR_EMU_X11_LAYOUT_H_
#define _MLDR_EMU_X11_LAYOUT_H_

// The i386 (ILP32) copy of the Display, Screen and Visual fields an i386 guest reads through Xlib.h macros, filled from the LP64
// host structs. mldr never includes Xlib.h: tests/mldr/emu-x11-layout-probe.sh checks these offsets against the real headers.

#include <stdint.h>

// F(type, member, kind, host offset, guest offset, refreshed after every host Xlib call). Kinds: INT is 4 bytes on both
// sides; ULONG (an XID) is 8 and 4, an overflow is an error; SERIAL is 8 and 4, keeping the low 32 bits like native i386;
// PTR is 8 and 4, the caller supplies the guest value. Each table has exactly one PTR row.
#define EMU_X11_HSZ_INT 4
#define EMU_X11_GSZ_INT 4
#define EMU_X11_HSZ_ULONG 8
#define EMU_X11_GSZ_ULONG 4
#define EMU_X11_HSZ_SERIAL 8
#define EMU_X11_GSZ_SERIAL 4
#define EMU_X11_HSZ_PTR 8
#define EMU_X11_GSZ_PTR 4

// Host offsets also read directly (emu_x11_host_screens), so each is named once and the probe checks the same number.
#define EMU_X11_HOFF_DISPLAY_DEFAULT_SCREEN 224
#define EMU_X11_HOFF_DISPLAY_NSCREENS 228
#define EMU_X11_HOFF_DISPLAY_SCREENS 232
#define EMU_X11_HOFF_SCREEN_ROOT_VISUAL 64

#define EMU_X11_DISPLAY_HOST_SIZE 296
#define EMU_X11_DISPLAY_GUEST_SIZE 176
#define EMU_X11_DISPLAY_FIELDS(F) \
	F(struct _XDisplay, fd, INT, 16, 8, 0) \
	F(struct _XDisplay, request, SERIAL, 152, 96, 1) \
	F(struct _XDisplay, default_screen, INT, EMU_X11_HOFF_DISPLAY_DEFAULT_SCREEN, 132, 0) \
	F(struct _XDisplay, screens, PTR, EMU_X11_HOFF_DISPLAY_SCREENS, 140, 0)

#define EMU_X11_SCREEN_HOST_SIZE 128
#define EMU_X11_SCREEN_GUEST_SIZE 80
#define EMU_X11_SCREEN_FIELDS(F) \
	F(Screen, root, ULONG, 16, 8, 0) \
	F(Screen, width, INT, 24, 12, 0) \
	F(Screen, height, INT, 28, 16, 0) \
	F(Screen, mwidth, INT, 32, 20, 0) \
	F(Screen, mheight, INT, 36, 24, 0) \
	F(Screen, root_depth, INT, 56, 36, 0) \
	F(Screen, root_visual, PTR, EMU_X11_HOFF_SCREEN_ROOT_VISUAL, 40, 0)

#define EMU_X11_VISUAL_HOST_SIZE 56
#define EMU_X11_VISUAL_GUEST_SIZE 32
#define EMU_X11_VISUAL_FIELDS(F) \
	F(Visual, ext_data, PTR, 0, 0, 0) \
	F(Visual, visualid, ULONG, 8, 4, 0) \
	F(Visual, class, INT, 16, 8, 0) \
	F(Visual, red_mask, ULONG, 24, 12, 0) \
	F(Visual, green_mask, ULONG, 32, 16, 0) \
	F(Visual, blue_mask, ULONG, 40, 20, 0) \
	F(Visual, bits_per_rgb, INT, 48, 24, 0) \
	F(Visual, map_entries, INT, 52, 28, 0)

#ifdef __cplusplus
extern "C" {
#endif

// What the host Display says about its screens, for a caller deciding whether one guest Screen can stand for them.
struct emu_x11_host_screens {
	int default_screen, nscreens;
	const void* screen0;      // the host Screen the guest copy is built from
	const void* root_visual;  // its root Visual*
};
// -EINVAL on NULL, or when the host has no first Screen.
int emu_x11_host_screens(const void* host_display, struct emu_x11_host_screens* out);

// Each converter zeroes the guest buffer and fills the listed fields from the host struct. It returns 0, or -EOVERFLOW
// when a host ULONG field exceeds 32 bits (the guest buffer is then unspecified), or -EINVAL on NULL.
int emu_x11_display_to_guest(const void* host, void* guest, uint32_t screens32);
int emu_x11_screen_to_guest(const void* host, void* guest, uint32_t root_visual32);
// ext_data is left NULL: the guest has no copy of the host's extension list.
int emu_x11_visual_to_guest(const void* host, void* guest);

// Rewrites only `request`, the Display field that changes after every host Xlib call; same errors.
int emu_x11_display_refresh(const void* host, void* guest);

#ifdef __cplusplus
}
#endif

#endif // _MLDR_EMU_X11_LAYOUT_H_
