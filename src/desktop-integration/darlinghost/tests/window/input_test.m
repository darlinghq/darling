// SPDX-License-Identifier: GPL-3.0-only
// Host test of dh_host_input.h with synthetic NSEvents: no window, no screen, nothing is posted. Expected values are literals, not macros.
// Prints "ok   case" or "FAIL case", exits 1 on any FAIL.
#import <AppKit/AppKit.h>
#include "dh_host_input.h"

static int fails;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); fails++; } } while (0)

static NSEvent *mouse(NSEventType t, double x, double y, NSEventModifierFlags m) {
	return [NSEvent mouseEventWithType:t location:NSMakePoint(x, y) modifierFlags:m timestamp:0 windowNumber:0 context:nil eventNumber:0 clickCount:1 pressure:0];
}
static NSEvent *key(NSEventType t, NSString *chars, uint16_t code, BOOL rep, NSEventModifierFlags m) {
	return [NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:0 context:nil characters:chars charactersIgnoringModifiers:chars isARepeat:rep keyCode:code];
}
static NSEvent *scroll(int unit, int32_t dy, int32_t dx, NSEventModifierFlags m) {
	CGEventRef c = CGEventCreateScrollWheelEvent(NULL, unit, 2, dy, dx);
	CGEventSetFlags(c, (CGEventFlags)m);
	NSEvent *e = [NSEvent eventWithCGEvent:c]; CFRelease(c); return e;
}
#define LEFT_SHIFT 0x20102u  // NSEventModifierFlagShift with the left device bit
#define LEFT_CMD 0x100108u
#define RIGHT_CMD 0x100110u
#define BOTH_CMD 0x100118u
#define CAPS 0x10000u

static const CGSize V = { 256, 192 };
static dhi_state st; static dh_event out[DHI_OUT_MAX];
static int conv(NSEvent *e, double x, double y) { return dhi_event(&st, e, NSMakePoint(x, y), V, 100, 0, 0, out); }
// What the guest would read: through the queue of a window told 256 x 192, as the provider does.
static dh_event last_q(void) {
	dhq *q = malloc(sizeof *q); dhq_init(q, 256, 192, 100, 1024, 768); dh_event e = out[0]; dhq_push(q, &e); dh_event r = q->ev[q->head]; free(q); return r;
}

typedef struct { const char *name; NSEvent *e; double x, y; uint32_t type, flags; int32_t ex, ey; uint32_t code, mods; } row;
static void mouse_rows(void) {
	row rows[] = {
		{"top edge is the first row", mouse(NSEventTypeMouseMoved, 0, 192, 0), 0, 192, 1, 2, 0, 0, 0, 0},
		{"bottom left pixel", mouse(NSEventTypeMouseMoved, 0, 0.5, 0), 0, 0.5, 1, 2, 0, 191, 0, 0},
		{"bottom edge is outside", mouse(NSEventTypeMouseMoved, 0, 0, 0), 0, 0, 1, 0, 0, 191, 0, 0},
		{"move centre", mouse(NSEventTypeMouseMoved, 128, 96, 0), 128, 96, 1, 2, 128, 96, 0, 0},
		{"y is flipped", mouse(NSEventTypeMouseMoved, 10, 20, 0), 10, 20, 1, 2, 10, 172, 0, 0},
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
		row *r = &rows[i]; if (r->type == 3 || r->type == 4) st.buttons |= 1u << r->code; int n = conv(r->e, r->x, r->y); dh_event o = out[0], q = last_q();
		char name[80]; snprintf(name, sizeof name, "mouse: %s", r->name);
		CHECK(name, n == 1 && o.type == r->type && o.flags == r->flags && q.x == r->ex && q.y == r->ey && o.code == r->code && o.mods == r->mods && o.time_lo == 0 && o.time_hi == 0);
	}
	CHECK("mouse: INSIDE is decided before clamping (a point outside clamped to an edge is not inside)", conv(mouse(NSEventTypeMouseMoved, 300, 10, 0), 300, 10) == 1 && !(out[0].flags & 2) && last_q().x == 255);
	CHECK("mouse: the unclamped position reaches the queue, which clamps it", out[0].x == 300);
	CHECK("mouse: a zero-size view gives no event", dhi_event(&st, mouse(NSEventTypeMouseMoved, 5, 5, 0), NSMakePoint(5, 5), CGSizeMake(0, 0), 100, 0, 0, out) == 0);
	CHECK("mouse: a NaN position gives no event", dhi_event(&st, mouse(NSEventTypeMouseMoved, 5, 5, 0), NSMakePoint(NAN, 5), V, 100, 0, 0, out) == 0);
	CHECK("mouse: a huge position saturates", dhi_event(&st, mouse(NSEventTypeMouseMoved, 5, 5, 0), NSMakePoint(1e300, -1e300), V, 100, 0, 0, out) == 1 && out[0].x == 1000000000 && out[0].y == 1000000000);
	dhi_event(&st, mouse(NSEventTypeMouseMoved, 100, 100, 0), NSMakePoint(100, 100), CGSizeMake(128, 96), 200, 0, 0, out);
	CHECK("mouse: points times the told scale, y flipped, a point above the view is outside (128 x 96 view at 200 per cent)", out[0].x == 200 && out[0].y == -8 && out[0].flags == 0);
	dhi_event(&st, mouse(NSEventTypeMouseMoved, 100, 20, 0), NSMakePoint(100, 20), CGSizeMake(128, 96), 200, 0, 0, out);
	CHECK("mouse: 200 per cent inside point", out[0].x == 200 && out[0].y == 152 && out[0].flags == 2);
	CHECK("mouse: the time stamp is split into two words", dhi_event(&st, mouse(NSEventTypeMouseMoved, 5, 5, 0), NSMakePoint(5, 5), V, 100, 0x123456789abcdef0ull, 0, out) == 1 && out[0].time_lo == 0x9abcdef0u && out[0].time_hi == 0x12345678u);
	uint64_t a = clock_gettime_nsec_np(CLOCK_UPTIME_RAW), n = dhi_now_ns(), b = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
	CHECK("time: dhi_now_ns is CLOCK_UPTIME_RAW", n >= a && n <= b);
}

static NSEvent *key2(NSEventType t, NSString *chars, NSString *ign, uint16_t code, BOOL rep, NSEventModifierFlags m) {
	return [NSEvent keyEventWithType:t location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:0 context:nil characters:chars charactersIgnoringModifiers:ign isARepeat:rep keyCode:code];
}
static void key_rows(void) {
	int n = conv(key(NSEventTypeKeyDown, @"a", 0, NO, 0), 0, 0);
	CHECK("key: down carries the character in x and y, no TEXT", n == 1 && out[0].type == 6 && out[0].code == 0 && out[0].flags == 0 && out[0].mods == 0 && out[0].x == 'a' && out[0].y == 'a');
	n = conv(key2(NSEventTypeKeyDown, @"A", @"a", 0, YES, NSEventModifierFlagShift), 0, 0);
	CHECK("key: shift and repeat: x the produced character, y the one without modifiers", n == 1 && out[0].flags == 1 && out[0].mods == 1 && out[0].x == 'A' && out[0].y == 'a');
	dhi_key_set(&st, 11, 1); n = conv(key(NSEventTypeKeyUp, @"b", 11, NO, 0), 0, 0);
	CHECK("key: up has x and y 0", n == 1 && out[0].type == 7 && out[0].code == 11 && out[0].x == 0 && out[0].y == 0);
	dhi_key_set(&st, 11, 1);
	CHECK("key: up while Command is held", conv(key(NSEventTypeKeyUp, @"b", 11, NO, NSEventModifierFlagCommand), 0, 0) == 1 && out[0].type == 7 && out[0].code == 11 && out[0].mods == 8);
	conv(key2(NSEventTypeKeyDown, @"\x01", @"a", 0, NO, NSEventModifierFlagControl), 0, 0);
	CHECK("key: Control and A gives x 1, y a", out[0].x == 1 && out[0].y == 'a' && out[0].mods == 2);
	n = conv(key2(NSEventTypeKeyDown, @"a", @"a", 0, NO, NSEventModifierFlagCommand), 0, 0);
	CHECK("key: with Command x is still the character, no TEXT", n == 1 && out[0].x == 'a' && out[0].mods == 8);
	conv(key(NSEventTypeKeyDown, @"\r", 36, NO, 0), 0, 0); int ok = out[0].x == 13 && out[0].y == 13;
	conv(key(NSEventTypeKeyDown, @"\t", 48, NO, 0), 0, 0); ok &= out[0].x == 9;
	conv(key(NSEventTypeKeyDown, @"\x1b", 53, NO, 0), 0, 0); ok &= out[0].x == 27;
	conv(key(NSEventTypeKeyDown, @"\x7f", 51, NO, 0), 0, 0); ok &= out[0].x == 127 && out[0].y == 127;
	CHECK("key: Return, Tab, Escape and Backspace give 13, 9, 27 and 127", ok);
	conv(key(NSEventTypeKeyDown, @"\r", 76, NO, 0), 0, 0); ok = out[0].x == 3 && out[0].y == 3;
	conv(key(NSEventTypeKeyDown, @"\x03", 76, NO, 0), 0, 0); ok &= out[0].x == 3;
	CHECK("key: Enter on the keypad (76) gives 3, not 13", ok);
	ok = 1; const uint16_t nav[] = { 126, 117, 122, 115, 114, 119, 116, 121 }; NSString *pu[] = { @"\uF700", @"\uF728", @"\uF704", @"\x01", @"\x05", @"\x04", @"\x0b", @"\x0c" };
	for (int i = 0; i < 8; i++) { n = conv(key(NSEventTypeKeyDown, pu[i], nav[i], NO, 0), 0, 0); ok &= n == 1 && out[0].x == 0 && out[0].y == 0 && out[0].code == nav[i]; }
	CHECK("key: arrows, function keys, Help, Home, End, Page Up and Down, Forward Delete give 0 and 0", ok);
	conv(key(NSEventTypeKeyDown, @"\uF700", 0, NO, 0), 0, 0);
	CHECK("key: a function-key value (U+F700) gives 0", out[0].x == 0 && out[0].y == 0);
	conv(key2(NSEventTypeKeyDown, @"\uF8FF", @"k", 40, NO, NSEventModifierFlagOption | NSEventModifierFlagShift), 0, 0);
	CHECK("key: U+F8FF of Option Shift K is kept in x", out[0].x == 0xF8FF && out[0].y == 'k');
	n = conv(key(NSEventTypeKeyDown, @"\U0001F600", 0, NO, 0), 0, 0);
	CHECK("key: one scalar above the BMP is in x", n == 1 && out[0].x == 0x1F600);
	n = conv(key(NSEventTypeKeyDown, @"", 0, NO, 0), 0, 0);
	CHECK("key: a dead key (no characters) gives x 0 and no TEXT", n == 1 && out[0].x == 0 && out[0].y == 0);
	n = conv(key2(NSEventTypeKeyDown, @"Ab\U0001F600", @"ab\U0001F600", 0, NO, NSEventModifierFlagShift), 0, 0);
	CHECK("text: several characters are TEXT events, one scalar each, and the KEY_DOWN has x 0", n == 4 && out[0].x == 0 && out[1].type == 8 && out[1].code == 'A' && out[2].code == 'b' && out[3].code == 0x1F600 && out[1].mods == 1);
	n = conv(key(NSEventTypeKeyDown, @"ab", 0, YES, 0), 0, 0);
	CHECK("text: the TEXT carries the repeat flag of its key", n == 3 && out[0].flags == 1 && out[1].type == 8 && out[1].flags == 1);
	CHECK("text: none with command, x is 0", conv(key(NSEventTypeKeyDown, @"ab", 0, NO, NSEventModifierFlagCommand), 0, 0) == 1 && out[0].x == 0);
	CHECK("text: none with control", conv(key(NSEventTypeKeyDown, @"ab", 0, NO, NSEventModifierFlagControl), 0, 0) == 1);
	CHECK("text: control characters and the private range are not text", conv(key(NSEventTypeKeyDown, @"a\r\x7f\uF700b", 0, NO, 0), 0, 0) == 3 && out[1].code == 'a' && out[2].code == 'b');
	CHECK("text: 12 scalars are 12 events", conv(key(NSEventTypeKeyDown, @"abcdefghijkl", 0, NO, 0), 0, 0) == 13);
	unichar lone[] = {'a', 0xD83D}, mixed[] = {0xD83D, 'x', 0xDE00, 'b'};
	n = conv(key(NSEventTypeKeyDown, [NSString stringWithCharacters:lone length:2], 0, NO, 0), 0, 0);
	CHECK("text: a lone high surrogate is skipped, what is left is one character", n == 1 && out[0].x == 'a');
	n = conv(key(NSEventTypeKeyDown, [NSString stringWithCharacters:mixed length:4], 0, NO, 0), 0, 0);
	CHECK("text: unpaired surrogates are skipped", n == 3 && out[0].x == 0 && out[1].code == 'x' && out[2].code == 'b');
}

static void scroll_rows(void) {
	memset(&st, 0, sizeof st);
	int n = conv(scroll(kCGScrollEventUnitLine, -7, 3, 0), 5, 5);
	CHECK("scroll: lines, dx high and dy low, signs of deltaX and deltaY", n == 1 && out[0].type == 5 && out[0].code == 0x0003fff9u && out[0].x == 5 && out[0].y == 187);
	n = conv(scroll(kCGScrollEventUnitLine, 2, 0, NSEventModifierFlagOption), 5, 5); // Shift would turn it sideways
	CHECK("scroll: mods are kept", n == 1 && out[0].code == 2 && out[0].mods == 4);
	memset(&st, 0, sizeof st);
	CHECK("scroll: a fraction of a line sends nothing yet", conv(scroll(kCGScrollEventUnitPixel, -3, 0, 0), 5, 5) == 0 && conv(scroll(kCGScrollEventUnitPixel, -3, 0, 0), 5, 5) == 0);
	n = conv(scroll(kCGScrollEventUnitPixel, -5, 0, 0), 5, 5);
	CHECK("scroll: slow scrolling adds up to a line (0.3 + 0.3 + 0.5 lines)", n == 1 && out[0].code == 0xffffu);
	CHECK("scroll: and the rest stays (0.1 line and 1.1 lines make one)", conv(scroll(kCGScrollEventUnitPixel, -11, 0, 0), 5, 5) == 1 && out[0].code == 0xffffu);
	memset(&st, 0, sizeof st); conv(scroll(kCGScrollEventUnitPixel, -5, 0, 0), 5, 5);
	CHECK("scroll: a reversal drops the remainder (no line from -0.5 then +0.6)", conv(scroll(kCGScrollEventUnitPixel, 6, 0, 0), 5, 5) == 0);
	memset(&st, 0, sizeof st); conv(scroll(kCGScrollEventUnitPixel, -7, 0, 0), 5, 5);
	CHECK("scroll: a reversal drops the remainder (-0.7 then +1.1 lines gives one line, not none)", conv(scroll(kCGScrollEventUnitPixel, 11, 0, 0), 5, 5) == 1 && out[0].code == 1);
	{ double acc = 0;
	CHECK("scroll: the int16 limit, direct: above", dhi_lines(&acc, 1e9) == 32767 && acc == 0);
	CHECK("scroll: the int16 limit, direct: below", dhi_lines(&acc, -1e9) == -32768 && acc == 0);
	acc = 30000.5;
	CHECK("scroll: the int16 limit, direct: the sum with the remainder", dhi_lines(&acc, 30000) == 32767 && acc == 0); }
	memset(&st, 0, sizeof st);
	CHECK("scroll: an amount of 0 sends nothing", conv(scroll(kCGScrollEventUnitLine, 0, 0, 0), 5, 5) == 0);
	memset(&st, 0, sizeof st); st.acc_y = 0.6; dh_event o[DHI_OUT_MAX];
	dhi_focus_lost(&st, 0, o);
	CHECK("scroll: losing the key drops the remainder", st.acc_y == 0 && st.acc_x == 0);
}

static void modifier_rows(void) {
	memset(&st, 0, sizeof st);
	NSEvent *sd = key(NSEventTypeFlagsChanged, @"", 56, NO, LEFT_SHIFT);
	CHECK("modifier: left shift down, x and y 0, no repeat", conv(sd, 0, 0) == 1 && out[0].type == 6 && out[0].code == 56 && out[0].mods == 1 && out[0].x == 0 && out[0].y == 0 && out[0].flags == 0);
	CHECK("modifier: the same again is no event", conv(sd, 0, 0) == 0);
	CHECK("modifier: left shift up", conv(key(NSEventTypeFlagsChanged, @"", 56, NO, 0), 0, 0) == 1 && out[0].type == 7 && out[0].code == 56 && out[0].mods == 0);
	CHECK("modifier: right command down", conv(key(NSEventTypeFlagsChanged, @"", 54, NO, RIGHT_CMD), 0, 0) == 1 && out[0].type == 6 && out[0].code == 54 && out[0].mods == 8);
	CHECK("modifier: left command down while right is held", conv(key(NSEventTypeFlagsChanged, @"", 55, NO, BOTH_CMD), 0, 0) == 1 && out[0].type == 6 && out[0].code == 55);
	CHECK("modifier: left command up, right still held (the level stays)", conv(key(NSEventTypeFlagsChanged, @"", 55, NO, RIGHT_CMD), 0, 0) == 1 && out[0].type == 7 && out[0].code == 55 && out[0].mods == 8);
	CHECK("modifier: right command up", conv(key(NSEventTypeFlagsChanged, @"", 54, NO, 0), 0, 0) == 1 && out[0].type == 7 && out[0].code == 54 && out[0].mods == 0);
	CHECK("modifier: without device bits the class flag toggles", conv(key(NSEventTypeFlagsChanged, @"", 58, NO, NSEventModifierFlagOption), 0, 0) == 1 && out[0].type == 6 && conv(key(NSEventTypeFlagsChanged, @"", 58, NO, 0), 0, 0) == 1 && out[0].type == 7);
	CHECK("modifier: control and function keys", conv(key(NSEventTypeFlagsChanged, @"", 59, NO, 0x40001u), 0, 0) == 1 && out[0].code == 59 && out[0].mods == 2 && conv(key(NSEventTypeFlagsChanged, @"", 63, NO, NSEventModifierFlagFunction), 0, 0) == 1 && out[0].code == 63 && out[0].mods == 0);
	CHECK("modifier: Caps Lock is a state: on is a down", conv(key(NSEventTypeFlagsChanged, @"", 57, NO, CAPS), 0, 0) == 1 && out[0].type == 6 && out[0].code == 57 && out[0].mods == 16);
	CHECK("modifier: Caps Lock off is an up", conv(key(NSEventTypeFlagsChanged, @"", 57, NO, 0), 0, 0) == 1 && out[0].type == 7 && out[0].code == 57 && out[0].mods == 0);
	CHECK("modifier: an unknown key code gives nothing", conv(key(NSEventTypeFlagsChanged, @"", 99, NO, 0x20102u), 0, 0) == 0);
}

static void focus_rows(void) {
	memset(&st, 0, sizeof st);
	conv(key(NSEventTypeFlagsChanged, @"", 55, NO, LEFT_CMD), 0, 0);
	conv(key(NSEventTypeKeyDown, @"q", 12, NO, LEFT_CMD), 0, 0);
	conv(mouse(NSEventTypeLeftMouseDown, 40, 150, LEFT_CMD), 40, 150);
	conv(key(NSEventTypeFlagsChanged, @"", 57, NO, LEFT_CMD | CAPS), 0, 0);
	conv(mouse(NSEventTypeMouseMoved, 40, 150, LEFT_CMD), 40, 150);
	dh_event o[DHI_OUT_MAX]; int n = dhi_focus_lost(&st, 7, o);
	CHECK("focus lost: the letter, the button and Command are released, then FOCUS 0", n == 4 && o[0].type == 7 && o[0].code == 12 && o[0].mods == 24 && o[1].type == 3 && o[1].code == 0 && o[1].x == 40 && o[1].y == 42 && o[2].type == 7 && o[2].code == 55 && o[2].mods == 16 && o[3].type == 9 && o[3].code == 0);
	CHECK("focus lost: the events carry the time", o[0].time_lo == 7 && o[3].time_lo == 7);
	CHECK("focus lost: nothing is held afterwards but Caps Lock", !dhi_key_held(&st, 12) && !dhi_key_held(&st, 55) && st.buttons == 0 && dhi_key_held(&st, 57));
	n = dhi_focus_lost(&st, 8, o);
	CHECK("focus lost again: only FOCUS 0", n == 1 && o[0].type == 9);
	n = dhi_focus_gained(&st, LEFT_SHIFT | CAPS, 9, o);
	CHECK("focus gained with Shift down: FOCUS 1, then the KEY_DOWN of Shift, Caps Lock is already known", n == 2 && o[0].type == 9 && o[0].code == 1 && o[1].type == 6 && o[1].code == 56 && o[1].mods == 17);
	n = dhi_focus_gained(&st, 0x100010u | 0x10000u, 9, o);
	CHECK("focus gained: a device bit picks the right key, and Shift released while away is released", n == 3 && o[1].type == 7 && o[1].code == 56 && o[2].type == 6 && o[2].code == 54);
	n = dhi_focus_gained(&st, NSEventModifierFlagCommand, 9, o); // right command held, caps is off now
	CHECK("focus gained: without device bits the left key, and a Caps Lock that went off is released", n >= 3 && o[n - 1].type == 7 && o[n - 1].code == 57);
	memset(&st, 0, sizeof st); n = dhi_focus_gained(&st, 0, 1, o);
	CHECK("focus gained with nothing down: FOCUS 1 only", n == 1 && o[0].code == 1);
	memset(&st, 0, sizeof st); n = dhi_focus_gained(&st, CAPS, 1, o);
	CHECK("focus gained with Caps Lock on: its state is sent", n == 2 && o[1].type == 6 && o[1].code == 57);
}

static void misc_rows(void) {
	dh_event o; dhi_close(5, &o);
	CHECK("close request is type 11", o.type == 11 && o.code == 0 && o.time_lo == 5);
	CHECK("resize 1x", dhi_resize(CGSizeMake(256, 192), 1.0, 512, 384, 3, &o) == 1 && o.type == 12 && o.x == 256 && o.y == 192 && o.code == 100 && o.time_lo == 3);
	CHECK("resize 1.5x", dhi_resize(CGSizeMake(240, 180), 1.5, 512, 384, 0, &o) == 1 && o.x == 240 && o.y == 180 && o.code == 150);
	CHECK("resize clamps to the maximum", dhi_resize(CGSizeMake(800, 600), 2.0, 320, 240, 0, &o) == 1 && o.x == 320 && o.y == 240 && o.code == 200);
	CHECK("resize clamps the scale to 50 and 400", dhi_resize(CGSizeMake(100, 80), 0.25, 320, 240, 0, &o) == 1 && o.code == 50 && dhi_resize(CGSizeMake(100, 80), 6.0, 320, 240, 0, &o) == 1 && o.code == 400);
	CHECK("resize refuses zero width, negative height, zero scale, zero maximum", !dhi_resize(CGSizeMake(0, 100), 1, 320, 240, 0, &o) && !dhi_resize(CGSizeMake(100, -5), 1, 320, 240, 0, &o) && !dhi_resize(CGSizeMake(100, 100), 0, 320, 240, 0, &o) && !dhi_resize(CGSizeMake(100, 100), 1, 0, 240, 0, &o));
	// position before and after a RESIZE, through the queue
	dhq *q = malloc(sizeof *q); dhq_init(q, 256, 192, 100, 1024, 768); dhi_state s2 = {0}; dh_event a[DHI_OUT_MAX];
	dhi_event(&s2, mouse(NSEventTypeMouseMoved, 200, 100, 0), NSMakePoint(200, 100), V, 100, 0, 0, a); dhq_push(q, &a[0]);
	dhq_resize(q, 100, 100, 100, 0);
	dhi_event(&s2, mouse(NSEventTypeMouseMoved, 200, 100, 0), NSMakePoint(200, 100), V, 100, 0, 0, a); dhq_push(q, &a[0]);
	CHECK("position is clamped to the size told at its place in the queue (before and after a RESIZE)", q->count == 3 && q->ev[q->head].x == 200 && q->ev[q->head].y == 92 && q->ev[(q->head + 2) % DHQ_MAX].x == 99 && q->ev[(q->head + 2) % DHQ_MAX].y == 92);
	free(q);
}

static NSEvent *omouse(CGEventType t, long btn, double x, double y) {
	CGEventRef c = CGEventCreateMouseEvent(NULL, t, CGPointMake(x, y), (CGMouseButton)2);
	CGEventSetIntegerValueField(c, kCGMouseEventButtonNumber, btn);
	NSEvent *e = [NSEvent eventWithCGEvent:c]; CFRelease(c); return e;
}
static NSEvent *pscroll(int unit, int32_t dy, int32_t dx, int phase) {
	CGEventRef c = CGEventCreateScrollWheelEvent(NULL, unit, 2, dy, dx);
	CGEventSetIntegerValueField(c, kCGScrollWheelEventScrollPhase, phase);
	NSEvent *e = [NSEvent eventWithCGEvent:c]; CFRelease(c); return e;
}
static int held_only_caps(const dhi_state *s) {
	for (uint32_t c = 0; c < 128; c++) if (dhi_key_held(s, c) && c != 57) return 0;
	return s->buttons == 0;
}

static void held_rows(void) {
	dh_event o[DHI_OUT_MAX]; int n;
	memset(&st, 0, sizeof st);
	CHECK("held: a left up without a down is dropped", conv(mouse(NSEventTypeLeftMouseUp, 5, 5, 0), 5, 5) == 0);
	CHECK("held: a drag without a down is dropped", conv(mouse(NSEventTypeLeftMouseDragged, 5, 5, 0), 5, 5) == 0);
	conv(mouse(NSEventTypeLeftMouseDown, 5, 5, 0), 5, 5);
	CHECK("held: a drag of another button than the held one is dropped", conv(mouse(NSEventTypeRightMouseDragged, 5, 5, 0), 5, 5) == 0 && conv(mouse(NSEventTypeLeftMouseDragged, 5, 5, 0), 5, 5) == 1);
	conv(mouse(NSEventTypeLeftMouseUp, 5, 5, 0), 5, 5);
	CHECK("held: after the up, a second up and a drag are dropped", conv(mouse(NSEventTypeLeftMouseUp, 5, 5, 0), 5, 5) == 0 && conv(mouse(NSEventTypeLeftMouseDragged, 5, 5, 0), 5, 5) == 0);
	n = dhi_focus_lost(&st, 0, o);
	CHECK("held: a button that was released is not released again at focus loss", n == 1 && o[0].type == 9);
	memset(&st, 0, sizeof st);
	n = conv(omouse(kCGEventOtherMouseDown, 2, 5, 5), 5, 5);
	CHECK("button 2: down, code 2", n == 1 && out[0].type == 2 && out[0].code == 2);
	CHECK("button 2: drag, code 2", conv(omouse(kCGEventOtherMouseDragged, 2, 5, 5), 5, 5) == 1 && out[0].type == 4 && out[0].code == 2);
	conv(mouse(NSEventTypeRightMouseDown, 5, 5, 0), 5, 5);
	n = dhi_focus_lost(&st, 0, o);
	CHECK("focus lost: buttons above 0 are released too, in order, then FOCUS 0", n == 3 && o[0].type == 3 && o[0].code == 1 && o[1].type == 3 && o[1].code == 2 && o[2].type == 9);
	CHECK("button 2: up", (conv(omouse(kCGEventOtherMouseDown, 2, 5, 5), 5, 5), conv(omouse(kCGEventOtherMouseUp, 2, 5, 5), 5, 5) == 1) && out[0].type == 3 && out[0].code == 2 && st.buttons == 0);
	CHECK("button 40 is not input", conv(omouse(kCGEventOtherMouseDown, 40, 5, 5), 5, 5) == 0 && st.buttons == 0);
	memset(&st, 0, sizeof st);
	conv(mouse(NSEventTypeLeftMouseDown, 40, 150, 0), 40, 150); conv(mouse(NSEventTypeLeftMouseDragged, 60, 100, 0), 60, 100);
	n = dhi_focus_lost(&st, 0, o);
	CHECK("focus lost: the release is at the last pointer position, inside", n == 2 && o[0].x == 60 && o[0].y == 92 && o[0].flags == 2);
	memset(&st, 0, sizeof st);
	conv(mouse(NSEventTypeLeftMouseDown, 40, 150, 0), 40, 150); conv(mouse(NSEventTypeLeftMouseDragged, 400, 100, 0), 400, 100);
	n = dhi_focus_lost(&st, 0, o);
	CHECK("focus lost: the release is not inside when the pointer was not", n == 2 && o[0].flags == 0 && o[0].x == 400);
	memset(&st, 0, sizeof st);
	conv(mouse(NSEventTypeLeftMouseDown, 40, 150, 0), 40, 150);
	n = dhi_event(&st, mouse(NSEventTypeLeftMouseUp, 40, 150, 0), NSMakePoint(40, 150), CGSizeMake(0, 0), 100, 0, 0, out);
	CHECK("held: an up with an unusable view still releases, where the pointer was", n == 1 && out[0].type == 3 && out[0].x == 40 && out[0].y == 42 && st.buttons == 0);
	CHECK("held: a down with an unusable view is not held", dhi_event(&st, mouse(NSEventTypeLeftMouseDown, 4, 4, 0), NSMakePoint(4, 4), CGSizeMake(0, 0), 100, 0, 0, out) == 0 && st.buttons == 0);
	// keys
	memset(&st, 0, sizeof st);
	CHECK("held: a key up without a down is dropped", conv(key(NSEventTypeKeyUp, @"a", 0, NO, 0), 0, 0) == 0);
	conv(key(NSEventTypeKeyDown, @"a", 0, NO, 0), 0, 0); conv(key(NSEventTypeKeyUp, @"a", 0, NO, 0), 0, 0);
	CHECK("held: a second key up is dropped and a released key is not released again", conv(key(NSEventTypeKeyUp, @"a", 0, NO, 0), 0, 0) == 0 && dhi_focus_lost(&st, 0, o) == 1);
	memset(&st, 0, sizeof st);
	n = conv(key(NSEventTypeKeyDown, @"a", 0, YES, 0), 0, 0);
	CHECK("held: a repeat of a key the guest does not have is a first press", n == 1 && out[0].flags == 0 && dhi_key_held(&st, 0));
	n = conv(key(NSEventTypeKeyDown, @"a", 0, YES, 0), 0, 0);
	CHECK("held: a repeat of a held key keeps REPEAT", n == 1 && out[0].flags == 1);
	CHECK("held: a key code from 128 is not input", conv(key(NSEventTypeKeyDown, @"a", 200, NO, 0), 0, 0) == 0 && conv(key(NSEventTypeKeyUp, @"a", 200, NO, 0), 0, 0) == 0);
	// input method: consumed
	memset(&st, 0, sizeof st);
	CHECK("im: a consumed key-down is not sent", dhi_event(&st, key(NSEventTypeKeyDown, @"a", 0, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_USED, out) == 0 && !dhi_key_held(&st, 0));
	CHECK("im: and its key-up is not sent either, also after the composition ended", conv(key(NSEventTypeKeyUp, @"a", 0, NO, 0), 0, 0) == 0);
	conv(key(NSEventTypeKeyDown, @"a", 0, NO, 0), 0, 0);
	CHECK("im: a repeat that is consumed is not sent", dhi_event(&st, key(NSEventTypeKeyDown, @"a", 0, YES, 0), NSZeroPoint, V, 100, 0, DHI_KEY_USED, out) == 0);
	CHECK("im: a key whose down was sent still gets its up, also while an input method is active", dhi_event(&st, key(NSEventTypeKeyUp, @"a", 0, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_USED, out) == 1 && out[0].type == 7);
	CHECK("im: modifier keys are reported during a composition", dhi_event(&st, key(NSEventTypeFlagsChanged, @"", 56, NO, LEFT_SHIFT), NSZeroPoint, V, 100, 0, DHI_KEY_USED, out) == 1 && out[0].type == 6 && out[0].code == 56);
	n = dhi_text_insert(@"\u00e9\U0001F600", 0, NSEventModifierFlagShift, 9, NULL, o);
	CHECK("im: dhi_text_insert gives one TEXT per scalar, with the mods and the time", n == 2 && o[0].type == 8 && o[0].code == 0xe9 && o[1].code == 0x1F600 && o[0].mods == 1 && o[0].time_lo == 9 && o[0].flags == 0 && o[0].x == 0);
	CHECK("im: dhi_text_insert carries the repeat flag", dhi_text_insert(@"a", 1, 0, 0, NULL, o) == 1 && o[0].flags == 1);
	int trunc = 0; unichar big[300]; for (int i = 0; i < 300; i++) big[i] = 'a';
	CHECK("im: dhi_text_insert is cut at 200 scalars", dhi_text_insert([NSString stringWithCharacters:big length:300], 0, 0, 0, &trunc, o) == 200 && trunc);
	CHECK("text: a key-down of 201 characters gives the key and 200 TEXT events", conv(key(NSEventTypeKeyDown, [NSString stringWithCharacters:big length:201], 0, NO, 0), 0, 0) == 201);
	// contract rows of v2
	conv(key2(NSEventTypeKeyDown, @"\0", @" ", 49, NO, NSEventModifierFlagControl), 0, 0);
	CHECK("key: Control and Space gives x 0 and y 32", out[0].x == 0 && out[0].y == 32 && out[0].mods == 2);
	conv(key2(NSEventTypeKeyDown, @"\0", @"@", 19, NO, NSEventModifierFlagControl), 0, 0);
	CHECK("key: Control and @ gives x 0 and y 64", out[0].x == 0 && out[0].y == 64);
	conv(key(NSEventTypeKeyDown, @"\uF739", 71, NO, 0), 0, 0); int ok = out[0].x == 0 && out[0].y == 0;
	conv(key(NSEventTypeKeyDown, @"\x1b", 71, NO, 0), 0, 0); ok &= out[0].x == 0 && out[0].y == 0;
	CHECK("key: keypad Clear (71) gives 0 and 0", ok);
	conv(key2(NSEventTypeKeyDown, @"\x19", @"\x19", 48, NO, NSEventModifierFlagShift), 0, 0);
	CHECK("key: Shift and Tab gives 25 and 25", out[0].x == 25 && out[0].y == 25 && out[0].mods == 1);
	CHECK("text: with Option the text is sent", conv(key(NSEventTypeKeyDown, @"ab", 0, NO, NSEventModifierFlagOption), 0, 0) == 3 && out[1].mods == 4);
	// fn, right keys
	memset(&st, 0, sizeof st);
	n = dhi_focus_gained(&st, NSEventModifierFlagFunction, 1, o);
	CHECK("focus gained with fn down: FOCUS 1, then KEY_DOWN 63", n == 2 && o[1].type == 6 && o[1].code == 63 && o[1].mods == 0);
	n = dhi_focus_lost(&st, 0, o);
	CHECK("focus lost releases fn", n == 2 && o[0].type == 7 && o[0].code == 63 && o[1].type == 9);
	n = dhi_focus_gained(&st, NSEventModifierFlagShift, 1, o);
	CHECK("focus gained: FOCUS 1 carries the mods", o[0].type == 9 && o[0].code == 1 && o[0].mods == 1);
	static const struct { uint16_t code; uint32_t flags, mods; } rk[] = {
		{ 56, 0x20002, 1 }, { 60, 0x20004, 1 }, { 59, 0x40001, 2 }, { 62, 0x42000, 2 }, { 58, 0x80020, 4 }, { 61, 0x80040, 4 }, { 55, 0x100008, 8 }, { 54, 0x100010, 8 } };
	ok = 1; for (unsigned i = 0; i < 8; i++) {
		memset(&st, 0, sizeof st);
		int a = conv(key(NSEventTypeFlagsChanged, @"", rk[i].code, NO, rk[i].flags), 0, 0); ok &= a == 1 && out[0].type == 6 && out[0].code == rk[i].code && out[0].mods == rk[i].mods;
		uint16_t other = rk[i ^ 1].code; uint32_t both = rk[i].flags | rk[i ^ 1].flags;
		a = conv(key(NSEventTypeFlagsChanged, @"", other, NO, both), 0, 0); ok &= a == 1 && out[0].type == 6 && out[0].code == other;
		a = conv(key(NSEventTypeFlagsChanged, @"", other, NO, rk[i].flags), 0, 0); ok &= a == 1 && out[0].type == 7 && out[0].code == other && out[0].mods == rk[i].mods;
	}
	CHECK("modifier: each of the 8 left and right keys, down, the other of its class down, the other up", ok);
	// gesture start and separate axes
	memset(&st, 0, sizeof st); conv(pscroll(kCGScrollEventUnitPixel, -7, 0, 0), 5, 5);
	CHECK("scroll: a gesture start drops the remainder (0.7 then 0.4 gives a line only after a start)", conv(pscroll(kCGScrollEventUnitPixel, -4, 0, 1), 5, 5) == 0);
	memset(&st, 0, sizeof st); conv(pscroll(kCGScrollEventUnitPixel, -7, 0, 0), 5, 5);
	CHECK("scroll: without a start the remainder stays (0.7 and 0.4 make a line)", conv(pscroll(kCGScrollEventUnitPixel, -4, 0, 0), 5, 5) == 1);
	memset(&st, 0, sizeof st); conv(pscroll(kCGScrollEventUnitPixel, -7, 0, 0), 5, 5);
	CHECK("scroll: a gesture that may begin drops it too", conv(pscroll(kCGScrollEventUnitPixel, -4, 0, 128), 5, 5) == 0);
	memset(&st, 0, sizeof st);
	CHECK("scroll: dx and dy keep their own remainders (0.6 across, then 0.6 down, is nothing)", conv(pscroll(kCGScrollEventUnitPixel, 0, 6, 0), 5, 5) == 0 && conv(pscroll(kCGScrollEventUnitPixel, 6, 0, 0), 5, 5) == 0);
	// rounding
	dhi_event(&st, mouse(NSEventTypeMouseMoved, 2.6, 100.4, 0), NSMakePoint(2.6, 100.4), V, 100, 0, 0, out);
	CHECK("mouse: pixels round down (2.6 across is 2, 91.6 down is 91)", out[0].x == 2 && out[0].y == 91);
	dhi_event(&st, mouse(NSEventTypeMouseMoved, 1.5, 100, 0), NSMakePoint(1.5, 100), V, 150, 0, 0, out);
	CHECK("mouse: the scale of the window is used at 150 per cent (1.5 is 2, 92 is 138)", out[0].x == 2 && out[0].y == 138);
}

// A random run against a model of what the guest believes: no UP or DRAG without its DOWN, no REPEAT on a first press, and after focus
// loss nothing held but Caps Lock.
static uint32_t rnd_state;
static uint32_t rnd(uint32_t n) { rnd_state = rnd_state * 1664525u + 1013904223u; return (rnd_state >> 8) % n; }
static void random_run(void) {
	int ok = 1, steps = 0; char why[64] = "";
	for (uint32_t seed = 1; seed <= 8 && ok; seed++) {
		rnd_state = seed * 7919u; memset(&st, 0, sizeof st);
		uint8_t kh[128] = {0}; uint32_t bh = 0; NSEventModifierFlags fl = 0;
		for (int i = 0; i < 4000 && ok; i++, steps++) {
			dh_event o[DHI_OUT_MAX]; int n = 0, lost = 0; double x = (double)rnd(300) - 20, y = (double)rnd(230) - 20;
			static const uint16_t codes[] = { 0, 1, 12, 36, 48, 49, 51, 76, 126, 122, 71, 200 };
			uint32_t kcode = codes[rnd(12)], mb = rnd(4); if (mb == 3) mb = 5;
			switch (rnd(16)) {
			case 0: case 1: n = dhi_event(&st, mb < 2 ? mouse(mb ? NSEventTypeRightMouseDown : NSEventTypeLeftMouseDown, x, y, fl) : omouse(kCGEventOtherMouseDown, mb, x, y), NSMakePoint(x, y), V, 100, 5, 0, o); break;
			case 2: case 3: n = dhi_event(&st, mb < 2 ? mouse(mb ? NSEventTypeRightMouseUp : NSEventTypeLeftMouseUp, x, y, fl) : omouse(kCGEventOtherMouseUp, mb, x, y), NSMakePoint(x, y), rnd(8) ? V : CGSizeMake(0, 0), 100, 5, 0, o); break;
			case 4: case 5: n = dhi_event(&st, mb < 2 ? mouse(mb ? NSEventTypeRightMouseDragged : NSEventTypeLeftMouseDragged, x, y, fl) : omouse(kCGEventOtherMouseDragged, mb, x, y), NSMakePoint(x, y), V, 100, 5, 0, o); break;
			case 6: n = dhi_event(&st, key(NSEventTypeKeyDown, @"a", kcode, rnd(2), fl), NSZeroPoint, V, 100, 5, (int)rnd(3), o); break;
			case 7: case 8: n = dhi_event(&st, key(NSEventTypeKeyUp, @"a", kcode, NO, fl), NSZeroPoint, V, 100, 5, 0, o); break;
			case 9: { static const uint16_t mk[] = { 54, 55, 56, 57, 58, 59, 60, 61, 62, 63 }; static const uint32_t fv[] = { 0x100010, 0x100008, 0x20002, 0x10000, 0x80020, 0x40001, 0x20004, 0x80040, 0x42000, 0x800000 };
				uint32_t a = rnd(10), b = rnd(10); fl = fv[a] | (rnd(2) ? fv[b] : 0); n = dhi_event(&st, key(NSEventTypeFlagsChanged, @"", mk[a], NO, fl), NSZeroPoint, V, 100, 5, (int)rnd(2), o); break; }
			case 10: n = dhi_focus_lost(&st, 5, o); lost = 1; break;
			case 11: n = dhi_focus_gained(&st, fl & 0xffff0000u, 5, o); break;
			case 12: n = dhi_event(&st, pscroll(rnd(2) ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine, (int)rnd(21) - 10, (int)rnd(21) - 10, (int)rnd(2)), NSMakePoint(x, y), V, 100, 5, 0, o); break;
			default: n = dhi_event(&st, mouse(NSEventTypeMouseMoved, x, y, fl), NSMakePoint(x, y), V, 100, 5, 0, o); break;
			}
			for (int j = 0; j < n && ok; j++) {
				const dh_event *e = &o[j];
				if (e->type == DH_EV_KEY_DOWN) { if ((e->flags & DH_EVF_REPEAT) && !kh[e->code & 127]) { ok = 0; snprintf(why, sizeof why, "repeat of a key not down"); } kh[e->code & 127] = 1; }
				else if (e->type == DH_EV_KEY_UP) { if (!kh[e->code & 127]) { ok = 0; snprintf(why, sizeof why, "key up without down"); } kh[e->code & 127] = 0; }
				else if (e->type == DH_EV_MOUSE_DOWN) bh |= 1u << e->code;
				else if (e->type == DH_EV_MOUSE_UP) { if (!(bh >> e->code & 1)) { ok = 0; snprintf(why, sizeof why, "button up without down"); } bh &= ~(1u << e->code); }
				else if (e->type == DH_EV_MOUSE_DRAG && !(bh >> e->code & 1)) { ok = 0; snprintf(why, sizeof why, "drag without down"); }
			}
			if (lost) { for (int c = 0; c < 128; c++) if (kh[c] && c != 57) { ok = 0; snprintf(why, sizeof why, "key held after focus loss"); } if (bh) { ok = 0; snprintf(why, sizeof why, "button held after focus loss"); } if (!held_only_caps(&st)) ok = 0; }
			for (int c = 0; c < 128; c++) if (kh[c] != (uint8_t)dhi_key_held(&st, c)) { ok = 0; snprintf(why, sizeof why, "state and guest differ"); }
			if (bh != st.buttons) { ok = 0; snprintf(why, sizeof why, "buttons and guest differ"); }
		}
	}
	if (!ok) fprintf(stderr, "random: %s after %d steps\n", why, steps);
	CHECK("random: 32000 steps: no UP or DRAG without its DOWN, no REPEAT on a first press, the state is what the guest has, nothing held after focus loss but Caps Lock", ok);
}

@interface ImView : NSView <NSTextInputClient>
@property (nonatomic) NSMutableString *log; @property (nonatomic) NSMutableString *marked; @property (nonatomic) NSEvent *key; @property dhi_im im; @property (nonatomic) NSMutableArray *texts; @property BOOL script;
@end
@implementation ImView
- (instancetype)init { self = [super initWithFrame:NSMakeRect(0, 0, 10, 10)]; _marked = [NSMutableString string]; _log = [NSMutableString string]; _texts = [NSMutableArray array]; return self; }
- (void)insertText:(id)s replacementRange:(NSRange)r { (void)r; [_log appendString:@"I"]; NSString *t = [s isKindOfClass:[NSAttributedString class]] ? [s string] : s; dhi_im im = _im; dhi_im_insert(&im, t, _key); _im = im; [_texts addObject:[NSString stringWithString:t]]; [_marked setString:@""]; }
- (void)doCommandBySelector:(SEL)sel { (void)sel; [_log appendString:@"C"]; dhi_im im = _im; dhi_im_command(&im); _im = im; }
- (void)setMarkedText:(id)s selectedRange:(NSRange)sr replacementRange:(NSRange)rr { (void)sr; (void)rr; [_marked setString:[s isKindOfClass:[NSAttributedString class]] ? [s string] : s]; [_log appendString:_marked.length ? @"M" : @"E"]; }
// Apple: the marked text stays as if it had been inserted normally (NSTextView keeps it); so it is text, once.
- (void)unmarkText { [_log appendString:@"U"]; if (_marked.length) { NSString *t = [NSString stringWithString:_marked]; dhi_im im = _im; dhi_im_insert(&im, t, _key); _im = im; [_texts addObject:t]; } [_marked setString:@""]; }
- (NSRange)selectedRange { return NSMakeRange(0, 0); }
- (NSRange)markedRange { return _marked.length ? NSMakeRange(0, _marked.length) : NSMakeRange(NSNotFound, 0); }
- (BOOL)hasMarkedText { return _marked.length > 0; }
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)r actualRange:(NSRangePointer)a { (void)r; (void)a; return nil; }
- (NSArray *)validAttributesForMarkedText { return @[]; }
- (NSRect)firstRectForCharacterRange:(NSRange)r actualRange:(NSRangePointer)a { (void)r; (void)a; return NSZeroRect; }
- (NSUInteger)characterIndexForPoint:(NSPoint)p { (void)p; return 0; }
@end

// One key-down through the flow the header describes. act: what a made-up input method does during the key (NULL: the real
// NSTextInputContext handles the event). Returns the events sent, in o.
typedef void (^Act)(ImView *v, NSEvent *e);
static int g_layout = 1;
static int flow(ImView *v, NSTextInputContext *c, NSEvent *e, Act act, dh_event *o, int *mode) {
	v.key = e; [v.texts removeAllObjects]; v.im = (dhi_im){0};
	int mb = [v hasMarkedText];
	if (act) act(v, e); else (void)[c handleEvent:e];
	dhi_im im = v.im;
	*mode = dhi_key_mode(mb, [v hasMarkedText], &im, g_layout);
	int n = 0;
	if (*mode == DHI_KEY_TEXT_THEN_KEY) for (NSString *t in v.texts) n += dhi_text_insert(t, 0, e.modifierFlags, 0, NULL, o + n);
	n += dhi_event(&st, e, NSZeroPoint, V, 100, 0, *mode, o + n);
	if (*mode == DHI_KEY_TEXT_FOLLOWS || *mode == DHI_KEY_USED) for (NSString *t in v.texts) n += dhi_text_insert(t, 0, e.modifierFlags, 0, NULL, o + n);
	return n;
}
#define MARK(w, str) [w setMarkedText:str selectedRange:NSMakeRange(0, 1) replacementRange:NSMakeRange(NSNotFound, 0)]
#define CANCEL(w) [w setMarkedText:@"" selectedRange:NSMakeRange(0, 0) replacementRange:NSMakeRange(NSNotFound, 0)]
#define INSERT(w, str) [w insertText:str replacementRange:NSMakeRange(NSNotFound, 0)]
static void im_rows(void) {
	ImView *v = [ImView new]; NSTextInputContext *c = [[NSTextInputContext alloc] initWithClient:v]; [c activate];
	dh_event o[DHI_OUT_MAX]; int m, n; memset(&st, 0, sizeof st); g_layout = 1;
	n = flow(v, c, key(NSEventTypeKeyDown, @"a", 0, NO, 0), NULL, o, &m);
	CHECK("im (measured): plain a is PLAIN, one KEY_DOWN with x a", m == DHI_KEY_PLAIN && n == 1 && o[0].type == 6 && o[0].x == 'a');
	n = flow(v, c, key(NSEventTypeKeyDown, @"\r", 36, NO, 0), NULL, o, &m);
	CHECK("im (measured): Return without composition is PLAIN (a command was seen), x 13", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 13);
	n = flow(v, c, key(NSEventTypeKeyDown, @"\uF702", 123, NO, 0), NULL, o, &m);
	CHECK("im (measured): an arrow is PLAIN, x 0", m == DHI_KEY_PLAIN && n == 1 && o[0].code == 123 && o[0].x == 0);
	n = flow(v, c, key(NSEventTypeKeyDown, @"\x1b", 53, NO, 0), NULL, o, &m);
	CHECK("im (measured): Escape without composition is PLAIN", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 27);
	n = flow(v, c, key(NSEventTypeKeyDown, @"a", 0, NO, NSEventModifierFlagCommand), NULL, o, &m);
	CHECK("im (measured): Cmd A is PLAIN", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 'a' && o[0].mods == 8);
	n = flow(v, c, key2(NSEventTypeKeyDown, @"", @"e", 14, NO, NSEventModifierFlagOption), NULL, o, &m);
	CHECK("im (measured): Option E as a synthetic event, nothing inserted, is PLAIN with x 0 and no TEXT", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 0 && o[0].y == 'e');
	n = flow(v, c, key2(NSEventTypeKeyDown, @"\u00e9", @"e", 14, NO, 0), NULL, o, &m);
	CHECK("im (measured): a synthetic event that already carries e-acute is PLAIN, x 233", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 0xe9);
	CHECK("im (measured): the input source of this process is read as a keyboard layout or not, as the system says", dhi_input_source_is_layout() == (int)[c.selectedKeyboardInputSource hasPrefix:@"com.apple.keylayout."]);
	// a keyboard layout with dead keys: reasoning rows
	n = flow(v, c, key2(NSEventTypeKeyDown, @"e", @"e", 14, NO, NSEventModifierFlagOption), ^(ImView *w, NSEvent *e) { (void)e; MARK(w, @"\u00b4"); }, o, &m);
	CHECK("dead (reasoning): Option E that makes marked text is DEAD: KEY_DOWN with x 0 (whatever the event holds) and y e, no TEXT", m == DHI_KEY_DEAD && n == 1 && o[0].type == 6 && o[0].x == 0 && o[0].y == 'e');
	n = flow(v, c, key2(NSEventTypeKeyDown, @"e", @"e", 14, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u00e9"); }, o, &m);
	CHECK("dead (reasoning): E that completes it is TEXT_FOLLOWS: KEY_DOWN x 0 y e, then TEXT e-acute once", m == DHI_KEY_TEXT_FOLLOWS && n == 2 && o[0].type == 6 && o[0].x == 0 && o[0].y == 'e' && o[1].type == 8 && o[1].code == 0xe9);
	MARK(v, @"\u00b4");
	n = flow(v, c, key(NSEventTypeKeyDown, @" ", 49, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u00b4 "); }, o, &m);
	CHECK("dead (reasoning): Space that completes it is TEXT_FOLLOWS, two TEXT", m == DHI_KEY_TEXT_FOLLOWS && n == 3 && o[0].x == 0 && o[1].code == 0xb4 && o[2].code == ' ');
	MARK(v, @"\u00b4");
	n = flow(v, c, key2(NSEventTypeKeyDown, @"x", @"x", 7, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u00b4x"); }, o, &m);
	CHECK("dead (reasoning): Option E then X is TEXT_FOLLOWS with two TEXT events", m == DHI_KEY_TEXT_FOLLOWS && n == 3 && o[0].x == 0 && o[1].code == 0xb4 && o[2].code == 'x');
	MARK(v, @"\u00b4");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\r", 36, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u00b4"); dhi_im im = w.im; dhi_im_command(&im); w.im = im; }, o, &m);
	CHECK("dead (reasoning): Return after a dead key is TEXT_THEN_KEY: the accent first, then Return itself, x 13", m == DHI_KEY_TEXT_THEN_KEY && n == 2 && o[0].type == 8 && o[0].code == 0xb4 && o[1].type == 6 && o[1].x == 13 && o[1].code == 36);
	MARK(v, @"\u00b4");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\x1b", 53, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; CANCEL(w); dhi_im im = w.im; dhi_im_command(&im); w.im = im; }, o, &m);
	CHECK("dead (reasoning): Escape after a dead key sends Escape itself", m == DHI_KEY_PLAIN && n == 1 && o[0].type == 6 && o[0].x == 27);
	MARK(v, @"\u00b4");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\x7f", 51, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; CANCEL(w); }, o, &m);
	CHECK("dead (reasoning): Backspace after a dead key, nothing inserted, sends Backspace itself", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 127);
	MARK(v, @"\u00b4");
	n = flow(v, c, key2(NSEventTypeKeyDown, @"`", @"`", 50, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; MARK(w, @"`"); }, o, &m);
	CHECK("dead (reasoning): a second dead key with nothing inserted is DEAD", m == DHI_KEY_DEAD && n == 1 && o[0].x == 0);
	[v unmarkText];
	n = flow(v, c, key2(NSEventTypeKeyDown, @"e", @"e", 14, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u00e9"); }, o, &m);
	CHECK("dead (reasoning): a dead key completed without marked text: an insert other than the key's own is TEXT_FOLLOWS", m == DHI_KEY_TEXT_FOLLOWS && n == 2 && o[0].x == 0 && o[1].code == 0xe9);
	n = flow(v, c, key2(NSEventTypeKeyDown, @"ab", @"a", 0, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"ab"); }, o, &m);
	CHECK("dead (reasoning): several characters inserted by a key are sent once: the KEY_DOWN with x 0 and two TEXT", m == DHI_KEY_TEXT_FOLLOWS && n == 3 && o[0].x == 0 && o[1].code == 'a' && o[2].code == 'b');
	// an input method: reasoning rows
	g_layout = 0;
	n = flow(v, c, key2(NSEventTypeKeyDown, @"k", @"k", 40, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; MARK(w, @"k"); }, o, &m);
	CHECK("input method (reasoning): a letter of a composition is USED, nothing sent", m == DHI_KEY_USED && n == 0 && !dhi_key_held(&st, 40));
	n = flow(v, c, key(NSEventTypeKeyDown, @"1", 18, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u62fc"); }, o, &m);
	CHECK("input method (reasoning): a digit that picks a candidate is USED, only its TEXT goes out", m == DHI_KEY_USED && n == 1 && o[0].type == 8 && o[0].code == 0x62fc);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\r", 36, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u6f22"); }, o, &m);
	CHECK("input method (reasoning): Return that commits is USED and only the TEXT goes out", m == DHI_KEY_USED && n == 1 && o[0].type == 8 && o[0].code == 0x6f22);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @" ", 49, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u65e5"); }, o, &m);
	CHECK("input method (reasoning): Space that commits is USED, its TEXT goes out", m == DHI_KEY_USED && n == 1 && o[0].type == 8 && o[0].code == 0x65e5);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @",", 43, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\u65e5\u3001"); }, o, &m);
	CHECK("input method (reasoning): a punctuation key that ends a composition is USED, both scalars as TEXT", m == DHI_KEY_USED && n == 2 && o[0].type == 8);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\x1b", 53, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; CANCEL(w); }, o, &m);
	CHECK("input method (reasoning): Escape that cancels a composition and is not handed back is USED, nothing sent", m == DHI_KEY_USED && n == 0);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\x1b", 53, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; CANCEL(w); dhi_im im = w.im; dhi_im_command(&im); w.im = im; }, o, &m);
	CHECK("input method (reasoning): Escape handed back as a command is the key itself, x 27", m == DHI_KEY_PLAIN && n == 1 && o[0].type == 6 && o[0].x == 27);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\r", 36, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\ud55c"); dhi_im im = w.im; dhi_im_command(&im); w.im = im; }, o, &m);
	CHECK("input method (reasoning): Korean Return commits the syllable and is handed back: TEXT first, then KEY_DOWN x 13, held", m == DHI_KEY_TEXT_THEN_KEY && n == 2 && o[0].type == 8 && o[0].code == 0xd55c && o[1].type == 6 && o[1].x == 13 && o[1].y == 13 && dhi_key_held(&st, 36));
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\t", 48, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\ud55c\t"); dhi_im im = w.im; dhi_im_command(&im); w.im = im; }, o, &m);
	CHECK("input method (reasoning): Tab after a syllable: TEXT of the syllable and of the tab, then KEY_DOWN x 9", m == DHI_KEY_TEXT_THEN_KEY && n == 3 && o[0].code == 0xd55c && o[1].code == 9 && o[2].type == 6 && o[2].x == 9);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\r", 36, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; [w unmarkText]; }, o, &m);
	CHECK("input method (reasoning): unmarkText with marked text keeps it as text: USED, TEXT k once", m == DHI_KEY_USED && n == 1 && o[0].type == 8 && o[0].code == 'k' && !v.hasMarkedText);
	MARK(v, @"k");
	n = flow(v, c, key(NSEventTypeKeyDown, @"\x1b", 53, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; CANCEL(w); }, o, &m);
	CHECK("input method (reasoning): an empty setMarkedText is the cancel, no text", m == DHI_KEY_USED && n == 0);
	[v unmarkText];
	n = flow(v, c, key(NSEventTypeKeyDown, @"2", 19, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"2"); }, o, &m);
	CHECK("input method (reasoning): a plain digit with nothing composing is PLAIN", m == DHI_KEY_PLAIN && n == 1 && o[0].x == '2');
	n = flow(v, c, key(NSEventTypeKeyDown, @",", 43, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; INSERT(w, @"\uff0c"); }, o, &m);
	CHECK("input method (reasoning): full-width punctuation for a comma is USED, with its TEXT", m == DHI_KEY_USED && n == 1 && o[0].type == 8 && o[0].code == 0xff0c);
	n = flow(v, c, key(NSEventTypeKeyDown, @"\r", 36, NO, 0), ^(ImView *w, NSEvent *e) { (void)e; dhi_im im = w.im; dhi_im_command(&im); w.im = im; }, o, &m);
	CHECK("input method (reasoning): Return with nothing composing is PLAIN", m == DHI_KEY_PLAIN && n == 1 && o[0].x == 13);
	g_layout = 1;
	CHECK("im: the UP of a used key is not sent", conv(key(NSEventTypeKeyUp, @"k", 40, NO, 0), 0, 0) == 0);
	static const struct { int mb, ma; unsigned ins; int own, cmd, layout, want; const char *n; } t[] = {
		{ 0, 0, 1, 1, 0, 1, 0, "layout: plain typing" }, { 0, 0, 0, 0, 1, 1, 0, "layout: Return, arrows, Escape" }, { 0, 0, 0, 0, 0, 1, 0, "layout: Option E as an empty event" },
		{ 0, 1, 0, 0, 0, 1, 3, "layout: a dead key itself" }, { 1, 0, 1, 0, 0, 1, 2, "layout: a character after a dead key" }, { 1, 0, 3, 0, 0, 1, 2, "layout: several characters after a dead key" },
		{ 1, 0, 1, 0, 1, 1, 4, "layout: Return after a dead key" }, { 1, 0, 0, 0, 1, 1, 0, "layout: Escape after a dead key" }, { 1, 0, 0, 0, 0, 1, 0, "layout: Backspace after a dead key" },
		{ 1, 1, 0, 0, 0, 1, 3, "layout: a second dead key" }, { 1, 1, 1, 0, 0, 1, 2, "layout: a second dead key with the first one's text" },
		{ 0, 0, 1, 0, 0, 1, 2, "layout: a character other than the key's own" }, { 0, 1, 1, 0, 0, 1, 2, "layout: text and a new dead key at once" }, { 1, 0, 1, 1, 1, 1, 4, "layout: own text completing a dead key, with a command" }, { 0, 0, 2, 1, 1, 1, 4, "layout: two characters equal to the key's, with a command" }, { 0, 1, 1, 0, 0, 0, 1, "method: text with a new composition" }, { 0, 0, 3, 0, 0, 1, 2, "layout: several characters" }, { 0, 0, 2, 1, 0, 1, 2, "layout: two characters equal to the key's" },
		{ 0, 0, 2, 0, 1, 1, 4, "layout: a command with inserted text and no composition keeps the text" }, { 0, 0, 1, 1, 1, 1, 0, "layout: a command with the key's own text is plain" },
		{ 0, 1, 0, 0, 0, 0, 1, "method: composition starts" }, { 1, 1, 0, 0, 0, 0, 1, "method: composition goes on" }, { 1, 0, 1, 0, 0, 0, 1, "method: a candidate is picked" },
		{ 1, 0, 1, 0, 1, 0, 4, "method: a command with text keeps the text and the key" }, { 1, 0, 0, 0, 1, 0, 0, "method: a command without text is the key itself" }, { 1, 1, 1, 0, 1, 0, 4, "method: a command with text and new marked text" }, { 1, 1, 1, 0, 0, 0, 1, "method: text and new marked text (Korean)" },
		{ 0, 0, 1, 1, 0, 0, 0, "method: plain typing" }, { 0, 0, 0, 0, 1, 0, 0, "method: Return with nothing composing" }, { 0, 0, 1, 0, 0, 0, 1, "method: other text with nothing composing" } };
	for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
		char nm[120]; snprintf(nm, sizeof nm, "im table: %s", t[i].n);
		CHECK(nm, dhi_key_mode_of(t[i].mb, t[i].ma, t[i].ins, t[i].own, t[i].cmd, t[i].layout) == t[i].want);
	}
	dh_event x[DHI_OUT_MAX]; int tr = 1;
	CHECK("text insert: NUL, control characters, DEL and U+F700 are not text", dhi_text_insert(@"a\0\x01\x7f\uF700\uF7FFb", 0, 0, 0, &tr, x) == 2 && !tr && x[0].code == 'a' && x[1].code == 'b');
	CHECK("text insert: TAB, LF and CR are text, the other controls are not", dhi_text_insert(@"a\tb\nc\rd\x01\x1b", 0, 0, 0, NULL, x) == 7 && x[1].code == 9 && x[3].code == 10 && x[5].code == 13);
	{ dh_event z[4]; memset(&st, 0, sizeof st);
	  int zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\r", @"\r", 36, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Return, characters hold the accent and CR: one KEY_DOWN with x 13, not x 0 and not another TEXT", zn == 1 && z[0].type == 6 && z[0].x == 13 && z[0].y == 13 && z[0].code == 36);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\x1b", @"\x1b", 53, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Escape: one KEY_DOWN with x 27", zn == 1 && z[0].x == 27 && z[0].y == 27);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\uF702", @"\uF702", 123, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Left: one KEY_DOWN with x 0 and y 0", zn == 1 && z[0].x == 0 && z[0].y == 0 && z[0].code == 123);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\uF708", @"\x1b", 53, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then a function-key value as the last scalar: x 0", zn == 1 && z[0].x == 0 && z[0].y == 27);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, [NSString stringWithFormat:@"\u00b4%C", (unichar)0], @" ", 49, NO, NSEventModifierFlagControl), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Control Space, the last scalar is NUL: x 0", zn == 1 && z[0].x == 0 && z[0].y == 32);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4a", @"a", 123, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Left with a letter in the characters: x 0, a key without a character", zn == 1 && z[0].x == 0 && z[0].code == 123);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4", @"\x03", 76, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then keypad Enter with only the accent in the characters: x 3", zn == 1 && z[0].x == 3 && z[0].y == 3);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\x03", @"\x03", 76, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then keypad Enter: x 3", zn == 1 && z[0].x == 3 && z[0].y == 3);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4", @"e", 14, NO, NSEventModifierFlagOption), NSZeroPoint, V, 100, 0, DHI_KEY_DEAD, z);
	  CHECK("dead key itself: x 0 whatever the characters hold, y e", zn == 1 && z[0].x == 0 && z[0].y == 'e');
	  CHECK("held: a DEAD key is remembered, its UP goes out", dhi_key_held(&st, 14) && dhi_event(&st, key(NSEventTypeKeyUp, @"e", 14, NO, 0), NSZeroPoint, V, 100, 0, 0, z) == 1 && z[0].type == 7 && z[0].code == 14);
	  CHECK("held: a TEXT_THEN_KEY key is remembered, its UP goes out", dhi_key_held(&st, 123) && dhi_event(&st, key(NSEventTypeKeyUp, @"\uF702", 123, NO, 0), NSZeroPoint, V, 100, 0, 0, z) == 1 && z[0].type == 7 && z[0].code == 123);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00e9", @"e", 14, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_FOLLOWS, z);
	  CHECK("held: a TEXT_FOLLOWS key is remembered, its UP goes out", zn == 1 && dhi_event(&st, key(NSEventTypeKeyUp, @"e", 14, NO, 0), NSZeroPoint, V, 100, 0, 0, z) == 1 && z[0].type == 7);
	  zn = dhi_event(&st, key(NSEventTypeKeyDown, @"k", 40, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_USED, z);
	  CHECK("held: a USED key is not remembered, no UP", zn == 0 && !dhi_key_held(&st, 40) && dhi_event(&st, key(NSEventTypeKeyUp, @"k", 40, NO, 0), NSZeroPoint, V, 100, 0, 0, z) == 0); }
	{ dhi_im im = {0}; NSEvent *ka = key(NSEventTypeKeyDown, @"a", 0, NO, 0);
	  dhi_im_insert(&im, @"a", ka); dhi_im_insert(&im, @"b", ka);
	  CHECK("im insert: two inserts add up, and own is gone after the second", im.inserted == 2 && !im.own);
	  im = (dhi_im){0}; dhi_im_insert(&im, @"b", ka); dhi_im_insert(&im, @"a", ka);
	  CHECK("im insert: a later insert equal to the key is not own", im.inserted == 2 && !im.own);
	  im = (dhi_im){0}; dhi_im_insert(&im, @"a", ka);
	  CHECK("im insert: the first insert equal to the key is own", im.inserted == 1 && im.own); }
	CHECK("source type: a keyboard layout is a layout", dhi_type_is_layout(kTISTypeKeyboardLayout));
	CHECK("source type: an input mode is not", !dhi_type_is_layout(kTISTypeKeyboardInputMode));
	CHECK("source type: an input method is not", !dhi_type_is_layout(kTISTypeKeyboardInputMethodWithoutModes) && !dhi_type_is_layout(kTISTypeKeyboardInputMethodModeEnabled));
	CHECK("source type: unreadable is not", !dhi_type_is_layout(NULL));
	{ NSMutableString *m = [NSMutableString string]; for (int i = 0; i < 200; i++) [m appendString:@"a"];
	  tr = 1; int n200 = dhi_text_insert(m, 0, 0, 0, &tr, x);
	  CHECK("text insert: exactly 200 scalars are all sent and not truncated", n200 == 200 && !tr);
	  [m appendString:@"a"]; int n201 = dhi_text_insert(m, 0, 0, 0, &tr, x);
	  CHECK("text insert: 201 scalars are cut at 200 and say so", n201 == 200 && tr);
	  NSMutableString *big = [NSMutableString stringWithString:@"\u00b4"]; for (int i = 0; i < 300; i++) [big appendString:@"q"]; [big appendString:@"\r"];
	  dh_event z[4]; memset(&st, 0, sizeof st);
	  int zn = dhi_event(&st, key2(NSEventTypeKeyDown, big, @"\r", 36, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Return with a very long characters string: x is its last scalar, 13", zn == 1 && z[0].x == 13);
	  [big appendString:@"\U0001F600"];
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, big, @"\r", 36, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("last scalar: a surrogate pair at the end is one scalar", zn == 1 && z[0].x == 0x1F600); }
	{ dh_event z[4]; memset(&st, 0, sizeof st);
	  int zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\t", @"\x19", 48, NO, NSEventModifierFlagShift), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Shift Tab: x 25 and y 25", zn == 1 && z[0].x == 25 && z[0].y == 25);
	  zn = dhi_event(&st, key2(NSEventTypeKeyDown, @"\u00b4\t", @"\t", 48, NO, 0), NSZeroPoint, V, 100, 0, DHI_KEY_TEXT_THEN_KEY, z);
	  CHECK("dead key then Tab: x 9 and y 9", zn == 1 && z[0].x == 9 && z[0].y == 9); }
	CHECK("text insert: U+F8FF is text", dhi_text_insert(@"\uF8FF", 0, 0, 0, NULL, x) == 1 && x[0].code == 0xF8FF);
	CHECK("text: U+F8FF in several characters is TEXT", conv(key(NSEventTypeKeyDown, @"a\uF8FFb", 0, NO, 0), 0, 0) == 4 && out[2].code == 0xF8FF);
}

// Measured rows: real dead keys. Events made with CGEventCreateKeyboardEvent (not posted), turned into NSEvents and given to a real
// NSTextInputContext in this process make marked text; nothing is shown. One child process per sequence (the context stops calling
// back after a reset in one process). Child: "input_test --seq K..." where K is [o][c][s][u]<keycode> (o Option, c Command, s Shift,
// u a key-up); it prints, per key, "S <mode> <mb> <ma> <n> <type:x:y:code>..." or "LAYOUT <0|1> <source id>".
static NSEvent *cgkey(CGKeyCode k, int down, CGEventFlags f) {
	CGEventSourceRef s = CGEventSourceCreate(kCGEventSourceStatePrivate);
	CGEventRef c = CGEventCreateKeyboardEvent(s, k, down); CGEventSetFlags(c, f);
	NSEvent *e = [NSEvent eventWithCGEvent:c]; CFRelease(c); CFRelease(s); return e;
}
// Test hook: DHI_CHILD_FAULT = before | mid | after (abort there), silent (no output), extra (one more line): they prove that the parent
// counts every such child as a failure.
static void child_line(void) { fflush(stdout); }
static int seq_child(int ac, char **av) {
	const char *fault = getenv("DHI_CHILD_FAULT"); if (!fault) fault = "";
	if (!strcmp(fault, "before")) abort();
	if (!strcmp(fault, "silent")) return 0;
	@autoreleasepool {
		TISInputSourceRef src = TISCopyCurrentKeyboardInputSource();
		NSString *sid = src ? (__bridge NSString *)TISGetInputSourceProperty(src, kTISPropertyInputSourceID) : @"?";
		printf("LAYOUT %d %s\n", dhi_input_source_is_layout(), sid.UTF8String); child_line();
		[NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
		NSWindow *w = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 20, 20) styleMask:0 backing:NSBackingStoreBuffered defer:YES];
		ImView *v = [ImView new]; w.contentView = v; [w makeFirstResponder:v];
		NSTextInputContext *c = [v inputContext] ?: [[NSTextInputContext alloc] initWithClient:v]; [c activate];
		dh_event o[DHI_OUT_MAX]; memset(&st, 0, sizeof st);
		for (int i = 2; i < ac; i++) {
			if (!strcmp(av[i], "deact") || !strcmp(av[i], "act")) { // the context is deactivated or activated: what does it hand to the view?
				[v.texts removeAllObjects]; [v.log setString:@""]; if (av[i][0] == 'd') [c deactivate]; else [c activate];
				printf("D %d %lu %s", [v hasMarkedText], (unsigned long)v.texts.count, v.log.length ? v.log.UTF8String : "-");
				for (NSString *t in v.texts) printf(" %s", t.UTF8String);
				puts(""); child_line(); continue;
			}
			int opt = 0, cmd = 0, sh = 0, up = 0; const char *p = av[i];
			for (; *p < '0' || *p > '9'; p++) { opt |= *p == 'o'; cmd |= *p == 'c'; sh |= *p == 's'; up |= *p == 'u'; }
			CGEventFlags f = (opt ? kCGEventFlagMaskAlternate : 0) | (cmd ? kCGEventFlagMaskCommand : 0) | (sh ? kCGEventFlagMaskShift : 0);
			NSEvent *e = cgkey((CGKeyCode)atoi(p), !up, f); int m = 0, n, mb = [v hasMarkedText];
			if (up) n = dhi_event(&st, e, NSZeroPoint, V, 100, 0, 0, o);
			else n = flow(v, c, e, NULL, o, &m);
			printf("S %d %d %d %d", m, mb, [v hasMarkedText], n);
			for (int j = 0; j < n; j++) printf(" %u:%d:%d:%u", o[j].type, o[j].x, o[j].y, o[j].code);
			puts(""); child_line();
			if (i == 2 && !strcmp(fault, "mid")) abort();
		}
		printf("END %d\n", ac - 2); child_line();
		if (!strcmp(fault, "after")) abort();
		if (!strcmp(fault, "extra")) puts("EXTRA");
		if (!strcmp(fault, "sanitizer")) for (int i = 0; i < 200; i++) fputs("2027-01-01 some system framework noise before the report\n", stderr);
		if (!strcmp(fault, "sanitizer")) fputs("==1==ERROR: AddressSanitizer: planted report\n", stderr);
		if (!strcmp(fault, "noise")) fputs("2027-01-01 some system framework noise\n", stderr);
	}
	return 0;
}
// Runs one sequence in a child (stdout and stderr together) and checks its shape: LAYOUT, one S or D line per key, END, nothing else, exit
// status 0. Anything else is RUN_FAIL with the reason in why. The last line goes to last, the LAYOUT flag to *layout.
enum { RUN_OK = 0, RUN_FAIL = 1 };
static int seq_exec(const char *keys, const char *fault, char *last, size_t cap, int *layout, char *why, size_t wcap) {
	extern char ***_NSGetArgv(void); char cmd[1200]; last[0] = 0; why[0] = 0; *layout = -1;
	int nk = 0; for (const char *q = keys; *q; q++) if (*q != ' ' && (q == keys || q[-1] == ' ')) nk++;
	char errf[1024]; snprintf(errf, sizeof errf, "%s/dhi_child_err_XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
	int efd = mkstemp(errf); if (efd < 0) { snprintf(why, wcap, "mkstemp failed"); return RUN_FAIL; } close(efd);
	snprintf(cmd, sizeof cmd, "DHI_CHILD_FAULT='%s' exec '%s' --seq %s 2>'%s'", fault, (*_NSGetArgv())[0], keys, errf);
	FILE *f = popen(cmd, "r"); if (!f) { snprintf(why, wcap, "popen failed"); return RUN_FAIL; }
	char ln[512]; int lines = 0, slines = 0, ends = 0, bad = 0;
	while (fgets(ln, sizeof ln, f)) {
		ln[strcspn(ln, "\n")] = 0;
		if (!strncmp(ln, "LAYOUT ", 7) && lines == 0) *layout = ln[7] == '1';
		else if ((!strncmp(ln, "S ", 2) || !strncmp(ln, "D ", 2)) && lines >= 1 && !ends) { snprintf(last, cap, "%s", ln); slines++; }
		else if (!strncmp(ln, "END ", 4) && !ends) ends = atoi(ln + 4) == nk ? 1 : -1;
		else if (!bad) { bad = 1; snprintf(why, wcap, "unexpected output: %.80s", ln); }
		lines++;
	}
	int st_ = pclose(f);
	// stderr is kept apart: only a sanitizer report in it is a failure (other lines of system frameworks are noise)
	// All of it, line by line: UBSan does not end the child, so its report can come after any amount of noise.
	int san = 0; char rep[121] = "", *el = NULL; size_t ec = 0; FILE *ef = fopen(errf, "r");
	if (ef) {
		while (!san && getline(&el, &ec, ef) > 0) if (strstr(el, "Sanitizer") || strstr(el, "runtime error")) { san = 1; snprintf(rep, sizeof rep, "%s", el); }
		free(el); fclose(ef);
	}
	unlink(errf);
	char prev[200]; snprintf(prev, sizeof prev, "%s", why);
	if (!WIFEXITED(st_) || WEXITSTATUS(st_) != 0) { snprintf(why, wcap, "child ended with status %d (signal %d)%s%s", WIFEXITED(st_) ? WEXITSTATUS(st_) : -1, WIFSIGNALED(st_) ? WTERMSIG(st_) : 0, bad ? ", " : "", bad ? prev : ""); return RUN_FAIL; }
	if (san) { snprintf(why, wcap, "sanitizer report in the child: %s", rep); return RUN_FAIL; }
	if (bad) return RUN_FAIL;
	if (*layout < 0 || ends != 1 || slines != nk) { snprintf(why, wcap, "child output has the wrong shape (%d key lines for %d keys, end %d)", slines, nk, ends); return RUN_FAIL; }
	return RUN_OK;
}
// Whether the measured rows may be skipped at all, decided once by a probe: only where the input source is not a keyboard layout or
// Option E makes no marked text there. Anything the probe itself gets wrong is a failure of every row.
// Skips only where the input source is not a layout, or a layout on which Option E makes no marked text (the flag, not the mode: a
// product defect that does not decide DEAD must not hide as a skip).
static int seq_skip_ok(int layout, const char *first_line) {
	int m, mb, ma; if (!layout) return 1;
	return sscanf(first_line, "S %d %d %d", &m, &mb, &ma) == 3 && ma == 0;
}
static int g_skip_ok = -1; static char g_skip_why[200], g_probe_bad[200];
static void seq_probe(void) {
	char l[512], w[200]; int lay;
	if (seq_exec("o14", "", l, sizeof l, &lay, w, sizeof w) != RUN_OK) { snprintf(g_probe_bad, sizeof g_probe_bad, "probe: %s", w); g_skip_ok = 0; return; }
	g_skip_ok = seq_skip_ok(lay, l);
	snprintf(g_skip_why, sizeof g_skip_why, "%s", lay ? "Option E makes no marked text on this input source" : "the input source is not a keyboard layout");
}
static int g_skipped;
static void meas(const char *name, const char *keys, const char *want) {
	char l[512], w[200]; int lay;
	if (g_probe_bad[0]) { printf("FAIL %s: %s\n", name, g_probe_bad); fails++; return; }
	if (g_skip_ok) { printf("skip %s: %s\n", name, g_skip_why); g_skipped++; return; }
	if (seq_exec(keys, "", l, sizeof l, &lay, w, sizeof w) != RUN_OK || !lay) { printf("FAIL %s: %s\n", name, w[0] ? w : "the input source is not a keyboard layout"); fails++; return; }
	CHECK(name, strcmp(l, want) == 0);
	if (strcmp(l, want)) printf("     got  %s\n     want %s\n", l, want);
}
#define MEAS(name, keys, want) meas(name, keys, want)
static void fault_rows(void) {
	static const struct { const char *f, *n; } t[] = { { "before", "a child that crashes before its first line" }, { "mid", "a child that crashes in the middle" },
		{ "after", "a child that crashes after its last line" }, { "silent", "a child that prints nothing" }, { "extra", "a child that prints one line too many" }, { "sanitizer", "a child with a sanitizer report on stderr" } };
	for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
		char l[512], w[200], nm[160]; int lay; snprintf(nm, sizeof nm, "measured harness: %s is a failure, not a skip", t[i].n);
		CHECK(nm, seq_exec("14 36", t[i].f, l, sizeof l, &lay, w, sizeof w) == RUN_FAIL && w[0]);
	}
	{ char l[512], w[200]; int lay; CHECK("measured harness: other stderr lines of a child are noise, not a failure", seq_exec("14 36", "noise", l, sizeof l, &lay, w, sizeof w) == RUN_OK); }
	CHECK("measured harness: skips are allowed where the source is not a layout", seq_skip_ok(0, "S 3 0 1 1 6:0:101:14"));
	CHECK("measured harness: skips are allowed where Option E makes no marked text", seq_skip_ok(1, "S 0 0 0 1 6:0:101:14"));
	CHECK("measured harness: no skips where Option E is a dead key", !seq_skip_ok(1, "S 3 0 1 1 6:0:101:14"));
	CHECK("measured harness: no skip when marked text appears but the mode is not DEAD", !seq_skip_ok(1, "S 0 0 1 1 6:0:101:14") && !seq_skip_ok(1, "garbage"));
	{ char l[512], w[200]; int lay; CHECK("measured harness: a child that is fine is accepted", seq_exec("14 36", "", l, sizeof l, &lay, w, sizeof w) == RUN_OK && lay >= 0); }
}
static void measured_rows(void) {
	seq_probe(); fault_rows();
	// "S mode mb ma n type:x:y:code ..."; types 6 KEY_DOWN 7 KEY_UP 8 TEXT; modes 0 PLAIN 2 TEXT_FOLLOWS 3 DEAD 4 TEXT_THEN_KEY; 0xb4 = 180, 0xe9 = 233
	MEAS("measured: Option E is a dead key: DEAD, KEY_DOWN x 0 y e, no TEXT", "o14", "S 3 0 1 1 6:0:101:14");
	MEAS("measured: dead key, then e: TEXT_FOLLOWS, KEY_DOWN x 0 y e, TEXT e-acute", "o14 14", "S 2 1 0 2 6:0:101:14 8:0:0:233");
	MEAS("measured: dead key, then x: the accent and x as two TEXT", "o14 7", "S 2 1 0 3 6:0:120:7 8:0:0:180 8:0:0:120");
	MEAS("measured: dead key, then Space: the accent as TEXT", "o14 49", "S 2 1 0 2 6:0:32:49 8:0:0:180");
	MEAS("measured: dead key, then Option E again: the accent as TEXT, the new dead key is marked", "o14 o14", "S 2 1 1 2 6:0:101:14 8:0:0:180");
	MEAS("measured: dead key, then Option U: the accent as TEXT", "o14 o32", "S 2 1 1 2 6:0:117:32 8:0:0:180");
	MEAS("measured: dead key, then Return: the accent once, then KEY_DOWN x 13", "o14 36", "S 4 1 0 2 8:0:0:180 6:13:13:36");
	MEAS("measured: dead key, then Tab: the accent once, then KEY_DOWN x 9", "o14 48", "S 4 1 0 2 8:0:0:180 6:9:9:48");
	MEAS("measured: dead key, then Escape: the accent once, then KEY_DOWN x 27", "o14 53", "S 4 1 0 2 8:0:0:180 6:27:27:53");
	MEAS("measured: dead key, then Delete: the accent once, then KEY_DOWN x 127", "o14 51", "S 4 1 0 2 8:0:0:180 6:127:127:51");
	MEAS("measured: dead key, then Left: the accent, then KEY_DOWN x 0 y 0", "o14 123", "S 4 1 0 2 8:0:0:180 6:0:0:123");
	MEAS("measured: dead key, then keypad Enter: the accent, then KEY_DOWN x 3", "o14 76", "S 4 1 0 2 8:0:0:180 6:3:3:76");
	MEAS("measured: dead key, then F5: the accent, then KEY_DOWN x 0 y 0", "o14 96", "S 4 1 0 2 8:0:0:180 6:0:0:96");
	MEAS("measured: dead key, then Command A: known, x 0 and the text a-acute (W5 does not offer Command keys to the text system)", "o14 c0", "S 2 1 0 2 6:0:97:0 8:0:0:225");
	MEAS("measured: plain Return is PLAIN x 13", "36", "S 0 0 0 1 6:13:13:36");
	MEAS("measured: plain Tab is PLAIN x 9", "48", "S 0 0 0 1 6:9:9:48");
	MEAS("measured: plain e is PLAIN x e", "14", "S 0 0 0 1 6:101:101:14");
	MEAS("measured: deactivating the context with a dead key pending: the system cancels it with an empty setMarkedText: (not unmarkText), no insertText", "o14 deact", "D 0 0 E");
	MEAS("measured: dead key, then Shift Tab: the accent, then KEY_DOWN x 25 y 25 (as plain Shift Tab)", "o14 s48", "S 4 1 0 2 8:0:0:180 6:25:25:48");
	MEAS("measured: plain Shift Tab is x 25 y 25", "s48", "S 0 0 0 1 6:25:25:48");
	MEAS("measured: dead key, then Shift Return: the accent, then KEY_DOWN x 13", "o14 s36", "S 4 1 0 2 8:0:0:180 6:13:13:36");
	MEAS("measured: after deactivate the context makes no callback: a dead key is lost as such", "o14 deact o14 14", "S 0 0 0 1 6:233:101:14");
	MEAS("measured: deactivate, then activate: a dead key works again", "o14 deact act o14 14", "S 2 1 0 2 6:0:101:14 8:0:0:233");
	MEAS("measured: deactivate, then activate: a plain key works", "14 deact act 14", "S 0 0 0 1 6:101:101:14");
	MEAS("measured: the UP of a dead key goes out", "o14 uo14", "S 0 1 1 1 7:0:0:14");
	MEAS("measured: the UP of Return after a dead key goes out", "o14 36 u36", "S 0 0 0 1 7:0:0:36");
}

static void f7_rows(void) {
	CHECK("f7: a key-up with Command in the key window of ours is forwarded", dhi_forward_keyup(1, NSEventModifierFlagCommand, 1));
	CHECK("f7: with other modifiers too", dhi_forward_keyup(1, NSEventModifierFlagCommand | NSEventModifierFlagShift | NSEventModifierFlagOption, 1));
	CHECK("f7: not a key-down", !dhi_forward_keyup(0, NSEventModifierFlagCommand, 1));
	CHECK("f7: not without Command", !dhi_forward_keyup(1, NSEventModifierFlagShift | NSEventModifierFlagControl, 1) && !dhi_forward_keyup(1, 0, 1));
	CHECK("f7: not when the key window is not ours", !dhi_forward_keyup(1, NSEventModifierFlagCommand, 0));
	dhi_state z; memset(&z, 0, sizeof z); dh_event o[DHI_OUT_MAX];
	int n = dhi_event(&z, key(NSEventTypeKeyDown, @"c", 8, NO, NSEventModifierFlagCommand), NSZeroPoint, V, 100, 0, DHI_KEY_PLAIN, o);
	CHECK("f7: Command C goes down", n == 1 && o[0].type == 6 && o[0].code == 8);
	n = dhi_event(&z, key(NSEventTypeKeyUp, @"c", 8, NO, NSEventModifierFlagCommand), NSZeroPoint, V, 100, 0, DHI_KEY_PLAIN, o);
	CHECK("f7: the forwarded key-up comes up once", n == 1 && o[0].type == 7 && o[0].code == 8);
	n = dhi_event(&z, key(NSEventTypeKeyUp, @"c", 8, NO, NSEventModifierFlagCommand), NSZeroPoint, V, 100, 0, DHI_KEY_PLAIN, o);
	CHECK("f7: delivered again by AppKit it is not sent twice", n == 0);
	n = dhi_event(&z, key(NSEventTypeKeyUp, @"v", 9, NO, NSEventModifierFlagCommand), NSZeroPoint, V, 100, 0, DHI_KEY_PLAIN, o);
	CHECK("f7: a key whose down was not sent gets no up", n == 0);
	CHECK("text input: active, accepting text, no Command uses inputContext", dhi_use_text_input(1, 0, 0));
	CHECK("text input: Command bypasses inputContext", !dhi_use_text_input(1, 0, NSEventModifierFlagCommand));
	CHECK("text input: Command with Shift bypasses inputContext", !dhi_use_text_input(1, 0, NSEventModifierFlagCommand | NSEventModifierFlagShift));
	CHECK("text input: Option, Shift, Control without Command use inputContext", dhi_use_text_input(1, 0, NSEventModifierFlagOption | NSEventModifierFlagShift | NSEventModifierFlagControl));
	CHECK("text input: inactive bypasses inputContext", !dhi_use_text_input(0, 0, 0));
	CHECK("text input: dropText bypasses inputContext", !dhi_use_text_input(1, 1, 0));
}
static void survivor_rows(void) {
	memset(&st, 0, sizeof st);
	CHECK("mouse: the right edge is outside", conv(mouse(NSEventTypeMouseMoved, 256, 100, 0), 256, 100) == 1 && out[0].flags == 0 && out[0].x == 256);
	CHECK("mouse: the last pixel column is inside", conv(mouse(NSEventTypeMouseMoved, 255.5, 100, 0), 255.5, 100) == 1 && out[0].flags == 2 && out[0].x == 255);
	CHECK("button 32 is not input", conv(omouse(kCGEventOtherMouseDown, 32, 5, 5), 5, 5) == 0 && st.buttons == 0);
	conv(mouse(NSEventTypeLeftMouseDown, 40, 150, 0), 40, 150); conv(mouse(NSEventTypeMouseMoved, 70, 90, 0), 70, 90);
	dh_event o[DHI_OUT_MAX]; int n = dhi_focus_lost(&st, 0, o);
	CHECK("focus lost: the release is where a plain move last was", n == 2 && o[0].x == 70 && o[0].y == 102);
	memset(&st, 0, sizeof st); conv(mouse(NSEventTypeLeftMouseDown, 40, 150, 0), 40, 150);
	n = dhi_event(&st, mouse(NSEventTypeLeftMouseUp, 1, 1, 0), NSMakePoint(1, 1), CGSizeMake(0, 0), 100, 0, 0, out);
	CHECK("held: the up with an unusable view has INSIDE of the last pointer event", n == 1 && out[0].flags == 2);
	dhi_event(&st, mouse(NSEventTypeMouseMoved, 2.2, 100.4, 0), NSMakePoint(2.2, 100.4), V, 125, 0, 0, out);
	CHECK("mouse: 125 per cent rounds down (2.75 is 2, 114.5 is 114)", out[0].x == 2 && out[0].y == 114);
}

int main(int argc, char **argv) {
	if (argc > 2 && !strcmp(argv[1], "--seq")) return seq_child(argc, argv);
	@autoreleasepool { measured_rows(); if (g_skipped) printf("input_test: %d measured rows SKIPPED, see above\n", g_skipped); mouse_rows(); key_rows(); scroll_rows(); modifier_rows(); focus_rows(); misc_rows(); held_rows(); im_rows(); survivor_rows(); f7_rows(); random_run(); }
	puts(fails ? "input_test: FAILED" : "input_test: ok");
	return fails != 0;
}
