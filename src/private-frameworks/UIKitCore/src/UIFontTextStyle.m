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
	return [self preferredFontForTextStyle:style];
}

/* GUESS: private selector observed at runtime; delegating to defaultMetrics
 * (1x here) is unmeasured on macOS (test: tests/src/uikit_font_scaled_value.m). */
- (CGFloat)_scaledValueForValue:(CGFloat)value
{
	return [[UIFontMetrics defaultMetrics] scaledValueForValue:value];
}

@end

@implementation UIFontDescriptor (UITextStyle)

+ (UIFontDescriptor *)preferredFontDescriptorWithTextStyle:(UIFontTextStyle)style
{
	UIFont *font = [UIFont preferredFontForTextStyle:style];
	return (UIFontDescriptor *)[UIFontDescriptor fontDescriptorWithFontAttributes:@{
		NSFontNameAttribute : [font fontName],
		NSFontSizeAttribute : @([font pointSize]),
		UIFontDescriptorTextStyleAttribute : style,
	}];
}

+ (UIFontDescriptor *)preferredFontDescriptorWithTextStyle:(UIFontTextStyle)style
                             compatibleWithTraitCollection:(UITraitCollection *)traitCollection
{
	return [self preferredFontDescriptorWithTextStyle:style];
}

@end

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
