// SPDX-License-Identifier: GPL-3.0-only
// Host test of dmfb_host_input.h with synthetic public NSEvents; expected values are literals, not dmfb.h macros.
#import <AppKit/AppKit.h>
#include "dmfb_host_input.h"

static int bad;
#define EXPECT(c, ...) do { if (!(c)) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); bad++; } } while (0)

static NSEvent *mouse(NSEventType t, double x, double y, NSEventModifierFlags m) {
	return [NSEvent mouseEventWithType:t location:NSMakePoint(x, y) modifierFlags:m timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:0];
}

static NSEvent *key(NSEventType t, NSString *chars, uint16_t code, BOOL rep, NSEventModifierFlags m) {
	return [NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:0 context:nil characters:chars charactersIgnoringModifiers:chars isARepeat:rep keyCode:code];
}

typedef struct { const char *name; NSEvent *e; double x, y; uint32_t type, flags; int32_t ex, ey; uint32_t code, mods; } row;

static void mouse_rows(void) {
	CGSize v = CGSizeMake(256, 192);
	row rows[] = {
		{"top edge is outside", mouse(NSEventTypeMouseMoved, 0, 192, 0), 0, 192, 1, 0, 0, 0, 0, 0},
		{"bottom left pixel", mouse(NSEventTypeMouseMoved, 0, 0, 0), 0, 0, 1, 2, 0, 191, 0, 0},
		{"move centre", mouse(NSEventTypeMouseMoved, 128, 96, 0), 128, 96, 1, 2, 128, 96, 0, 0},
		{"y flip", mouse(NSEventTypeMouseMoved, 10, 20, 0), 10, 20, 1, 2, 10, 172, 0, 0},
		{"left down shift", mouse(NSEventTypeLeftMouseDown, 5, 190, NSEventModifierFlagShift), 5, 190, 2, 2, 5, 2, 0, 1},
		{"right down ctrl alt", mouse(NSEventTypeRightMouseDown, 5, 190, NSEventModifierFlagControl | NSEventModifierFlagOption), 5, 190, 2, 2, 5, 2, 1, 2 | 4},
		{"left up cmd caps", mouse(NSEventTypeLeftMouseUp, 7, 8, NSEventModifierFlagCommand | NSEventModifierFlagCapsLock), 7, 8, 3, 2, 7, 184, 0, 8 | 16},
		{"right up", mouse(NSEventTypeRightMouseUp, 7, 8, 0), 7, 8, 3, 2, 7, 184, 1, 0},
		{"left drag", mouse(NSEventTypeLeftMouseDragged, 100, 50, 0), 100, 50, 4, 2, 100, 142, 0, 0},
		{"right drag", mouse(NSEventTypeRightMouseDragged, 100, 50, 0), 100, 50, 4, 2, 100, 142, 1, 0},
		{"clamp low", mouse(NSEventTypeMouseMoved, -30, 500, 0), -30, 500, 1, 0, 0, 0, 0, 0},
		{"clamp high", mouse(NSEventTypeMouseMoved, 999, -40, 0), 999, -40, 1, 0, 255, 191, 0, 0},
		{"right edge outside", mouse(NSEventTypeMouseMoved, 256, 0, 0), 256, 0, 1, 0, 255, 191, 0, 0},
	};
	for (size_t i = 0; i < sizeof rows / sizeof *rows; i++) {
		dmfb_event o;
		row *r = &rows[i];
		int ok = dmhost_translate(r->e, NSMakePoint(r->x, r->y), v, 256, 192, &o);
		EXPECT(ok == 1 && o.type == r->type && o.flags == r->flags && o.x == r->ex && o.y == r->ey && o.code == r->code && o.mods == r->mods && o.time_ns == 0,
		       "%s: ok %d type %u flags %u x %d y %d code %u mods %u", r->name, ok, o.type, o.flags, o.x, o.y, o.code, o.mods);
	}
	dmfb_event o;
	EXPECT(dmhost_translate(mouse(NSEventTypeMouseMoved, 5, 5, 0), NSMakePoint(5, 5), CGSizeMake(0, 0), 256, 192, &o) == 1 && o.x == 0 && o.y == 0 && o.flags == 0, "zero-size view: x %d y %d", o.x, o.y);
	/* view and frame differ: 2x view, y scaled and flipped */
	EXPECT(dmhost_translate(mouse(NSEventTypeMouseMoved, 100, 100, 0), NSMakePoint(100, 100), CGSizeMake(512, 384), 256, 192, &o) == 1 && o.x == 50 && o.y == 142, "scale: x %d y %d", o.x, o.y);
}

static void key_rows(void) {
	dmfb_event o;
	NSEvent *kd = key(NSEventTypeKeyDown, @"a", 0, NO, 0), *kr = key(NSEventTypeKeyDown, @"a", 0, YES, NSEventModifierFlagShift);
	EXPECT(dmhost_translate(kd, NSZeroPoint, CGSizeMake(256, 192), 256, 192, &o) == 1 && o.type == 6 && o.code == 0 && o.flags == 0 && o.mods == 0, "key down");
	EXPECT(dmhost_translate(kr, NSZeroPoint, CGSizeMake(256, 192), 256, 192, &o) == 1 && o.type == 6 && o.flags == 1 && o.mods == 1, "repeat flag %u", o.flags);
	EXPECT(dmhost_translate(key(NSEventTypeKeyUp, @"b", 11, NO, 0), NSZeroPoint, CGSizeMake(256, 192), 256, 192, &o) == 1 && o.type == 7 && o.code == 11, "key up code %u", o.code);
	EXPECT(dmhost_translate(key(NSEventTypeFlagsChanged, @"", 56, NO, 0), NSZeroPoint, CGSizeMake(256, 192), 256, 192, &o) == 0, "flags-changed is ignored");
	dmfb_event t[8];
	int n = dmhost_text(key(NSEventTypeKeyDown, @"Ab\U0001F600", 0, NO, NSEventModifierFlagShift), t, 8);
	EXPECT(n == 3 && t[0].type == 8 && t[0].code == 'A' && t[1].code == 'b' && t[2].code == 0x1F600 && t[0].mods == 1, "text n %d", n);
	EXPECT(dmhost_text(key(NSEventTypeKeyDown, @"a", 0, NO, NSEventModifierFlagCommand), t, 8) == 0, "no text with command");
	EXPECT(dmhost_text(key(NSEventTypeKeyDown, @"\r\x7f", 36, NO, 0), t, 8) == 0, "no text for control and function keys");
	EXPECT(dmhost_text(key(NSEventTypeKeyUp, @"a", 0, NO, 0), t, 8) == 0, "no text on key up");
	EXPECT(dmhost_text(key(NSEventTypeKeyDown, @"abc", 0, NO, 0), t, 2) == 2, "text honours max");
	unichar lone[] = {'a', 0xD83D}, mixed[] = {0xD83D, 'x', 0xDE00, 'b'};
	n = dmhost_text(key(NSEventTypeKeyDown, [NSString stringWithCharacters:lone length:2], 0, NO, 0), t, 8);
	EXPECT(n == 1 && t[0].code == 'a', "lone high surrogate is skipped, n %d", n);
	n = dmhost_text(key(NSEventTypeKeyDown, [NSString stringWithCharacters:mixed length:4], 0, NO, 0), t, 8);
	EXPECT(n == 2 && t[0].code == 'x' && t[1].code == 'b', "unpaired surrogates are skipped, n %d", n);
}

static void scroll_and_simple(void) {
	dmfb_event o;
	CGEventRef c = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 2, -7, 3);
	NSEvent *e = [NSEvent eventWithCGEvent:c];
	EXPECT(dmhost_translate(e, NSZeroPoint, CGSizeMake(256, 192), 256, 192, &o) == 1 && o.type == 5 && o.x == 3 && o.y == -7, "scroll x %d y %d", o.x, o.y);
	CFRelease(c);
	dmhost_simple(10, 0, &o);
	EXPECT(o.type == 10 && o.code == 0 && o.x == 0 && o.mods == 0, "close");
	dmhost_simple(9, 1, &o);
	EXPECT(o.type == 9 && o.code == 1, "focus gained");
}

static void resize_rows(void) {
	dmfb_event o;
	EXPECT(dmhost_resize(CGSizeMake(256, 192), 1.0, 512, 384, &o) == 1 && o.type == 11 && o.x == 256 && o.y == 192 && o.code == 100 && o.time_ns == 0,
	       "resize 1x: %u %d %d %u", o.type, o.x, o.y, o.code);
	EXPECT(dmhost_resize(CGSizeMake(240, 180), 1.5, 512, 384, &o) == 1 && o.type == 11 && o.x == 240 && o.y == 180 && o.code == 150,
	       "resize 1.5x: %d %d %u", o.x, o.y, o.code);
	EXPECT(dmhost_resize(CGSizeMake(512, 384), 2.0, 512, 384, &o) == 1 && o.x == 512 && o.y == 384 && o.code == 200,
	       "resize 2x: %d %d %u", o.x, o.y, o.code);
	EXPECT(dmhost_resize(CGSizeMake(800, 600), 2.0, 320, 240, &o) == 1 && o.x == 320 && o.y == 240 && o.code == 200,
	       "resize clamp max: %d %d", o.x, o.y);
	EXPECT(dmhost_resize(CGSizeMake(100, 80), 0.25, 320, 240, &o) == 1 && o.code == 50, "resize clamp scale low: %u", o.code);
	EXPECT(dmhost_resize(CGSizeMake(100, 80), 6.0, 320, 240, &o) == 1 && o.code == 400, "resize clamp scale high: %u", o.code);
	EXPECT(dmhost_resize(CGSizeMake(0, 100), 1.0, 320, 240, &o) == 0, "reject zero width");
	EXPECT(dmhost_resize(CGSizeMake(100, -5), 1.0, 320, 240, &o) == 0, "reject negative height");
	EXPECT(dmhost_resize(CGSizeMake(100, 100), 0.0, 320, 240, &o) == 0, "reject zero scale");
	EXPECT(dmhost_resize(CGSizeMake(100, 100), 1.0, 0, 240, &o) == 0, "reject zero max_w");
}

int main(void) {
	@autoreleasepool {
		mouse_rows();
		key_rows();
		scroll_and_simple();
		resize_rows();
	}
	if (!bad) puts("  ok: NSEvent translation table (mouse, flip, scale, clamp, keys, repeat, text, scroll, focus, close)");
	return bad != 0;
}
