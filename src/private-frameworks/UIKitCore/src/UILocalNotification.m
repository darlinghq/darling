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
#import <objc/runtime.h>

NSString *const UILocalNotificationDefaultSoundName = @"UILocalNotificationDefaultSoundName";
UIApplicationExtensionPointIdentifier const UIApplicationKeyboardExtensionPointIdentifier = @"com.apple.keyboard-service";
UIApplicationOpenExternalURLOptionsKey const UIApplicationOpenExternalURLOptionsEventAttributionKey =
	@"UIApplicationOpenExternalURLOptionsEventAttributionKey";

@implementation UILocalNotification {
@public
	/* Survives -copy, so a copy cancels the scheduled original. */
	NSString *_uuid;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_uuid = [[NSUUID UUID] UUIDString];
		/* The defaults read from a Mac Catalyst process on macOS 27.3. */
		_hasAction = YES;
		_regionTriggersOnce = YES;
	}
	return self;
}

static NSArray<NSString *> *stringKeys(void)
{
	return @[@"alertBody", @"alertAction", @"alertLaunchImage", @"alertTitle", @"soundName", @"category"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_uuid = [[coder decodeObjectForKey:@"uuid"] copy] ?: _uuid;
		_fireDate = [[coder decodeObjectForKey:@"fireDate"] copy];
		_timeZone = [[coder decodeObjectForKey:@"timeZone"] copy];
		_repeatInterval = (NSCalendarUnit)[coder decodeIntegerForKey:@"repeatInterval"];
		_repeatCalendar = [[coder decodeObjectForKey:@"repeatCalendar"] copy];
		_hasAction = [coder decodeBoolForKey:@"hasAction"];
		_applicationIconBadgeNumber = [coder decodeIntegerForKey:@"badge"];
		_userInfo = [[coder decodeObjectForKey:@"userInfo"] copy];
		for (NSString *key in stringKeys()) {
			id value = [coder decodeObjectForKey:key];
			if (value != nil)
				[self setValue:value forKey:key];
		}
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_uuid forKey:@"uuid"];
	[coder encodeObject:_fireDate forKey:@"fireDate"];
	[coder encodeObject:_timeZone forKey:@"timeZone"];
	[coder encodeInteger:(NSInteger)_repeatInterval forKey:@"repeatInterval"];
	[coder encodeObject:_repeatCalendar forKey:@"repeatCalendar"];
	[coder encodeBool:_hasAction forKey:@"hasAction"];
	[coder encodeInteger:_applicationIconBadgeNumber forKey:@"badge"];
	[coder encodeObject:_userInfo forKey:@"userInfo"];
	for (NSString *key in stringKeys())
		[coder encodeObject:[self valueForKey:key] forKey:key];
}

- (id)copyWithZone:(NSZone *)zone
{
	UILocalNotification *copy = [[[self class] alloc] init];
	copy->_uuid = _uuid;
	copy.fireDate = _fireDate;
	copy.timeZone = _timeZone;
	copy.repeatInterval = _repeatInterval;
	copy.repeatCalendar = _repeatCalendar;
	copy.region = _region;
	copy.regionTriggersOnce = _regionTriggersOnce;
	copy.hasAction = _hasAction;
	copy.applicationIconBadgeNumber = _applicationIconBadgeNumber;
	copy.userInfo = _userInfo;
	for (NSString *key in stringKeys())
		[copy setValue:[self valueForKey:key] forKey:key];
	return copy;
}

@end

/* The notifications scheduled by this process.  They are not kept across
 * launches, and a region never triggers (there is no region monitoring). */
@interface UIKitLocalNotificationScheduler : NSObject <NSUserNotificationCenterDelegate>
@property (nonatomic, readonly) NSMutableArray<UILocalNotification *> *scheduled;
@end

@implementation UIKitLocalNotificationScheduler {
	NSMutableDictionary<NSString *, NSTimer *> *_timers;
	NSMutableDictionary<NSString *, UILocalNotification *> *_delivered;
}

+ (instancetype)shared
{
	static UIKitLocalNotificationScheduler *scheduler;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ scheduler = [[self alloc] init]; });
	return scheduler;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_scheduled = [NSMutableArray array];
		_timers = [NSMutableDictionary dictionary];
		_delivered = [NSMutableDictionary dictionary];
	}
	return self;
}

static void tellDelegate(UILocalNotification *notification)
{
	UIApplication *application = [UIApplication sharedApplication];
	id<UIApplicationDelegate> delegate = [application delegate];
	if ([delegate respondsToSelector:@selector(application:didReceiveLocalNotification:)])
		[delegate application:application didReceiveLocalNotification:notification];
}

/* The active application is handed the notification; otherwise it is shown
 * by the user notification centre, and handed over when clicked. */
- (void)present:(UILocalNotification *)notification
{
	if (notification.applicationIconBadgeNumber > 0)
		[[UIApplication sharedApplication] setApplicationIconBadgeNumber:notification.applicationIconBadgeNumber];
	if ([[UIApplication sharedApplication] applicationState] == UIApplicationStateActive) {
		tellDelegate(notification);
		return;
	}
	NSUserNotification *native = [[NSUserNotification alloc] init];
	native.title = notification.alertTitle
		?: [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleName"];
	native.informativeText = notification.alertBody;
	native.hasActionButton = notification.hasAction;
	if (notification.alertAction != nil)
		native.actionButtonTitle = notification.alertAction;
	native.soundName = [notification.soundName isEqual:UILocalNotificationDefaultSoundName]
		? NSUserNotificationDefaultSoundName : notification.soundName;
	native.identifier = notification->_uuid;
	_delivered[notification->_uuid] = notification;
	NSUserNotificationCenter *center = [NSUserNotificationCenter defaultUserNotificationCenter];
	center.delegate = self;
	[center deliverNotification:native];
}

- (void)userNotificationCenter:(NSUserNotificationCenter *)center didActivateNotification:(NSUserNotification *)native
{
	UILocalNotification *notification = _delivered[native.identifier ?: @""];
	if (notification != nil)
		tellDelegate(notification);
}

- (void)_fired:(NSTimer *)timer
{
	UILocalNotification *notification = [timer userInfo];
	[_timers removeObjectForKey:notification->_uuid];
	[self present:notification];
	if (notification.repeatInterval == 0) {
		[self remove:notification];
		return;
	}
	NSCalendar *calendar = notification.repeatCalendar ?: [NSCalendar currentCalendar];
	NSDateComponents *one = [[NSDateComponents alloc] init];
	NSCalendarUnit unit = notification.repeatInterval;
	if (unit & NSCalendarUnitYear) one.year = 1;
	else if (unit & NSCalendarUnitMonth) one.month = 1;
	else if (unit & NSCalendarUnitWeekOfYear) one.weekOfYear = 1;
	else if (unit & NSCalendarUnitDay) one.day = 1;
	else if (unit & NSCalendarUnitHour) one.hour = 1;
	else one.minute = 1;
	NSDate *next = [calendar dateByAddingComponents:one toDate:[timer fireDate] options:0];
	if (next != nil)
		[self arm:notification date:next];
}

- (void)arm:(UILocalNotification *)notification date:(NSDate *)date
{
	NSTimer *timer = [[NSTimer alloc] initWithFireDate:date interval:0 target:self selector:@selector(_fired:)
		userInfo:notification repeats:NO];
	[[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
	_timers[notification->_uuid] = timer;
}

- (void)add:(UILocalNotification *)notification
{
	[self remove:notification];
	UILocalNotification *copy = [notification copy];
	/* No fire date, or one in the past, presents at once. */
	if (copy.fireDate == nil || [copy.fireDate timeIntervalSinceNow] <= 0) {
		[self present:copy];
		if (copy.repeatInterval == 0)
			return;
	}
	[_scheduled addObject:copy];
	[self arm:copy date:[copy.fireDate timeIntervalSinceNow] > 0 ? copy.fireDate
		: [NSDate dateWithTimeIntervalSinceNow:60]];
}

- (void)remove:(UILocalNotification *)notification
{
	NSString *uuid = notification->_uuid;
	[_timers[uuid] invalidate];
	[_timers removeObjectForKey:uuid];
	for (UILocalNotification *each in [_scheduled copy])
		if ([each->_uuid isEqualToString:uuid])
			[_scheduled removeObjectIdenticalTo:each];
}

@end

@implementation UIApplication (UILocalNotifications)

- (void)presentLocalNotificationNow:(UILocalNotification *)notification
{
	[[UIKitLocalNotificationScheduler shared] present:[notification copy]];
}

- (void)scheduleLocalNotification:(UILocalNotification *)notification
{
	[[UIKitLocalNotificationScheduler shared] add:notification];
}

- (void)cancelLocalNotification:(UILocalNotification *)notification
{
	[[UIKitLocalNotificationScheduler shared] remove:notification];
}

- (void)cancelAllLocalNotifications
{
	UIKitLocalNotificationScheduler *scheduler = [UIKitLocalNotificationScheduler shared];
	for (UILocalNotification *each in [scheduler.scheduled copy])
		[scheduler remove:each];
}

- (NSArray<UILocalNotification *> *)scheduledLocalNotifications
{
	return [[UIKitLocalNotificationScheduler shared].scheduled copy];
}

- (void)setScheduledLocalNotifications:(NSArray<UILocalNotification *> *)notifications
{
	[self cancelAllLocalNotifications];
	for (UILocalNotification *each in notifications)
		[self scheduleLocalNotification:each];
}

@end

static const void *const keepAliveKey = &keepAliveKey;

@implementation UIApplication (UIKitDeprecatedServices)

- (void)setNewsstandIconImage:(UIImage *)image { }

- (void)setStatusBarOrientation:(UIInterfaceOrientation)orientation animated:(BOOL)animated
{
	[self setStatusBarOrientation:orientation];
}

- (BOOL)setKeepAliveTimeout:(NSTimeInterval)timeout handler:(void (^)(void))handler
{
	if (timeout < UIMinimumKeepAliveTimeout)
		return NO;
	objc_setAssociatedObject(self, keepAliveKey, handler, OBJC_ASSOCIATION_COPY_NONATOMIC);
	return YES;
}

- (void)clearKeepAliveTimeout
{
	objc_setAssociatedObject(self, keepAliveKey, nil, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

- (BOOL)isProximitySensingEnabled { return [[UIDevice currentDevice] isProximityMonitoringEnabled]; }
- (void)setProximitySensingEnabled:(BOOL)enabled { [[UIDevice currentDevice] setProximityMonitoringEnabled:enabled]; }

@end
