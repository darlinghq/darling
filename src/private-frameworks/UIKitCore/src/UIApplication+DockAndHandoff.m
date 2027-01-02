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
/*
 * The shortcut items in the Dock menu, and user activities handed to the
 * application by AppKit (Handoff and continued activities).
 */
#import "UIKitPrivate.h"
#import "UIInputPrivate.h"

/* The delegate methods for shortcut items (all optional). */
@interface NSObject (UIKitCoreShortcutDelegate)
- (void)windowScene:(UIWindowScene *)windowScene performActionForShortcutItem:(UIApplicationShortcutItem *)item
	completionHandler:(void (^)(BOOL succeeded))completionHandler;
- (void)scene:(UIScene *)scene didUpdateUserActivity:(NSUserActivity *)activity;
@end

/* The items the application declares in its Info.plist come before those it
 * sets at run time. */
static NSArray<UIApplicationShortcutItem *> *allShortcutItems(void)
{
	NSMutableArray *items = [NSMutableArray array];
	NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
	for (NSDictionary *entry in info[@"UIApplicationShortcutItems"]) {
		if (![entry isKindOfClass:[NSDictionary class]])
			continue;
		NSString *type = entry[@"UIApplicationShortcutItemType"];
		NSString *title = entry[@"UIApplicationShortcutItemTitle"];
		if (type == nil || title == nil)
			continue;
		NSString *subtitle = entry[@"UIApplicationShortcutItemSubtitle"];
		NSBundle *bundle = [NSBundle mainBundle];
		title = [bundle localizedStringForKey:title value:title table:@"InfoPlist"];
		if (subtitle != nil)
			subtitle = [bundle localizedStringForKey:subtitle value:subtitle table:@"InfoPlist"];
		[items addObject:[[UIApplicationShortcutItem alloc] initWithType:type localizedTitle:title
			localizedSubtitle:subtitle icon:nil userInfo:entry[@"UIApplicationShortcutItemUserInfo"]]];
	}
	[items addObjectsFromArray:[[UIApplication sharedApplication] shortcutItems] ?: @[]];
	return items;
}

static UIWindowScene *targetScene(void)
{
	UIApplication *application = [UIApplication sharedApplication];
	UIWindowScene *scene = [[application keyWindow] windowScene];
	if (scene != nil)
		return scene;
	for (UIScene *each in [application connectedScenes])
		if ([each isKindOfClass:[UIWindowScene class]])
			return (UIWindowScene *)each;
	return nil;
}

static void performShortcut(UIApplicationShortcutItem *item)
{
	UIApplication *application = [UIApplication sharedApplication];
	UIWindowScene *scene = targetScene();
	id sceneDelegate = [scene delegate];
	void (^done)(BOOL) = ^(BOOL succeeded) { };
	if ([sceneDelegate respondsToSelector:@selector(windowScene:performActionForShortcutItem:completionHandler:)])
		[sceneDelegate windowScene:scene performActionForShortcutItem:item completionHandler:done];
	else if ([[application delegate] respondsToSelector:
	             @selector(application:performActionForShortcutItem:completionHandler:)])
		[[application delegate] application:application performActionForShortcutItem:item completionHandler:done];
}

/* The scenes' activation conditions choose which scene takes an activity. */
static UIWindowScene *sceneForActivity(NSUserActivity *activity)
{
	NSString *target = activity.targetContentIdentifier;
	UIWindowScene *preferred = nil;
	for (UIScene *scene in [[UIApplication sharedApplication] connectedScenes]) {
		if (![scene isKindOfClass:[UIWindowScene class]] || target == nil)
			continue;
		if ([scene.activationConditions.prefersToActivateForTargetContentIdentifierPredicate evaluateWithObject:target])
			preferred = (UIWindowScene *)scene;
	}
	return preferred ?: targetScene();
}

static BOOL usesScenes(void)
{
	return [[NSBundle mainBundle] objectForInfoDictionaryKey:@"UIApplicationSceneManifest"] != nil;
}

@interface UIApplicationLifecycle : NSObject
@end

@implementation UIApplicationLifecycle (UIKitDockAndHandoff)

- (NSArray<UIMHMenuItem *> *)applicationDockMenuItems
{
	NSMutableArray *result = [NSMutableArray array];
	for (UIApplicationShortcutItem *item in allShortcutItems()) {
		UIMHMenuItem *native = [[UIMHMenuItem alloc] init];
		native.title = item.localizedTitle;
		native.handler = ^{ performShortcut(item); };
		[result addObject:native];
	}
	return result;
}

- (void)applicationWillContinueUserActivityWithType:(NSString *)type
{
	UIApplication *application = [UIApplication sharedApplication];
	UIWindowScene *scene = targetScene();
	if (usesScenes()) {
		if ([[scene delegate] respondsToSelector:@selector(scene:willContinueUserActivityWithType:)])
			[[scene delegate] scene:scene willContinueUserActivityWithType:type];
	} else if ([[application delegate] respondsToSelector:@selector(application:willContinueUserActivityWithType:)]) {
		[[application delegate] application:application willContinueUserActivityWithType:type];
	}
}

- (BOOL)applicationContinueUserActivity:(NSUserActivity *)activity
{
	UIApplication *application = [UIApplication sharedApplication];
	if (usesScenes()) {
		UIWindowScene *scene = sceneForActivity(activity);
		if (![[scene delegate] respondsToSelector:@selector(scene:continueUserActivity:)])
			return NO;
		[[scene delegate] scene:scene continueUserActivity:activity];
		return YES;
	}
	id<UIApplicationDelegate> delegate = [application delegate];
	if (![delegate respondsToSelector:@selector(application:continueUserActivity:restorationHandler:)])
		return NO;
	return [delegate application:application continueUserActivity:activity
		restorationHandler:^(NSArray *objects) {
			for (id object in objects)
				if ([object respondsToSelector:@selector(restoreUserActivityState:)])
					[object restoreUserActivityState:activity];
		}];
}

- (void)applicationDidFailToContinueUserActivityWithType:(NSString *)type error:(NSError *)error
{
	UIWindowScene *scene = targetScene();
	if (usesScenes() && [[scene delegate] respondsToSelector:@selector(scene:didFailToContinueUserActivityWithType:error:)])
		[[scene delegate] scene:scene didFailToContinueUserActivityWithType:type error:error];
}

- (void)applicationDidUpdateUserActivity:(NSUserActivity *)activity
{
	UIWindowScene *scene = sceneForActivity(activity);
	if (usesScenes() && [[scene delegate] respondsToSelector:@selector(scene:didUpdateUserActivity:)])
		[(id)[scene delegate] scene:scene didUpdateUserActivity:activity];
}

@end
