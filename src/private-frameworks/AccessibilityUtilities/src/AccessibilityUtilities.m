// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AccessibilityUtilities/AccessibilityUtilities.h>
#include <dispatch/dispatch.h>
#include <limits.h>
#include <math.h>

#define AX_EXPORT __attribute__((visibility("default")))

AX_EXPORT NSString *AXDurationStringForDurationWithSeconds(NSTimeInterval duration) {
    if (!isfinite(duration) || duration <= 0.0) {
        return @"0 seconds";
    }
    double rounded = round(duration);
    long long totalSeconds;
    if (rounded >= 9223372036854775808.0) {
        totalSeconds = LLONG_MAX;
    } else {
        totalSeconds = (long long)rounded;
    }
    long long hours = totalSeconds / 3600;
    long long minutes = (totalSeconds % 3600) / 60;
    long long seconds = totalSeconds % 60;

    NSMutableArray<NSString *> *parts = [NSMutableArray arrayWithCapacity:3];
    if (hours > 0) {
        [parts addObject:[NSString stringWithFormat:@"%lld %@", hours, hours == 1 ? @"hour" : @"hours"]];
    }
    if (minutes > 0) {
        [parts addObject:[NSString stringWithFormat:@"%lld %@", minutes, minutes == 1 ? @"minute" : @"minutes"]];
    }
    if (seconds > 0 || [parts count] == 0) {
        [parts addObject:[NSString stringWithFormat:@"%lld %@", seconds, seconds == 1 ? @"second" : @"seconds"]];
    }
    return [parts componentsJoinedByString:@", "];
}

#ifdef AX_NO_SWIFT
@implementation AXSettings

+ (AXSettings *)sharedInstance {
    static AXSettings *shared = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        shared = [[AXSettings alloc] init];
    });
    return shared;
}

- (instancetype)init {
    return [super init];
}

@end
#endif
