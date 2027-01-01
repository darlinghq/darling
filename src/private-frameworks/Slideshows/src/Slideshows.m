// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <AppKit/AppKit.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so no slideshow is made, played or exported.
DARLING_STUB_CLASS(MPAnimationPath)
DARLING_STUB_SUBCLASS(MPAnimationPathKeyframed, MPAnimationPath)
DARLING_STUB_CLASS(MPAssetManager)
DARLING_STUB_CLASS(MPAuthoringController)
DARLING_STUB_CLASS_OF(MPDocument, NSDocument)
DARLING_STUB_CLASS(MPEffect)
DARLING_STUB_CLASS(MPEffectManager)
DARLING_STUB_CLASS(MPUtilities)
DARLING_STUB_CLASS_OF(MRMarimbaTextView, NSTextView)
DARLING_STUB_CLASS_OF(OFNSViewController, NSViewController)
DARLING_STUB_CLASS(OKMediaItem)
DARLING_STUB_CLASS(OMSlideshow)
DARLING_STUB_CLASS(OMSlideshowManager)
DARLING_STUB_SUBCLASS(OMSlideshowMediaItem, OKMediaItem)
DARLING_STUB_CLASS(OMSlideshowTheme)
DARLING_STUB_SUBCLASS(OMSlideshowViewController, OFNSViewController)
DARLING_STUB_CLASS(OMSynopsisPath)

EXPORT NSString *const kMPAuthoringSubtitles = @"kMPAuthoringSubtitles";
EXPORT NSString *const kMPAuthoringTitleStrings = @"kMPAuthoringTitleStrings";
EXPORT NSString *const kMPSlideAnimatedCropCenterKey = @"center";
EXPORT NSString *const kMPSlideAnimatedCropZoomKey = @"scale";
EXPORT NSString *const kOMSlideshowExport60FPSKey = @"export60FPS";
EXPORT NSString *const kOMSlideshowExportHeightKey = @"exportHeight";
EXPORT NSString *const kOMSlideshowExportPresetKey = @"exportPreset";
EXPORT NSString *const kOMSlideshowExportWidthKey = @"exportWidth";

// GUESS: the type. On macOS they are nil, too, when nothing has used the framework yet.
EXPORT NSString *kOMSlideshowSynopsisCollectionGroups = nil;
EXPORT NSString *kOMSlideshowSynopsisGroupItems = nil;
EXPORT NSString *kOMSlideshowSynopsisItemAttachments = nil;
EXPORT NSString *kOMSlideshowSynopsisItemType = nil;
EXPORT NSString *kOMSlideshowSynopsisItemValue = nil;
