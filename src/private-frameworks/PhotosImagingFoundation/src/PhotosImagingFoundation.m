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
// GUESS: the functions that fit a size to a ratio ignore a ratio with only one zero. This was measured with two zeros.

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

// MARK: Points and rectangles. A relative point is (0, 0) at the origin of its rectangle and (1, 1) at the opposite corner.
// GUESS: the order of points, rectangles and numbers in the arguments. It makes no difference on x86_64, where this was measured.

EXPORT CGPoint PAAbsolutePointInRect(CGPoint relative, CGRect rect)
{
	return CGPointMake(rect.origin.x + relative.x * rect.size.width, rect.origin.y + relative.y * rect.size.height);
}

EXPORT CGPoint PARelativePointInRect(CGPoint point, CGRect rect)
{
	return CGPointMake(rect.size.width ? (point.x - rect.origin.x) / rect.size.width : 0,
		rect.size.height ? (point.y - rect.origin.y) / rect.size.height : 0);
}

// The rectangle of a size whose relative point is at an absolute one.
static CGRect rectAt(CGPoint absolute, CGPoint relative, CGFloat width, CGFloat height)
{
	return CGRectMake(absolute.x - relative.x * width, absolute.y - relative.y * height, width, height);
}

EXPORT CGRect PARectRescaleRelativeXY(CGRect rect, CGPoint scale, CGPoint anchor)
{
	return rectAt(PAAbsolutePointInRect(anchor, rect), anchor, rect.size.width * scale.x, rect.size.height * scale.y);
}

// Moves the relative point by an offset while the relative anchor stays in its place.
EXPORT CGRect PARectResizeByMovingRelativePoint(CGRect rect, CGPoint relative, CGPoint offset, CGPoint anchor)
{
	CGFloat width = rect.size.width, height = rect.size.height;
	// GUESS: a direction in which the two are at the same place does not change.
	if (relative.x != anchor.x) width += offset.x / (relative.x - anchor.x);
	if (relative.y != anchor.y) height += offset.y / (relative.y - anchor.y);
	return rectAt(PAAbsolutePointInRect(anchor, rect), anchor, width, height);
}

// The largest rectangle with the same ratio and the same place of the relative anchor that fits.
EXPORT CGRect PARectResizeToFitInRect(CGRect rect, CGRect bounds, CGPoint anchor)
{
	CGPoint fixed = PAAbsolutePointInRect(anchor, rect);
	CGFloat width = rect.size.width, height = rect.size.height;
	CGFloat x = fmin((fixed.x - bounds.origin.x) / (anchor.x * width),
		(bounds.origin.x + bounds.size.width - fixed.x) / ((1 - anchor.x) * width));
	CGFloat y = fmin((fixed.y - bounds.origin.y) / (anchor.y * height),
		(bounds.origin.y + bounds.size.height - fixed.y) / ((1 - anchor.y) * height));
	CGFloat scale = fmin(x, y);
	return rectAt(fixed, anchor, width * scale, height * scale);
}

// Gives the rectangle a ratio so that the relative point moves as little as possible while the relative anchor stays.
EXPORT CGRect PARectAspectConstrain(CGRect rect, IntSize ratio, CGPoint relative, CGPoint anchor)
{
	double value = PAAspectRatioValue(ratio), x = relative.x - anchor.x, y = relative.y - anchor.y;
	CGFloat height = (x * x * value * rect.size.width + y * y * rect.size.height) / (x * x * value * value + y * y);
	return rectAt(PAAbsolutePointInRect(anchor, rect), anchor, height * value, height);
}

// Adds the smallest rectangle with the ratio that is not under the minimum size, with the same place of the relative anchor.
EXPORT CGRect PARectEnforceMinimumSizeAndAspectRatio(CGRect rect, IntSize ratio, CGSize minimum, CGPoint anchor)
{
	CGFloat width = minimum.width, height = minimum.height;
	if (ratio.width && ratio.height) {
		width = fmax(width, height * PAAspectRatioValue(ratio));
		height = width / PAAspectRatioValue(ratio);
	}
	return CGRectUnion(rect, rectAt(PAAbsolutePointInRect(anchor, rect), anchor, width, height));
}

EXPORT CGRect PFRectFromPoints(CGPoint point, CGPoint other)
{
	return CGRectMake(fmin(point.x, other.x), fmin(point.y, other.y), fabs(point.x - other.x), fabs(point.y - other.y));
}

// The nearest point in the rectangle.
EXPORT CGPoint PFRectContainPoint(CGRect rect, CGPoint point)
{
	return CGPointMake(fmin(fmax(point.x, rect.origin.x), rect.origin.x + rect.size.width),
		fmin(fmax(point.y, rect.origin.y), rect.origin.y + rect.size.height));
}

// The places 1 to 9 are in three rows from the highest y to the lowest and from the lowest x to the highest.
EXPORT CGPoint PFRectPoint(CGRect rect, NSInteger place)
{
	if (place < 1 || place > 9) return rect.origin;
	return PAAbsolutePointInRect(CGPointMake((place - 1) % 3 / 2.0, 1 - (place - 1) / 3 / 2.0), rect);
}

EXPORT CGRect PFRectAlignWithRect(CGRect rect, CGRect other, NSInteger place, NSInteger otherPlace)
{
	if (place < 1 || place > 9) return rect;
	CGPoint from = PFRectPoint(rect, place), to = PFRectPoint(other, otherPlace);
	return CGRectMake(rect.origin.x + to.x - from.x, rect.origin.y + to.y - from.y, rect.size.width, rect.size.height);
}

EXPORT CGPoint PFPointMapToRect(CGPoint point, CGRect from, CGRect to)
{
	return CGPointMake(to.origin.x + (point.x - from.origin.x) / from.size.width * to.size.width,
		to.origin.y + (point.y - from.origin.y) / from.size.height * to.size.height);
}

EXPORT CGRect PFRectMapRect(CGRect rect, CGRect from, CGRect to)
{
	if (CGRectIsEmpty(from)) return rect;
	CGPoint origin = PFPointMapToRect(rect.origin, from, to);
	return CGRectMake(origin.x, origin.y, rect.size.width / from.size.width * to.size.width,
		rect.size.height / from.size.height * to.size.height);
}

EXPORT CGRect PFRectScale(CGRect rect, CGFloat x, CGFloat y)
{
	return CGRectMake(rect.origin.x, rect.origin.y, rect.size.width * x, rect.size.height * y);
}

EXPORT CGRect PFRectUniformScale(CGRect rect, CGFloat scale)
{
	return PFRectScale(rect, scale, scale);
}

static CGFloat fittingScale(CGRect rect, CGRect target)
{
	return fmin(target.size.width / rect.size.width, target.size.height / rect.size.height);
}

static CGRect centeredScale(CGRect rect, CGRect target, CGFloat scale)
{
	CGPoint middle = CGPointMake(0.5, 0.5);
	return rectAt(PAAbsolutePointInRect(middle, target), middle, rect.size.width * scale, rect.size.height * scale);
}

EXPORT CGRect PFRectScaleToFill(CGRect rect, CGRect target)
{
	if (CGRectIsEmpty(target)) return CGRectZero;
	return CGRectIsEmpty(rect) ? target : PFRectUniformScale(rect, fittingScale(rect, target));
}

EXPORT CGRect PFRectCenteredScaleToFill(CGRect rect, CGRect target)
{
	return centeredScale(rect, target, fmax(target.size.width / rect.size.width, target.size.height / rect.size.height));
}

EXPORT CGRect PFRectCenteredScaleToContain(CGRect rect, CGRect target)
{
	if (CGRectIsEmpty(target)) return CGRectZero;
	return CGRectIsEmpty(rect) ? target : PFRectCenteredScaleToFill(rect, target);
}

EXPORT CGRect PFRectCenteredScaleToFillByCropping(CGRect rect, CGRect target)
{
	return centeredScale(rect, target, fittingScale(rect, target));
}

// A rectangle that fits already keeps its size. macOS gives NaN for an empty one.
EXPORT CGRect PFRectCenteredScaleToFit(CGRect rect, CGRect target)
{
	return centeredScale(rect, target, fmin(1, fittingScale(rect, target)));
}

EXPORT NSAffineTransform *PANSAffineTransformWithCGAffineTransform(CGAffineTransform t)
{
	NSAffineTransform *result = [NSAffineTransform transform];
	[result setTransformStruct:(NSAffineTransformStruct){ t.a, t.b, t.c, t.d, t.tx, t.ty }];
	return result;
}
