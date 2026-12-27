// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// GUESS: the texts are the names. On macOS they are others.
EXPORT NSString *const kSetupAssistantWindowDataKey = @"kSetupAssistantWindowDataKey";
EXPORT NSString *const kSetupAssistantWindowScreenNumberKey = @"kSetupAssistantWindowScreenNumberKey";
EXPORT NSString *const kSetupAssistantWindowXPositionKey = @"kSetupAssistantWindowXPositionKey";
EXPORT NSString *const kSetupAssistantWindowYPositionKey = @"kSetupAssistantWindowYPositionKey";

// A stub: the methods of this class are not known.
DARLING_STUB_CLASS(SALauncher)
