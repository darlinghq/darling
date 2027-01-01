// CFLAGS: -framework Foundation -framework UserNotifications
// UNUserNotificationCenter calls its completion handlers on a background thread, one at a time and in order, and the main
// thread may wait for them. Observed on macOS 26.7.3, where the program must be in an application bundle.
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

static void waitFor(const char *what, void (^start)(void (^done)(void)))
{
	dispatch_semaphore_t finished = dispatch_semaphore_create(0);
	__block BOOL onMain = YES;
	start(^{
		onMain = [NSThread isMainThread];
		dispatch_semaphore_signal(finished);
	});
	BOOL came = dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0;
	BOOL ok = came && !onMain;
	printf("%s %s: %s\n", ok ? "ok  " : "FAIL", what, !came ? "no call within 5 s" : onMain ? "main thread" : "background");
	failures += !ok;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
		waitFor("settings", ^(void (^done)(void)) {
			[center getNotificationSettingsWithCompletionHandler:^(UNNotificationSettings *settings) { done(); }];
		});
		waitFor("categories", ^(void (^done)(void)) {
			[center getNotificationCategoriesWithCompletionHandler:^(NSSet *categories) { done(); }];
		});
		waitFor("authorization", ^(void (^done)(void)) {
			[center requestAuthorizationWithOptions:UNAuthorizationOptionProvisional
				completionHandler:^(BOOL granted, NSError *error) { done(); }];
		});
		waitFor("add", ^(void (^done)(void)) {
			UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];
			content.title = @"title";
			UNNotificationTrigger *later = [UNTimeIntervalNotificationTrigger triggerWithTimeInterval:600 repeats:NO];
			[center addNotificationRequest:[UNNotificationRequest requestWithIdentifier:@"one" content:content trigger:later]
				withCompletionHandler:^(NSError *error) { done(); }];
		});
		waitFor("pending", ^(void (^done)(void)) {
			[center getPendingNotificationRequestsWithCompletionHandler:^(NSArray *requests) { done(); }];
		});
		waitFor("delivered", ^(void (^done)(void)) {
			[center getDeliveredNotificationsWithCompletionHandler:^(NSArray *notifications) { done(); }];
		});
		waitFor("badge", ^(void (^done)(void)) {
			[center setBadgeCount:0 withCompletionHandler:^(NSError *error) { done(); }];
		});

		static atomic_int active, position, wrong;
		dispatch_group_t group = dispatch_group_create();
		for (int i = 0; i < 8; i++) {
			dispatch_group_enter(group);
			[center getNotificationSettingsWithCompletionHandler:^(UNNotificationSettings *settings) {
				if (atomic_fetch_add(&active, 1) != 0 || atomic_fetch_add(&position, 1) != i)
					atomic_fetch_add(&wrong, 1);
				usleep(50000);
				atomic_fetch_sub(&active, 1);
				dispatch_group_leave(group);
			}];
		}
		long late = dispatch_group_wait(group, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		BOOL ok = late == 0 && wrong == 0;
		printf("%s 8 calls: one handler at a time, in order\n", ok ? "ok  " : "FAIL");
		failures += !ok;
		[center removeAllPendingNotificationRequests];
	}
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures != 0;
}
