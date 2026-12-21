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
