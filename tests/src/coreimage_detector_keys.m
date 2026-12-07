// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 fr4nck
//
// The CIDetector option keys CIDetectorAspectRatio and CIDetectorFocalLength (the rectangle detector's options). The documentation
// gives no string values: this test pins the symbol names (the values the exported constants have on macOS 26.7.3 and 10.14.4) and
// checks that each key is a non-empty NSString that differs from the other detector keys.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

static void checkKey(const char *name, NSString *value, NSArray<NSString *> *others)
{
	if (value == nil || ![value isKindOfClass:[NSString class]] || [value length] == 0) {
		printf("FAIL: %s is nil, not an NSString or empty\n", name);
		failures++;
		return;
	}
	if (![value isEqualToString:[NSString stringWithUTF8String:name]]) {
		printf("FAIL: %s is '%s'\n", name, [value UTF8String]);
		failures++;
	}
	for (NSString *other in others) {
		if ([value isEqualToString:other]) {
			printf("FAIL: %s has the same value as another key (%s)\n", name, [other UTF8String]);
			failures++;
		}
	}
}

int main(void)
{
	@autoreleasepool {
		NSArray *others = @[ CIDetectorAccuracy, CIDetectorTracking, CIDetectorMinFeatureSize, CIDetectorImageOrientation ];

		checkKey("CIDetectorAspectRatio", CIDetectorAspectRatio, others);
		checkKey("CIDetectorFocalLength", CIDetectorFocalLength, others);
		if ([CIDetectorAspectRatio isEqualToString:CIDetectorFocalLength]) {
			printf("FAIL: the two keys are equal\n");
			failures++;
		}
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
