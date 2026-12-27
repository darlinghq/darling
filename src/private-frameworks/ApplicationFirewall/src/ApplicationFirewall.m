// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

// On macOS 26.7.3 the result was 0 for every application that was tried (PROVENANCE.md). Darling has no firewall.
__attribute__((visibility("default"))) long AFGetAppStateByBundleID(CFStringRef bundleID)
{
	NSLog(@"AFGetAppStateByBundleID: there is no firewall, no state for %@", bundleID);
	return 0;
}
