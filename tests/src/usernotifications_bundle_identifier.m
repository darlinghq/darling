// CFLAGS: -fobjc-arc -framework Foundation -framework UserNotifications
/* A notification centre for an app that is named by its bundle identifier, as News makes one, as it behaves on
 * macOS 26.7.3. */
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

@interface UNUserNotificationCenter (SPI)
- (instancetype)initWithBundleIdentifier:(NSString *)bundleIdentifier;
@property (copy) NSString *bundleIdentifier;
@property (weak) id privateDelegate;
@end

static int failures;
#define CHECK(...) do { int ok = !!(__VA_ARGS__); printf("%s %s\n", ok ? "PASS" : "FAIL", #__VA_ARGS__); failures += !ok; } while (0)

static NSUInteger pending(UNUserNotificationCenter *center)
{
	__block NSUInteger count = NSNotFound;
	[center getPendingNotificationRequestsWithCompletionHandler:^(NSArray *requests) { count = requests.count; }];
	for (int i = 0; i < 100 && count == NSNotFound; i++)
		[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
	return count;
}

int main(void)
{
	@autoreleasepool {
		NSMutableString *name = [@"org.example.one" mutableCopy];
		UNUserNotificationCenter *one = [[UNUserNotificationCenter alloc] initWithBundleIdentifier:name];
		[name setString:@"changed"];
		CHECK([one isMemberOfClass:[UNUserNotificationCenter class]] && [one.bundleIdentifier isEqual:@"org.example.one"]);
		CHECK([[UNUserNotificationCenter alloc] initWithBundleIdentifier:@"org.example.one"] != one);
		one.bundleIdentifier = @"org.example.two";
		CHECK([one.bundleIdentifier isEqual:@"org.example.two"]);
		CHECK(one.privateDelegate == nil);
		@autoreleasepool {
			NSObject *delegate = [NSObject new];
			one.privateDelegate = delegate;
			CHECK(one.privateDelegate == delegate && one.delegate == nil);
		}
		CHECK(one.privateDelegate == nil); // it's weak

		NSString *reason = nil;
		@try {
			(void)[[UNUserNotificationCenter alloc] initWithBundleIdentifier:nil];
		} @catch (NSException *exception) {
			reason = [exception.name stringByAppendingFormat:@": %@", exception.reason];
		}
		CHECK([reason isEqual:@"NSInternalInconsistencyException: Invalid parameter not satisfying: bundleIdentifier != nil"]);

		// Each centre has its own requests. macOS refuses to add one for a program without permission.
		UNUserNotificationCenter *other = [[UNUserNotificationCenter alloc] initWithBundleIdentifier:@"org.example.other"];
		__block NSError *error = nil;
		__block BOOL added = NO;
		UNNotificationTrigger *trigger = [UNTimeIntervalNotificationTrigger triggerWithTimeInterval:3600 repeats:NO];
		[one addNotificationRequest:[UNNotificationRequest requestWithIdentifier:@"request" content:[UNMutableNotificationContent new] trigger:trigger]
		      withCompletionHandler:^(NSError *result) { error = result; added = YES; }];
		for (int i = 0; i < 100 && !added; i++)
			[[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
		CHECK(added);
		CHECK(pending(one) == (error ? 0 : 1));
		CHECK(pending(other) == 0);
		CHECK(pending([UNUserNotificationCenter currentNotificationCenter]) == 0);
		[one removeAllPendingNotificationRequests];
		CHECK(pending(one) == 0);
		one.bundleIdentifier = nil;
		CHECK(one.bundleIdentifier == nil && pending(one) == 0);
		printf("%d failures\n", failures);
		return failures != 0;
	}
}
