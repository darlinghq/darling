// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <math.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so they hold nothing.
DARLING_STUB_CLASS(IPAColorProfile)
DARLING_STUB_CLASS(IPAEditOperation)
DARLING_STUB_CLASS(IPAImageSizePolicy)

EXPORT NSString *const IPALivePhotoAdjustment_AutoLoop_Flavor_AutoLoop = @"AutoLoop";
EXPORT NSString *const IPALivePhotoAdjustment_AutoLoop_Flavor_LongExposure = @"LongExposure";
EXPORT NSString *const IPALivePhotoAdjustment_AutoLoop_Flavor_Mirror = @"Mirror";
EXPORT NSString *const IPALivePhotoAdjustment_AutoLoop_Flavor = @"flavor";
EXPORT NSString *const IPALivePhotoAdjustment_AutoLoop_Identifier = @"AutoLoop";
EXPORT NSString *const IPALivePhotoAdjustment_AutoLoop_Recipe = @"recipe";
EXPORT NSString *const IPALivePhotoAdjustment_HighResolutionFusion_Identifier = @"HighResolutionFusion";
EXPORT NSString *const IPALivePhotoAdjustment_KeyFrame_Identifier = @"LivePhotoKeyFrame";
EXPORT NSString *const IPALivePhotoAdjustment_Mute_Identifier = @"Mute";
EXPORT NSString *const IPAPhotoAdjustment_CinematicDepthEffect_Identifier = @"CinematicDepthEffect";
EXPORT NSString *const IPAPhotoAdjustment_Crop_Identifier = @"Crop";
EXPORT NSString *const IPAPhotoAdjustment_DepthEffect_Aperture = @"aperture";
EXPORT NSString *const IPAPhotoAdjustment_DepthEffect_DepthInfo = @"depthInfo";
EXPORT NSString *const IPAPhotoAdjustment_DepthEffect_FocusRect = @"focusRect";
EXPORT NSString *const IPAPhotoAdjustment_DepthEffect_GlassesMatteAllowed = @"glassesMatteAllowed";
EXPORT NSString *const IPAPhotoAdjustment_DepthEffect_Identifier = @"DepthEffect";
EXPORT NSString *const IPAPhotoAdjustment_Effect_Identifier = @"Effect";
EXPORT NSString *const IPAPhotoAdjustment_PortraitEffect_Identifier = @"PortraitEffect";
EXPORT NSString *const IPAPhotoAdjustment_PortraitEffect_PortraitEffectFilterName = @"portraitEffectFilterName";
EXPORT NSString *const IPAPhotoAdjustment_PortraitEffect_PortraitInfo = @"portraitInfo";
EXPORT NSString *const IPAPhotoAdjustment_PortraitEffect_SpillMatteAllowed = @"spillMatteAllowed";
EXPORT NSString *const IPAPhotoAdjustment_PortraitEffect_Strength = @"strength";
EXPORT NSString *const IPAPhotoAdjustment_RedEyeBB_Identifier = @"RedEyeBB";
EXPORT NSString *const IPAPhotoAdjustment_Retouch_Identifier = @"Retouch";
EXPORT NSString *const IPAPhotoAdjustment_SloMo_Identifier = @"SlowMotion";
EXPORT NSString *const IPAPhotoAdjustment_SmartBlackAndWhite_Identifier = @"SmartBlackAndWhite";
EXPORT NSString *const IPAPhotoAdjustment_SmartColor_Identifier = @"SmartColor";
EXPORT NSString *const IPAPhotoAdjustment_SmartTone_Identifier = @"SmartTone";
EXPORT NSString *const IPAPhotoAdjustment_SpatialAudio_Identifier = @"SpatialAudio";
EXPORT NSString *const IPAPhotoAdjustment_WhiteBalance_Identifier = @"WhiteBalance";
EXPORT NSString *const IPAVideoAdjustment_Trim_Identifier = @"Trim";
EXPORT NSString *const IPAVideoAdjustment_Trim_Key_EndTime = @"endTime";
EXPORT NSString *const IPAVideoAdjustment_Trim_Key_StartTime = @"startTime";

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const IPAAdjustmentOriginator_iOS_Camera = @"IPAAdjustmentOriginator_iOS_Camera";
EXPORT NSString *const IPAAdjustmentOriginator_iOS_Photos = @"IPAAdjustmentOriginator_iOS_Photos";
EXPORT NSString *const IPAAdjustmentOriginator_OSX_Legacy = @"IPAAdjustmentOriginator_OSX_Legacy";
EXPORT NSString *const IPAAdjustmentOriginator_OSX_Photos = @"IPAAdjustmentOriginator_OSX_Photos";
EXPORT NSString *const IPAAdjustmentOriginator_Unknown = @"IPAAdjustmentOriginator_Unknown";
EXPORT NSString *const IPADestructiveVideoAdjustmentFormat = @"IPADestructiveVideoAdjustmentFormat";
EXPORT NSString *const IPAPhotoAdjustment_PosterFrame_Identifier = @"IPAPhotoAdjustment_PosterFrame_Identifier";
EXPORT NSString *const IPAUnknownAdjustmentFormat = @"IPAUnknownAdjustmentFormat";
EXPORT NSString *const IPAVideoLogComponent = @"IPAVideoLogComponent";
EXPORT NSString *const PAAutoCalculator_Identifier_CurvesGrayscale_v2 = @"PAAutoCalculator_Identifier_CurvesGrayscale_v2";
EXPORT NSString *const PAAutoCalculator_Identifier_CurvesSeparateChannels = @"PAAutoCalculator_Identifier_CurvesSeparateChannels";
EXPORT NSString *const PAAutoCalculator_Identifier_Default = @"PAAutoCalculator_Identifier_Default";
EXPORT NSString *const PAAutoCalculator_Identifier_LevelsLuminance = @"PAAutoCalculator_Identifier_LevelsLuminance";
EXPORT NSString *const PAAutoCalculator_Identifier_LevelsRGB = @"PAAutoCalculator_Identifier_LevelsRGB";

typedef struct {
	NSInteger width, height;
} IntSize; // GUESS: the name

EXPORT const IntSize PFZeroIntSize = { 0, 0 };

// MARK: Orientations, 1 to 8 as in EXIF

EXPORT BOOL IPAOrientationIsValid(NSInteger orientation)
{
	return orientation >= 1 && orientation <= 8;
}

static BOOL swapsAxes(NSInteger orientation)
{
	return orientation >= 5 && orientation <= 8;
}

EXPORT NSInteger IPAOrientationInverse(NSInteger orientation)
{
	return orientation == 6 ? 8 : orientation == 8 ? 6 : orientation;
}

// macOS aborts if an orientation is not valid.
EXPORT NSInteger IPAOrientationConcat(NSInteger first, NSInteger second)
{
	static const uint8_t results[8][8] = {
		{ 1, 2, 3, 4, 5, 6, 7, 8 },
		{ 2, 1, 4, 3, 8, 7, 6, 5 },
		{ 3, 4, 1, 2, 7, 8, 5, 6 },
		{ 4, 3, 2, 1, 6, 5, 8, 7 },
		{ 5, 6, 7, 8, 1, 2, 3, 4 },
		{ 6, 5, 8, 7, 4, 3, 2, 1 },
		{ 7, 8, 5, 6, 3, 4, 1, 2 },
		{ 8, 7, 6, 5, 2, 1, 4, 3 },
	};
	if (!IPAOrientationIsValid(first) || !IPAOrientationIsValid(second)) {
		NSLog(@"IPAOrientationConcat: %ld or %ld is not an orientation", (long)first, (long)second);
		return IPAOrientationIsValid(first) ? first : second;
	}
	return results[first - 1][second - 1];
}

// An angle between two quarter turns counts as the one that is nearer to 0.
EXPORT NSInteger IPAOrientationFromClockwiseRotation(NSInteger degrees)
{
	switch ((degrees / 90 % 4 + 4) % 4) {
	case 1: return 6;
	case 2: return 3;
	case 3: return 8;
	default: return 1;
	}
}

// macOS gives a name of its own. It is not known, so this text is ours.
EXPORT NSString *IPAOrientationName(NSInteger orientation)
{
	return [NSString stringWithFormat:@"orientation %ld", (long)orientation];
}

EXPORT CGAffineTransform IPAOrientationMakeTransformWithSize(NSInteger orientation, CGSize size)
{
	CGFloat width = size.width, height = size.height;
	switch (orientation) {
	case 2: return CGAffineTransformMake(-1, 0, 0, 1, width, 0);
	case 3: return CGAffineTransformMake(-1, 0, 0, -1, width, height);
	case 4: return CGAffineTransformMake(1, 0, 0, -1, 0, height);
	case 5: return CGAffineTransformMake(0, -1, -1, 0, height, width);
	case 6: return CGAffineTransformMake(0, -1, 1, 0, 0, width);
	case 7: return CGAffineTransformMake(0, 1, 1, 0, 0, 0);
	case 8: return CGAffineTransformMake(0, 1, -1, 0, height, 0);
	default: return CGAffineTransformMake(1, 0, 0, 1, 0, 0);
	}
}

static CGPoint transform(CGPoint point, CGAffineTransform t)
{
	return CGPointMake(t.a * point.x + t.c * point.y + t.tx, t.b * point.x + t.d * point.y + t.ty);
}

EXPORT CGPoint IPAOrientationTransformImagePoint(NSInteger orientation, CGSize size, CGPoint point)
{
	return transform(point, IPAOrientationMakeTransformWithSize(orientation, size));
}

EXPORT CGPoint IPAOrientationTransformVector(NSInteger orientation, CGPoint vector)
{
	return transform(vector, IPAOrientationMakeTransformWithSize(orientation, CGSizeMake(0, 0)));
}

EXPORT CGSize IPAOrientationTransformImageSize(NSInteger orientation, CGSize size)
{
	return swapsAxes(orientation) ? CGSizeMake(size.height, size.width) : size;
}

// MARK: Aspect ratios

EXPORT IntSize PAAspectRatioMake(NSInteger width, NSInteger height)
{
	return (IntSize){ width, height };
}

EXPORT double PAAspectRatioValue(IntSize ratio)
{
	return (double)ratio.width / (double)ratio.height;
}

EXPORT BOOL PAAspectRatioIsEqual(IntSize ratio, IntSize other)
{
	return ratio.width * other.height == ratio.height * other.width;
}

EXPORT IntSize PAAspectRatioWithOrientation(IntSize ratio, NSInteger orientation)
{
	return swapsAxes(orientation) ? (IntSize){ ratio.height, ratio.width } : ratio;
}

// Makes a size narrower until it has the ratio. A size that is too narrow stays as it is.
EXPORT IntSize PAAspectRatioConformWidth(IntSize size, IntSize ratio)
{
	if (ratio.width && ratio.height) size.width = MIN(size.width, (NSInteger)(size.height * PAAspectRatioValue(ratio)));
	return size;
}

// Makes a size higher until it has the ratio. A size that is too high stays as it is.
EXPORT IntSize PAAspectRatioConformHeight(IntSize size, IntSize ratio)
{
	if (ratio.width && ratio.height) size.height = MAX(size.height, (NSInteger)(size.width / PAAspectRatioValue(ratio)));
	return size;
}
