// CFLAGS: -framework Foundation -framework UserNotifications
//
// Copyright (C) 2026 Darling developers
//
// The UserNotifications error domain and the thumbnail time option key.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString *const UNErrorDomain;
extern NSString *const UNNotificationAttachmentOptionsThumbnailTimeKey;

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

	@autoreleasepool {
		const struct { const char *name; NSString *value; NSString *expected; } rows[] = {
			{ "UNErrorDomain", UNErrorDomain, @"UNErrorDomain" },
			{ "UNNotificationAttachmentOptionsThumbnailTimeKey", UNNotificationAttachmentOptionsThumbnailTimeKey, @"thumbnailTime" },
		};
		for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
			if (![rows[i].value isEqualToString: rows[i].expected]) {
				printf("FAIL: %s is %s\n", rows[i].name, [rows[i].value UTF8String]);
				failures++;
			}
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
