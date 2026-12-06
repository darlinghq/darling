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

// What the descriptions of the X11 libraries (hostlib/X11-common.hostinc) cannot tell by themselves: which struct an
// XEvent holds, which a pointer in an XInput 2 event or device description points to, and which array the data of a
// ClientMessage is. Core events are told apart by their type; extension events by their type relative to the event
// base the server gave the extension on that display, which is asked for when the display is opened, and XInput 2
// events by their extension opcode and evtype. The constants are those of the X protocol and its extensions'
// specifications (X.h, randr.h, XKB.h, XI2.h).

#include "emu_hostlib.h"
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct x11_display {
	void* display;     // the host Display
	int randr_event, xkb_event, shape_event, xi_opcode;   // -1: the server does not have the extension
};

static struct x11_display g_displays[16];
static pthread_mutex_t g_displays_lock = PTHREAD_MUTEX_INITIALIZER;

void emu_hl_x11_display_opened(void* display, int (*query_extension)(void*, const char*, int*, int*, int*))
{
	struct x11_display d = { display, -1, -1, -1, -1 };
	int opcode, event, error;
	if (query_extension(display, "RANDR", &opcode, &event, &error))
		d.randr_event = event;
	if (query_extension(display, "XKEYBOARD", &opcode, &event, &error))
		d.xkb_event = event;
	if (query_extension(display, "SHAPE", &opcode, &event, &error))
		d.shape_event = event;
	if (query_extension(display, "XInputExtension", &opcode, &event, &error))
		d.xi_opcode = opcode;
	pthread_mutex_lock(&g_displays_lock);
	size_t free_at = sizeof(g_displays) / sizeof(g_displays[0]);
	for (size_t i = 0; i < sizeof(g_displays) / sizeof(g_displays[0]); i++) {
		if (g_displays[i].display == display || (g_displays[i].display == NULL && free_at == sizeof(g_displays) /
		    sizeof(g_displays[0])))
			free_at = i;
	}
	if (free_at < sizeof(g_displays) / sizeof(g_displays[0]))
		g_displays[free_at] = d;
	pthread_mutex_unlock(&g_displays_lock);
}

void emu_hl_x11_display_closed(void* display)
{
	pthread_mutex_lock(&g_displays_lock);
	for (size_t i = 0; i < sizeof(g_displays) / sizeof(g_displays[0]); i++)
		if (g_displays[i].display == display)
			g_displays[i].display = NULL;
	pthread_mutex_unlock(&g_displays_lock);
}

static bool display_of(void* display, struct x11_display* out)
{
	bool found = false;
	pthread_mutex_lock(&g_displays_lock);
	for (size_t i = 0; i < sizeof(g_displays) / sizeof(g_displays[0]) && !found; i++) {
		if (display != NULL && g_displays[i].display == display) {
			*out = g_displays[i];
			found = true;
		}
	}
	pthread_mutex_unlock(&g_displays_lock);
	return found;
}

static bool field(const struct emu_hl_sel_ctx* ctx, uint16_t type, const char* name, int64_t* out)
{
	return emu_hl_read_field(ctx->lib, type, name, ctx->base, ctx->abi, out);
}

// The core events by type (X.h), as the members of XEvent that hold them
static const char* const core_events[36] = {
	[0] = "xerror", // what Xlib gives an error handler
	[2] = "xkey", [3] = "xkey", [4] = "xbutton", [5] = "xbutton", [6] = "xmotion", [7] = "xcrossing",
	[8] = "xcrossing", [9] = "xfocus", [10] = "xfocus", [11] = "xkeymap", [12] = "xexpose",
	[13] = "xgraphicsexpose", [14] = "xnoexpose", [15] = "xvisibility", [16] = "xcreatewindow",
	[17] = "xdestroywindow", [18] = "xunmap", [19] = "xmap", [20] = "xmaprequest", [21] = "xreparent",
	[22] = "xconfigure", [23] = "xconfigurerequest", [24] = "xgravity", [25] = "xresizerequest",
	[26] = "xcirculate", [27] = "xcirculaterequest", [28] = "xproperty", [29] = "xselectionclear",
	[30] = "xselectionrequest", [31] = "xselection", [32] = "xcolormap", [33] = "xclient", [34] = "xmapping",
	[35] = "xcookie", // GenericEvent
};

// RandR's events: RRScreenChangeNotify, then RRNotify with a subtype (randr.h)
static const char* const randr_notify[] = {
	"XRRCrtcChangeNotifyEvent", "XRROutputChangeNotifyEvent", "XRROutputPropertyNotifyEvent",
	"XRRProviderChangeNotifyEvent", "XRRProviderPropertyNotifyEvent", "XRRResourceChangeNotifyEvent",
};

// XKB's one event, by xkb_type (XKB.h)
static const char* const xkb_events[] = {
	"XkbNewKeyboardNotifyEvent", "XkbMapNotifyEvent", "XkbStateNotifyEvent", "XkbControlsNotifyEvent",
	"XkbIndicatorNotifyEvent", "XkbIndicatorNotifyEvent", "XkbNamesNotifyEvent", "XkbCompatMapNotifyEvent",
	"XkbBellNotifyEvent", "XkbActionMessageEvent", "XkbAccessXNotifyEvent", "XkbExtensionDeviceNotifyEvent",
};

static const char* select_xevent(const struct emu_hl_sel_ctx* ctx)
{
	int64_t type;
	if (!field(ctx, ctx->type, "type", &type)) {
		const int any = emu_hl_field_type(ctx->lib, ctx->type, "xany");
		if (any < 0 || !emu_hl_read_field(ctx->lib, (uint16_t)any, "type", ctx->base, ctx->abi, &type))
			return NULL;
	}
	type &= 0x7f; // the bit for events sent with XSendEvent
	if (type < 36 && core_events[type] != NULL)
		return core_events[type];

	// an extension's event: the display's event bases
	const int any = emu_hl_field_type(ctx->lib, ctx->type, "xany");
	int64_t display;
	struct x11_display d;
	if (any < 0 || !emu_hl_read_field(ctx->lib, (uint16_t)any, "display", ctx->base, ctx->abi, &display) ||
	    !display_of(ctx->host_ptr(ctx, (uint64_t)display), &d))
		return "xany";
	if (d.randr_event >= 0 && type == d.randr_event)
		return "XRRScreenChangeNotifyEvent";
	if (d.randr_event >= 0 && type == d.randr_event + 1) {
		const int notify = emu_hl_type_named(ctx->lib, "XRRNotifyEvent");
		int64_t subtype;
		if (notify >= 0 && emu_hl_read_field(ctx->lib, (uint16_t)notify, "subtype", ctx->base, ctx->abi, &subtype) &&
		    subtype >= 0 && subtype < (int64_t)(sizeof(randr_notify) / sizeof(randr_notify[0])))
			return randr_notify[subtype];
		return "XRRNotifyEvent";
	}
	if (d.xkb_event >= 0 && type == d.xkb_event) {
		const int xkb_any = emu_hl_type_named(ctx->lib, "XkbAnyEvent");
		int64_t xkb_type;
		if (xkb_any >= 0 && emu_hl_read_field(ctx->lib, (uint16_t)xkb_any, "xkb_type", ctx->base, ctx->abi, &xkb_type) &&
		    xkb_type >= 0 && xkb_type < (int64_t)(sizeof(xkb_events) / sizeof(xkb_events[0])))
			return xkb_events[xkb_type];
		return "XkbAnyEvent";
	}
	if (d.shape_event >= 0 && type == d.shape_event)
		return "XShapeEvent";
	return "xany"; // an event of an extension not described: its common fields
}

// What XGetEventData puts in an XInput 2 event's cookie, by evtype (XI2.h)
static const char* const xi2_events[] = {
	[1] = "XIDeviceChangedEvent", [2] = "XIDeviceEvent", [3] = "XIDeviceEvent", [4] = "XIDeviceEvent",
	[5] = "XIDeviceEvent", [6] = "XIDeviceEvent", [7] = "XIEnterEvent", [8] = "XIEnterEvent", [9] = "XIEnterEvent",
	[10] = "XIEnterEvent", [11] = "XIHierarchyEvent", [12] = "XIPropertyEvent", [13] = "XIRawEvent",
	[14] = "XIRawEvent", [15] = "XIRawEvent", [16] = "XIRawEvent", [17] = "XIRawEvent", [18] = "XIDeviceEvent",
	[19] = "XIDeviceEvent", [20] = "XIDeviceEvent", [21] = "XITouchOwnershipEvent", [22] = "XIRawEvent",
	[23] = "XIRawEvent", [24] = "XIRawEvent", [25] = "XIBarrierEvent", [26] = "XIBarrierEvent",
	[27] = "XIGesturePinchEvent", [28] = "XIGesturePinchEvent", [29] = "XIGesturePinchEvent",
	[30] = "XIGestureSwipeEvent", [31] = "XIGestureSwipeEvent", [32] = "XIGestureSwipeEvent",
};

static const char* select_cookie_data(const struct emu_hl_sel_ctx* ctx)
{
	int64_t extension, evtype, display;
	struct x11_display d;
	if (!field(ctx, ctx->type, "extension", &extension) || !field(ctx, ctx->type, "evtype", &evtype) ||
	    !field(ctx, ctx->type, "display", &display) || !display_of(ctx->host_ptr(ctx, (uint64_t)display), &d))
		return NULL;
	if (d.xi_opcode < 0 || extension != d.xi_opcode || evtype < 0 ||
	    evtype >= (int64_t)(sizeof(xi2_events) / sizeof(xi2_events[0])))
		return NULL;
	return xi2_events[evtype];
}

// An XInput 2 device class, by its type (XI2.h)
static const char* select_class(const struct emu_hl_sel_ctx* ctx)
{
	int64_t type;
	if (!field(ctx, ctx->type, "type", &type))
		return NULL;
	switch (type) {
	case 0: return "XIKeyClassInfo";
	case 1: return "XIButtonClassInfo";
	case 2: return "XIValuatorClassInfo";
	case 3: return "XIScrollClassInfo";
	case 8: return "XITouchClassInfo";
	case 9: return "XIGestureClassInfo";
	default: return NULL;
	}
}

// A ClientMessage's data: 20 bytes, 10 shorts or 5 longs, by its format
static const char* select_client_data(const struct emu_hl_sel_ctx* ctx)
{
	int64_t format;
	if (!field(ctx, ctx->type, "format", &format))
		return NULL;
	return format == 32 ? "l" : format == 16 ? "s" : "b";
}

const struct emu_hl_selector emu_hl_selectors_x11[] = {
	{ "union _XEvent", NULL, select_xevent },
	{ "XGenericEventCookie", "data", select_cookie_data },
	{ "XIAnyClassInfo", NULL, select_class },
	{ "XClientMessageEvent", "data", select_client_data },
	{ NULL, NULL, NULL },
};
