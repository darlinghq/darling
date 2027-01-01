// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <UIKit/UIKit.h>
#import <darling-stub-class.h>
#include <math.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"

// Stubs: the methods of these classes are not known.
DARLING_STUB_CLASS_OF(MTUIAnalogClockView, UIView)
DARLING_STUB_CLASS_OF(MTUIGlyphTimeView, UIView)
DARLING_STUB_CLASS_OF(MTUITimerCountdownView, UIView)
DARLING_STUB_CLASS_OF(MTUIWorldClockCellView, UIView)
DARLING_STUB_CLASS_OF(MTUIDateLabel, UIView)
DARLING_STUB_SUBCLASS(MTUIDigitalClockLabel, MTUIDateLabel)
DARLING_STUB_CLASS_OF(MTUITimeView, UILabel)
DARLING_STUB_CLASS_OF(MTUIBaseTableViewCell, UITableViewCell)
DARLING_STUB_SUBCLASS(MTUIChevronTableViewCell, MTUIBaseTableViewCell)

// The answers of a Mac to a Mac Catalyst program
EXPORT BOOL MTUIIsPadIdiom(void)
{
	return YES;
}

EXPORT BOOL MTUIIsPhoneIdiom(void)
{
	return NO;
}

EXPORT BOOL MTUIIsVeryWidePhoneSize(void)
{
	return NO;
}

EXPORT BOOL MTUIShouldUseLargePadLayout(void)
{
	return NO;
}

EXPORT CGFloat MTUIMainScreenScale(void)
{
	return [[UIScreen mainScreen] scale];
}

EXPORT CGFloat MTUIRoundToPixel(CGFloat length)
{
	CGFloat scale = MTUIMainScreenScale();
	return scale > 0 ? round(length * scale) / scale : length;
}

// The same as CLLocationCoordinate2D. The numbers are not checked.
typedef struct { double latitude, longitude; } Coordinate;
EXPORT Coordinate MTUILocationCoordinate2DMake(double latitude, double longitude)
{
	return (Coordinate){ latitude, longitude };
}

// Private selectors observed at runtime; MobileTimerUI ownership, category name, and color values are guesses.
@implementation UIColor (MTUIStyling)

+ (UIColor *)mtui_tintColor
{
	return [UIColor systemOrangeColor];
}

+ (UIColor *)mtui_backgroundColor
{
	return [UIColor systemBackgroundColor];
}

+ (UIColor *)mtui_cellSeparatorColor
{
	return [UIColor separatorColor];
}

+ (UIColor *)mtui_startResumeButtonTextColor
{
	return [UIColor systemGreenColor];
}

+ (UIColor *)mtui_startResumeButtonTintColor
{
	return [UIColor systemGreenColor];
}

+ (UIColor *)mtui_worldClockMapLandColor
{
	return [UIColor systemGray2Color];
}

+ (UIColor *)mtui_tertiaryTextColor
{
	return [UIColor tertiaryLabelColor];
}

+ (UIColor *)mtui_primaryTextColor
{
	return [UIColor labelColor];
}

@end

// GUESS: selector name observed at runtime; MobileTimerUI ownership (inferred
// from the mtui_ prefix), category name, and returning self without altering
// font attributes are unmeasured on macOS (see MobileTimerUI/PROVENANCE.md).
@implementation UIFont (MTUIStyling)

- (UIFont *)mtui_fontByAddingTimeFontAttributes
{
	return self;
}

@end

// GUESS: selector name observed at runtime; MobileTimerUI ownership (inferred
// from the mtui_ prefix), category name, and checking effective layout
// direction are unmeasured on macOS (see MobileTimerUI/PROVENANCE.md).
@implementation UIView (MTUIAdditions)

- (BOOL)mtui_isRTL
{
	return [self effectiveUserInterfaceLayoutDirection] == UIUserInterfaceLayoutDirectionRightToLeft;
}

@end
