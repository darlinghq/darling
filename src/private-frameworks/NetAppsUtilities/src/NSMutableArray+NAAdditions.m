// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

// Private selector observed at runtime; NetAppsUtilities ownership, category name,
// and nil-ignoring behavior are unmeasured guesses.
@implementation NSMutableArray (NAAdditions)

- (void)na_safeAddObject:(id)object
{
	if (object != nil)
		[self addObject:object];
}

@end
