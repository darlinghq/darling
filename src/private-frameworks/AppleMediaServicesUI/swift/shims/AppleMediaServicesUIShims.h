/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// The Objective-C types that the Swift API of AppleMediaServicesUI names. AppleMediaServices has them, but not in its header.
#import <Foundation/Foundation.h>

@interface AMSProcessInfo : NSObject
@end
@protocol AMSBagProtocol
@end
// The App Store's imports name a C structure or option set; a guest probe showed that it has 8 bytes.
typedef struct AMSMediaTaskType {
	NSUInteger rawValue;
} AMSMediaTaskType;
