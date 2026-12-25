// CFLAGS: -framework Foundation -framework UserNotifications
// Copyright (C) 2026 Darling developers
//
// UserNotifications string constants: the values are the ones read from the constants on macOS.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#include <stdio.h>

static int failures;

static void expect_string(const char *name, NSString *value, NSString *expected)
{
	if (![value isEqualToString:expected]) {
		printf("FAIL: %s is \"%s\", expected \"%s\"\n", name, [value UTF8String] ?: "(nil)", [expected UTF8String]);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		expect_string("UNNotificationAttachmentOptionsThumbnailClippingRectKey", UNNotificationAttachmentOptionsThumbnailClippingRectKey, @"thumbnailClippingRect");
		expect_string("UNNotificationAttachmentOptionsThumbnailHiddenKey", UNNotificationAttachmentOptionsThumbnailHiddenKey, @"thumbnailHidden");
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
