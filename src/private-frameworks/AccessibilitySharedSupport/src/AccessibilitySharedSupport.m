// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stub: macOS has eight contexts, which are not known here.
EXPORT NSArray *AXSSVoiceOverAvailableTextualContextIdentifiers(void)
{
	NSLog(@"STUB: AXSSVoiceOverAvailableTextualContextIdentifiers finds no context");
	return [NSArray array];
}

// As there are no contexts, every identifier is unknown. An unknown one gives nil, as on macOS.
EXPORT NSString *AXSSVoiceOverLocalizedNameForTextualContextIdentifier(NSString *identifier)
{
	return nil;
}

EXPORT NSString *AXSSVoiceOverSymbolNameForTextualContextIdentifier(NSString *identifier)
{
	return nil;
}
