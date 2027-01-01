// CFLAGS: -fobjc-arc -framework Foundation -framework UserNotifications
/* A scheduled notification that is removed before it's due isn't delivered. */
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static void spin(NSTimeInterval seconds)
{
	[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static BOOL schedule(UNUserNotificationCenter *center, NSString *identifier)
{
	__block BOOL done = NO, added = NO;
	UNNotificationTrigger *trigger = [UNTimeIntervalNotificationTrigger triggerWithTimeInterval:2 repeats:NO];
	[center addNotificationRequest:[UNNotificationRequest requestWithIdentifier:identifier content:[UNMutableNotificationContent new] trigger:trigger]
	         withCompletionHandler:^(NSError *error) { added = error == nil; done = YES; }];
	for (int i = 0; i < 100 && !done; i++)
		spin(0.1);
	return added;
}

static NSSet *delivered(UNUserNotificationCenter *center)
{
	__block NSSet *identifiers = nil;
	[center getDeliveredNotificationsWithCompletionHandler:^(NSArray<UNNotification *> *notifications) { identifiers = [NSSet setWithArray:[notifications valueForKeyPath:@"request.identifier"]]; }];
	for (int i = 0; i < 100 && !identifiers; i++)
		spin(0.1);
	return identifiers;
}

@interface UNUserNotificationCenter (NotPublic)
- (NSArray<UNNotification *> *)deliveredNotifications;
@end

int main(void)
{
	@autoreleasepool {
		UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
		[center removeAllDeliveredNotifications];
		CHECK(schedule(center, @"removed") && schedule(center, @"kept"));
		[center removePendingNotificationRequestsWithIdentifiers:@[ @"removed" ]];
		spin(4);
		CHECK([delivered(center) isEqual:[NSSet setWithObject:@"kept"]]);
		CHECK([[center.deliveredNotifications valueForKeyPath:@"request.identifier"] isEqual:@[ @"kept" ]]);

		[center removeAllDeliveredNotifications];
		CHECK(schedule(center, @"one") && schedule(center, @"two"));
		[center removeAllPendingNotificationRequests];
		spin(4);
		CHECK([delivered(center) isEqual:[NSSet set]]);
		CHECK([center.deliveredNotifications isEqual:@[]]);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
