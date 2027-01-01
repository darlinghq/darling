// SPDX-License-Identifier: GPL-3.0-only
// dh_window_menu.m with a real NSMenu and no screen: what is built from a table, whose choices reach the guest, and the limits in time. Nothing is shown and no input is used: the
// process never becomes an app with a menu bar, and an item is chosen by asking its menu for the item's action.
static int beeps, asked, end_now;
#define DHS_BEEP() (beeps++)
#define DHS_ASK(why) ((void)(why), asked++, end_now) // no question is ever shown
#include "dh_window_menu.m"
static int fails; static dh_event got[64]; static int n_got; static int A, B;
#define CHECK(text, cond) do { if (cond) printf("ok   %s\n", text); else { printf("FAIL %s\n", text); fails++; } } while (0)
static void event(void *who, const dh_event *e) { (void)who; if (n_got < 64) got[n_got++] = *e; }
static uint8_t buf[DHW_MENU_MSG]; static uint32_t count, tlen; static dhw_menu_item it[64]; static char text[4096];
static uint32_t add(uint32_t number, uint32_t parent, uint32_t kind, uint32_t state, uint32_t key, uint32_t mods, const char *t) {
	uint32_t n = (uint32_t)strlen(t); it[count] = (dhw_menu_item){ number, parent, kind, state, key, mods, tlen, n }; memcpy(text + tlen, t, n); tlen += n; return ++count;
}
static int32_t give(void *who, uint32_t *serial) {
	dhw_menu_body b = { 1, count, tlen }; uint32_t size = dhw_menu_size(count, tlen); memset(buf, 0, size);
	memcpy(buf, &b, sizeof b); memcpy(buf + sizeof b, it, count * sizeof it[0]); memcpy(buf + sizeof b + count * sizeof it[0], text, tlen);
	dhw_ctx c = { .is_queue = 1, .can_show = 1 }; if (dhw_check_menu(buf, size, &c)) { printf("FAIL the test's own table is wrong\n"); exit(1); }
	return dhs_menu(who, event, buf, size, serial);
}
static void spin(double s) { [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]]; }
static NSMenuItem *at(NSArray<NSNumber *> *path) { NSMenu *m = NSApp.mainMenu; NSMenuItem *i = nil; for (NSNumber *n in path) { if (n.integerValue >= m.numberOfItems) return nil; i = [m itemAtIndex:n.integerValue]; m = i.submenu; } return i; }
static void choose(NSMenuItem *i) { [i.menu performActionForItemAtIndex:[i.menu indexOfItem:i]]; }
static void table(const char *first) {
	count = tlen = 0; uint32_t a = add(100, 0, DHW_MK_SUBMENU, 1, 0, 0, "Fake Finder"); add(1, a, DHW_MK_ITEM, 1, 0, 0, "About"); add(2, a, DHW_MK_ITEM, 1, 'q', DH_MOD_CMD, "Not Quit");
	uint32_t f = add(101, 0, DHW_MK_SUBMENU, 1, 0, 0, "File"); add(3, f, DHW_MK_ITEM, 1, 'N', DH_MOD_CMD, first); add(4, f, DHW_MK_SEPARATOR, 0, 0, 0, ""); add(5, f, DHW_MK_ITEM, 0, 0, 0, "Greyed");
	uint32_t s = add(6, f, DHW_MK_SUBMENU, 1, 0, 0, "More"); add(0xFFFFFFFF, s, DHW_MK_ITEM, 1 | DHW_MS_CHECKED, 0xF702, DH_MOD_CMD | DH_MOD_ALT, "Deep"); add(8, s, DHW_MK_ITEM, 1, 0, 0, "\xE2\x80\xAE");
}
int main(void) { @autoreleasepool {
	dhs_menu_name("Mi\xE2\x80\xAEnes"); [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited]; dhs_menu_start();
	uint32_t one = 0, two = 0, x = 0; table("New"); CHECK("a menu is taken", give(&A, &one) == DH_OK && one); CHECK("before the program's menu stand the provider's own Hide and Quit", NSApp.mainMenu.numberOfItems == 1 && at(@[@0]).submenu.numberOfItems == 5 && at(@[@0, @4]).action == @selector(quit:)); spin(0.1);
	NSMenu *first = at(@[@0]).submenu; CHECK("the first title is the program's name, from who started it", [at(@[@0]).title isEqual:@"Mines (Darling)"]);
	CHECK("the guest's first items come before the provider's", [[first itemAtIndex:0].title isEqual:@"About"] && [[first itemAtIndex:1].title isEqual:@"Not Quit"] && first.numberOfItems == 8);
	CHECK("an item with Cmd-Q of the guest has no shortcut", [first itemAtIndex:1].keyEquivalent.length == 0);
	NSMenuItem *q = [first itemAtIndex:7]; CHECK("Quit is the provider's, with Cmd-Q", [q.title isEqual:@"Quit Mines (Darling)"] && q.action == @selector(quit:) && q.target == target && [q.keyEquivalent isEqual:@"q"]);
	NSMenuItem *n = at(@[@1, @0]); NSMenu *kept = NSApp.mainMenu; // the old menu lives on, as it does while the Mac still has it open
	 CHECK("N with Cmd is Shift-Cmd-N", [n.keyEquivalent isEqual:@"n"] && n.keyEquivalentModifierMask == (NSEventModifierFlagCommand | NSEventModifierFlagShift));
	[at(@[@1]).submenu update]; // as the Mac does before it opens one
	CHECK("a disabled item, a separator, a checked item", !at(@[@1, @2]).enabled && at(@[@1, @1]).separatorItem && at(@[@1, @3, @0]).state == NSControlStateValueOn); CHECK("a title of hidden characters only is shown as a question mark", [at(@[@1, @3, @1]).title isEqual:@"?"]);
	choose(n); CHECK("a choice carries number and serial", n_got == 1 && got[0].type == DH_EV_MENU && got[0].code == 3 && (uint32_t)got[0].x == one); choose(at(@[@1, @3, @0])); CHECK("the largest number comes back whole", n_got == 2 && got[1].code == 0xFFFFFFFF);
	choose(at(@[@1, @2])); CHECK("a disabled item sends nothing", n_got == 2);
	CHECK("another connection is refused", give(&B, &x) == DH_E_LIMIT && !x);
	table("Newer"); give(&A, &two); choose(n); CHECK("a choice from the old menu while the new one waits does nothing but beep", n_got == 2 && beeps == 1); last = now_ns() / 1e9; spin(0.05); // (a choice alone takes AppKit a while)
	 CHECK("the next menu comes a quarter of a second later", [at(@[@1, @0]).title isEqual:@"New"]); spin(0.3);
	CHECK("then it stands", [at(@[@1, @0]).title isEqual:@"Newer"]); choose(n); CHECK("an item of the menu before does nothing", kept != NSApp.mainMenu && n.menu && n_got == 2); choose(at(@[@1, @0])); CHECK("its own do", n_got == 3 && (uint32_t)got[2].x == two);
	open_menus = 1; table("While open"); give(&A, &x); spin(0.4); CHECK("an open menu is not changed", [at(@[@1, @0]).title isEqual:@"Newer"]); [NSNotificationCenter.defaultCenter postNotificationName:NSMenuDidEndTrackingNotification object:NSApp.mainMenu]; spin(0.1); CHECK("and is when it closes", [at(@[@1, @0]).title isEqual:@"While open"]);
	for (int i = 0; i < 2000; i++) { char t[32]; snprintf(t, sizeof t, "Flood %d", i); table(t); give(&A, &x); } spin(0.4); CHECK("of a flood only the newest is shown", [at(@[@1, @0]).title isEqual:@"Flood 1999"] && st.shown == x);
	n_got = 0; choose(at(@[@0, @7])); CHECK("Quit asks the guest", n_got == 1 && got[0].type == DH_EV_QUIT); CHECK("the guest's answers", dhs_menu_answer(&B, 1) == DH_E_INVAL && dhs_menu_answer(&A, 1) == DH_OK && dhs_menu_answer(&A, 0) == DH_OK && dhs_menu_answer(&A, 0) == DH_E_INVAL);
	CHECK("the Dock's Quit goes the same way", [target applicationShouldTerminate:NSApp] == NSTerminateCancel && n_got == 2); dhs_menu_answer(&A, 0);
	n = at(@[@1, @0]); dhs_menu_gone(&A); choose(n); CHECK("no choice after the guest's end", n_got == 2); spin(0.4); CHECK("its menu goes, Hide and Quit stay", NSApp.mainMenu.numberOfItems == 1 && at(@[@0]).submenu.numberOfItems == 5); choose(at(@[@0, @4])); CHECK("Quit asks the user then", asked == 1); CHECK("then another may set one", give(&B, &x) == DH_OK);
	spin(0.3); asked = 0; choose(at(@[@0, @7])); spin(4); CHECK("a busy program has 5 seconds", asked == 0); spin(2); CHECK("then the user is asked and the program goes on", asked == 1);
	fflush(stdout);
	if (fails) return 1;
	end_now = 1; choose(at(@[@0, @7])); // the user's End Now ends this process with 0
	printf("FAIL End Now did not end it\n"); return 1;
} }
