// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <UIKit/UIKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS_OF(DialerController, UIViewController)
DARLING_STUB_SUBCLASS(MPKeypadViewController, DialerController)
DARLING_STUB_CLASS(PHDevice)

EXPORT NSNumberFormatter *SharedNumberFormatter(void)
{
	static NSNumberFormatter *formatter;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ formatter = [[NSNumberFormatter alloc] init]; });
	return formatter;
}

// A stub: what it takes, does and returns is not known.
EXPORT id InitializeIconAndTitle(void)
{
	NSLog(@"CallsDialer: InitializeIconAndTitle is a stub");
	return nil;
}
