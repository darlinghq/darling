// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

// GUESS: returns the user's Weather library directory path; inferred from symbol name.
NSString *WDWeatherLibraryDirectory(void) {
	NSArray<NSString *> *paths = NSSearchPathForDirectoriesInDomains(
		NSLibraryDirectory, NSUserDomainMask, YES);
	NSString *libraryDir = paths.firstObject;
	if (libraryDir.length == 0) {
		libraryDir = [NSHomeDirectory() stringByAppendingPathComponent:@"Library"];
	}
	return [libraryDir stringByAppendingPathComponent:@"Weather"];
}
