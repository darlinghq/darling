// SPDX-License-Identifier: GPL-3.0-only
// dh_window_screen: see dh_window_screen.h. ARC. One DHSWindow per window; lock guards what belongs to the dh_window (win, d), which dhs_close
// clears: a block that main runs later finds them gone. Input is dh_host_input.h (pointer, keys, scroll, input methods through NSTextInputClient). Not done
// yet: a move to another screen.
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#include <math.h>
#include <os/lock.h>
#include "dh_log.h"
#include "dh_host_input.h"
#include "dh_window_menu.h"
#include "dh_window_screen.h"

@class DHSView;
@interface DHSWindow : NSObject <NSWindowDelegate> {
@public
	os_unfair_lock lock;
	dhd *d; void *win; void (*event)(void *, const dh_event *); void (*wake)(void *);
	dhw_set_body todo[DH_WSET_HIDE + 1]; uint32_t asked; // the newest request of each kind that main has not done yet (bits 1 << what), so a guest cannot pile up work
	NSWindow *nsw; DHSView *view; // main only from here on
	uint32_t conn; int popup; // of which connection; a menu window
	uint32_t w, h, scale, max_w, max_h;
	int32_t px, py; int placed, setting, moved, resized; // the corner the program knows; it has set one; its frame is being set; MOVE, RESIZE was sent since
	dhi_state st; int dropText; // main only: what the guest has of the input; a hidden window takes no more text
}
@end
@interface DHSView : NSView <NSTextInputClient> { @public __weak DHSWindow *o; NSMutableString *marked; NSMutableArray<NSString *> *texts; dhi_im im; NSEvent *curKey; BOOL inKey; }
- (void)commitText; // the input method commits what it has, then what is left is discarded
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
static CGSize view_size(DHSView *v) { return v.bounds.size; }

@implementation DHSWindow
- (void)send:(dh_event)e at:(NSTimeInterval)t {
	uint64_t ns = (uint64_t)(t * 1e9); e.time_lo = (uint32_t)ns; e.time_hi = (uint32_t)(ns >> 32);
	os_unfair_lock_lock(&lock);
	if (win) event(win, &e);
	os_unfair_lock_unlock(&lock);
}
- (void)sendEvents:(const dh_event *)ev count:(int)n {
	os_unfair_lock_lock(&lock);
	if (win) for (int i = 0; i < n; i++) event(win, &ev[i]);
	os_unfair_lock_unlock(&lock);
}
- (void)input:(NSEvent *)ev { // a pointer event or a scroll: dh_host_input.h decides what the guest sees
	NSPoint p = [view convertPoint:ev.locationInWindow fromView:nil];
	dh_event o[DHI_OUT_MAX]; int n = dhi_event(&st, ev, p, view.bounds.size, scale, (uint64_t)(ev.timestamp * 1e9), DHI_KEY_PLAIN, o);
	[self sendEvents:o count:n];
}
- (BOOL)windowShouldClose:(NSWindow *)s { // the program decides: the method commits first, and the window may go on living and typing
	(void)s; [view commitText];
	[self send:(dh_event){ .type = DH_EV_CLOSE_REQUEST } at:NSProcessInfo.processInfo.systemUptime];
	if (nsw.keyWindow && activates) [view.inputContext activate];
	return NO;
}
- (void)windowDidBecomeKey:(NSNotification *)n {
	(void)n; if (activates) [view.inputContext activate];
	dh_event o[DHI_OUT_MAX]; int k = dhi_focus_gained(&st, NSEvent.modifierFlags, (uint64_t)(NSProcessInfo.processInfo.systemUptime * 1e9), o);
	[self sendEvents:o count:k];
}
- (void)windowDidResignKey:(NSNotification *)n {
	(void)n; [view commitText]; // the text of a method goes out before FOCUS 0
	dh_event o[DHI_OUT_MAX]; int k = dhi_focus_lost(&st, (uint64_t)(NSProcessInfo.processInfo.systemUptime * 1e9), o);
	[self sendEvents:o count:k];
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
- (void)press:(NSEvent *)e code:(uint32_t)c { DHSWindow *s = o; if (!s || c > 31) return; if (!s->popup) typed_to = s; [s input:e]; }
- (void)mouseDown:(NSEvent *)e { [self press:e code:0]; }
- (void)mouseUp:(NSEvent *)e { [o input:e]; }
- (void)mouseDragged:(NSEvent *)e { [o input:e]; }
- (void)rightMouseDown:(NSEvent *)e { [self press:e code:1]; }
- (void)rightMouseUp:(NSEvent *)e { [o input:e]; }
- (void)rightMouseDragged:(NSEvent *)e { [o input:e]; }
- (void)otherMouseDown:(NSEvent *)e { [self press:e code:(uint32_t)e.buttonNumber]; }
- (void)otherMouseUp:(NSEvent *)e { [o input:e]; }
- (void)otherMouseDragged:(NSEvent *)e { [o input:e]; }
- (void)mouseMoved:(NSEvent *)e { [o input:e]; }
- (void)scrollWheel:(NSEvent *)e { [o input:e]; }

// Keys: dh_host_input.h, with the text input system in between (see its header, steps 1 to 6). Without activation (test runs) no window is key and
// AppKit makes no callbacks, so a key is sent as it is.
- (void)sendTexts:(NSEvent *)e repeat:(int)rep {
	DHSWindow *s = o; uint64_t ns = (uint64_t)(e.timestamp * 1e9);
	for (NSString *t in texts) { dh_event b[DHI_TEXT_MAX]; int n = dhi_text_insert(t, rep, e.modifierFlags, ns, NULL, b); [s sendEvents:b count:n]; }
}
- (void)keyDown:(NSEvent *)e {
	DHSWindow *s = o; if (!s) return;
	int mode = DHI_KEY_PLAIN; NSTextInputContext *c = dhi_use_text_input(activates, s->dropText, e.modifierFlags) ? self.inputContext : nil;
	if (c) {
		int layout = dhi_input_source_is_layout(), mb = marked.length > 0;
		im = (dhi_im){ 0 }; [texts removeAllObjects]; curKey = e; inKey = YES;
		(void)[c handleEvent:e]; // its answer is not used: the view saw what happened
		inKey = NO; curKey = nil;
		mode = dhi_key_mode(mb, marked.length > 0, &im, layout);
	}
	int rep = e.isARepeat && dhi_key_held(&s->st, e.keyCode);
	dh_event out[DHI_OUT_MAX];
	if (mode == DHI_KEY_TEXT_THEN_KEY) [self sendTexts:e repeat:rep];
	int n = dhi_event(&s->st, e, NSZeroPoint, view_size(self), s->scale, (uint64_t)(e.timestamp * 1e9), mode, out);
	[s sendEvents:out count:n];
	if (mode == DHI_KEY_TEXT_FOLLOWS || mode == DHI_KEY_USED) [self sendTexts:e repeat:rep];
}
- (void)keyUp:(NSEvent *)e { dh_event out[DHI_OUT_MAX]; DHSWindow *s = o; if (!s) return; [s sendEvents:out count:dhi_event(&s->st, e, NSZeroPoint, view_size(self), s->scale, (uint64_t)(e.timestamp * 1e9), DHI_KEY_PLAIN, out)]; }
- (void)flagsChanged:(NSEvent *)e { [self keyUp:e]; } // dhi_event tells a modifier key's press from its release
// A window hides or closes, or loses the key: the method commits what it has (text that arrives now goes out at once, rule 4), and what is
// still marked after that is discarded.
- (void)commitText {
	if (!activates) return;
	NSTextInputContext *c = self.inputContext; [c deactivate];
	if (marked.length) { [c discardMarkedText]; [marked setString:@""]; }
}
- (void)putText:(NSString *)t { // text without a key (an input method's answer, dictation, the emoji panel), or the text of the key being handled
	DHSWindow *s = o; if (!s || !t.length) return;
	if (inKey) { dhi_im_insert(&im, t, curKey); [texts addObject:t]; return; }
	if (s->dropText) return; // a hidden window: the guest would give the text to the key window
	dh_event b[DHI_TEXT_MAX]; int n = dhi_text_insert(t, 0, 0, (uint64_t)(NSProcessInfo.processInfo.systemUptime * 1e9), NULL, b);
	[s sendEvents:b count:n];
}
static NSString *str_of(id str) {
	if ([str isKindOfClass:NSAttributedString.class]) return [(NSAttributedString *)str string] ?: @"";
	return [str isKindOfClass:NSString.class] ? (NSString *)str : @"";
}
- (void)insertText:(id)str replacementRange:(NSRange)r { (void)r; // a copy: AppKit may pass its own marked string, which is cleared next
	NSString *t = [NSString stringWithString:str_of(str)];
	[marked setString:@""]; [self putText:t];
}
- (void)setMarkedText:(id)str selectedRange:(NSRange)sr replacementRange:(NSRange)rr { (void)sr; (void)rr;
	[marked setString:str_of(str)];
}
- (void)unmarkText { // Apple: the marked text stays as if inserted, so it is text, once
	NSString *t = marked.length ? [NSString stringWithString:marked] : nil; [marked setString:@""]; if (t) [self putText:t];
}
- (BOOL)hasMarkedText { return marked.length > 0; }
- (NSRange)markedRange { return marked.length ? NSMakeRange(0, marked.length) : NSMakeRange(NSNotFound, 0); }
- (NSRange)selectedRange { return NSMakeRange(0, 0); }
- (NSAttributedString *)attributedSubstringForProposedRange:(NSRange)r actualRange:(NSRangePointer)a { (void)r; (void)a; return nil; }
- (NSArray<NSAttributedStringKey> *)validAttributesForMarkedText { return @[]; }
- (NSRect)firstRectForCharacterRange:(NSRange)r actualRange:(NSRangePointer)a { (void)r; (void)a; return [self.window convertRectToScreen:[self convertRect:NSMakeRect(0, 0, 1, 1) toView:nil]]; }
- (NSUInteger)characterIndexForPoint:(NSPoint)p { (void)p; return 0; }
- (void)doCommandBySelector:(SEL)sel { (void)sel; if (inKey) dhi_im_command(&im); } // the key was not used: it goes on as a key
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
		else {
			(void)[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyUp handler:^NSEvent *(NSEvent *e) { // a key-up with Command held does not reach the view
				NSWindow *kw = NSApp.keyWindow; NSView *v = kw.contentView; BOOL ours = [v isKindOfClass:DHSView.class] && (!e.window || e.window == kw);
				if (dhi_forward_keyup(e.type == NSEventTypeKeyUp, e.modifierFlags, ours)) [(DHSView *)v keyUp:e];
				return e;
			}];
			(void)[NSNotificationCenter.defaultCenter addObserverForName:NSTextInputContextKeyboardSelectionDidChangeNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
				(void)n; static BOOL in_change = NO;
				if (in_change || !NSApp.active) return;
				NSWindow *kw = NSApp.keyWindow; NSView *v = kw.contentView;
				if (![v isKindOfClass:DHSView.class]) return;
				DHSView *dv = (DHSView *)v;
				DHSWindow *s = dv->o;
				if (!s || s->dropText) return;
				in_change = YES;
				@try {
					[dv commitText];
					if (kw.keyWindow && NSApp.active && dv->o && !dv->o->dropText) [dv.inputContext activate];
				} @finally {
					in_change = NO;
				}
			}];
		}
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
		DHSView *v = [[DHSView alloc] initWithFrame:r]; v->o = o; v->marked = [NSMutableString new]; v->texts = [NSMutableArray new];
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
		o->dropText = 0;
		if (o->popup) { if (popup_ok(o)) [o->nsw orderFrontRegardless]; else [o windowShouldClose:o->nsw]; break; }
		if (!activates) { typed_to = o; [o->nsw orderFrontRegardless]; break; }
		// The program takes the front once, for its first window. After that only the user brings it back: a program that shows a window while
		// the user is in another one gets it among its own windows, behind those of the program in front, and the keyboard stays there.
		if (left) { [o->nsw orderFront:nil]; break; }
		[o->nsw makeKeyAndOrderFront:nil];
		if (!entered) { entered = 1; [NSApp activateIgnoringOtherApps:YES]; }
		break;
	case DH_WSET_HIDE: o->dropText = 1; [o->view commitText]; [o->nsw orderOut:nil]; popups_check(); break; // the guest has hidden it: late text would land in its key window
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
