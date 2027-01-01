// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stub: which groups are not valid is not known. macOS answers YES for every number that was tried, also for 0 and the largest one.
EXPORT BOOL PTGroupIDIsValid(uint32_t group)
{
	NSLog(@"STUB: PTGroupIDIsValid answers YES without a check");
	return YES;
}
