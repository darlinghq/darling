// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

EXPORT NSString *const kObliterationTypeKey = @"ObliterationType";
EXPORT NSString *const kObliterationMessageKey = @"ObliterationMessage";
EXPORT NSString *const kObliterationTypeWipeAndBrick = @"ObliterationTypeWipeAndBrick";

// Darling cannot erase the computer.
EXPORT BOOL Mobile_Obliterate_IsSupported(void)
{
	return NO;
}

// A stub. It is not known which result means failure, and a wrong one could tell the caller that everything was erased.
// So it ends the program. Programs should not get here, because Mobile_Obliterate_IsSupported says no.
EXPORT void Mobile_Obliterate(void)
{
	NSLog(@"MobileObliteration: Mobile_Obliterate is not supported, nothing was erased");
	abort();
}
