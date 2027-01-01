// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS(TSAppMonitor)
DARLING_STUB_CLASS(TUAssembly)
DARLING_STUB_CLASS(TUKeyboardInputMonitor)
DARLING_STUB_CLASS(TUWindowRestorationManager)

// GUESS: the value is the symbol's own name. Nothing posts it here.
EXPORT NSString *const TUDidFinishRestoringWindowsNotification = @"TUDidFinishRestoringWindowsNotification";
