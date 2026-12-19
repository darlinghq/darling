// SPDX-License-Identifier: GPL-3.0-only
// dmfb_host_input: public NSEvent to dmfb_event translation for the bridge. No window needed, so it is host-testable.
// time_ns is left 0; the bridge stamps it at push time.
#ifndef DMFB_HOST_INPUT_H
#define DMFB_HOST_INPUT_H
#import <AppKit/AppKit.h>
#include <math.h>
#include "dmfb.h"

static inline uint32_t dmhost_mods(NSEventModifierFlags f) {
	return (f & NSEventModifierFlagShift ? DMFB_MOD_SHIFT : 0) | (f & NSEventModifierFlagControl ? DMFB_MOD_CTRL : 0) |
	       (f & NSEventModifierFlagOption ? DMFB_MOD_ALT : 0) | (f & NSEventModifierFlagCommand ? DMFB_MOD_CMD : 0) |
	       (f & NSEventModifierFlagCapsLock ? DMFB_MOD_CAPS : 0);
}

static inline int32_t dmhost_clamp(double v, uint32_t n) {
	long i = (long)v;
	return i < 0 ? 0 : i >= (long)n ? (int32_t)n - 1 : (int32_t)i;
}

// pt is in view coordinates (origin bottom-left); the result is in frame pixels, origin top-left, clamped.
static inline void dmhost_point(NSPoint pt, CGSize view, uint32_t fw, uint32_t fh, dmfb_event *o) {
	if (view.width <= 0 || view.height <= 0 || !fw || !fh) return;
	int in = pt.x >= 0 && pt.x < view.width && pt.y >= 0 && pt.y < view.height;
	o->x = dmhost_clamp(pt.x * fw / view.width, fw);
	o->y = dmhost_clamp((view.height - pt.y) * fh / view.height, fh);
	if (in) o->flags |= DMFB_EVF_INSIDE;
}

// Returns 1 and fills *o for mouse, scroll and key events; 0 for every other event type.
static inline int dmhost_translate(NSEvent *e, NSPoint view_pt, CGSize view, uint32_t fw, uint32_t fh, dmfb_event *o) {
	memset(o, 0, sizeof *o);
	o->mods = dmhost_mods(e.modifierFlags);
	switch (e.type) {
	case NSEventTypeMouseMoved: o->type = DMFB_EV_MOUSE_MOVE; break;
	case NSEventTypeLeftMouseDown: o->type = DMFB_EV_MOUSE_DOWN; break;
	case NSEventTypeRightMouseDown: o->type = DMFB_EV_MOUSE_DOWN; o->code = 1; break;
	case NSEventTypeOtherMouseDown: o->type = DMFB_EV_MOUSE_DOWN; o->code = (uint32_t)e.buttonNumber; break;
	case NSEventTypeLeftMouseUp: o->type = DMFB_EV_MOUSE_UP; break;
	case NSEventTypeRightMouseUp: o->type = DMFB_EV_MOUSE_UP; o->code = 1; break;
	case NSEventTypeOtherMouseUp: o->type = DMFB_EV_MOUSE_UP; o->code = (uint32_t)e.buttonNumber; break;
	case NSEventTypeLeftMouseDragged: o->type = DMFB_EV_MOUSE_DRAG; break;
	case NSEventTypeRightMouseDragged: o->type = DMFB_EV_MOUSE_DRAG; o->code = 1; break;
	case NSEventTypeOtherMouseDragged: o->type = DMFB_EV_MOUSE_DRAG; o->code = (uint32_t)e.buttonNumber; break;
	case NSEventTypeScrollWheel:
		o->type = DMFB_EV_SCROLL;
		// Units are pixels for precise (trackpad) devices, lines otherwise: see hasPreciseScrollingDeltas.
		o->x = (int32_t)lround(e.scrollingDeltaX);
		o->y = (int32_t)lround(e.scrollingDeltaY);
		return 1;
	case NSEventTypeKeyDown:
	case NSEventTypeKeyUp:
		o->type = e.type == NSEventTypeKeyDown ? DMFB_EV_KEY_DOWN : DMFB_EV_KEY_UP;
		o->code = e.keyCode;
		if (e.isARepeat) o->flags |= DMFB_EVF_REPEAT;
		return 1;
	default: return 0;
	}
	dmhost_point(view_pt, view, fw, fh, o);
	return 1;
}

// Text for a key-down: one DMFB_EV_TEXT per Unicode scalar, skipping control characters, the function-key
// private range and anything typed with control or command held. Returns how many were written (at most max).
static inline int dmhost_text(NSEvent *e, dmfb_event *out, int max) {
	int n = 0;
	if (e.type != NSEventTypeKeyDown || (e.modifierFlags & (NSEventModifierFlagControl | NSEventModifierFlagCommand))) return 0;
	NSString *s = e.characters;
	for (NSUInteger i = 0; i < s.length && n < max;) {
		uint32_t c = [s characterAtIndex:i++];
		if (c >= 0xD800 && c < 0xDC00) { /* a lone surrogate is not a scalar: skip it */
			uint32_t lo = i < s.length ? [s characterAtIndex:i] : 0;
			if (lo < 0xDC00 || lo > 0xDFFF) continue;
			i++;
			c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
		} else if (c >= 0xDC00 && c <= 0xDFFF) continue;
		if (c < 0x20 || c == 0x7F || (c >= 0xF700 && c <= 0xF8FF)) continue;
		memset(&out[n], 0, sizeof out[n]);
		out[n].type = DMFB_EV_TEXT;
		out[n].code = c;
		out[n++].mods = dmhost_mods(e.modifierFlags);
	}
	return n;
}

// Focus and close come from window notifications, not from an NSEvent.
static inline void dmhost_simple(uint32_t type, uint32_t code, dmfb_event *o) {
	memset(o, 0, sizeof *o);
	o->type = type;
	o->code = code;
}

// Translates a backing pixel size and backingScaleFactor into a clamped DMFB_EV_RESIZE event.
static inline int dmhost_resize(CGSize backing_px, CGFloat backing_scale, uint32_t max_w, uint32_t max_h, dmfb_event *o) {
	double dw = (double)backing_px.width, dh = (double)backing_px.height, ds = (double)backing_scale * 100.0;
	if (!o || !max_w || !max_h || !isfinite(dw) || !isfinite(dh) || !isfinite(ds) || dw < 1.0 || dh < 1.0 ||
	    backing_scale <= 0.0)
		return 0;
	long w = dw >= (double)max_w ? (long)max_w : lround(dw);
	long h = dh >= (double)max_h ? (long)max_h : lround(dh);
	long s = ds >= (double)DMFB_SCALE_MAX ? (long)DMFB_SCALE_MAX :
		 ds <= (double)DMFB_SCALE_MIN ? (long)DMFB_SCALE_MIN : lround(ds);
	if (w < 1) w = 1;
	if (h < 1) h = 1;
	memset(o, 0, sizeof *o);
	o->type = DMFB_EV_RESIZE;
	o->x = (int32_t)w;
	o->y = (int32_t)h;
	o->code = (uint32_t)s;
	return 1;
}
#endif
