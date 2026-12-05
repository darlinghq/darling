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

// Contract tests of PreferencePanes.framework's NSPreferencePane.
// usage: preferencepanes <directory with Main.nib and Plain.nib> [output file]
// (the output file is for systems where `open` cannot redirect the output)
// Test fixtures: tests/preferencepanes (Main.xib and Plain.xib compiled with ibtool).
// Behaviour the header does not spell out is pinned from black-box runs of this
// test and of a probe on macOS 10.14.4 and 26.7.3 (this test builds and passes
// there, except for the nib cases on 32-bit i386 of 10.14.4, whose AppKit
// cannot load the fixtures). The nib outlet ownership blocks at the end pass on
// x86_64 10.14.4. On 26.7.3 everything passes except the two checks that the nib
// window is freed after the pane lets go of it (see there); Darling follows 10.14.4.
#import <Cocoa/Cocoa.h>
#import <PreferencePanes/PreferencePanes.h>
#import <objc/runtime.h>
#include <signal.h>
#include <unistd.h>

static int gFailures;
#define CHECK(cond, ...) do { \
	if (cond) printf("PASS: %s\n", #cond); \
	else { gFailures++; printf("FAIL: %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static NSMutableArray *gLog;

// LogPane records every call the framework makes on the pane
@interface LogPane : NSPreferencePane
{
	BOOL _overrideAssign;     // explicit instance variables: the 32-bit runtime does not synthesize them
	BOOL _laterReply;
	NSString *_nibNameOverride;
}
@property BOOL overrideAssign;
@property BOOL laterReply;
@property (copy) NSString *nibNameOverride;
@end

@implementation LogPane
@synthesize overrideAssign = _overrideAssign, laterReply = _laterReply, nibNameOverride = _nibNameOverride;
- (void)note:(NSString *)s { [gLog addObject:s]; }
- (NSView *)loadMainView { [self note:@"loadMainView"]; return [super loadMainView]; }
- (void)mainViewDidLoad { [self note:@"mainViewDidLoad"]; [super mainViewDidLoad]; }
- (NSString *)mainNibName { [self note:@"mainNibName"]; return self.nibNameOverride ? self.nibNameOverride : [super mainNibName]; }
- (void)assignMainView { [self note:@"assignMainView"]; if (!self.overrideAssign) [super assignMainView]; }
- (NSPreferencePaneUnselectReply)shouldUnselect { return self.laterReply ? NSUnselectLater : [super shouldUnselect]; }
- (void)setMainView:(NSView *)v { [self note:@"setMainView:"]; [super setMainView:v]; }
- (void)setInitialKeyView:(NSView *)v { [self note:@"setInitialKeyView:"]; [super setInitialKeyView:v]; }
@end

static NSString *LogString(void) { return [gLog componentsJoinedByString:@" "]; }

// Spies for the nib objects: the test swaps the class of an instance (no instance variables are
// added) to learn when it is freed.
static BOOL gWindowFreed;
static NSUInteger gKeyViewsFreed, gKeyViewsFreedBeforeWindow;

@interface SpyWindow : NSWindow
@end
@implementation SpyWindow
- (void)dealloc { gWindowFreed = YES; [super dealloc]; }
@end

@interface SpyButton : NSButton
@end
@implementation SpyButton
- (void)dealloc { gKeyViewsFreed++; if (!gWindowFreed) gKeyViewsFreedBeforeWindow++; [super dealloc]; }
@end

// An owner with the outlet instance variables of NSPreferencePane and nothing else
@interface PlainOwner : NSObject
{
	NSWindow *_window;
	NSView *_initialKeyView, *_firstKeyView, *_lastKeyView;
}
@end
@implementation PlainOwner
@end

// A pane that spies on the nib objects the moment loadMainView has connected them
@interface SpyPane : NSPreferencePane
@end
@implementation SpyPane
- (void)assignMainView
{
	[self spyOnNibObjects];
	[super assignMainView];
}
- (void)spyOnNibObjects
{
	object_setClass([self valueForKey:@"_window"], [SpyWindow class]);
	for (NSString *key in @[ @"_initialKeyView", @"_firstKeyView", @"_lastKeyView" ])
		object_setClass([self valueForKey:key], [SpyButton class]);
}
@end

static void OnCrash(int sig)
{
	static const char msg[] = "FAIL: crashed (an object was released more often than it was retained)\n";
	write(STDOUT_FILENO, msg, sizeof msg - 1);
	_exit(1);
}

static void Pump(void)
{
	for (int i = 0; i < 4; i++) {
		NSEvent *e = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:[NSDate dateWithTimeIntervalSinceNow:0.05] inMode:NSDefaultRunLoopMode dequeue:YES];
		if (e)
			[NSApp sendEvent:e];
	}
}

// Loads the fixture nib the way an application that keeps the top-level objects does; returns the array, retained
static NSArray *LoadTopLevelObjects(NSBundle *bundle, id owner)
{
	NSArray *objects = nil;
	@autoreleasepool {
		if (![bundle loadNibNamed:@"Main" owner:owner topLevelObjects:&objects])
			objects = nil;
		[objects retain];
	}
	return objects;
}

static NSBundle *MakeBundle(NSString *root, NSString *name, id mainNib, NSArray *nibs, BOOL localized)
{
	NSFileManager *fm = [NSFileManager defaultManager];
	NSString *b = [root stringByAppendingPathComponent:name];
	NSString *res = [b stringByAppendingPathComponent:@"Contents/Resources"];
	[fm createDirectoryAtPath:res withIntermediateDirectories:YES attributes:nil error:nil];
	NSMutableDictionary *d = [NSMutableDictionary dictionaryWithObjectsAndKeys:[@"org.darlinghq.test." stringByAppendingString:name], @"CFBundleIdentifier", name, @"CFBundleName", nil];
	if (mainNib)
		[d setObject:mainNib forKey:@"NSMainNibFile"];
	[d writeToFile:[b stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];
	for (NSArray *pair in nibs) { // @[source path, destination name]
		NSString *dir = localized ? [res stringByAppendingPathComponent:@"English.lproj"] : res;
		[fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
		[fm copyItemAtPath:pair[0] toPath:[dir stringByAppendingFormat:@"/%@.nib", pair[1]] error:nil];
	}
	return [NSBundle bundleWithPath:b];
}

@interface NotificationRecorder : NSObject
{
	NSMutableArray *_seen;
}
@property (retain) NSMutableArray *seen;
- (void)note:(NSNotification *)n;
@end
@implementation NotificationRecorder
@synthesize seen = _seen;
- (instancetype)init { if ((self = [super init])) _seen = [NSMutableArray new]; return self; }
- (void)note:(NSNotification *)n { [self.seen addObject:n]; }
@end

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc < 2) { fprintf(stderr, "usage: preferencepanes <fixtures dir>\n"); return 2; }
		setvbuf(stdout, NULL, _IONBF, 0);
		if (argc > 2)
			freopen(argv[2], "w", stdout);
		[NSApplication sharedApplication];
		gLog = [NSMutableArray new];
		NSString *fixtures = [NSString stringWithUTF8String:argv[1]];
		NSString *mainNib = [fixtures stringByAppendingPathComponent:@"Main.nib"];
		NSString *plainNib = [fixtures stringByAppendingPathComponent:@"Plain.nib"];
		NSString *tmp = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"preferencepanes-%d", getpid()]];
		[[NSFileManager defaultManager] createDirectoryAtPath:tmp withIntermediateDirectories:YES attributes:nil error:nil];

		// constants
		CHECK([NSPreferencePaneDoUnselectNotification isEqualToString:@"NSPreferencePaneDoUnselectNotification"], "value");
		CHECK([NSPreferencePaneCancelUnselectNotification isEqualToString:@"NSPreferencePaneCancelUnselectNotification"], "value");
		CHECK([NSPreferencePaneSwitchToPaneNotification isEqualToString:@"NSPreferencePaneSwitchToPaneNotification"], "value");
		CHECK([NSPreferencePrefPaneIsAvailableNotification isEqualToString:@"NSPreferencePrefPaneIsAvailableNotification"], "value");
		CHECK([NSPreferencePaneUpdateHelpMenuNotification isEqualToString:@"NSPreferencePaneUpdateHelpMenuNotification"], "value");
		CHECK([NSPrefPaneHelpMenuInfoPListKey isEqualToString:@"NSPrefPaneHelpAnchors"], "value");
		CHECK([NSPrefPaneHelpMenuTitleKey isEqualToString:@"title"], "value");
		CHECK([NSPrefPaneHelpMenuAnchorKey isEqualToString:@"anchor"], "value");
		CHECK(NSUnselectCancel == 0 && NSUnselectNow == 1 && NSUnselectLater == 2, "enum values");

		// instance layout of the header
		{
			unsigned n; Ivar *iv = class_copyIvarList([NSPreferencePane class], &n);
			NSMutableArray *names = [NSMutableArray array];
			for (unsigned i = 0; i < n; i++) [names addObject:[NSString stringWithUTF8String:ivar_getName(iv[i])]];
			free(iv);
			NSString *want = @"_window _initialKeyView _firstKeyView _lastKeyView _mainView _bundle _reserved1 _reserved2 _reserved3";
			CHECK([[names componentsJoinedByString:@" "] isEqualToString:want], "ivars: %s", [[names componentsJoinedByString:@" "] UTF8String]);
		}

		NSBundle *mainBundle = MakeBundle(tmp, @"main.bundle", @"Main", @[ @[ mainNib, @"Main" ], @[ plainNib, @"Plain" ], @[ mainNib, @"Alt" ] ], NO);

		// a fresh pane
		{
			LogPane *p = [[LogPane alloc] initWithBundle:mainBundle];
			CHECK(p.bundle == mainBundle, "bundle");
			CHECK(!p.isSelected, "selected");
			CHECK(p.autoSaveTextFields, "autoSaveTextFields default is YES");
			CHECK(p.shouldUnselect == NSUnselectNow, "default shouldUnselect is NSUnselectNow");
			CHECK(p.mainView == nil && p.initialKeyView == nil && p.firstKeyView == nil && p.lastKeyView == nil, "views unset");
			CHECK([[p mainNibName] isEqualToString:@"Main"], "mainNibName from NSMainNibFile");
			p.laterReply = YES;
			CHECK(p.shouldUnselect == NSUnselectLater, "override can answer NSUnselectLater");
		}

		// loadMainView with a nib
		{
			LogPane *p = [[LogPane alloc] initWithBundle:mainBundle];
			[gLog removeAllObjects];
			NSView *v = [p loadMainView];
			CHECK([LogString() isEqualToString:@"loadMainView mainNibName assignMainView setMainView: mainViewDidLoad"], "call order: %s", [LogString() UTF8String]);
			CHECK(v != nil && v == p.mainView, "loadMainView returns the main view");
			CHECK(NSEqualRects(v.frame, NSMakeRect(0, 0, 480, 270)), "frame of the nib's content view: %s", [NSStringFromRect(v.frame) UTF8String]);
			CHECK(v.superview == nil && v.window == nil, "main view is detached from the nib window");
			CHECK(v.subviews.count == 3, "subviews: %lu", (unsigned long)v.subviews.count);
			CHECK([(NSButton *)p.initialKeyView isKindOfClass:[NSButton class]] && [[(NSButton *)p.initialKeyView title] isEqualToString:@"Initial"], "initialKeyView outlet");
			CHECK([[(NSButton *)p.firstKeyView title] isEqualToString:@"First"], "firstKeyView outlet");
			CHECK([[(NSButton *)p.lastKeyView title] isEqualToString:@"Last"], "lastKeyView outlet");
			CHECK([p.initialKeyView isDescendantOf:v], "key views are subviews of the main view");
			CHECK([p valueForKey:@"_window"] == nil, "the nib window is released after assignMainView");
			CHECK(!p.isSelected, "loading does not select");
			NSView *v2 = [p loadMainView];
			CHECK(v2 != nil && v2 != v && v2 == p.mainView, "a second load makes a new view");
		}

		// a nib that does not connect the key views
		{
			NSBundle *b = MakeBundle(tmp, @"plain.bundle", @"Plain", @[ @[ plainNib, @"Plain" ] ], NO);
			LogPane *p = [[LogPane alloc] initWithBundle:b];
			NSView *v = [p loadMainView];
			CHECK(v != nil && v == p.mainView, "plain: main view");
			CHECK(p.initialKeyView == nil && p.firstKeyView == nil && p.lastKeyView == nil, "no default key views are invented");
		}

		// QUIRK test: no NSMainNibFile in the Info.plist
		{
			NSBundle *b = MakeBundle(tmp, @"nokey.bundle", nil, @[ @[ mainNib, @"Main" ] ], NO);
			LogPane *p = [[LogPane alloc] initWithBundle:b];
			CHECK([[p mainNibName] isEqualToString:@"Main"], "test_quirk_main_nib_name_defaults_to_main");
			CHECK([p loadMainView] == p.mainView && p.mainView != nil, "the default name finds Main.nib");
		}

		// nib names: the extension is not part of the name, localized nibs are found
		{
			NSBundle *b = MakeBundle(tmp, @"ext.bundle", @"Main.nib", @[ @[ mainNib, @"Main" ] ], NO);
			LogPane *p = [[LogPane alloc] initWithBundle:b];
			CHECK([[p mainNibName] isEqualToString:@"Main.nib"], "mainNibName is returned as given");
			[gLog removeAllObjects];
			NSView *v = [p loadMainView];
			CHECK(p.mainView == nil, "a name with extension finds no nib; main view stays unset");
			CHECK(v != nil && NSEqualRects(v.frame, NSZeroRect), "failure still returns a (empty) view");
			CHECK([LogString() rangeOfString:@"assignMainView"].location == NSNotFound && [LogString() rangeOfString:@"mainViewDidLoad"].location == NSNotFound, "failure: no assignMainView/mainViewDidLoad: %s", [LogString() UTF8String]);

			b = MakeBundle(tmp, @"loc.bundle", @"Main", @[ @[ mainNib, @"Main" ] ], YES);
			p = [[LogPane alloc] initWithBundle:b];
			CHECK([p loadMainView] == p.mainView && p.mainView != nil, "localized nib is found");

			b = MakeBundle(tmp, @"missing.bundle", @"Missing", @[], NO);
			p = [[LogPane alloc] initWithBundle:b];
			v = [p loadMainView];
			CHECK(p.mainView == nil && v != nil, "missing nib");
		}

		// subclass hooks
		{
			LogPane *p = [[LogPane alloc] initWithBundle:mainBundle];
			p.nibNameOverride = @"Alt";
			[gLog removeAllObjects];
			CHECK([p loadMainView] == p.mainView && p.mainView != nil, "mainNibName override decides the nib");

			p = [[LogPane alloc] initWithBundle:mainBundle];
			[gLog removeAllObjects];
			[p assignMainView];
			CHECK(p.mainView == nil, "assignMainView without a window leaves the main view unset");

			p = [[LogPane alloc] initWithBundle:mainBundle];
			p.overrideAssign = YES;
			[gLog removeAllObjects];
			NSView *v = [p loadMainView];
			CHECK(v == nil && [LogString() hasSuffix:@"assignMainView mainViewDidLoad"], "assign override that sets nothing: %s", [LogString() UTF8String]);
		}

		// selection state
		{
			LogPane *p = [[LogPane alloc] initWithBundle:mainBundle];
			[p willSelect];
			CHECK(!p.isSelected, "willSelect");
			[p didSelect];
			CHECK(p.isSelected, "didSelect selects");
			[p willUnselect];
			CHECK(p.isSelected, "willUnselect");
			[p didUnselect];
			CHECK(!p.isSelected, "didUnselect deselects");
		}

		// setters
		{
			LogPane *p = [[LogPane alloc] initWithBundle:mainBundle];
			NSView *a = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 10, 20)];
			p.mainView = a;
			p.firstKeyView = a;
			p.initialKeyView = nil;
			CHECK(p.mainView == a && p.firstKeyView == a && p.initialKeyView == nil, "key view and main view setters");
		}

		// notifications
		{
			LogPane *p = [[LogPane alloc] initWithBundle:mainBundle];
			NotificationRecorder *r = [NotificationRecorder new];
			NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
			NSArray *names = @[ NSPreferencePaneDoUnselectNotification, NSPreferencePaneCancelUnselectNotification, NSPreferencePaneUpdateHelpMenuNotification ];
			for (NSString *n in names)
				[nc addObserver:r selector:@selector(note:) name:n object:nil];

			[p replyToShouldUnselect:YES];
			CHECK(r.seen.count == 1 && [[r.seen[0] name] isEqualToString:NSPreferencePaneDoUnselectNotification] && [r.seen[0] object] == p && [r.seen[0] userInfo] == nil, "replyToShouldUnselect:YES posts DoUnselect for the pane");
			[r.seen removeAllObjects];
			[p replyToShouldUnselect:NO];
			CHECK(r.seen.count == 1 && [[r.seen[0] name] isEqualToString:NSPreferencePaneCancelUnselectNotification] && [r.seen[0] object] == p, "replyToShouldUnselect:NO posts CancelUnselect for the pane");
			[r.seen removeAllObjects];

			NSArray *items = @[ @{ NSPrefPaneHelpMenuTitleKey: @"Help item", NSPrefPaneHelpMenuAnchorKey: @"anch" } ];
			[p updateHelpMenuWithArray:items];
			CHECK(r.seen.count == 1 && [r.seen[0] object] == items && [r.seen[0] userInfo] == nil, "test_quirk_update_help_menu_notification_object");
			[r.seen removeAllObjects];
			[p updateHelpMenuWithArray:nil];
			CHECK(r.seen.count == 1 && [r.seen[0] object] == nil, "update help menu with nil");
			[nc removeObserver:r];
		}

		// QUIRK test: a nib connects the outlets of a pane with a reference of the pane's own, because
		// the pane's instance variables are strong (object_setIvar retains on a pane, not on a plain
		// NSObject subclass). The retain counts of a plain owner are the baseline (one less each, on
		// macOS 10.14.4 and 26.7.3). The pane has no set_<outlet>: methods of its own to do it.
		{
			const char *outletSetters[] = { "set_window:", "set_initialKeyView:", "set_firstKeyView:", "set_lastKeyView:" };
			for (unsigned i = 0; i < sizeof outletSetters / sizeof *outletSetters; i++)
				CHECK(![NSPreferencePane instancesRespondToSelector:sel_registerName(outletSetters[i])], "NSPreferencePane does not respond to %s", outletSetters[i]);
			{
				PlainOwner *plain = [PlainOwner new];
				NSPreferencePane *owner = [[NSPreferencePane alloc] initWithBundle:mainBundle];
				NSView *v = [[NSView alloc] initWithFrame:NSZeroRect];
				long before = (long)CFGetRetainCount((CFTypeRef)v);
				object_setIvar(plain, class_getInstanceVariable([PlainOwner class], "_firstKeyView"), v);
				CHECK((long)CFGetRetainCount((CFTypeRef)v) == before, "test_quirk_nib_outlets_are_retained_by_the_pane: object_setIvar does not retain for a plain owner");
				object_setIvar(owner, class_getInstanceVariable([NSPreferencePane class], "_firstKeyView"), v);
				CHECK((long)CFGetRetainCount((CFTypeRef)v) == before + 1, "test_quirk_nib_outlets_are_retained_by_the_pane: object_setIvar retains for a pane");
				object_setIvar(owner, class_getInstanceVariable([NSPreferencePane class], "_firstKeyView"), nil);
				CHECK((long)CFGetRetainCount((CFTypeRef)v) == before, "test_quirk_nib_outlets_are_retained_by_the_pane: storing nil releases it again");
				[v release];
				[owner release];
				[plain release];
			}
		}
		{
			signal(SIGSEGV, OnCrash);
			signal(SIGBUS, OnCrash);
			LogPane *pane = [[LogPane alloc] initWithBundle:mainBundle];
			PlainOwner *plain = [PlainOwner new];
			[gLog removeAllObjects];
			NSArray *paneObjects = LoadTopLevelObjects(mainBundle, pane);
			NSArray *plainObjects = LoadTopLevelObjects(mainBundle, plain);
			NSWindow *paneWindow = [pane valueForKey:@"_window"], *plainWindow = [plain valueForKey:@"_window"];
			NSView *paneKey = [pane valueForKey:@"_firstKeyView"], *plainKey = [plain valueForKey:@"_firstKeyView"];
			CHECK(paneWindow && plainWindow && paneKey && plainKey, "the nib connected the outlets");
			if (paneWindow && plainWindow && paneKey && plainKey) {
				long wp = (long)CFGetRetainCount((CFTypeRef)paneWindow), wo = (long)CFGetRetainCount((CFTypeRef)plainWindow);
				long kp = (long)CFGetRetainCount((CFTypeRef)paneKey), ko = (long)CFGetRetainCount((CFTypeRef)plainKey);
				CHECK(wp == wo + 1, "test_quirk_nib_outlets_are_retained_by_the_pane: window retain count %ld, plain owner %ld", wp, wo);
				CHECK(kp == ko + 1, "test_quirk_nib_outlets_are_retained_by_the_pane: first key view retain count %ld, plain owner %ld", kp, ko);
			}
			CHECK([LogString() rangeOfString:@"setInitialKeyView:"].location == NSNotFound, "the nib does not go through the public key view setters: %s", [LogString() UTF8String]);
			[paneObjects release];
			[pane release];
			[plainObjects release];
			[plain release];
			Pump();
		}

		// A nib loaded with loadNibNamed:owner:topLevelObjects:, the top-level objects dropped and the pane
		// released afterwards, as an application that owns its panes does.
		{
			gWindowFreed = NO;
			gKeyViewsFreed = gKeyViewsFreedBeforeWindow = 0;
			LogPane *pane = [[LogPane alloc] initWithBundle:mainBundle];
			NSArray *objects = LoadTopLevelObjects(mainBundle, pane);
			CHECK(objects.count > 0 && [pane valueForKey:@"_window"] != nil, "pane nib loaded");
			object_setClass([pane valueForKey:@"_window"], [SpyWindow class]);
			for (NSString *key in @[ @"_initialKeyView", @"_firstKeyView", @"_lastKeyView" ]) {
				CHECK([[pane valueForKey:key] class] == [NSButton class], "key view outlet %s is an NSButton", [key UTF8String]);
				object_setClass([pane valueForKey:key], [SpyButton class]);
			}

			[objects release];
			Pump();
			CHECK(!gWindowFreed && gKeyViewsFreed == 0, "the pane keeps its nib objects alive after the top-level objects are dropped (window freed %d, key views freed %lu)", gWindowFreed, (unsigned long)gKeyViewsFreed);

			@autoreleasepool {
				[pane release];
				CHECK(gKeyViewsFreedBeforeWindow == 0, "the pane's release does not free key views of a window that is still alive (%lu)", (unsigned long)gKeyViewsFreedBeforeWindow);
				Pump();
				[NSApp updateWindows];
				Pump();
			}
			// macOS 10.14.4 frees the window here. macOS 26.7.3 does not: the fixture's window is visible after the
			// load, and AppKit keeps it alive past the release of the pane, and past -close; the same goes for
			// the check after the second load below. Darling follows 10.14.4.
			CHECK(gWindowFreed, "the nib window is freed once the pane is released and the application's window list let go of it");
			CHECK(gKeyViewsFreedBeforeWindow == 0 && gKeyViewsFreed == 3, "the key views follow the window: freed %lu, before the window %lu", (unsigned long)gKeyViewsFreed, (unsigned long)gKeyViewsFreedBeforeWindow);
		}

		// Loading a nib again into the same pane connects the outlets again: the pane lets go of the objects of
		// the first load, and only then.
		{
			gWindowFreed = NO;
			gKeyViewsFreed = gKeyViewsFreedBeforeWindow = 0;
			LogPane *pane = [[LogPane alloc] initWithBundle:mainBundle];
			NSArray *first = LoadTopLevelObjects(mainBundle, pane);
			NSWindow *firstWindow = [pane valueForKey:@"_window"];
			object_setClass(firstWindow, [SpyWindow class]);
			for (NSString *key in @[ @"_initialKeyView", @"_firstKeyView", @"_lastKeyView" ])
				object_setClass([pane valueForKey:key], [SpyButton class]);

			NSArray *second = LoadTopLevelObjects(mainBundle, pane);
			CHECK([pane valueForKey:@"_window"] != nil && [pane valueForKey:@"_window"] != firstWindow, "the second load connected a new window");
			CHECK(!gWindowFreed && gKeyViewsFreed == 0, "the first objects are still alive while their top-level array is (window freed %d, key views freed %lu)", gWindowFreed, (unsigned long)gKeyViewsFreed);

			@autoreleasepool {
				[first release];
				Pump();
				[NSApp updateWindows];
				Pump();
			}
			CHECK(gWindowFreed, "the pane let go of the window of the first load when the second load connected its outlet");
			CHECK(gKeyViewsFreedBeforeWindow == 0 && gKeyViewsFreed == 3, "the pane let go of the key views of the first load: freed %lu, before the window %lu", (unsigned long)gKeyViewsFreed, (unsigned long)gKeyViewsFreedBeforeWindow);

			@autoreleasepool {
				[second release];
				[pane release];
				Pump();
			}
		}

		// The loadMainView path takes the content view out of the nib window and clears _window. The nib's own
		// reference to its top-level window is not released by anyone (the pane's own reference is the one that
		// clearing _window gives up), so the window outlives the pane. macOS measured the same: the window is
		// still alive after the pane is freed. This pins that, and that releasing the pane releases nothing twice.
		{
			gWindowFreed = NO;
			gKeyViewsFreed = 0;
			SpyPane *pane = [[SpyPane alloc] initWithBundle:mainBundle];
			NSView *view = [pane loadMainView];
			CHECK(view != nil && view == pane.mainView && [pane valueForKey:@"_window"] == nil, "loadMainView with spies");
			CHECK(!gWindowFreed && gKeyViewsFreed == 0, "nothing is freed while the pane is alive (window %d, key views %lu)", gWindowFreed, (unsigned long)gKeyViewsFreed);
			@autoreleasepool {
				[pane release];
				Pump();
				[NSApp updateWindows];
				Pump();
			}
			CHECK(!gWindowFreed, "the nib window outlives the pane on the loadMainView path, as on macOS");
			CHECK([NSApp windows] != nil, "the window list is intact after the pane of the loadMainView path is released");
		}

		// Storing an outlet again with the pane as the only owner: the same value keeps it alive (the new
		// value is retained before the old one is released), nil over nil is harmless, nil releases the pane's reference exactly once.
		{
			gKeyViewsFreed = 0;
			gWindowFreed = YES; // the spy counts "before the window" only while it is NO
			LogPane *pane = [[LogPane alloc] initWithBundle:mainBundle];
			NSButton *button = [[NSButton alloc] initWithFrame:NSMakeRect(0, 0, 10, 10)];
			object_setClass(button, [SpyButton class]);
			[pane setValue:nil forKey:@"_firstKeyView"];
			[pane setValue:button forKey:@"_firstKeyView"];
			[button release];
			@autoreleasepool {
				[pane setValue:button forKey:@"_firstKeyView"];
				[pane setValue:button forKey:@"_firstKeyView"];
			}
			CHECK(gKeyViewsFreed == 0, "storing the same outlet value again does not free it (freed %lu)", (unsigned long)gKeyViewsFreed);
			@autoreleasepool { [pane setValue:nil forKey:@"_firstKeyView"]; }
			CHECK(gKeyViewsFreed == 1, "storing nil releases the pane's reference (freed %lu)", (unsigned long)gKeyViewsFreed);
			[pane release];
			CHECK(gKeyViewsFreed == 1, "the pane's dealloc releases nothing after the outlet was cleared (freed %lu)", (unsigned long)gKeyViewsFreed);
		}

		[[NSFileManager defaultManager] removeItemAtPath:tmp error:nil];
	}
	printf(gFailures ? "FAILED: %d\n" : "ALL PASSED\n", gFailures);
	return gFailures != 0;
}
