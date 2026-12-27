// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// A stub. What it takes and returns is not known, and a wrong result could tell the caller that a disk was restored.
// So it ends the program.
EXPORT void RestoreOperation(void)
{
	NSLog(@"Restore: RestoreOperation is not supported, nothing was restored");
	abort();
}
