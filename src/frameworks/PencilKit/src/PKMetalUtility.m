/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

/* Not part of PencilKit's public API. On macOS the method returns YES with a Metal device; NO without one is inferred. */
__attribute__((visibility("default")))
@interface PKMetalUtility : NSObject
+ (BOOL)isMetalAvailable;
@end

@implementation PKMetalUtility

+ (BOOL)isMetalAvailable
{
	static BOOL available;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		available = MTLCreateSystemDefaultDevice() != nil;
	});
	return available;
}

@end
