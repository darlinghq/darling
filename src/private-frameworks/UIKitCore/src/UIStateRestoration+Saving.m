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
 * State preservation and restoration, as documented for UIKit.
 *
 * An application with a scene manifest restores each window scene from the
 * NSUserActivity its delegate returns (stateRestorationActivityForScene:).
 * Other applications use the UIStateRestoring flow: view controllers and views
 * that have a restoration identifier, and registered objects, are encoded when
 * the application goes to the background or terminates and decoded at the next
 * launch, before application:didFinishLaunchingWithOptions:.
 *
 * The state is kept in ~/Library/Saved Application State, as other Mac
 * applications keep it.  What a user closes is not saved.
 */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

static NSString *const scenesKey = @"UIKitScenes";
static NSString *const controllersKey = @"UIKitViewControllers";
static NSString *const objectsKey = @"UIKitRestorableObjects";

static NSURL *stateURL(NSString *name)
{
	NSString *identifier = [[NSBundle mainBundle] bundleIdentifier] ?: [[NSProcessInfo processInfo] processName];
	NSString *directory = [NSHomeDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"Library/Saved Application State/%@.savedState", identifier]];
	return [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:name]];
}

static void writeData(NSData *data, NSString *name)
{
	NSURL *url = stateURL(name);
	[[NSFileManager defaultManager] createDirectoryAtURL:[url URLByDeletingLastPathComponent]
		withIntermediateDirectories:YES attributes:nil error:NULL];
	if (data != nil)
		[data writeToURL:url atomically:YES];
	else
		[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
}

#pragma mark - Scenes

/* A user activity is kept as the values a restored one needs; its userInfo
 * holds property list types, as documented. */
static NSDictionary *activityValues(NSUserActivity *activity)
{
	NSMutableDictionary *values = [NSMutableDictionary dictionary];
	values[@"activityType"] = activity.activityType;
	values[@"title"] = activity.title;
	values[@"userInfo"] = activity.userInfo;
	values[@"targetContentIdentifier"] = activity.targetContentIdentifier;
	values[@"webpageURL"] = activity.webpageURL.absoluteString;
	return values;
}

static NSUserActivity *activityFromValues(NSDictionary *values)
{
	NSString *type = values[@"activityType"];
	if (![type isKindOfClass:[NSString class]])
		return nil;
	NSUserActivity *activity = [[NSUserActivity alloc] initWithActivityType:type];
	activity.title = values[@"title"];
	activity.userInfo = values[@"userInfo"];
	activity.targetContentIdentifier = values[@"targetContentIdentifier"];
	if (values[@"webpageURL"] != nil)
		activity.webpageURL = [NSURL URLWithString:values[@"webpageURL"]];
	return activity;
}

static void saveScenes(void)
{
	NSMutableArray *saved = [NSMutableArray array];
	for (UIScene *scene in [[UIApplication sharedApplication] connectedScenes]) {
		UISceneSession *session = scene.session;
		id<UISceneDelegate> delegate = scene.delegate;
		if ([delegate respondsToSelector:@selector(stateRestorationActivityForScene:)])
			session.stateRestorationActivity = [delegate stateRestorationActivityForScene:scene];
		NSUserActivity *activity = session.stateRestorationActivity;
		if (activity == nil)
			continue;
		[saved addObject:@{@"identifier": session.persistentIdentifier, @"role": session.role,
			@"activity": activityValues(activity)}];
	}
	NSData *data = nil;
	if (saved.count > 0)
		data = [NSPropertyListSerialization dataWithPropertyList:@{scenesKey: saved}
			format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL];
	writeData(data, @"Scenes.plist");
}

/* The saved scenes not yet connected again, oldest first. */
static NSMutableArray<NSDictionary *> *pendingScenes(void)
{
	static NSMutableArray *pending;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		pending = [NSMutableArray array];
		NSData *data = [NSData dataWithContentsOfURL:stateURL(@"Scenes.plist")];
		NSDictionary *plist = data != nil
			? [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL] : nil;
		if ([plist isKindOfClass:[NSDictionary class]] && [plist[scenesKey] isKindOfClass:[NSArray class]])
			[pending addObjectsFromArray:plist[scenesKey]];
	});
	return pending;
}

/* Gives a new session the identity and activity of a saved one of its role. */
void _UIKitRestoreSceneSession(UISceneSession *session)
{
	NSMutableArray<NSDictionary *> *pending = pendingScenes();
	for (NSUInteger i = 0; i < pending.count; i++) {
		NSDictionary *saved = pending[i];
		if (![saved[@"role"] isEqual:session.role])
			continue;
		[session setValue:saved[@"identifier"] forKey:@"persistentIdentifier"];
		session.stateRestorationActivity = activityFromValues(saved[@"activity"]);
		[pending removeObjectAtIndex:i];
		return;
	}
}

/* How many further scenes of the role the saved state holds. */
NSUInteger _UIKitPendingSceneCount(UISceneSessionRole role)
{
	NSUInteger count = 0;
	for (NSDictionary *saved in pendingScenes())
		if ([saved[@"role"] isEqual:role])
			count++;
	return count;
}

#pragma mark - View controllers

static NSMapTable<NSString *, id> *registeredObjects(void)
{
	return [UIApplication performSelector:@selector(_registeredStateObjects)];
}

/* Encodes one object's state into its own archive. */
static NSData *encodeState(void (^encode)(NSCoder *), BOOL secure)
{
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:secure];
	encode(archiver);
	[archiver finishEncoding];
	return archiver.encodedData;
}

static NSKeyedUnarchiver *decoderFor(NSData *data, BOOL secure)
{
	NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingFromData:data error:NULL];
	unarchiver.requiresSecureCoding = secure;
	return unarchiver;
}

static NSArray<UIView *> *identifiedViews(UIView *view)
{
	NSMutableArray *result = [NSMutableArray array];
	if (view.restorationIdentifier != nil)
		[result addObject:view];
	for (UIView *child in view.subviews)
		[result addObjectsFromArray:identifiedViews(child)];
	return result;
}

/* The controllers below one that UIKit walks: children and the presented one. */
static NSArray<UIViewController *> *below(UIViewController *controller)
{
	NSMutableArray *result = [NSMutableArray arrayWithArray:controller.childViewControllers ?: @[]];
	UIViewController *presented = controller.presentedViewController;
	if (presented != nil && presented.presentingViewController == controller)
		[result addObject:presented];
	return result;
}

/* A controller is preserved when it and everything above it has an identifier. */
static void encodeController(UIViewController *controller, NSArray *parentPath, NSMutableArray *entries, BOOL secure)
{
	NSString *identifier = controller.restorationIdentifier;
	if (identifier == nil)
		return;
	NSArray *path = [parentPath arrayByAddingObject:identifier];
	NSMutableDictionary *entry = [NSMutableDictionary dictionary];
	entry[@"path"] = path;
	Class restorationClass = controller.restorationClass;
	if (restorationClass != Nil)
		entry[@"class"] = NSStringFromClass(restorationClass);
	entry[@"state"] = encodeState(^(NSCoder *coder) { [controller encodeRestorableStateWithCoder:coder]; }, secure);
	NSMutableDictionary *views = [NSMutableDictionary dictionary];
	for (UIView *view in identifiedViews(controller.viewIfLoaded))
		views[view.restorationIdentifier] =
			encodeState(^(NSCoder *coder) { [view encodeRestorableStateWithCoder:coder]; }, secure);
	entry[@"views"] = views;
	[entries addObject:entry];
	for (UIViewController *child in below(controller))
		encodeController(child, path, entries, secure);
}

static UIViewController *existingController(NSArray<NSString *> *path)
{
	for (UIWindow *window in [[UIApplication sharedApplication] windows]) {
		UIViewController *controller = window.rootViewController;
		if (![controller.restorationIdentifier isEqualToString:path.firstObject])
			continue;
		for (NSUInteger i = 1; i < path.count && controller != nil; i++) {
			UIViewController *next = nil;
			for (UIViewController *each in below(controller))
				if ([each.restorationIdentifier isEqualToString:path[i]]) {
					next = each;
					break;
				}
			controller = next;
		}
		if (controller != nil)
			return controller;
	}
	return nil;
}

/* Puts a controller the application recreated under its parent. */
static void attach(UIViewController *controller, NSArray<NSString *> *path)
{
	if (path.count == 1) {
		for (UIWindow *window in [[UIApplication sharedApplication] windows])
			if (window.rootViewController == nil) {
				window.rootViewController = controller;
				return;
			}
		return;
	}
	UIViewController *parent = existingController([path subarrayWithRange:NSMakeRange(0, path.count - 1)]);
	if (parent == nil || controller.parentViewController != nil || controller.presentingViewController != nil)
		return;
	if ([parent isKindOfClass:[UINavigationController class]])
		[(UINavigationController *)parent pushViewController:controller animated:NO];
	else
		[parent presentViewController:controller animated:NO completion:nil];
}

static NSMutableArray<void (^)(void)> *finishers;
static NSInteger extensions;

static void finishRestoration(void)
{
	if (extensions > 0)
		return;
	NSArray *blocks = [finishers copy];
	[finishers removeAllObjects];
	for (void (^block)(void) in blocks)
		block();
}

void _UIKitExtendStateRestoration(NSInteger by)
{
	extensions = MAX(0, extensions + by);
	finishRestoration();
}

static BOOL delegateWants(SEL secure, SEL plain, NSCoder *coder, BOOL *isSecure)
{
	UIApplication *application = [UIApplication sharedApplication];
	id<UIApplicationDelegate> delegate = application.delegate;
	*isSecure = [delegate respondsToSelector:secure];
	SEL selector = *isSecure ? secure : plain;
	if (![delegate respondsToSelector:selector])
		return NO;
	BOOL (*send)(id, SEL, id, id) = (BOOL (*)(id, SEL, id, id))[(NSObject *)delegate methodForSelector:selector];
	return send(delegate, selector, application, coder);
}

static void saveApplicationState(void)
{
	UIApplication *application = [UIApplication sharedApplication];
	id<UIApplicationDelegate> delegate = application.delegate;
	BOOL secure = NO;
	NSKeyedArchiver *archiver = [[NSKeyedArchiver alloc] initRequiringSecureCoding:NO];
	if (!delegateWants(@selector(application:shouldSaveSecureApplicationState:),
	                   @selector(application:shouldSaveApplicationState:), archiver, &secure))
		return;
	[archiver encodeObject:[[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleVersion"]
		forKey:UIApplicationStateRestorationBundleVersionKey];
	[archiver encodeInteger:[[UIDevice currentDevice] userInterfaceIdiom]
		forKey:UIApplicationStateRestorationUserInterfaceIdiomKey];
	[archiver encodeObject:[NSDate date] forKey:UIApplicationStateRestorationTimestampKey];
	[archiver encodeObject:[[UIDevice currentDevice] systemVersion] forKey:UIApplicationStateRestorationSystemVersionKey];
	if ([delegate respondsToSelector:@selector(application:willEncodeRestorableStateWithCoder:)])
		[delegate application:application willEncodeRestorableStateWithCoder:archiver];

	NSMutableArray *entries = [NSMutableArray array];
	for (UIWindow *window in application.windows)
		encodeController(window.rootViewController, @[], entries, secure);
	[archiver encodeObject:entries forKey:controllersKey];

	NSMutableDictionary *objects = [NSMutableDictionary dictionary];
	for (NSString *identifier in registeredObjects()) {
		id<UIStateRestoring> object = [registeredObjects() objectForKey:identifier];
		if ([object respondsToSelector:@selector(encodeRestorableStateWithCoder:)])
			objects[identifier] =
				encodeState(^(NSCoder *coder) { [object encodeRestorableStateWithCoder:coder]; }, secure);
	}
	[archiver encodeObject:objects forKey:objectsKey];
	[archiver finishEncoding];
	writeData(archiver.encodedData, @"Application.data");
}

void _UIKitRestoreApplicationState(void)
{
	NSData *data = [NSData dataWithContentsOfURL:stateURL(@"Application.data")];
	if (data == nil)
		return;
	UIApplication *application = [UIApplication sharedApplication];
	id<UIApplicationDelegate> delegate = application.delegate;
	BOOL secure = NO;
	NSKeyedUnarchiver *unarchiver = decoderFor(data, NO);
	if (unarchiver == nil
	    || !delegateWants(@selector(application:shouldRestoreSecureApplicationState:),
	                      @selector(application:shouldRestoreApplicationState:), unarchiver, &secure))
		return;
	finishers = [NSMutableArray array];
	NSSet *containers = [NSSet setWithObjects:[NSArray class], [NSDictionary class], [NSString class], [NSData class], nil];
	NSArray *entries = [unarchiver decodeObjectOfClasses:containers forKey:controllersKey];
	for (NSDictionary *entry in entries) {
		NSArray<NSString *> *path = entry[@"path"];
		NSKeyedUnarchiver *coder = decoderFor(entry[@"state"], secure);
		UIViewController *controller = existingController(path);
		if (controller == nil) {
			Class restorationClass = NSClassFromString(entry[@"class"] ?: @"");
			if ([restorationClass respondsToSelector:@selector(viewControllerWithRestorationIdentifierPath:coder:)])
				controller = [restorationClass viewControllerWithRestorationIdentifierPath:path coder:coder];
			else if ([delegate respondsToSelector:@selector(application:viewControllerWithRestorationIdentifierPath:coder:)])
				controller = [delegate application:application viewControllerWithRestorationIdentifierPath:path
					coder:coder];
			if (controller == nil)
				continue;
			controller.restorationIdentifier = path.lastObject;
			attach(controller, path);
		}
		[controller decodeRestorableStateWithCoder:coder];
		NSDictionary *views = entry[@"views"];
		if (views.count > 0) {
			[controller loadViewIfNeeded];
			for (UIView *view in identifiedViews(controller.viewIfLoaded)) {
				NSData *state = views[view.restorationIdentifier];
				if (state != nil)
					[view decodeRestorableStateWithCoder:decoderFor(state, secure)];
			}
		}
		[finishers addObject:^{ [controller applicationFinishedRestoringState]; }];
	}
	NSDictionary *objects = [unarchiver decodeObjectOfClasses:containers forKey:objectsKey];
	for (NSString *identifier in objects) {
		id<UIStateRestoring> object = [registeredObjects() objectForKey:identifier];
		if ([object respondsToSelector:@selector(decodeRestorableStateWithCoder:)])
			[object decodeRestorableStateWithCoder:decoderFor(objects[identifier], secure)];
		if ([object respondsToSelector:@selector(applicationFinishedRestoringState)])
			[finishers addObject:^{ [object applicationFinishedRestoringState]; }];
	}
	if ([delegate respondsToSelector:@selector(application:didDecodeRestorableStateWithCoder:)])
		[delegate application:application didDecodeRestorableStateWithCoder:unarchiver];
	finishRestoration();
}

void _UIKitSaveState(BOOL usesScenes)
{
	if (usesScenes)
		saveScenes();
	else
		saveApplicationState();
}
