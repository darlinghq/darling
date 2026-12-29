// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

// QUIRK: the values do not follow the alphabetical order of the documentation, which gives none.
// Black-box observation on macOS 26.7.3 (tier 2); test: cinematic_swift.
typedef NS_ENUM(NSInteger, CNSpatialAudioRenderingStyle) {
	CNSpatialAudioRenderingStyleCinematic = 0,
	CNSpatialAudioRenderingStyleStudio = 1,
	CNSpatialAudioRenderingStyleInFrame = 2,
	CNSpatialAudioRenderingStyleCinematicBackgroundStem = 3,
	CNSpatialAudioRenderingStyleCinematicForegroundStem = 4,
	CNSpatialAudioRenderingStyleStudioForegroundStem = 5,
	CNSpatialAudioRenderingStyleInFrameForegroundStem = 6,
	CNSpatialAudioRenderingStyleStandard = 7,
	CNSpatialAudioRenderingStyleStudioBackgroundStem = 8,
	CNSpatialAudioRenderingStyleInFrameBackgroundStem = 9,
};
