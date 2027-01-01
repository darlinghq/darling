// SPDX-License-Identifier: GPL-3.0-only
// dh_window_screen: see dh_window_screen.h. ARC. One DHSWindow per window; lock guards what belongs to the dh_window (win, d), which dhs_close
// clears: a block that main runs later finds them gone. Not done yet: input methods (DH_EV_TEXT), a move to another screen.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <os/lock.h>
#include "dh_log.h"
#include "dh_window_menu.h"
#include "dh_window_screen.h"

@interface DHSWindow : NSObject <NSWindowDelegate> {
@public
	os_unfair_lock lock;
	dhd *d; void *win; void (*event)(void *, const dh_event *); void (*wake)(void *);
	dhw_set_body todo[DH_WSET_HIDE + 1]; uint32_t asked; // the newest request of each kind that main has not done yet (bits 1 << what), so a guest cannot pile up work
	NSWindow *nsw; NSView *view; // main only from here on
	uint32_t conn; int popup; // of which connection; a menu window
	uint32_t w, h, scale, max_w, max_h, buttons;
	int32_t px, py; int placed, setting, moved, resized; // the corner the program knows; it has set one; its frame is being set; MOVE, RESIZE was sent since
	uint64_t down[4]; // the keys whose KEY_DOWN was sent
}
@end
@interface DHSView : NSView { @public __weak DHSWindow *o; }
@end

static int activates = 1; // set once, before the loop runs
static int entered, left; // main only: this program has taken the front once, for its first window; the user is in another program now
static __weak DHSWindow *typed_to; // without activation: the ordinary window that was shown or clicked last gets the keys sent to this process
static NSMutableArray<DHSWindow *> *all; // main only: every window that has its NSWindow

// A menu window may be seen only while its connection also shows an ordinary window and has the keyboard, and only on a screen that it is not
// larger than: no program can lay a window over the others. Without activation (test runs) no window ever has the keyboard, and that is not asked for.
static BOOL popup_ok(DHSWindow *p) {
	BOOL parent = NO, key = !activates;
	for (DHSWindow *o in all) if (!o->popup && o->conn == p->conn && o->nsw.visible) { parent = YES; if (NSApp.active && o->nsw.keyWindow) key = YES; }
	if (!parent || !key) return NO;
	NSRect f = p->nsw.frame;
	for (NSScreen *s in NSScreen.screens) if (NSIntersectsRect(f, s.frame)) return f.size.width <= s.frame.size.width && f.size.height <= s.frame.size.height;
	return NO;
}
static void popups_check(void) { // the ones that may not stay go, and their program is told
	for (DHSWindow *o in [all copy]) if (o->popup && o->nsw.visible && !popup_ok(o)) { [o->nsw orderOut:nil]; [o windowShouldClose:o->nsw]; }
}
static void popups_check_soon(void) { dispatch_async(dispatch_get_main_queue(), ^{ popups_check(); }); } // after the next window has the keyboard
static uint32_t mods_of(NSEventModifierFlags f) {
	return (f & NSEventModifierFlagShift ? DH_MOD_SHIFT : 0) | (f & NSEventModifierFlagControl ? DH_MOD_CTRL : 0) | (f & NSEventModifierFlagOption ? DH_MOD_ALT : 0)
	     | (f & NSEventModifierFlagCommand ? DH_MOD_CMD : 0) | (f & NSEventModifierFlagCapsLock ? DH_MOD_CAPS : 0);
}
static int32_t scalar_of(NSString *s) { // the first scalar; 0 for none and for AppKit's function key range
	if (!s.length) return 0;
	uint32_t c = [s characterAtIndex:0];
	if (c >= 0xD800 && c < 0xDC00 && s.length > 1) c = 0x10000 + ((c - 0xD800) << 10) + ([s characterAtIndex:1] - 0xDC00u);
	return c > 0x10FFFF || (c >= 0xD800 && c < 0xE000) || (c >= 0xF700 && c <= 0xF8FF) ? 0 : (int32_t)c;
}

@implementation DHSWindow
- (void)send:(dh_event)e at:(NSTimeInterval)t {
	uint64_t ns = (uint64_t)(t * 1e9); e.time_lo = (uint32_t)ns; e.time_hi = (uint32_t)(ns >> 32);
	os_unfair_lock_lock(&lock);
	if (win) event(win, &e);
	os_unfair_lock_unlock(&lock);
}
- (void)mouse:(NSEvent *)ev type:(uint32_t)type code:(uint32_t)code {
	NSPoint p = [view convertPoint:ev.locationInWindow fromView:nil]; NSSize sz = view.bounds.size;
	if (sz.width <= 0 || sz.height <= 0) return;
	double x = floor(p.x * w / sz.width), y = floor((sz.height - p.y) * h / sz.height);
	int inside = x >= 0 && y >= 0 && x < w && y < h;
	dh_event e = { .type = type, .flags = inside ? DH_EVF_INSIDE : 0, .x = (int32_t)fmin(fmax(x, 0), w - 1.0), .y = (int32_t)fmin(fmax(y, 0), h - 1.0), .code = code, .mods = mods_of(ev.modifierFlags) };
	[self send:e at:ev.timestamp];
}
- (void)key:(uint32_t)code down:(int)dn x:(int32_t)x y:(int32_t)y flags:(uint32_t)fl event:(NSEventModifierFlags)m at:(NSTimeInterval)t {
	if (code > 255) return;
	uint64_t bit = 1ull << (code & 63); int had = !!(down[code >> 6] & bit);
	if (!dn && !had) return;
	if (dn) down[code >> 6] |= bit; else down[code >> 6] &= ~bit;
	[self send:(dh_event){ .type = dn ? DH_EV_KEY_DOWN : DH_EV_KEY_UP, .flags = fl, .x = x, .y = y, .code = code, .mods = mods_of(m) } at:t];
}
- (BOOL)windowShouldClose:(NSWindow *)s { (void)s; [self send:(dh_event){ .type = DH_EV_CLOSE_REQUEST } at:NSProcessInfo.processInfo.systemUptime]; return NO; } // the program decides
- (void)windowDidBecomeKey:(NSNotification *)n { (void)n; [self send:(dh_event){ .type = DH_EV_FOCUS, .code = 1, .mods = mods_of(NSEvent.modifierFlags) } at:NSProcessInfo.processInfo.systemUptime]; }
- (void)windowDidResignKey:(NSNotification *)n {
	(void)n; NSTimeInterval t = NSProcessInfo.processInfo.systemUptime;
	for (uint32_t k = 0; k < 256; k++) [self key:k down:0 x:0 y:0 flags:0 event:0 at:t];
	[self send:(dh_event){ .type = DH_EV_FOCUS } at:t];
	popups_check_soon();
}
- (void)windowDidMiniaturize:(NSNotification *)n { (void)n; popups_check(); }
- (void)windowDidResize:(NSNotification *)n { // by the user; size: has stored the size it sets, so its own change is not sent
	(void)n; NSSize c = view.bounds.size;
	uint32_t nw = (uint32_t)fmin(fmax(lround(c.width * scale / 100.0), 1), max_w), nh = (uint32_t)fmin(fmax(lround(c.height * scale / 100.0), 1), max_h);
	if (scale && (nw != w || nh != h)) {
		w = nw; h = nh; resized = 1;
		[self tellSize];
	}
	[self windowDidMove:n]; // the left and the top edge move the corner
}
- (void)windowDidMove:(NSNotification *)n {
	(void)n; if (!placed || setting) return;
	NSRect c = [nsw contentRectForFrameRect:nsw.frame];
	int32_t x = (int32_t)lround(c.origin.x), y = (int32_t)lround(NSMaxY(NSScreen.screens.firstObject.frame) - NSMaxY(c));
	if (x == px && y == py) return;
	px = x; py = y; moved = 1;
	[self tellPlace];
}
- (int)frameWaits { os_unfair_lock_lock(&lock); int f = !!(asked & 1u << DH_WSET_FRAME); os_unfair_lock_unlock(&lock); return f; }
- (void)tellSize { [self send:(dh_event){ .type = DH_EV_RESIZE, .x = (int32_t)w, .y = (int32_t)h, .code = scale } at:NSProcessInfo.processInfo.systemUptime]; }
- (void)tellPlace { [self send:(dh_event){ .type = DH_EV_MOVE, .x = px, .y = py } at:NSProcessInfo.processInfo.systemUptime]; }
- (void)size:(uint32_t)nw h:(uint32_t)nh scale:(uint32_t)s {
	w = nw; h = nh; scale = s;
	nsw.contentMaxSize = NSMakeSize(floor(max_w * 100.0 / s), floor(max_h * 100.0 / s)); // the shared pixels end there
	[nsw setContentSize:NSMakeSize(nw * 100.0 / s, nh * 100.0 / s)];
}
@end

@implementation DHSView
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent *)e { (void)e; return YES; }
- (void)press:(NSEvent *)e code:(uint32_t)c { DHSWindow *s = o; if (!s || c > 31) return; s->buttons |= 1u << c; if (!s->popup) typed_to = s; [s mouse:e type:DH_EV_MOUSE_DOWN code:c]; }
- (void)lift:(NSEvent *)e code:(uint32_t)c { DHSWindow *s = o; if (!s || c > 31 || !(s->buttons & 1u << c)) return; s->buttons &= ~(1u << c); [s mouse:e type:DH_EV_MOUSE_UP code:c]; }
- (void)drag:(NSEvent *)e code:(uint32_t)c { DHSWindow *s = o; if (s && c <= 31 && (s->buttons & 1u << c)) [s mouse:e type:DH_EV_MOUSE_DRAG code:c]; }
- (void)mouseDown:(NSEvent *)e { [self press:e code:0]; }
- (void)mouseUp:(NSEvent *)e { [self lift:e code:0]; }
- (void)mouseDragged:(NSEvent *)e { [self drag:e code:0]; }
- (void)rightMouseDown:(NSEvent *)e { [self press:e code:1]; }
- (void)rightMouseUp:(NSEvent *)e { [self lift:e code:1]; }
- (void)rightMouseDragged:(NSEvent *)e { [self drag:e code:1]; }
- (void)otherMouseDown:(NSEvent *)e { [self press:e code:(uint32_t)e.buttonNumber]; }
- (void)otherMouseUp:(NSEvent *)e { [self lift:e code:(uint32_t)e.buttonNumber]; }
- (void)otherMouseDragged:(NSEvent *)e { [self drag:e code:(uint32_t)e.buttonNumber]; }
- (void)mouseMoved:(NSEvent *)e { [o mouse:e type:DH_EV_MOUSE_MOVE code:0]; }
- (void)scrollWheel:(NSEvent *)e {
	int dx = (int)fmin(fmax(rint(e.deltaX), -32767), 32767), dy = (int)fmin(fmax(rint(e.deltaY), -32767), 32767);
	if (dx || dy) [o mouse:e type:DH_EV_SCROLL code:DH_SCROLL_CODE(dx, dy)];
}
- (void)keyDown:(NSEvent *)e {
	[o key:e.keyCode down:1 x:scalar_of(e.characters) y:scalar_of(e.charactersIgnoringModifiers) flags:e.isARepeat ? DH_EVF_REPEAT : 0 event:e.modifierFlags at:e.timestamp];
}
- (void)keyUp:(NSEvent *)e { [o key:e.keyCode down:0 x:0 y:0 flags:0 event:e.modifierFlags at:e.timestamp]; }
- (void)flagsChanged:(NSEvent *)e {
	DHSWindow *s = o; uint32_t c = e.keyCode;
	if (!s || c < 54 || c > 63) return;
	int dn = c == 57 ? !!(e.modifierFlags & NSEventModifierFlagCapsLock) : !(s->down[c >> 6] & 1ull << (c & 63));
	[s key:c down:dn x:0 y:0 flags:0 event:e.modifierFlags at:e.timestamp];
}
@end

// Without activation (test runs on a Mac in use) a window must leave the keyboard where it is, when it is clicked too: an ordinary window activates
// the program on a mouse press, and a panel that does not could still become the key window.
@interface DHSQuietPanel : NSPanel
@end
@implementation DHSQuietPanel
- (BOOL)canBecomeKeyWindow { return NO; }
- (BOOL)canBecomeMainWindow { return NO; }
@end
// What a person at the Mac types or clicks is not for a test: a press without the mark that the test's tools put on their events ends the provider at
// once, before any program sees it, and the log does not say what it was.
enum { DHS_TEST_MARK = 0x44485431 }; // kCGEventSourceUserData of the events of tests
static void quiet_input(void) { // and no window is ever key then, so AppKit would drop the keys a test sends to this process alone
	NSEventMask keys = NSEventMaskKeyDown | NSEventMaskKeyUp | NSEventMaskFlagsChanged, presses = NSEventMaskLeftMouseDown | NSEventMaskRightMouseDown | NSEventMaskOtherMouseDown;
	(void)[NSEvent addLocalMonitorForEventsMatchingMask:keys | presses | NSEventMaskScrollWheel handler:^NSEvent *(NSEvent *e) {
		if (!e.CGEvent || CGEventGetIntegerValueField(e.CGEvent, kCGEventSourceUserData) != DHS_TEST_MARK) { dh_log("dh-provider: input that the test did not send, ended\n"); (void)dh_log_flush(200); _exit(4); }
		if (!(keys & NSEventMaskFromType(e.type))) return e;
		DHSWindow *o = typed_to; NSView *v = o ? o->view : nil;
		if (e.type == NSEventTypeKeyDown) [v keyDown:e]; else if (e.type == NSEventTypeKeyUp) [v keyUp:e]; else [v flagsChanged:e];
		return nil;
	}];
}

int dhs_available(void) { CFDictionaryRef s = CGSessionCopyCurrentDictionary(); if (s) CFRelease(s); return s != NULL; }

void dhs_main(int activate) {
	activates = activate;
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:activate ? NSApplicationActivationPolicyRegular : NSApplicationActivationPolicyAccessory];
#ifdef DHS_TRACE // by hand only: every mouse button event this process gets, before AppKit gives it to a window
		(void)[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseDown | NSEventMaskLeftMouseUp handler:^(NSEvent *e) {
			NSPoint p = e.locationInWindow; dh_log("dh-trace: type %lu window %ld at %.1f,%.1f active %d key %ld\n", (unsigned long)e.type, (long)e.windowNumber, p.x, p.y, NSApp.active, (long)NSApp.keyWindow.windowNumber);
			return e;
		}];
#endif
		(void)[NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidResignActiveNotification object:nil queue:nil usingBlock:^(NSNotification *n) { (void)n; left = 1; popups_check(); }];
		(void)[NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidBecomeActiveNotification object:nil queue:nil usingBlock:^(NSNotification *n) { (void)n; left = 0; }];
		if (!activate) quiet_input();
		dhs_menu_start();
		[NSApp run];
	}
	exit(0);
}

dhs_win *dhs_open(const dhw_seam_cfg *c, dhd *d) {
	DHSWindow *o = [DHSWindow new];
	if (!o) return NULL;
	o->lock = OS_UNFAIR_LOCK_INIT; o->d = d; o->win = c->win; o->event = c->event; o->wake = c->wake;
	uint32_t w = c->w, h = c->h, scale = c->scale_pct, st = c->style, conn = c->conn, mw = c->max_w, mh = c->max_h; BOOL clear = (st & DH_STYLE_POPUP) && c->alpha == DH_ALPHA_PREMUL;
	dispatch_async(dispatch_get_main_queue(), ^{
		if (!o->win) return; // closed before main came here (a stale read only makes a window that the close block takes away)
		NSWindowStyleMask m = NSWindowStyleMaskBorderless;
		if (!(st & DH_STYLE_BORDERLESS)) m = (st & DH_STYLE_TITLED ? NSWindowStyleMaskTitled : 0) | (st & DH_STYLE_CLOSABLE ? NSWindowStyleMaskClosable : 0) | (st & DH_STYLE_MINIATURIZABLE ? NSWindowStyleMaskMiniaturizable : 0) | (st & DH_STYLE_RESIZABLE ? NSWindowStyleMaskResizable : 0);
		NSRect r = NSMakeRect(0, 0, w * 100.0 / scale, h * 100.0 / scale);
		o->nsw = [(activates ? [NSWindow alloc] : [DHSQuietPanel alloc]) initWithContentRect:r styleMask:activates ? m : m | NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
		if (!activates) o->nsw.hidesOnDeactivate = NO;
		o->conn = conn; o->popup = !!(st & DH_STYLE_POPUP);
		if (!all) all = [NSMutableArray new];
		[all addObject:o];
		if (o->popup) { o->nsw.level = NSPopUpMenuWindowLevel; o->nsw.hasShadow = YES; }
		if (clear) { o->nsw.opaque = NO; o->nsw.backgroundColor = NSColor.clearColor; }
		o->nsw.releasedWhenClosed = NO; o->nsw.delegate = o; o->nsw.acceptsMouseMovedEvents = YES;
		DHSView *v = [[DHSView alloc] initWithFrame:r]; v->o = o;
		CALayer *l = [CALayer layer]; l.contentsGravity = kCAGravityResize; if (!clear) l.backgroundColor = CGColorGetConstantColor(kCGColorWhite);
		v.layer = l; v.wantsLayer = YES; // a layer of our own: AppKit draws nothing into it
		o->view = v; o->nsw.contentView = v; [o->nsw makeFirstResponder:v];
		o->w = w; o->h = h; o->scale = scale; o->max_w = mw; o->max_h = mh;
		o->nsw.collectionBehavior = NSWindowCollectionBehaviorFullScreenNone; // full screen would not keep to the maximum
		o->nsw.contentMaxSize = NSMakeSize(floor(mw * 100.0 / scale), floor(mh * 100.0 / scale)); // the shared pixels end there
		[o->nsw center];
	});
	return (dhs_win *)CFBridgingRetain(o);
}

void dhs_surface(dhs_win *p, IOSurfaceRef s) {
	DHSWindow *o = (__bridge DHSWindow *)(void *)p;
	dispatch_async(dispatch_get_main_queue(), ^{
		if (o->view) {
			[CATransaction begin]; [CATransaction setDisableActions:YES];
			o->view.layer.contents = (__bridge id)s;
			[CATransaction commit];
		}
		os_unfair_lock_lock(&o->lock);
		if (o->win) { dhd_contents_set(o->d, s); o->wake(o->win); } // the wake makes the idle call that must follow every dhd_contents_set
		os_unfair_lock_unlock(&o->lock);
		CFRelease(s);
	});
}

static void apply(DHSWindow *o, const dhw_set_body *b) {
	switch (b->what) {
	case DH_WSET_TITLE: o->nsw.title = [[NSString alloc] initWithBytes:b->title length:b->title_len encoding:NSUTF8StringEncoding] ?: @""; break;
	case DH_WSET_SHOW:
		if (o->popup) { if (popup_ok(o)) [o->nsw orderFrontRegardless]; else [o windowShouldClose:o->nsw]; break; }
		if (!activates) { typed_to = o; [o->nsw orderFrontRegardless]; break; }
		// The program takes the front once, for its first window. After that only the user brings it back: a program that shows a window while
		// the user is in another one gets it among its own windows, behind those of the program in front, and the keyboard stays there.
		if (left) { [o->nsw orderFront:nil]; break; }
		[o->nsw makeKeyAndOrderFront:nil];
		if (!entered) { entered = 1; [NSApp activateIgnoringOtherApps:YES]; }
		break;
	case DH_WSET_HIDE: [o->nsw orderOut:nil]; popups_check(); break;
	case DH_WSET_FRAME: {
		o->setting = 1;
		[o size:b->w h:b->h scale:b->scale_pct];
		NSRect c = [o->nsw contentRectForFrameRect:o->nsw.frame];
		c.origin = NSMakePoint(b->x, NSMaxY(NSScreen.screens.firstObject.frame) - b->y - c.size.height); // x, y: the top-left corner of the content
		[o->nsw setFrameOrigin:[o->nsw frameRectForContentRect:c].origin];
		NSRect real = [o->nsw contentRectForFrameRect:o->nsw.frame]; // the Mac may not put it where the program asked: then it is told the real corner
		o->setting = 0; o->placed = 1; o->px = (int32_t)lround(real.origin.x); o->py = (int32_t)lround(NSMaxY(NSScreen.screens.firstObject.frame) - NSMaxY(real));
		if (o->px != b->x || o->py != b->y) o->moved = 1;
		if (o->popup) popups_check();
		// The user may have resized or moved it since the program asked. Not while a newer frame waits: that one tells. The size is told after every
		// frame from the first resize on, and the queue drops it if the program knows it, so a RESIZE that crossed two frames cannot stay the last word.
		if ([o frameWaits]) break;
		if (o->resized) [o tellSize];
		if (o->moved) { o->moved = 0; [o tellPlace]; } // the program may still read an older place after this frame
	}
	}
}

// Title and frame are done before show or hide, of which only the later one counts.
void dhs_set(dhs_win *p, const dhw_set_body *b) {
	DHSWindow *o = (__bridge DHSWindow *)(void *)p;
	os_unfair_lock_lock(&o->lock);
	int waiting = o->asked != 0;
	if (b->what == DH_WSET_SHOW || b->what == DH_WSET_HIDE) o->asked &= ~(1u << DH_WSET_SHOW | 1u << DH_WSET_HIDE);
	o->todo[b->what] = *b; o->asked |= 1u << b->what;
	os_unfair_lock_unlock(&o->lock);
	if (waiting) return;
	dispatch_async(dispatch_get_main_queue(), ^{
		dhw_set_body t[DH_WSET_HIDE + 1];
		os_unfair_lock_lock(&o->lock);
		uint32_t go = o->asked; memcpy(t, o->todo, sizeof t); o->asked = 0;
		os_unfair_lock_unlock(&o->lock);
		for (uint32_t k = DH_WSET_TITLE; k <= DH_WSET_HIDE; k++) if (o->nsw && (go & 1u << k)) apply(o, &t[k]);
	});
}

void dhs_close(dhs_win *p) {
	DHSWindow *o = CFBridgingRelease(p);
	os_unfair_lock_lock(&o->lock);
	o->win = NULL; o->d = NULL;
	os_unfair_lock_unlock(&o->lock);
	dispatch_async(dispatch_get_main_queue(), ^{ o->nsw.delegate = nil; [o->nsw close]; o->nsw = nil; o->view = nil; [all removeObjectIdenticalTo:o]; popups_check(); });
}

uint32_t dhs_screens(uint32_t i, dh_screen_info_t *out) {
	NSArray<NSScreen *> *a = NSScreen.screens;
	if (i < a.count) {
		NSScreen *s = a[i]; NSRect f = s.frame, v = s.visibleFrame; double top = NSMaxY(a[0].frame);
		*out = (dh_screen_info_t){ (int32_t)f.origin.x, (int32_t)(top - NSMaxY(f)), (uint32_t)f.size.width, (uint32_t)f.size.height, (uint32_t)(s.backingScaleFactor * 100),
			(uint32_t)s.maximumFramesPerSecond * 1000, (int32_t)v.origin.x, (int32_t)(top - NSMaxY(v)), (uint32_t)v.size.width, (uint32_t)v.size.height };
	}
	return (uint32_t)a.count;
}
