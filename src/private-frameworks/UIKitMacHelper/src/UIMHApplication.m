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

#import <UIKitMacHelper/UIKitMacHelper.h>
#import <AppKit/AppKit.h>
#import "UIMHMenuPrivate.h"

/* The AppKit delegate of a UIKit process: it passes the native lifecycle on to
 * UIKitCore's client and never lets AppKit's own policies (such as quitting
 * when the last window closes) decide for the UIKit application. */
@interface UIMHApplicationDelegate : NSObject <NSApplicationDelegate>
@property (nonatomic, strong) id<UIMHApplicationClient> client;
@end

@implementation UIMHApplicationDelegate

- (void)applicationWillFinishLaunching:(NSNotification *)notification
{
	[_client applicationWillFinishLaunching];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
	[_client applicationDidFinishLaunching];
}

- (void)applicationDidBecomeActive:(NSNotification *)notification
{
	[_client applicationDidBecomeActive];
}

- (void)applicationWillResignActive:(NSNotification *)notification
{
	[_client applicationWillResignActive];
}

- (void)applicationDidHide:(NSNotification *)notification
{
	[_client applicationDidHide];
}

- (void)applicationWillUnhide:(NSNotification *)notification
{
	[_client applicationWillUnhide];
}

- (void)applicationWillTerminate:(NSNotification *)notification
{
	[_client applicationWillTerminate];
}

- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender
{
	return NSTerminateNow;
}

- (void)application:(NSApplication *)application openURLs:(NSArray<NSURL *> *)urls
{
	[_client applicationOpenURLs:urls];
}

- (NSMenu *)applicationDockMenu:(NSApplication *)sender
{
	if (![_client respondsToSelector:@selector(applicationDockMenuItems)])
		return nil;
	NSArray<UIMHMenuItem *> *items = [_client applicationDockMenuItems];
	return [items count] > 0 ? UIMHCreateMenu(@"", items) : nil;
}

- (BOOL)application:(NSApplication *)application willContinueUserActivityWithType:(NSString *)type
{
	if (![_client respondsToSelector:@selector(applicationWillContinueUserActivityWithType:)])
		return NO;
	[_client applicationWillContinueUserActivityWithType:type];
	return YES;
}

- (BOOL)application:(NSApplication *)application continueUserActivity:(NSUserActivity *)activity
 restorationHandler:(void (^)(NSArray *restorableObjects))restorationHandler
{
	return [_client respondsToSelector:@selector(applicationContinueUserActivity:)]
	       && [_client applicationContinueUserActivity:activity];
}

- (void)application:(NSApplication *)application didFailToContinueUserActivityWithType:(NSString *)type error:(NSError *)error
{
	if ([_client respondsToSelector:@selector(applicationDidFailToContinueUserActivityWithType:error:)])
		[_client applicationDidFailToContinueUserActivityWithType:type error:error];
}

- (void)application:(NSApplication *)application didUpdateUserActivity:(NSUserActivity *)activity
{
	if ([_client respondsToSelector:@selector(applicationDidUpdateUserActivity:)])
		[_client applicationDidUpdateUserActivity:activity];
}

- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender hasVisibleWindows:(BOOL)visible
{
	if (!visible)
		[_client applicationShouldReopen];
	return NO;
}

@end

static UIMHApplicationDelegate *sDelegate;

/* The AppKit delegate, not the application's own UIApplicationDelegate. */
id UINSSharedApplicationDelegate(void)
{
	return sDelegate;
}

@implementation UIMHApplication

+ (void)runWithClient:(id<UIMHApplicationClient>)client
{
	NSApplication *app = [NSApplication sharedApplication];
	sDelegate = [[UIMHApplicationDelegate alloc] init];
	sDelegate.client = client;
	[app setDelegate:sDelegate];
	[app setActivationPolicy:NSApplicationActivationPolicyRegular];
	if ([app mainMenu] == nil)
		[self installStandardMenus];
	[app run];
	exit(0);
}

+ (BOOL)isActive
{
	return [NSApp isActive];
}

+ (BOOL)isHidden
{
	return [NSApp isHidden];
}

+ (void)terminate
{
	[NSApp terminate:nil];
}

+ (void)installStandardMenus
{
	NSString *name = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleName"]
	                 ?: [[NSProcessInfo processInfo] processName];
	NSMenu *mainMenu = [[NSMenu alloc] initWithTitle:@""];
	NSMenuItem *appItem = [[NSMenuItem alloc] initWithTitle:name action:NULL keyEquivalent:@""];
	NSMenu *appMenu = [[NSMenu alloc] initWithTitle:name];
	[appMenu addItemWithTitle:[@"Hide " stringByAppendingString:name] action:@selector(hide:) keyEquivalent:@"h"];
	[appMenu addItem:[NSMenuItem separatorItem]];
	[appMenu addItemWithTitle:[@"Quit " stringByAppendingString:name] action:@selector(terminate:) keyEquivalent:@"q"];
	[appItem setSubmenu:appMenu];
	[mainMenu addItem:appItem];
	[NSApp setMainMenu:mainMenu];
}

@end
