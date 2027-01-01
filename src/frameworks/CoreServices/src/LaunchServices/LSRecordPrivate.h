/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import <LaunchServices/LSRecord.h>

// Initializers of the record classes that are not part of their interface.
@interface LSRecord (Private)
// The designated initializer: a record of the bundle at the URL
- (instancetype)_initWithURL:(NSURL *)url;
@end

@interface LSBundleRecord (Private)
- (instancetype)_initWithBundleURL:(NSURL *)url;
@end

@interface LSApplicationExtensionRecord (Private)
- (instancetype)_initWithExtensionURL:(NSURL *)url containingApplication:(LSApplicationRecord *)application;
@end

@interface LSPropertyList (Private)
- (instancetype)_initWithDictionary:(NSDictionary *)dictionary;
@end

// nil when the program is not signed or has no entitlements, and for a signature without SHA-256 hashes (old ones have
// SHA-1 only), which the reader refuses
NSDictionary *_LSCopySignedEntitlements(NSURL *executableURL) __attribute__((visibility("hidden")));
