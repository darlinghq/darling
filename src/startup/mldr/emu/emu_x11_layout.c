#include "emu_x11_layout.h"
#include <errno.h>
#include <string.h>

enum field_kind { KIND_INT, KIND_ULONG, KIND_SERIAL, KIND_PTR };

struct field {
	uint16_t host_off, guest_off;
	enum field_kind kind;
	int refreshed;
};

#define FIELD(type, member, kind, host_off, guest_off, refreshed) { host_off, guest_off, KIND_##kind, refreshed },
#define IS_PTR(type, member, kind, host_off, guest_off, refreshed) + (KIND_##kind == KIND_PTR)

static const struct field g_display_fields[] = { EMU_X11_DISPLAY_FIELDS(FIELD) };
static const struct field g_screen_fields[] = { EMU_X11_SCREEN_FIELDS(FIELD) };
static const struct field g_visual_fields[] = { EMU_X11_VISUAL_FIELDS(FIELD) };

_Static_assert(0 EMU_X11_DISPLAY_FIELDS(IS_PTR) == 1, "the Display table must have exactly one PTR row");
_Static_assert(0 EMU_X11_SCREEN_FIELDS(IS_PTR) == 1, "the Screen table must have exactly one PTR row");
_Static_assert(0 EMU_X11_VISUAL_FIELDS(IS_PTR) == 1, "the Visual table must have exactly one PTR row");

static int convert(const struct field* fields, size_t count, size_t guest_size, const void* host, void* guest, uint32_t ptr,
	int refresh_only)
{
	if (!host || !guest)
		return -EINVAL;
	if (!refresh_only)
		memset(guest, 0, guest_size);
	for (size_t i = 0; i < count; i++) {
		const struct field* f = &fields[i];
		const uint8_t* src = (const uint8_t*)host + f->host_off;
		uint8_t* dst = (uint8_t*)guest + f->guest_off;
		uint64_t wide;
		uint32_t narrow;
		if (refresh_only && !f->refreshed)
			continue;
		switch (f->kind) {
		case KIND_INT:
			memcpy(dst, src, 4);
			continue;
		case KIND_ULONG:
			memcpy(&wide, src, 8);
			if (wide > UINT32_MAX)
				return -EOVERFLOW;
			narrow = (uint32_t)wide;
			break;
		case KIND_SERIAL:
			memcpy(&wide, src, 8);
			narrow = (uint32_t)wide;
			break;
		case KIND_PTR:
			narrow = ptr;
			break;
		}
		memcpy(dst, &narrow, 4);
	}
	return 0;
}

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

int emu_x11_display_to_guest(const void* host, void* guest, uint32_t screens32)
{
	return convert(g_display_fields, COUNT(g_display_fields), EMU_X11_DISPLAY_GUEST_SIZE, host, guest, screens32, 0);
}

int emu_x11_display_refresh(const void* host, void* guest)
{
	return convert(g_display_fields, COUNT(g_display_fields), EMU_X11_DISPLAY_GUEST_SIZE, host, guest, 0, 1);
}

int emu_x11_host_screens(const void* host_display, struct emu_x11_host_screens* out)
{
	if (!host_display || !out)
		return -EINVAL;
	const uint8_t* d = host_display;
	memcpy(&out->default_screen, d + EMU_X11_HOFF_DISPLAY_DEFAULT_SCREEN, sizeof(int));
	memcpy(&out->nscreens, d + EMU_X11_HOFF_DISPLAY_NSCREENS, sizeof(int));
	memcpy(&out->screen0, d + EMU_X11_HOFF_DISPLAY_SCREENS, sizeof(void*));
	if (!out->screen0)
		return -EINVAL;
	memcpy(&out->root_visual, (const uint8_t*)out->screen0 + EMU_X11_HOFF_SCREEN_ROOT_VISUAL, sizeof(void*));
	return 0;
}

int emu_x11_screen_to_guest(const void* host, void* guest, uint32_t root_visual32)
{
	return convert(g_screen_fields, COUNT(g_screen_fields), EMU_X11_SCREEN_GUEST_SIZE, host, guest, root_visual32, 0);
}

int emu_x11_visual_to_guest(const void* host, void* guest)
{
	return convert(g_visual_fields, COUNT(g_visual_fields), EMU_X11_VISUAL_GUEST_SIZE, host, guest, 0, 0);
}
