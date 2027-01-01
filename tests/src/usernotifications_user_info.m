// CFLAGS: -fobjc-arc -framework Foundation -framework AppKit -framework UserNotifications
/*
 * The userInfo an app sets on a local notification comes back equal with the pending request, with the
 * delivered notification and in willPresent. One that cannot be sent, and one usernoted cannot use, is left
 * out and the notification stays. The response to a click is not covered: a test cannot click.
 */
#import <AppKit/AppKit.h>
#import <UserNotifications/UserNotifications.h>
#include <xpc/xpc.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static void spin(NSTimeInterval seconds)
{
	[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

@interface Delegate : NSObject <UNUserNotificationCenterDelegate>
@property (strong) UNNotification *presented;
@end

@implementation Delegate
- (void)userNotificationCenter:(UNUserNotificationCenter *)center willPresentNotification:(UNNotification *)notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions))completionHandler
{
	self.presented = notification;
	completionHandler(UNNotificationPresentationOptionBanner);
}
@end

static void post(UNUserNotificationCenter *center, NSString *identifier, NSDictionary *userInfo, NSTimeInterval delay)
{
	UNMutableNotificationContent *content = [UNMutableNotificationContent new];
	content.title = identifier;
	content.threadIdentifier = @"thread";
	if (userInfo)
		content.userInfo = userInfo;
	UNNotificationTrigger *trigger = delay > 0 ? [UNTimeIntervalNotificationTrigger triggerWithTimeInterval:delay repeats:NO] : nil;
	[center addNotificationRequest:[UNNotificationRequest requestWithIdentifier:identifier content:content trigger:trigger]
	         withCompletionHandler:nil];
}

/* The content of a delivered notification, waiting for it to be delivered. */
static UNNotificationContent *delivered(UNUserNotificationCenter *center, NSString *identifier)
{
	for (int attempt = 0; attempt < 50; attempt++) {
		__block NSArray<UNNotification *> *all = nil;
		[center getDeliveredNotificationsWithCompletionHandler:^(NSArray<UNNotification *> *notifications) { all = notifications; }];
		for (int i = 0; i < 100 && !all; i++)
			spin(0.1);
		for (UNNotification *notification in all) {
			if ([notification.request.identifier isEqualToString:identifier])
				return notification.request.content;
		}
		spin(0.1);
	}
	return nil;
}

static UNNotificationContent *pending(UNUserNotificationCenter *center, NSString *identifier)
{
	__block NSArray<UNNotificationRequest *> *all = nil;
	[center getPendingNotificationRequestsWithCompletionHandler:^(NSArray<UNNotificationRequest *> *requests) { all = requests; }];
	for (int i = 0; i < 100 && !all; i++)
		spin(0.1);
	for (UNNotificationRequest *request in all) {
		if ([request.identifier isEqualToString:identifier])
			return request.content;
	}
	return nil;
}

/* Posts to usernoted without the framework, with whatever is given as the userInfo. */
static void post_raw(xpc_connection_t connection, NSString *identifier, xpc_object_t userInfo)
{
	NSString *bundle = [[NSBundle mainBundle] bundleIdentifier] ?: [[NSProcessInfo processInfo] processName];
	xpc_object_t message = xpc_dictionary_create(NULL, NULL, 0);
	xpc_dictionary_set_string(message, "darling-op", "post");
	xpc_dictionary_set_string(message, "bundle-id", bundle.UTF8String);
	xpc_dictionary_set_string(message, "notification-id", identifier.UTF8String);
	xpc_dictionary_set_value(message, "user-info", userInfo);
	xpc_object_t reply = xpc_connection_send_message_with_reply_sync(connection, message);
	CHECK(reply != NULL && xpc_get_type(reply) == XPC_TYPE_DICTIONARY);
}

static xpc_object_t xpc_plist(id plist)
{
	NSData *data = [NSPropertyListSerialization dataWithPropertyList:plist format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL];
	return xpc_data_create(data.bytes, data.length);
}

int main(void)
{
	@autoreleasepool {
		UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
		Delegate *delegate = [Delegate new];
		center.delegate = delegate;
		[center removeAllDeliveredNotifications];
		[center removeAllPendingNotificationRequests];

		NSData *bytes = [NSData dataWithBytes:"\0\1\377" length:3];
		NSDictionary *info = @{
			@"string": @"message 7 \u00e9", @"integer": @42, @"real": @1.5, @"yes": @YES,
			@"date": [NSDate dateWithTimeIntervalSince1970:1234567.5], @"data": bytes,
			@"array": @[ @"a", @[ @2 ], @{ @"deep": bytes } ], @"dictionary": @{ @"empty": @{} },
		};

		post(center, @"pending", info, 3600);
		UNNotificationContent *content = pending(center, @"pending");
		CHECK([content.userInfo isEqual:info]);
		CHECK([content.threadIdentifier isEqualToString:@"thread"]);
		[center removeAllPendingNotificationRequests];

		post(center, @"delivered", info, 0);
		content = delivered(center, @"delivered");
		CHECK([content.userInfo isEqual:info]);
		CHECK([content.threadIdentifier isEqualToString:@"thread"]);

		NSDictionary *large = @{ @"data": [NSMutableData dataWithLength:60000] };
		post(center, @"large", large, 0);
		CHECK([delivered(center, @"large").userInfo isEqual:large]);

		post(center, @"none", nil, 0);
		post(center, @"empty", @{}, 0);
		post(center, @"not-a-plist", @{ @"object": [NSObject new] }, 0);
		post(center, @"too-long", @{ @"data": [NSMutableData dataWithLength:70000] }, 0);
		for (NSString *identifier in @[ @"none", @"empty", @"not-a-plist", @"too-long" ]) {
			content = delivered(center, identifier);
			CHECK(content != nil && content.userInfo.count == 0);
		}

		xpc_connection_t connection = xpc_connection_create_mach_service("com.apple.usernoted", NULL, 0);
		xpc_connection_set_event_handler(connection, ^(xpc_object_t event) {});
		xpc_connection_resume(connection);
		post_raw(connection, @"raw-valid", xpc_plist(info));
		CHECK([delivered(center, @"raw-valid").userInfo isEqual:info]);
		post_raw(connection, @"raw-string", xpc_string_create("not data"));
		post_raw(connection, @"raw-number", xpc_int64_create(7));
		post_raw(connection, @"raw-garbage", xpc_data_create("bplist00\377\377", 10));
		post_raw(connection, @"raw-array", xpc_plist(@[ @"not a dictionary" ]));
		post_raw(connection, @"raw-long", xpc_plist(@{ @"data": [NSMutableData dataWithLength:70000] }));
		for (NSString *identifier in @[ @"raw-string", @"raw-number", @"raw-garbage", @"raw-array", @"raw-long" ]) {
			content = delivered(center, identifier);
			CHECK(content != nil && content.userInfo.count == 0);
		}

		[NSApplication sharedApplication];
		[NSApp activateIgnoringOtherApps:YES];
		for (int i = 0; i < 30 && ![NSApp isActive]; i++)
			spin(0.1);
		if (![NSApp isActive]) {
			printf("SKIP willPresent: this session does not make the process the active application\n");
		} else {
			delegate.presented = nil;
			post(center, @"presented", info, 0);
			for (int i = 0; i < 50 && !delegate.presented; i++)
				spin(0.1);
			CHECK([delegate.presented.request.content.userInfo isEqual:info]);
		}

		[center removeAllDeliveredNotifications];
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
