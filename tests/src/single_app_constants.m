// CFLAGS: -framework Foundation -framework CoreBluetooth -framework UserNotifications -framework Vision
//
// Copyright (C) 2026 Darling developers
//
// Constants that Books, FindMy and Freeform import. The values were printed on macOS 26.7.3.
// Each one is declared here, so the program links only if the symbol is exported.

#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString *const CBManagerNeedsRestrictedStateOperation;
extern NSString *const UNNotificationAttachmentOptionsHiddenFromDefaultExpandedViewKey;
extern NSString *const VNComputeStageMain;

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		const struct { NSString *value, *expected; } rows[] = {
			{ CBManagerNeedsRestrictedStateOperation, @"kCBManagerNeedsRestrictedStateOperation" },
			{ UNNotificationAttachmentOptionsHiddenFromDefaultExpandedViewKey, @"hidden" },
			{ VNComputeStageMain, @"VNComputeStageMain" },
		};
		for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
			if (![rows[i].value isEqualToString:rows[i].expected]) {
				printf("FAIL %s is %s\n", [rows[i].expected UTF8String], [rows[i].value UTF8String]);
				failures++;
			}
		}
	}

	if (!failures)
		printf("PASS\n");
	return failures != 0;
}
