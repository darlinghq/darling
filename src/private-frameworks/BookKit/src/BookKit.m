// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so nothing in the library is found.
DARLING_STUB_CLASS(BKAgent)

EXPORT NSString *const kBKAgentLibraryUpdatedNotification = @"BKAgentLibraryUpdatedNotification";
EXPORT NSString *const kBKAgentMetadataKeyPath = @"path";
EXPORT NSString *const kBKAgentRestartedNotification = @"BKAgentRestartedNotification";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const kBKAgentMetadataKeyGeneratedItemId = @"kBKAgentMetadataKeyGeneratedItemId";
