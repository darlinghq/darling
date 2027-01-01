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
#import "UIKitPrivate.h"
#import <float.h>
#import <objc/runtime.h>

const UIBackgroundTaskIdentifier UIBackgroundTaskInvalid = 0;
/* The three intervals were read from a Mac Catalyst process on macOS 27.3. */
const NSTimeInterval UIMinimumKeepAliveTimeout = 600;
const NSTimeInterval UIApplicationBackgroundFetchIntervalMinimum = 0;
const NSTimeInterval UIApplicationBackgroundFetchIntervalNever = DBL_MAX;
NSRunLoopMode const UITrackingRunLoopMode = @"UITrackingRunLoopMode";

/* The strings were read from a Mac Catalyst process on macOS 27.3. */
NSNotificationName const UIApplicationWillChangeStatusBarOrientationNotification = @"UIApplicationWillChangeStatusBarOrientationNotification";
NSNotificationName const UIApplicationDidChangeStatusBarOrientationNotification = @"UIApplicationDidChangeStatusBarOrientationNotification";
NSNotificationName const UIApplicationWillChangeStatusBarFrameNotification = @"UIApplicationWillChangeStatusBarFrameNotification";
NSNotificationName const UIApplicationDidChangeStatusBarFrameNotification = @"UIApplicationDidChangeStatusBarFrameNotification";
NSString *const UIApplicationStatusBarOrientationUserInfoKey = @"UIApplicationStatusBarOrientationUserInfoKey";
NSString *const UIApplicationStatusBarFrameUserInfoKey = @"UIApplicationStatusBarFrameUserInfoKey";
NSExceptionName const UIApplicationInvalidInterfaceOrientationException = @"UIApplicationInvalidInterfaceOrientation";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsLocalNotificationKey = @"UIApplicationLaunchOptionsLocalNotificationKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsEventAttributionKey = @"UIApplicationLaunchOptionsEventAttributionKey";
UIApplicationLaunchOptionsKey const UIApplicationLaunchOptionsUserActivityDictionaryKey = @"UIApplicationLaunchOptionsUserActivityDictionaryKey";
NSString *const UIApplicationOpenDefaultApplicationsSettingsURLString = @"app-settings:default-applications";

/* State of the service APIs of the one application object. */
@interface UIApplicationServicesState : NSObject
@property (nonatomic) NSInteger badge;
@property (nonatomic, copy) NSArray<UIApplicationShortcutItem *> *shortcutItems;
@property (nonatomic, strong) NSMutableIndexSet *backgroundTasks;
@property (nonatomic, strong) NSMutableSet<NSString *> *startedTests;
@property (nonatomic) NSUInteger lastTask;
@property (nonatomic, strong) UIUserNotificationSettings *notificationSettings;
@property (nonatomic) BOOL shakeToEdit;
@property (nonatomic) BOOL networkActivity;
@property (nonatomic) UIStatusBarStyle statusBarStyle;
@property (nonatomic) UIInterfaceOrientation statusBarOrientation;
@end

@implementation UIApplicationServicesState
- (instancetype)init
{
	if ((self = [super init])) {
		_backgroundTasks = [NSMutableIndexSet indexSet];
		_shortcutItems = @[];
		_startedTests = [NSMutableSet set];
		_shakeToEdit = YES;
		_statusBarOrientation = UIInterfaceOrientationPortrait;
	}
	return self;
}
@end

static UIApplicationServicesState *state(UIApplication *application)
{
	static const void *const key = &key;
	@synchronized(application) {
		UIApplicationServicesState *result = objc_getAssociatedObject(application, key);
		if (result == nil) {
			result = [[UIApplicationServicesState alloc] init];
			objc_setAssociatedObject(application, key, result, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		}
		return result;
	}
}

static void onMain(dispatch_block_t block)
{
	dispatch_async(dispatch_get_main_queue(), block);
}

@implementation UIApplication (UIApplicationServices)

- (UIWindow *)keyWindow
{
	for (UIWindow *window in [self windows])
		if ([window isKeyWindow])
			return window;
	return nil;
}

/* Private; NO in a normally launched process on macOS 26.7.3. */
- (BOOL)launchedToTest { return NO; }

/* Private; Darling does not record extended launch-time telemetry.
 * GUESS: returns NO (not yet measured on macOS). */
- (BOOL)shouldRecordExtendedLaunchTime { return NO; }

/* Private; the name of the launch measurement in a normally launched application on macOS 26.7.3. */
- (NSString *)_launchTestName { return @"launch"; }

/* Private; Darling only remembers which measurements were started. */
- (void)startedTest:(NSString *)name
{
	if (name == nil)
		return;
	UIApplicationServicesState *services = state(self);
	@synchronized(services) {
		[services.startedTests addObject:[name copy]];
	}
}

- (BOOL)isRunningTest
{
	UIApplicationServicesState *services = state(self);
	@synchronized(services) {
		return services.startedTests.count != 0;
	}
}

- (BOOL)isRunningTest:(NSString *)name
{
	UIApplicationServicesState *services = state(self);
	@synchronized(services) {
		return name != nil && [services.startedTests containsObject:name];
	}
}

#pragma mark - URLs

/* The settings URLs name panes of the iOS Settings application, which does not
 * exist here; universal links are not supported. */
static BOOL isSettingsURL(NSURL *url)
{
	return [[url scheme] caseInsensitiveCompare:@"app-settings"] == NSOrderedSame;
}

- (BOOL)canOpenURL:(NSURL *)url
{
	return url != nil && !isSettingsURL(url) && [UIMHSystem canOpenURL:url];
}

- (BOOL)openURL:(NSURL *)url
{
	return url != nil && !isSettingsURL(url) && [UIMHSystem openURL:url];
}

- (void)openURL:(NSURL *)url options:(NSDictionary<UIApplicationOpenExternalURLOptionsKey, id> *)options
    completionHandler:(void (^)(BOOL))completion
{
	BOOL universalOnly = [options[UIApplicationOpenURLOptionUniversalLinksOnly] boolValue];
	onMain(^{
		BOOL ok = !universalOnly && [self openURL:url];
		if (completion != nil)
			completion(ok);
	});
}

#pragma mark - Badge and shortcuts

- (NSInteger)applicationIconBadgeNumber { return state(self).badge; }

- (void)setApplicationIconBadgeNumber:(NSInteger)number
{
	state(self).badge = number;
	[UIMHSystem setDockBadgeLabel:number > 0 ? [NSString stringWithFormat:@"%ld", (long)number] : nil];
}

- (NSArray<UIApplicationShortcutItem *> *)shortcutItems { return state(self).shortcutItems; }
- (void)setShortcutItems:(NSArray<UIApplicationShortcutItem *> *)items
{
	state(self).shortcutItems = [[NSArray alloc] initWithArray:items ?: @[] copyItems:YES];
}

#pragma mark - Background execution

/* A Mac does not suspend a process, so tasks are only counted and their
 * expiration handlers never run. */
- (NSTimeInterval)backgroundTimeRemaining { return DBL_MAX; }

- (UIBackgroundTaskIdentifier)beginBackgroundTaskWithExpirationHandler:(void (^)(void))handler
{
	return [self beginBackgroundTaskWithName:nil expirationHandler:handler];
}

- (UIBackgroundTaskIdentifier)beginBackgroundTaskWithName:(NSString *)name expirationHandler:(void (^)(void))handler
{
	UIApplicationServicesState *s = state(self);
	@synchronized(s) {
		NSUInteger identifier = ++s.lastTask;
		[s.backgroundTasks addIndex:identifier];
		return identifier;
	}
}

- (void)endBackgroundTask:(UIBackgroundTaskIdentifier)identifier
{
	UIApplicationServicesState *s = state(self);
	@synchronized(s) {
		if (identifier != UIBackgroundTaskInvalid)
			[s.backgroundTasks removeIndex:identifier];
	}
}

- (void)setMinimumBackgroundFetchInterval:(NSTimeInterval)interval { }
- (UIBackgroundRefreshStatus)backgroundRefreshStatus { return UIBackgroundRefreshStatusAvailable; }
- (BOOL)isProtectedDataAvailable { return YES; }

#pragma mark - Notifications

/* There is no push service, so registration fails as the delegate is told for
 * an application without the entitlement. */
- (void)registerForRemoteNotifications
{
	onMain(^{
		id<UIApplicationDelegate> delegate = [self delegate];
		if ([delegate respondsToSelector:@selector(application:didFailToRegisterForRemoteNotificationsWithError:)]) {
			NSError *error = [NSError errorWithDomain:NSCocoaErrorDomain code:3000 userInfo:@{
				NSLocalizedDescriptionKey: @"Remote notifications are not available."}];
			[delegate application:self didFailToRegisterForRemoteNotificationsWithError:error];
		}
	});
}

- (void)unregisterForRemoteNotifications { }
- (BOOL)isRegisteredForRemoteNotifications { return NO; }
- (void)registerForRemoteNotificationTypes:(UIRemoteNotificationType)types { [self registerForRemoteNotifications]; }
- (UIRemoteNotificationType)enabledRemoteNotificationTypes { return UIRemoteNotificationTypeNone; }

- (void)registerUserNotificationSettings:(UIUserNotificationSettings *)settings
{
	state(self).notificationSettings = settings;
	onMain(^{
		id<UIApplicationDelegate> delegate = [self delegate];
		if ([delegate respondsToSelector:@selector(application:didRegisterUserNotificationSettings:)])
			[delegate application:self didRegisterUserNotificationSettings:settings];
	});
}

- (UIUserNotificationSettings *)currentUserNotificationSettings { return state(self).notificationSettings; }

- (void)beginReceivingRemoteControlEvents { }
- (void)endReceivingRemoteControlEvents { }

#pragma mark - Icons and appearance

- (BOOL)supportsAlternateIcons { return NO; }
- (NSString *)alternateIconName { return nil; }

- (void)setAlternateIconName:(NSString *)name completionHandler:(void (^)(NSError *))completionHandler
{
	onMain(^{
		if (completionHandler != nil)
			completionHandler([NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil]);
	});
}

- (UIUserInterfaceLayoutDirection)userInterfaceLayoutDirection
{
	NSString *language = [[NSLocale preferredLanguages] firstObject];
	return language != nil && [NSLocale characterDirectionForLanguage:language] == NSLocaleLanguageDirectionRightToLeft
		? UIUserInterfaceLayoutDirectionRightToLeft : UIUserInterfaceLayoutDirectionLeftToRight;
}

- (NSString *)preferredContentSizeCategory { return UIContentSizeCategoryLarge; }
- (BOOL)applicationSupportsShakeToEdit { return state(self).shakeToEdit; }
- (void)setApplicationSupportsShakeToEdit:(BOOL)value { state(self).shakeToEdit = value; }

- (UIStatusBarStyle)statusBarStyle { return state(self).statusBarStyle; }
- (void)setStatusBarStyle:(UIStatusBarStyle)style { state(self).statusBarStyle = style; }
- (void)setStatusBarStyle:(UIStatusBarStyle)style animated:(BOOL)animated { state(self).statusBarStyle = style; }
- (BOOL)isStatusBarHidden { return YES; }
- (void)setStatusBarHidden:(BOOL)hidden { }
- (void)setStatusBarHidden:(BOOL)hidden animated:(BOOL)animated { }
- (void)setStatusBarHidden:(BOOL)hidden withAnimation:(UIStatusBarAnimation)animation { }
- (CGRect)statusBarFrame { return CGRectZero; }
- (UIInterfaceOrientation)statusBarOrientation { return state(self).statusBarOrientation; }
- (void)setStatusBarOrientation:(UIInterfaceOrientation)orientation { state(self).statusBarOrientation = orientation; }
- (NSTimeInterval)statusBarOrientationAnimationDuration { return 0.4; }
- (BOOL)isNetworkActivityIndicatorVisible { return state(self).networkActivity; }
- (void)setNetworkActivityIndicatorVisible:(BOOL)visible { state(self).networkActivity = visible; }

- (UIInterfaceOrientationMask)supportedInterfaceOrientationsForWindow:(UIWindow *)window
{
	id<UIApplicationDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(application:supportedInterfaceOrientationsForWindow:)])
		return [delegate application:self supportedInterfaceOrientationsForWindow:window];
	return UIInterfaceOrientationMaskAllButUpsideDown;
}

@end
