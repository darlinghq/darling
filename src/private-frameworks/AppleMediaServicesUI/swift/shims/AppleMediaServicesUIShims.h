/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

// The Objective-C and C types that the Swift API of AppleMediaServicesUI names. The bag protocol is the one of
// AppleMediaServices; the process class is not in that framework's header.
#import <Foundation/Foundation.h>
#import "AppleMediaServicesShims.h"

@interface AMSProcessInfo : NSObject
@end
// The App Store's imports name a C structure or option set; a guest probe showed that it has 8 bytes.
typedef struct AMSMediaTaskType {
	NSUInteger rawValue;
} AMSMediaTaskType;
