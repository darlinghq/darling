// SPDX-License-Identifier: GPL-3.0-only
// dh_window_menu: see dh_window_menu.h. ARC. lock guards the state and the waiting menu; AppKit is touched on main only.
#include "dh_window_menu.h"
#include <os/lock.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dh_log.h"
#include "dh_menu_proto.h"
#include "dh_menu_state.h"

enum { NAME_MAX_BYTES = 64 };
static const double apply_gap = 0.25; // seconds between two menus: a guest that sends more gets only its newest shown

static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
static dhm_state st;            // under lock
static void *waiting;           // under lock: a copy of the newest menu that main has not built yet
static uint32_t waiting_serial;
static dhs_menu_event tell;     // under lock, as st.owner
static int queued;              // under lock: main will come
static NSString *name = @"Darling program"; // main, and before the loop
static int open_menus;          // main: the user has a menu open, so it stays as it is
static double last;             // main: when the last menu was built
static NSAlert *question __attribute__((unused)); // main
#ifndef DHS_BEEP // a test counts instead
#define DHS_BEEP() NSBeep()
#endif

static void apply(void);
static uint64_t now_ns(void) { return clock_gettime_nsec_np(CLOCK_UPTIME_RAW); }

static int send_event(uint32_t type, uint32_t code, int32_t x) { // under lock
	uint64_t t = now_ns();
	dh_event e = { .type = type, .code = code, .x = x, .time_lo = (uint32_t)t, .time_hi = (uint32_t)(t >> 32) };
	if (st.owner && tell) tell((void *)st.owner, &e);
	return st.owner != NULL;
}
static void end_guest(const char *why) { // dh-run ends the guest when its provider is gone
	dh_log("dh-provider: %s, the program is ended\n", why);
	(void)dh_log_flush(200);
	_exit(0);
}

@interface DHSMenuTarget : NSObject <NSApplicationDelegate>
@end
static DHSMenuTarget *target;

@implementation DHSMenuTarget
- (void)chosen:(NSMenuItem *)i { // its number is the tag, the serial of its menu the represented object
	os_unfair_lock_lock(&lock);
	int ok = dhm_choice_ok(&st) && [i.representedObject unsignedIntValue] == st.shown;
	if (ok) send_event(DH_EV_MENU, (uint32_t)i.tag, (int32_t)st.shown);
	os_unfair_lock_unlock(&lock);
	if (!ok) DHS_BEEP(); // the program has sent a newer menu since: the choice is not for it, and the user hears that
}
- (void)quit:(id)s {
	(void)s;
	os_unfair_lock_lock(&lock);
	dhm_action a = dhm_quit(&st, now_ns());
	if (a == DHM_TELL_GUEST) send_event(DH_EV_QUIT, 0, 0);
	os_unfair_lock_unlock(&lock);
	if (a == DHM_TELL_GUEST) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)DHM_QUIT_WAIT_NS), dispatch_get_main_queue(), ^{
		os_unfair_lock_lock(&lock);
		dhm_action t = dhm_tick(&st, now_ns());
		os_unfair_lock_unlock(&lock);
		if (t == DHM_ASK_USER) [self ask:@"It does not answer. Unsaved work is lost."];
	});
	if (a == DHM_ASK_USER) [self ask:@"Unsaved work is lost."];
}
- (void)ask:(NSString *)why {
#ifdef DHS_ASK // a test answers by itself
	if (DHS_ASK(why)) end_guest("the user chose End Now");
#else
	if (!question) {
		question = [NSAlert new];
		question.messageText = [NSString stringWithFormat:@"End %@ now?", name]; question.informativeText = why;
		[question addButtonWithTitle:@"Cancel"]; [question addButtonWithTitle:@"End Now"];
		NSModalResponse r = [question runModal];
		question = nil;
		if (r == NSAlertSecondButtonReturn) end_guest("the user chose End Now");
	}
#endif
}
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)a { (void)a; [self quit:nil]; return NSTerminateCancel; }
@end

static NSString *text_of(const uint8_t *t, uint32_t n) {
	uint8_t c[DHW_MENU_TITLE]; uint32_t k = dhw_title_clean(t, n, c, sizeof c);
	NSString *s = [[NSString alloc] initWithBytes:c length:k encoding:NSUTF8StringEncoding];
	return n && !s.length ? @"?" : s ?: @"?"; // a title of hidden characters only is not shown as nothing
}
static NSMenu *new_menu(NSString *title) { NSMenu *m = [[NSMenu alloc] initWithTitle:title]; m.autoenablesItems = NO; return m; }

static void own_items(NSMenu *m) { // what the guest cannot change
	if (m.numberOfItems) [m addItem:NSMenuItem.separatorItem];
	struct { NSString *title; SEL act; NSString *key; NSEventModifierFlags mods; id to; } t[] = {
		{ [@"Hide " stringByAppendingString:name], @selector(hide:), @"h", NSEventModifierFlagCommand, NSApp },
		{ @"Hide Others", @selector(hideOtherApplications:), @"h", NSEventModifierFlagCommand | NSEventModifierFlagOption, NSApp },
		{ @"Show All", @selector(unhideAllApplications:), @"", 0, NSApp }, { nil, NULL, nil, 0, nil },
		{ [@"Quit " stringByAppendingString:name], @selector(quit:), @"q", NSEventModifierFlagCommand, target } };
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		if (!t[i].title) { [m addItem:NSMenuItem.separatorItem]; continue; }
		NSMenuItem *n = [m addItemWithTitle:t[i].title action:t[i].act keyEquivalent:t[i].key];
		n.keyEquivalentModifierMask = t[i].mods; n.target = t[i].to;
	}
}

static NSMenu *plain_menu(void) { // while the program has given no menu: Hide and Quit must always be there
	NSMenu *bar = new_menu(@""), *first = new_menu(name);
	[bar addItemWithTitle:name action:NULL keyEquivalent:@""].submenu = first;
	own_items(first);
	return bar;
}

NSMenu *dhs_menu_build(const void *body, uint32_t serial) {
	const dhw_menu_body *b = body; const dhw_menu_item *it = (const dhw_menu_item *)(b + 1); const uint8_t *text = (const uint8_t *)(it + b->count);
	if (!target) target = [DHSMenuTarget new];
	NSMenu *bar = new_menu(@""), *first = new_menu(name);
	NSMenuItem *f = [bar addItemWithTitle:name action:NULL keyEquivalent:@""]; f.submenu = first;
	NSMutableArray *menus = [NSMutableArray arrayWithCapacity:b->count]; // by entry; NSNull for what has no menu
	int have_first = 0;
	for (uint32_t i = 0; i < b->count; i++) {
		const dhw_menu_item *m = &it[i]; NSMenu *in = m->parent ? menus[m->parent - 1] : bar;
		if (!m->parent && !have_first) { have_first = 1; [menus addObject:first]; continue; } // the guest's own application menu goes into ours
		if (m->kind == DHW_MK_SEPARATOR) { [in addItem:NSMenuItem.separatorItem]; [menus addObject:NSNull.null]; continue; }
		NSMenuItem *n = [in addItemWithTitle:text_of(text + m->title_off, m->title_len) action:NULL keyEquivalent:@""];
		n.enabled = !!(m->state & DHW_MS_ENABLED);
		n.state = m->state & DHW_MS_CHECKED ? NSControlStateValueOn : m->state & DHW_MS_MIXED ? NSControlStateValueMixed : NSControlStateValueOff;
		if (m->kind == DHW_MK_SUBMENU) { NSMenu *sub = new_menu(n.title); n.submenu = sub; [menus addObject:sub]; continue; }
		[menus addObject:NSNull.null];
		n.target = target; n.action = @selector(chosen:); n.tag = (NSInteger)m->number; n.representedObject = @(serial);
		uint32_t key = m->key, mods = m->mods;
		if (!key || dhw_menu_key_reserved(key, mods)) continue;
		dhw_menu_key_plain(&key, &mods);
		n.keyEquivalent = [[NSString alloc] initWithBytes:&key length:4 encoding:NSUTF32LittleEndianStringEncoding] ?: @"";
		n.keyEquivalentModifierMask = NSEventModifierFlagCommand | (mods & DH_MOD_SHIFT ? NSEventModifierFlagShift : 0) | (mods & DH_MOD_CTRL ? NSEventModifierFlagControl : 0) | (mods & DH_MOD_ALT ? NSEventModifierFlagOption : 0);
	}
	own_items(first);
	return bar;
}

static void apply_soon(double s) { dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(s * 1e9)), dispatch_get_main_queue(), ^{ apply(); }); }
static void apply(void) { // main; queued stays set until the newest menu stands
	double t = now_ns() / 1e9;
	if (open_menus) return; // the end of the tracking comes here again
	if (t - last < apply_gap) { apply_soon(apply_gap - (t - last)); return; }
	os_unfair_lock_lock(&lock);
	void *b = waiting; uint32_t s = waiting_serial; int gone = !st.owner;
	waiting = NULL; queued = 0;
	os_unfair_lock_unlock(&lock);
	if (gone) { free(b); NSApp.mainMenu = plain_menu(); return; }
	if (!b) return;
	NSMenu *m = dhs_menu_build(b, s);
	free(b);
	NSApp.mainMenu = m;
	last = now_ns() / 1e9; // after the work, so that a menu that is slow to build leaves main its time
	os_unfair_lock_lock(&lock);
	if (st.owner) st.shown = s; // a newer one may be waiting already: then no choice counts until it stands
	os_unfair_lock_unlock(&lock);
}
static void want_apply(void) { // under lock
	if (queued) return;
	queued = 1;
	dispatch_async(dispatch_get_main_queue(), ^{ apply(); });
}

int32_t dhs_menu(void *who, dhs_menu_event event, const void *body, uint32_t size, uint32_t *serial) {
	void *c = malloc(size);
	if (!c) return DH_E_PROVIDER;
	memcpy(c, body, size);
	os_unfair_lock_lock(&lock);
	*serial = dhm_accept(&st, who);
	if (*serial) { void *old = waiting; waiting = c; c = old; waiting_serial = *serial; tell = event; want_apply(); }
	os_unfair_lock_unlock(&lock);
	free(c);
	return *serial ? DH_OK : DH_E_LIMIT;
}
int32_t dhs_menu_answer(void *who, uint32_t asking) {
	os_unfair_lock_lock(&lock);
	int ok = dhm_answer(&st, who, !!asking);
	os_unfair_lock_unlock(&lock);
	return ok ? DH_OK : DH_E_INVAL;
}
void dhs_menu_gone(void *who) {
	os_unfair_lock_lock(&lock);
	void *b = NULL;
	if (dhm_gone(&st, who)) { b = waiting; waiting = NULL; tell = NULL; want_apply(); }
	os_unfair_lock_unlock(&lock);
	free(b);
}
void dhs_menu_full(void *who) { (void)who; dispatch_async(dispatch_get_main_queue(), ^{ DHS_BEEP(); }); }

void dhs_menu_name(const char *utf8) {
	uint8_t c[NAME_MAX_BYTES]; uint32_t n = utf8 ? (uint32_t)strnlen(utf8, 4096) : 0;
	if (!n || !dhw_utf8_ok((const uint8_t *)utf8, n) || !(n = dhw_title_clean((const uint8_t *)utf8, n, c, sizeof c))) return;
	name = [[[NSString alloc] initWithBytes:c length:n encoding:NSUTF8StringEncoding] stringByAppendingString:@" (Darling)"];
}
void dhs_menu_start(void) {
	if (!target) target = [DHSMenuTarget new];
	NSApp.delegate = target;
	// AppKit takes the title of the first menu from the process, whatever the item says.
	NSProcessInfo.processInfo.processName = name;
	NSMutableDictionary *info = (NSMutableDictionary *)NSBundle.mainBundle.infoDictionary;
	if ([info isKindOfClass:NSMutableDictionary.class]) info[@"CFBundleName"] = name;
	NSApp.mainMenu = plain_menu();
	NSNotificationCenter *c = NSNotificationCenter.defaultCenter;
	(void)[c addObserverForName:NSMenuDidBeginTrackingNotification object:nil queue:nil usingBlock:^(NSNotification *n) { if (n.object == NSApp.mainMenu) open_menus = 1; }];
	(void)[c addObserverForName:NSMenuDidEndTrackingNotification object:nil queue:nil usingBlock:^(NSNotification *n) {
		if (n.object != NSApp.mainMenu || !open_menus) return;
		open_menus = 0;
		apply_soon(0); // after the chosen item was sent
	}];
}
