// CFLAGS: -fno-objc-arc -framework Foundation
//
// The app hears about a scheduled NSUserNotification when it is due, and while it is the active application its
// delegate decides whether the notification is shown (Darling only: asks usernoted what it shows). Foundation
// finds out whether the app is active from the NSApp of AppKit; this test has an NSApp of its own instead.
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>
#include <xpc/xpc.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static BOOL active;
@interface Application : NSObject
@end
@implementation Application
- (BOOL)isActive { return active; }
@end
__attribute__((visibility("default"))) id NSApp;

@interface Delegate : NSObject <NSUserNotificationCenterDelegate> {
@public
	int asked, delivered;
	BOOL answer, lastPresented, removes;
}
@end
@implementation Delegate
- (BOOL)userNotificationCenter:(NSUserNotificationCenter *)center shouldPresentNotification:(NSUserNotification *)notification
{
	asked++;
	if (removes)
		[center removeDeliveredNotification: notification];
	return answer;
}
- (void)userNotificationCenter:(NSUserNotificationCenter *)center didDeliverNotification:(NSUserNotification *)notification
{
	delivered++;
	lastPresented = notification.presented;
}
@end

// Whether usernoted has the notification among the shown ones
static BOOL shown(NSUserNotification *notification)
{
	static xpc_connection_t connection;
	if (connection == NULL) {
		connection = xpc_connection_create_mach_service("com.apple.usernoted", NULL, 0);
		xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {});
		xpc_connection_resume(connection);
	}
	NSString *bundle = [[NSBundle mainBundle] bundleIdentifier] ?: [[NSProcessInfo processInfo] processName];
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, "darling-op", "get-delivered");
	xpc_dictionary_set_string(message, "bundle-id", [bundle UTF8String]);
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, message);
	xpc_object_t list = xpc_get_type(reply) == XPC_TYPE_DICTIONARY ? xpc_dictionary_get_value(reply, "delivered-notifications") : NULL;
	CHECK(list != NULL);
	for (size_t i = 0; list != NULL && i < xpc_array_get_count(list); i++) {
		const char *identifier = xpc_dictionary_get_string(xpc_array_get_value(list, i), "notification-id");
		if (identifier != NULL && strcmp(identifier, [notification.identifier UTF8String]) == 0)
			return YES;
	}
	return NO;
}

static void spin(NSTimeInterval seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: seconds]];
}

// Delivers or schedules one and waits until the delegate has heard about it, then for usernoted
static NSUserNotification *send(NSUserNotificationCenter *center, Delegate *delegate, BOOL scheduled, BOOL repeats)
{
	NSUserNotification *notification = [[[NSUserNotification alloc] init] autorelease];
	notification.title = @"title";
	delegate->asked = delegate->delivered = 0;
	if (scheduled) {
		notification.deliveryDate = [NSDate dateWithTimeIntervalSinceNow: 1];
		if (repeats) {
			NSDateComponents *interval = [[[NSDateComponents alloc] init] autorelease];
			interval.minute = 5;
			notification.deliveryRepeatInterval = interval;
		}
		[center scheduleNotification: notification];
		CHECK([center.scheduledNotifications count] == 1 && [center.deliveredNotifications count] == 0);
	} else {
		[center deliverNotification: notification];
	}
	for (int i = 0; i < 100 && delegate->delivered == 0; i++)
		spin(0.1);
	spin(0.5);
	CHECK(delegate->delivered == 1);
	CHECK([center.deliveredNotifications count] == 1);
	CHECK([[center.deliveredNotifications lastObject] actualDeliveryDate] != nil);
	CHECK([center.scheduledNotifications count] == (repeats ? 1 : 0));
	return notification;
}

int main(void)
{
	@autoreleasepool {
		NSUserNotificationCenter *center = [NSUserNotificationCenter defaultUserNotificationCenter];
		Delegate *delegate = [[[Delegate alloc] init] autorelease];
		NSApp = [[Application alloc] init];
		center.delegate = delegate;

		for (int scheduled = 0; scheduled < 2; scheduled++) {
			for (int mode = 0; mode < 3; mode++) { // not active; active and shown; active and not shown
				printf("scheduled %d mode %d\n", scheduled, mode);
				active = mode != 0;
				delegate->answer = mode == 1;
				NSUserNotification *notification = send(center, delegate, scheduled, NO);
				CHECK(delegate->asked == (mode != 0));
				CHECK(delegate->lastPresented == (mode != 2));
				if (scheduled && mode == 2)
					spin(4); // usernoted shows what it gets no answer about after 3 seconds
				CHECK(shown(notification) == (mode != 2));
				[center removeDeliveredNotification: [center.deliveredNotifications lastObject]];
				CHECK([center.deliveredNotifications count] == 0);
				CHECK(!shown(notification));
			}
		}

		// One that repeats stays scheduled
		active = NO;
		NSUserNotification *repeating = send(center, delegate, YES, YES);
		CHECK(shown(repeating));
		[center removeScheduledNotification: repeating];
		CHECK([center.scheduledNotifications count] == 0);
		[center removeAllDeliveredNotifications];

		// Removed while the delegate is asked
		active = delegate->answer = delegate->removes = YES;
		for (int scheduled = 0; scheduled < 2; scheduled++) {
			NSUserNotification *notification = [[[NSUserNotification alloc] init] autorelease];
			notification.title = @"removed";
			delegate->asked = delegate->delivered = 0;
			if (scheduled) {
				notification.deliveryDate = [NSDate dateWithTimeIntervalSinceNow: 1];
				[center scheduleNotification: notification];
			} else {
				[center deliverNotification: notification];
			}
			spin(5);
			CHECK(delegate->asked == 1 && delegate->delivered == 0);
			CHECK([center.deliveredNotifications count] == 0 && [center.scheduledNotifications count] == 0);
			CHECK(!shown(notification));
		}

		// Removed after it was due, before the program could hear about it
		delegate->removes = NO;
		delegate->asked = delegate->delivered = 0;
		NSUserNotification *late = [[[NSUserNotification alloc] init] autorelease];
		late.title = @"late";
		late.deliveryDate = [NSDate dateWithTimeIntervalSinceNow: 1];
		[center scheduleNotification: late];
		[NSThread sleepForTimeInterval: 2];
		[center removeScheduledNotification: late];
		spin(4);
		CHECK(delegate->asked == 0 && delegate->delivered == 0);
		CHECK([center.deliveredNotifications count] == 0 && !shown(late));

		// Without a delegate the active application shows nothing
		center.delegate = nil;
		NSUserNotification *silent = [[[NSUserNotification alloc] init] autorelease];
		silent.title = @"silent";
		[center deliverNotification: silent];
		spin(1);
		CHECK(!silent.presented && !shown(silent));
		[center removeAllDeliveredNotifications];
	}
	puts(failures == 0 ? "PASSED" : "FAILED");
	return failures != 0;
}
