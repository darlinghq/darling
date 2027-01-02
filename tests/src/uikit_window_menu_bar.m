/* Copyright (C) 2026 Lubos Dolezel
 *
 * A Mac Catalyst window follows AppKit's rule for a full-size content view: it has no menu strip where the window system
 * places a menu bar, and keeps one as a row above the content where the strip is the only menu. */
#import <UIKit/UIKit.h>
#import <AppKit/NSToolbar.h>
#import <CoreFoundation/CoreFoundation.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <math.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)
#define EQUAL(a, b) do { double x_ = (a), y_ = (b); \
	if (fabs(x_ - y_) > 0.01) { printf("FAIL line %d: %s is %g, not %g\n", __LINE__, #a, x_, y_); failures++; } } while (0)

static id application(void)
{
	return ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"NSApplication"), sel_registerName("sharedApplication"));
}

static BOOL isShown(id window)
{
	return [[window valueForKey:@"visible"] boolValue];
}

static BOOL hasMainMenu(id window)
{
	return ((BOOL (*)(id, SEL))objc_msgSend)(window, sel_registerName("hasMainMenu"));
}

static BOOL classHasMainMenu(Class cls, NSUInteger mask)
{
	return ((BOOL (*)(id, SEL, NSUInteger))objc_msgSend)(cls, sel_registerName("hasMainMenuForStyleMask:"), mask);
}

static CGRect rectOf(id object, NSString *key) { return [[object valueForKeyPath:key] CGRectValue]; }

static id visibleStrip(id window)
{
	for (id view in [window valueForKeyPath:@"contentView.superview.subviews"])
		if ([view isKindOfClass:NSClassFromString(@"NSMainMenuView")] && ![[view valueForKey:@"hidden"] boolValue])
			return view;
	return nil;
}

@interface Delegate : UIResponder <UIApplicationDelegate, NSToolbarDelegate>
@property (nonatomic, strong) UIWindow *window;
@end

@implementation Delegate

- (NSArray *)toolbarDefaultItemIdentifiers:(NSToolbar *)toolbar { return @[NSToolbarFlexibleSpaceItemIdentifier]; }
- (NSArray *)toolbarAllowedItemIdentifiers:(NSToolbar *)toolbar { return [self toolbarDefaultItemIdentifiers:toolbar]; }

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
	_window = [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 800, 600)];
	_window.rootViewController = [UIViewController new];
	[_window makeKeyAndVisible];
	[self performSelector:@selector(run) withObject:nil afterDelay:1];
	return YES;
}

- (void)settle
{
	[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
	[_window layoutIfNeeded];
}

/* The window's frame is the content, and the strip above it where there is one. */
- (void)checkGeometry:(id)window strip:(BOOL)strip
{
	CGRect content = rectOf(window, @"contentView.frame");
	CGFloat menuHeight = ((CGFloat (*)(id, SEL))objc_msgSend)(NSClassFromString(@"NSMainMenuView"), sel_registerName("menuHeight"));
	EQUAL(content.size.width, _window.bounds.size.width);
	EQUAL(content.size.height, _window.bounds.size.height);
	EQUAL(rectOf(window, @"frame").size.height, content.size.height + (strip ? menuHeight : 0));
	CHECK(hasMainMenu(window) == strip);
	CHECK((visibleStrip(window) != nil) == strip);
	if (strip && visibleStrip(window) != nil) {
		CGRect row = rectOf(visibleStrip(window), @"frame");
		EQUAL(row.origin.y, CGRectGetMaxY(content));
		EQUAL(row.size.height, menuHeight);
	}
}

- (void)run
{
	id window = nil;
	for (id candidate in [application() valueForKey:@"windows"])
		if (isShown(candidate))
			window = candidate;
	BOOL (*places)(void) = dlsym(RTLD_DEFAULT, "_CGSNativeConnectionPlacesMenuBar");
	if (window == nil || places == NULL || [[application() valueForKeyPath:@"mainMenu.numberOfItems"] integerValue] == 0) {
		printf("FAIL: no window, menu or backend\n");
		_exit(1);
	}
	BOOL onlyMenu = !places();
	printf("the strip %s the only menu\n", onlyMenu ? "is" : "is not");

	NSUInteger mask = [[window valueForKey:@"styleMask"] unsignedIntegerValue];
	CHECK(classHasMainMenu([window class], mask) == classHasMainMenu(NSClassFromString(@"NSWindow"), mask));
	CHECK(classHasMainMenu([window class], mask) == onlyMenu);
	for (id shown in [application() valueForKey:@"windows"])
		if (isShown(shown))
			CHECK(hasMainMenu(shown) == onlyMenu);
	/* Where the strip is gone, the menu is in the bar along the top of the screen. */
	Class controller = NSClassFromString(@"NSMenuBarController");
	CHECK(controller != Nil);
	CHECK(((BOOL (*)(id, SEL))objc_msgSend)(controller, sel_registerName("menuBarCoversScreen")) == !onlyMenu);

	[self checkGeometry:window strip:onlyMenu];
	EQUAL(_window.safeAreaInsets.top, 0);

	NSToolbar *toolbar = [[NSToolbar alloc] initWithIdentifier:@"toolbar"];
	toolbar.delegate = self;
	_window.windowScene.titlebar.titleVisibility = UITitlebarTitleVisibilityHidden;
	_window.windowScene.titlebar.toolbarStyle = UITitlebarToolbarStyleUnified;
	_window.windowScene.titlebar.toolbar = toolbar;
	[self settle];
	[self checkGeometry:window strip:onlyMenu];
	/* The strip is above the content, so only the toolbar covers it. */
	EQUAL(_window.safeAreaInsets.top, 52);

	printf(failures ? "%d FAILED\n" : "ALL PASSED\n", failures);
	fflush(stdout);
	_exit(failures != 0);
}

@end

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	/* Strips in every window that can carry one, also where the desktop has a global menu. */
	CFPreferencesSetAppValue(CFSTR("DarlingMenuBarStyle"), CFSTR("window"), kCFPreferencesCurrentApplication);
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"Delegate");
	}
}
