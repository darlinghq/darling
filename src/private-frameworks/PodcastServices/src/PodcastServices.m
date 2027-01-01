// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no episode is found or changed.
DARLING_STUB_CLASS(PODContentAnchor)
DARLING_STUB_CLASS(PODContentChange)
DARLING_STUB_CLASS(PODContentChangeEntityData)
DARLING_STUB_CLASS(PODContentChangeSetBuilder)
DARLING_STUB_CLASS(PODContentEntity)
DARLING_STUB_CLASS(PODService)
DARLING_STUB_SUBCLASS(PODContentService, PODService)
DARLING_STUB_SUBCLASS(PODEpisode, PODContentEntity)
DARLING_STUB_SUBCLASS(PODEpisodeChange, PODContentChange)
DARLING_STUB_SUBCLASS(PODPlaylistChange, PODContentChange)
DARLING_STUB_SUBCLASS(PODPlaylistChangeEntityData, PODContentChangeEntityData)
DARLING_STUB_SUBCLASS(PODShowArtworkChange, PODContentChange)
DARLING_STUB_SUBCLASS(PODShowChange, PODContentChange)

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const PODContentDomainSyncToApp = @"PODContentDomainSyncToApp";
EXPORT NSString *const PODContentDomainSyncToDevice = @"PODContentDomainSyncToDevice";
