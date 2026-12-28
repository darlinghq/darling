// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// The value that macOS has when a process starts. Whether macOS changes it later is not known.
EXPORT uint64_t UIAccessibilityTraitTextEntry = 0;

// Hours, minutes and seconds. On macOS the text also has attributes for speech.
EXPORT NSString *UIAXTimeStringForDuration(NSTimeInterval duration)
{
	long hours = duration / 3600, minutes = (duration - hours * 3600.0) / 60;
	return [NSMutableString stringWithFormat:@"%ld:%ld:%f", hours, minutes, duration - hours * 3600.0 - minutes * 60.0];
}

// A stub: Darling has no screen reader that could speak.
EXPORT void UIAccessibilitySpeakAndDoNotBeInterrupted(id text)
{
	NSLog(@"UIAccessibility: UIAccessibilitySpeakAndDoNotBeInterrupted is a stub");
}
