// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <math.h>
#import <darling-stub-class.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known, so nothing is rendered or exported.
DARLING_STUB_CLASS(NUAdjustment)
DARLING_STUB_CLASS(NUFitScalePolicy)
DARLING_STUB_SUBCLASS(NUAspectFitScalePolicy, NUFitScalePolicy)
DARLING_STUB_CLASS(NUBrushStroke)
DARLING_STUB_CLASS(NURenderRequest)
DARLING_STUB_SUBCLASS(NUAutoCalculator, NURenderRequest)
DARLING_STUB_SUBCLASS(NUImageRenderRequest, NURenderRequest)
DARLING_STUB_SUBCLASS(NUBufferRenderRequest, NUImageRenderRequest)
DARLING_STUB_CLASS(NUColorSampler)
DARLING_STUB_CLASS(NUColorSpace)
DARLING_STUB_CLASS(NUCompositionUtilities)
DARLING_STUB_CLASS_OF(NUError, NSError)
DARLING_STUB_CLASS(NUFillScalePolicy)
DARLING_STUB_SUBCLASS(NUGenericAdjustment, NUAdjustment)
DARLING_STUB_SUBCLASS(NUGeometryRequest, NURenderRequest)
DARLING_STUB_CLASS(NUGlobalSettings)
DARLING_STUB_SUBCLASS(NUHistogramRenderRequest, NURenderRequest)
DARLING_STUB_CLASS(NUIdentifier)
DARLING_STUB_CLASS(NUImageExportFormat)
DARLING_STUB_SUBCLASS(NUImageExportFormatHEIF, NUImageExportFormat)
DARLING_STUB_SUBCLASS(NUImageExportFormatJPEG, NUImageExportFormat)
DARLING_STUB_SUBCLASS(NUImageExportFormatPNG, NUImageExportFormat)
DARLING_STUB_SUBCLASS(NUImageExportFormatTIFF, NUImageExportFormat)
DARLING_STUB_CLASS(NUImageFactory)
DARLING_STUB_CLASS(NUImageHistogram)
DARLING_STUB_SUBCLASS(NUImagePropertiesRequest, NURenderRequest)
DARLING_STUB_SUBCLASS(NUMutableBrushStroke, NUBrushStroke)
DARLING_STUB_CLASS(NUPixelCountScalePolicy)
DARLING_STUB_CLASS(NUPriority)
DARLING_STUB_CLASS(NURenderTransaction)
DARLING_STUB_CLASS(NUScheduler)
DARLING_STUB_SUBCLASS(NUTagColorSampler, NUColorSampler)
DARLING_STUB_SUBCLASS(NUVideoPropertiesRequest, NURenderRequest)
DARLING_STUB_SUBCLASS(NUVideoRenderRequest, NURenderRequest)
DARLING_STUB_CLASS(NUVideoUtilities)

// GUESS: the text is the name. On macOS it is another one.
EXPORT NSString *const NUErrorDomain = @"NUErrorDomain";

typedef struct { NSInteger x, y; } NUPixelPoint;
typedef struct { NSInteger width, height; } NUPixelSize;
typedef struct { NUPixelPoint origin; NUPixelSize size; } NUPixelRect;
typedef struct { NSInteger numerator, denominator; } NUScale;

EXPORT const NUPixelPoint NUPixelPointZero = { 0, 0 };
EXPORT const NUPixelSize NUPixelSizeZero = { 0, 0 };

EXPORT BOOL NUIsAppleInternal(void)
{
	return NO;
}

EXPORT BOOL NUIsRoughlyEqual(double a, double b, double tolerance)
{
	return fabs(a - b) <= tolerance;
}

EXPORT NUScale NUScaleInvert(NUScale scale)
{
	return (NUScale){ scale.denominator, scale.numerator };
}

// macOS aborts if a part is not positive.
EXPORT double NUScaleToDouble(NUScale scale)
{
	if (scale.numerator > 0 && scale.denominator > 0) return (double)scale.numerator / scale.denominator;
	NSLog(@"NUScaleToDouble: invalid scale %ld/%ld", (long)scale.numerator, (long)scale.denominator);
	return 0;
}

EXPORT BOOL NUPixelSizeIsEmpty(NUPixelSize size)
{
	return size.width == 0 || size.height == 0;
}

EXPORT CGSize NUPixelSizeToCGSize(NUPixelSize size)
{
	return CGSizeMake(size.width, size.height);
}

EXPORT CGPoint NUPixelPointToCGPoint(NUPixelPoint point)
{
	return CGPointMake(point.x, point.y);
}

EXPORT CGRect NUPixelRectToCGRect(NUPixelRect rect)
{
	return CGRectMake(rect.origin.x, rect.origin.y, rect.size.width, rect.size.height);
}

// The names of the modes are our own.
enum { roundUp, roundDown, roundNearest, roundToZero, roundToEvenSize };

// macOS aborts for mode 4 here.
static NSInteger pixel(CGFloat value, NSInteger mode)
{
	switch (mode) {
	case roundUp: return ceil(value);
	case roundDown: return floor(value);
	case roundNearest: return round(value);
	case roundToZero: return trunc(value);
	}
	NSLog(@"NeutrinoCore: unknown rounding mode %ld", (long)mode);
	return round(value);
}

EXPORT NUPixelPoint NUPixelPointFromCGPoint(CGPoint point, NSInteger mode)
{
	return (NUPixelPoint){ pixel(point.x, mode), pixel(point.y, mode) };
}

EXPORT NUPixelSize NUPixelSizeFromCGSize(CGSize size, NSInteger mode)
{
	return (NUPixelSize){ pixel(size.width, mode), pixel(size.height, mode) };
}

// Rounds both edges of one dimension. For a rectangle, roundUp makes it larger and roundDown makes it smaller.
static void pixelEdges(CGFloat start, CGFloat length, NSInteger mode, NSInteger *first, NSInteger *count)
{
	CGFloat end = start + length, low = floor(start), high = ceil(end);
	switch (mode) {
	case roundUp:
		break;
	case roundDown:
		low = ceil(start);
		high = MAX(low, floor(end));
		break;
	case roundNearest:
		low = rint(start);
		high = rint(end);
		break;
	case roundToZero:
		low = trunc(start);
		high = trunc(end);
		break;
	case roundToEvenSize:
		// An odd size loses the pixel that is covered less, and the last one if both are covered equally.
		if (fmod(high - low, 2) != 0) {
			if (low + 1 - start < end - (high - 1)) low++;
			else high--;
		}
		break;
	default:
		NSLog(@"NeutrinoCore: unknown rounding mode %ld", (long)mode);
	}
	*first = low;
	*count = high - low;
}

EXPORT NUPixelRect NUPixelRectFromCGRect(CGRect rect, NSInteger mode)
{
	if (CGRectIsNull(rect)) return (NUPixelRect){ { NSIntegerMin, NSIntegerMin }, { 0, 0 } };
	NUPixelRect result;
	pixelEdges(rect.origin.x, rect.size.width, mode, &result.origin.x, &result.size.width);
	pixelEdges(rect.origin.y, rect.size.height, mode, &result.origin.y, &result.size.height);
	return result;
}

// An orientation is a number from 1 to 8, as in EXIF.
static BOOL isOrientation(NSInteger orientation)
{
	if (orientation >= 1 && orientation <= 8) return YES;
	NSLog(@"NeutrinoCore: %ld is no orientation", (long)orientation);
	return NO;
}

// macOS aborts for 0.
EXPORT NSInteger NUOrientationConcat(NSInteger first, NSInteger second)
{
	static const char table[8][8] = {
		{ 1, 2, 3, 4, 5, 6, 7, 8 }, { 2, 1, 4, 3, 8, 7, 6, 5 }, { 3, 4, 1, 2, 7, 8, 5, 6 }, { 4, 3, 2, 1, 6, 5, 8, 7 },
		{ 5, 6, 7, 8, 1, 2, 3, 4 }, { 6, 5, 8, 7, 4, 3, 2, 1 }, { 7, 8, 5, 6, 3, 4, 1, 2 }, { 8, 7, 6, 5, 2, 1, 4, 3 },
	};
	if (!isOrientation(first) || !isOrientation(second)) return 1;
	return table[first - 1][second - 1];
}

EXPORT NSInteger NUOrientationFromClockwiseRotation(NSInteger degrees)
{
	switch ((degrees % 360 + 360) % 360) {
	case 90: return 6;
	case 180: return 3;
	case 270: return 8;
	}
	return 1;
}

// The rectangle is in an image of this size, before the orientation is applied.
EXPORT CGRect NUOrientationTransformRect(NSInteger orientation, CGRect rect, NUPixelSize size)
{
	if (!isOrientation(orientation)) return rect;
	CGFloat x = rect.origin.x, y = rect.origin.y, right = size.width - CGRectGetMaxX(rect), bottom = size.height - CGRectGetMaxY(rect);
	CGFloat width = rect.size.width, height = rect.size.height;
	switch (orientation) {
	case 2: return CGRectMake(right, y, width, height);
	case 3: return CGRectMake(right, bottom, width, height);
	case 4: return CGRectMake(x, bottom, width, height);
	case 5: return CGRectMake(bottom, right, height, width);
	case 6: return CGRectMake(y, right, height, width);
	case 7: return CGRectMake(y, x, height, width);
	case 8: return CGRectMake(bottom, x, height, width);
	}
	return rect;
}

// Partial: how the size of the image is passed is not known. Only two orientations work without it.
EXPORT CGPoint NUOrientationTransformPoint(NSInteger orientation, CGPoint point)
{
	if (orientation == 7) return CGPointMake(point.y, point.x);
	if (orientation != 1) NSLog(@"STUB: NUOrientationTransformPoint leaves the point as it is for orientation %ld", (long)orientation);
	return point;
}
