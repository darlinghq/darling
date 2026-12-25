/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * A second scene requested at run time, with its title bar, brought forward and destroyed, and the menu bar of such an
 * application.
 * The order of the delegate calls was observed with a Mac Catalyst app on macOS 26.7.3.  Needs a display.
 *
 * Build with the Info.plist embedded in the executable:
 *   -sectcreate __TEXT __info_plist uikit_scene_sessions.plist
 */
#import <UIKit/UIKit.h>
#include <objc/message.h>
#include <stdio.h>
#include <stdlib.h>

static NSMutableString *sLog;
static int sScenes, sFailures;

#define CHECK(c) do { if (!(c)) { sFailures++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

/* What happened since the last call, which is printed for the log of a failed run. */
static NSString *taken(void)
{
	NSString *result = [sLog stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
	[sLog setString:@""];
	printf("got '%s'\n", result.UTF8String);
	return result;
}

@interface SessionSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property (nonatomic, strong) UIWindow *window;
@property (nonatomic) int number;
@end
@implementation SessionSceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options
{
	self.number = ++sScenes;
	scene.title = [NSString stringWithFormat:@"%d", self.number];
	[sLog appendFormat:@"connect%d,%lu ", self.number, (unsigned long)options.userActivities.count];
	self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
	self.window.rootViewController = [UIViewController new];
	[self.window makeKeyAndVisible];
}
- (void)sceneWillEnterForeground:(UIScene *)scene { [sLog appendFormat:@"foreground%d ", self.number]; }
- (void)sceneDidBecomeActive:(UIScene *)scene { [sLog appendFormat:@"active%d ", self.number]; }
- (void)sceneWillResignActive:(UIScene *)scene { [sLog appendFormat:@"resign%d ", self.number]; }
- (void)sceneDidEnterBackground:(UIScene *)scene { [sLog appendFormat:@"background%d ", self.number]; }
- (void)sceneDidDisconnect:(UIScene *)scene { [sLog appendFormat:@"disconnect%d ", self.number]; }
@end

static UISceneSession *sessionTitled(NSString *title)
{
	for (UISceneSession *session in UIApplication.sharedApplication.openSessions)
		if ([session.scene.title isEqualToString:title])
			return session;
	return nil;
}

/* The titles of a menu of the menu bar, separators left out. */
static NSArray *menuTitles(NSString *title)
{
	id app = ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"NSApplication"), @selector(sharedApplication));
	NSArray *items = [[app valueForKey:@"mainMenu"] valueForKey:@"itemArray"];
	if (title == nil)
		return [items valueForKey:@"title"];
	for (id item in items)
		if ([[item valueForKey:@"title"] isEqualToString:title])
			return [[[item valueForKey:@"submenu"] valueForKey:@"itemArray"] valueForKey:@"title"];
	return nil;
}

/* The native windows that show, with what UITitlebar asked of them. */
static NSArray *nativeWindows(void)
{
	id app = ((id (*)(id, SEL))objc_msgSend)(NSClassFromString(@"NSApplication"), @selector(sharedApplication));
	NSMutableArray *windows = [NSMutableArray array];
	for (id window in [app valueForKey:@"windows"])
		if ([[window valueForKey:@"isVisible"] boolValue] && [[window valueForKey:@"title"] length] > 0)
			[windows addObject:window];
	return windows;
}

static id nativeWindowTitled(NSString *title)
{
	for (id window in nativeWindows())
		if ([[window valueForKey:@"title"] isEqualToString:title])
			return window;
	return nil;
}

static UIWindowScene *sceneTitled(NSString *title)
{
	return (UIWindowScene *)sessionTitled(title).scene;
}

@interface SessionAppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation SessionAppDelegate
- (UISceneConfiguration *)application:(UIApplication *)application configurationForConnectingSceneSession:(UISceneSession *)session
			      options:(UISceneConnectionOptions *)options
{
	UISceneConfiguration *configuration = [UISceneConfiguration configurationWithName:@"test" sessionRole:session.role];
	configuration.delegateClass = SessionSceneDelegate.class;
	return configuration;
}
- (void)application:(UIApplication *)application didDiscardSceneSessions:(NSSet<UISceneSession *> *)sessions
{
	[sLog appendFormat:@"discard%lu ", (unsigned long)sessions.count];
}
- (void)buildMenuWithBuilder:(id<UIMenuBuilder>)builder
{
	[super buildMenuWithBuilder:builder];
	if (builder.system != UIMenuSystem.mainSystem)
		return;
	/* Menus that the system has, though they may be empty, take what is put beside or into them. */
	[builder insertChildMenu:[UIMenu menuWithTitle:@"" image:nil identifier:nil options:UIMenuOptionsDisplayInline
		children:@[ [UIAction actionWithTitle:@"Spell More" image:nil identifier:nil handler:^(UIAction *a) {}] ]]
		atStartOfMenuForIdentifier:UIMenuSpelling];
	[builder insertSiblingMenu:[UIMenu menuWithTitle:@"Extra" children:@[ [UIAction actionWithTitle:@"Act" image:nil
		identifier:nil handler:^(UIAction *a) {}] ]] afterMenuForIdentifier:UIMenuFormat];
}
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options
{
#define AT(seconds, ...) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)((seconds) * NSEC_PER_SEC)), \
		dispatch_get_main_queue(), ^{ __VA_ARGS__ })
	AT(2,
		CHECK([taken() isEqualToString:@"connect1,0 foreground1 active1"]);
		NSArray *bar = menuTitles(nil);
		NSUInteger format = [bar indexOfObject:@"Format"];
		CHECK(format != NSNotFound && format + 1 < bar.count && [bar[format + 1] isEqualToString:@"Extra"]);
		CHECK([menuTitles(@"Edit") containsObject:@"Find"]);
		CHECK([menuTitles(@"Edit") containsObject:@"Spelling and Grammar"]);
		CHECK(![menuTitles(@"Edit") containsObject:@"Speech"]);
		CHECK([menuTitles(@"File") containsObject:@"New Window"]);
		NSUserActivity *activity = [[NSUserActivity alloc] initWithActivityType:@"org.darlinghq.tests.second"];
		[application requestSceneSessionActivation:nil userActivity:activity options:nil errorHandler:nil];
	);
	AT(4,
		CHECK([taken() isEqualToString:@"connect2,1 foreground2 active2"]);
		CHECK(application.connectedScenes.count == 2);
		for (UIScene *scene in application.connectedScenes)
			CHECK(scene.activationState == UISceneActivationStateForegroundActive);
		/* Each scene has a native window of its own. */
		CHECK(nativeWindows().count == 2);
		CHECK(nativeWindowTitled(@"1") != nil && nativeWindowTitled(@"2") != nil);

		/* The title bar belongs to the scene's window. */
		id toolbar = ((id (*)(id, SEL, id))objc_msgSend)([NSClassFromString(@"NSToolbar") alloc], sel_registerName("initWithIdentifier:"), @"bar");
		UITitlebar *titlebar = sceneTitled(@"2").titlebar;
		CHECK(titlebar != nil && toolbar != nil);
		titlebar.toolbar = toolbar;
		titlebar.toolbarStyle = UITitlebarToolbarStyleUnified;
		titlebar.titleVisibility = UITitlebarTitleVisibilityHidden;
		CHECK(titlebar.toolbar == toolbar);
		CHECK([nativeWindowTitled(@"2") valueForKey:@"toolbar"] == toolbar);
		CHECK([[nativeWindowTitled(@"2") valueForKey:@"titleVisibility"] integerValue] == 1);
		CHECK([nativeWindowTitled(@"1") valueForKey:@"toolbar"] == nil);
		CHECK([[nativeWindowTitled(@"1") valueForKey:@"titleVisibility"] integerValue] == 0);
		[application requestSceneSessionActivation:sessionTitled(@"1") userActivity:nil options:nil errorHandler:nil];
	);
	AT(6,
		CHECK([taken() isEqualToString:@""]);
		[application requestSceneSessionDestruction:sessionTitled(@"2") options:nil errorHandler:nil];
	);
	AT(8,
		CHECK([taken() isEqualToString:@"resign2 background2 discard1 disconnect2"]);
		CHECK(application.connectedScenes.count == 1);
		CHECK(application.openSessions.count == 1);
		CHECK(nativeWindows().count == 1);
		printf(sFailures ? "FAILED %d\n" : "PASS\n", sFailures);
		exit(sFailures != 0);
	);
	return YES;
}
@end

int main(int argc, char **argv)
{
	alarm(60);
	sLog = [NSMutableString string];
	@autoreleasepool {
		return UIApplicationMain(argc, argv, nil, @"SessionAppDelegate");
	}
}
