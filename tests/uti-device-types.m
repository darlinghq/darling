// Copyright (C) 2026 Lubos Dolezel
//
// The device types of Apple's HomePod and Apple Vision Pro are declared (as on macOS 26.7.3, where
// UTType(identifier) resolves them as declared types): com.apple.homepod conforms to com.apple.ios-device,
// com.apple.visionpro to com.apple.device, and com.apple.vision-pro to com.apple.visionpro.
#import <Foundation/Foundation.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        static NSString *const pairs[][2] = {
            { @"com.apple.homepod", @"com.apple.ios-device" },
            { @"com.apple.visionpro", @"com.apple.device" },
            { @"com.apple.vision-pro", @"com.apple.visionpro" },
        };
        int failures = 0;

        for (size_t i = 0; i < sizeof pairs / sizeof *pairs; i++) {
            UTType *type = [UTType typeWithIdentifier: pairs[i][0]];
            UTType *parent = [UTType typeWithIdentifier: pairs[i][1]];

            if (!type || !type.isDeclared || type.isDynamic) {
                printf("FAIL: %s is not a declared type\n", pairs[i][0].UTF8String);
                failures++;
            } else if (!parent || ![type conformsToType: parent]) {
                printf("FAIL: %s does not conform to %s\n", pairs[i][0].UTF8String, pairs[i][1].UTF8String);
                failures++;
            }
        }
        if (failures == 0) {
            puts("PASS: uti-device-types");
        }
        return failures ? 1 : 0;
    }
}
