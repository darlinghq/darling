/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
#import "UIKitPrivate.h"
#import <UIKit/UIFontTextStyle.h>

/* Default sizes and weights of the text styles in a Mac Catalyst process,
 * observed on macOS 27.3, and those of the Mac idiom on macOS 26.7.3. */
static void textStyleSize(UIFontTextStyle style, CGFloat *size, BOOL *semibold)
{
	static NSDictionary<NSString *, NSNumber *> *sizes;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		sizes = _UIKitHasMacIdiom()
			? @{ UIFontTextStyleLargeTitle : @26, UIFontTextStyleTitle1 : @22, UIFontTextStyleTitle2 : @17,
			     UIFontTextStyleTitle3 : @15, UIFontTextStyleHeadline : @13, UIFontTextStyleSubheadline : @11,
			     UIFontTextStyleBody : @13, UIFontTextStyleCallout : @12, UIFontTextStyleFootnote : @10,
			     UIFontTextStyleCaption1 : @10, UIFontTextStyleCaption2 : @10,
			     UIFontTextStyleExtraLargeTitle : @36, UIFontTextStyleExtraLargeTitle2 : @28 }
			: @{ UIFontTextStyleLargeTitle : @34, UIFontTextStyleTitle1 : @28, UIFontTextStyleTitle2 : @22,
			   UIFontTextStyleTitle3 : @20, UIFontTextStyleHeadline : @17, UIFontTextStyleSubheadline : @15,
			   UIFontTextStyleBody : @17, UIFontTextStyleCallout : @16, UIFontTextStyleFootnote : @13,
			   UIFontTextStyleCaption1 : @12, UIFontTextStyleCaption2 : @11,
			   UIFontTextStyleExtraLargeTitle : @36, UIFontTextStyleExtraLargeTitle2 : @28 };
	});
	NSNumber *found = sizes[style];
	*size = found != nil ? [found doubleValue] : 17;
	*semibold = [style isEqualToString:UIFontTextStyleHeadline];
}

/* The size of a text style on iOS for a content size category, as in the tables of Apple's Human Interface Guidelines
 * ("iOS, iPadOS Dynamic Type sizes"): https://developer.apple.com/design/human-interface-guidelines/typography
 * The size for the default category where the tables have none.  Mac Catalyst has one size for all categories. */
static CGFloat sizeForCategory(UIFontTextStyle style, UIContentSizeCategory category, CGFloat defaultSize)
{
	static NSArray<UIContentSizeCategory> *categories;
	static NSDictionary<UIFontTextStyle, NSArray<NSNumber *> *> *sizes;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		categories = @[ UIContentSizeCategoryExtraSmall, UIContentSizeCategorySmall, UIContentSizeCategoryMedium,
			UIContentSizeCategoryLarge, UIContentSizeCategoryExtraLarge, UIContentSizeCategoryExtraExtraLarge,
			UIContentSizeCategoryExtraExtraExtraLarge, UIContentSizeCategoryAccessibilityMedium,
			UIContentSizeCategoryAccessibilityLarge, UIContentSizeCategoryAccessibilityExtraLarge,
			UIContentSizeCategoryAccessibilityExtraExtraLarge, UIContentSizeCategoryAccessibilityExtraExtraExtraLarge ];
		sizes = @{
			UIFontTextStyleLargeTitle : @[ @31, @32, @33, @34, @36, @38, @40, @44, @48, @52, @56, @60 ],
			UIFontTextStyleTitle1 : @[ @25, @26, @27, @28, @30, @32, @34, @38, @43, @48, @53, @58 ],
			UIFontTextStyleTitle2 : @[ @19, @20, @21, @22, @24, @26, @28, @34, @39, @44, @50, @56 ],
			UIFontTextStyleTitle3 : @[ @17, @18, @19, @20, @22, @24, @26, @31, @37, @43, @49, @55 ],
			UIFontTextStyleHeadline : @[ @14, @15, @16, @17, @19, @21, @23, @28, @33, @40, @47, @53 ],
			UIFontTextStyleBody : @[ @14, @15, @16, @17, @19, @21, @23, @28, @33, @40, @47, @53 ],
			UIFontTextStyleCallout : @[ @13, @14, @15, @16, @18, @20, @22, @26, @32, @38, @44, @51 ],
			UIFontTextStyleSubheadline : @[ @12, @13, @14, @15, @17, @19, @21, @25, @30, @36, @42, @49 ],
			UIFontTextStyleFootnote : @[ @12, @12, @12, @13, @15, @17, @19, @23, @27, @33, @38, @44 ],
			UIFontTextStyleCaption1 : @[ @11, @11, @11, @12, @14, @16, @18, @22, @26, @32, @37, @43 ],
			UIFontTextStyleCaption2 : @[ @11, @11, @11, @11, @13, @15, @17, @20, @24, @29, @34, @40 ],
		};
	});
	NSUInteger column = category != nil ? [categories indexOfObject:category] : NSNotFound;
	NSArray<NSNumber *> *row = style != nil ? sizes[style] : nil;
	return column != NSNotFound && row != nil ? [row[column] doubleValue] : defaultSize;
}

@implementation UIFont (UITextStyle)

+ (UIFont *)preferredFontForTextStyle:(UIFontTextStyle)style
{
	CGFloat size;
	BOOL semibold;
	textStyleSize(style, &size, &semibold);
	return semibold ? [UIFont systemFontOfSize:size weight:0.3] : [UIFont systemFontOfSize:size];
}

+ (UIFont *)preferredFontForTextStyle:(UIFontTextStyle)style
        compatibleWithTraitCollection:(UITraitCollection *)traitCollection
{
	UIFont *font = [self preferredFontForTextStyle:style];
	if (!_UIKitIsIOS())
		return font;
	CGFloat size = sizeForCategory(style, [traitCollection preferredContentSizeCategory], [font pointSize]);
	return size == [font pointSize] ? font : [font fontWithSize:size];
}

/* GUESS: private selector observed at runtime; delegating to defaultMetrics
 * (1x here) is unmeasured on macOS (test: tests/src/uikit_font_scaled_value.m). */
- (CGFloat)_scaledValueForValue:(CGFloat)value
{
	return [[UIFontMetrics defaultMetrics] scaledValueForValue:value];
}

@end

@implementation UIFontDescriptor (UITextStyle)

static UIFontDescriptor *descriptorForStyle(UIFont *font, UIFontTextStyle style)
{
	return (UIFontDescriptor *)[UIFontDescriptor fontDescriptorWithFontAttributes:@{
		NSFontNameAttribute : [font fontName],
		NSFontSizeAttribute : @([font pointSize]),
		UIFontDescriptorTextStyleAttribute : style,
	}];
}

+ (UIFontDescriptor *)preferredFontDescriptorWithTextStyle:(UIFontTextStyle)style
{
	return descriptorForStyle([UIFont preferredFontForTextStyle:style], style);
}

+ (UIFontDescriptor *)preferredFontDescriptorWithTextStyle:(UIFontTextStyle)style
                             compatibleWithTraitCollection:(UITraitCollection *)traitCollection
{
	return descriptorForStyle([UIFont preferredFontForTextStyle:style compatibleWithTraitCollection:traitCollection], style);
}

@end

/* Under Mac Catalyst nothing is scaled.  GUESS: on iOS fonts and values are scaled by the content size category
 * (documentation of UIFontMetrics), by factors that it doesn't give; they aren't here either. */
@implementation UIFontMetrics {
	UIFontTextStyle _textStyle;
}

+ (UIFontMetrics *)defaultMetrics
{
	static UIFontMetrics *metrics;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ metrics = [[UIFontMetrics alloc] initForTextStyle:UIFontTextStyleBody]; });
	return metrics;
}

+ (instancetype)metricsForTextStyle:(UIFontTextStyle)textStyle
{
	return [[self alloc] initForTextStyle:textStyle];
}

- (instancetype)initForTextStyle:(UIFontTextStyle)textStyle
{
	if ((self = [super init]))
		_textStyle = [textStyle copy];
	return self;
}

- (UIFont *)scaledFontForFont:(UIFont *)font
{
	return font;
}

- (UIFont *)scaledFontForFont:(UIFont *)font maximumPointSize:(CGFloat)maximumPointSize
{
	if (maximumPointSize > 0 && [font pointSize] > maximumPointSize)
		return [font fontWithSize:maximumPointSize];
	return font;
}

- (UIFont *)scaledFontForFont:(UIFont *)font compatibleWithTraitCollection:(UITraitCollection *)traitCollection
{
	return font;
}

- (UIFont *)scaledFontForFont:(UIFont *)font maximumPointSize:(CGFloat)maximumPointSize
    compatibleWithTraitCollection:(UITraitCollection *)traitCollection
{
	return [self scaledFontForFont:font maximumPointSize:maximumPointSize];
}

- (CGFloat)scaledValueForValue:(CGFloat)value
{
	return value;
}

- (CGFloat)scaledValueForValue:(CGFloat)value compatibleWithTraitCollection:(UITraitCollection *)traitCollection
{
	return value;
}

@end
