// CFLAGS: -framework UserNotifications -framework Foundation
// Copyright (C) 2026 Lubos Dolezel
//
// +[NSString localizedUserNotificationStringForKey:arguments:] (UserNotifications) returns the string
// for a notification's title or body: the key is localized from the main bundle's strings, and the
// arguments are substituted into the result. Written from the public documentation; this test
// bundle has no Localizable.strings, so the key is the format. Not yet compared against macOS.
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

static int failures;

static void expect(NSString *got, NSString *expected, const char *what)
{
	if (![got isEqualToString:expected])
	{
		printf("FAIL: %s: got '%s', expected '%s'\n", what, got.UTF8String, expected.UTF8String);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect([NSString localizedUserNotificationStringForKey:@"Export finished" arguments:nil], @"Export finished", "no arguments");
		expect([NSString localizedUserNotificationStringForKey:@"Export finished" arguments:@[]], @"Export finished", "empty arguments");
		expect([NSString localizedUserNotificationStringForKey:@"Saved %@ to %@" arguments:@[@"a.mp4", @"Movies"]], @"Saved a.mp4 to Movies", "sequential");
		expect([NSString localizedUserNotificationStringForKey:@"%2$@ then %1$@" arguments:@[@"one", @"two"]], @"two then one", "positional");
		expect([NSString localizedUserNotificationStringForKey:@"100%% of %@" arguments:@[@"it"]], @"100% of it", "percent sign");
		expect([NSString localizedUserNotificationStringForKey:@"Count %@" arguments:@[@3]], @"Count 3", "number argument");
		expect([NSString localizedUserNotificationStringForKey:@"Missing %@" arguments:@[]], @"Missing %@", "specifier without argument");
		expect([NSString localizedUserNotificationStringForKey:@"Ends with %" arguments:@[@"x"]], @"Ends with %", "trailing percent");
	}
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
