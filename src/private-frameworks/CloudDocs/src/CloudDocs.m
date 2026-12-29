// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

NSString *const BRCloudDocsErrorDomain = @"BRCloudDocsErrorDomain";

// The signature is inferred from the name and from calls on macOS without an Apple Account. Darling has none.
__attribute__((visibility("default")))
BOOL BRLoggedInUserHasManagedAppleID(BOOL *_Nullable isManaged, NSError *_Nullable *_Nullable error)
{
	if (isManaged)
		*isManaged = NO;
	if (error)
		*error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFeatureUnsupportedError userInfo:nil];
	return NO;
}
