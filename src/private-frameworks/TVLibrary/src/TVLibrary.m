// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no library is shown and nothing is played.
DARLING_STUB_CLASS_OF(TVLibraryActivityButtonController, NSViewController)
DARLING_STUB_CLASS(TVLibraryInterfaceGlue)
DARLING_STUB_CLASS_OF(TVLibraryViewController, NSViewController)
DARLING_STUB_CLASS(TVPlaybackEngineProvider)

EXPORT NSString *const TVPlaybackEngineDidFinishPlaybackNotification = @"TVPlaybackEngineDidFinishPlaybackNotification";
EXPORT NSString *const TVPlaybackEngineDidReportPlaybackToUTSNotification = @"TVPlaybackEngineDidReportPlaybackToUTSNotification";
EXPORT NSString *const TVPlaybackEngineDidStopPlaybackNotification = @"TVPlaybackEngineDidStopPlaybackNotification";
EXPORT NSString *const TVPlaybackEngineVideoDidCrossPostPlayBoundaryNotification = @"TVPlaybackEngineVideoDidCrossPostPlayBoundaryNotification";
EXPORT NSString *const TVPlaybackEngineWillStartPlaybackNotification = @"TVPlaybackEngineWillStartPlaybackNotification";
EXPORT NSString *const TVPlaybackPIPModeExitedNotification = @"TVPlaybackPIPModeExitedNotification";
EXPORT NSString *const TVPlaybackPlayheadPositionRangeChangedNotification = @"TVPlaybackPlayheadPositionRangeChangedNotification";
