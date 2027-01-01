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
#import <UIKit/UIKit.h>
#import <objc/runtime.h>

@implementation UIContextMenuSystem

+ (UIContextMenuSystem *)sharedSystem
{
	static UIContextMenuSystem *system;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ system = [[self alloc] init]; });
	return system;
}

@end

/* The color is kept; UIVisualEffectView does not draw it yet. */
@implementation UIColorEffect {
	UIColor *_color;
}

+ (instancetype)effectWithColor:(UIColor *)color
{
	UIColorEffect *effect = [[self alloc] init];
	effect->_color = color;
	return effect;
}

@end

@implementation UISliderTick {
	float _position;
}

+ (instancetype)tickWithPosition:(float)position title:(NSString *)title image:(UIImage *)image
{
	UISliderTick *tick = [[self alloc] init];
	tick->_position = position;
	tick.title = title;
	tick.image = image;
	return tick;
}

- (float)position { return _position; }

- (id)copyWithZone:(NSZone *)zone
{
	return [[self class] tickWithPosition:_position title:_title image:_image];
}

@end

@implementation UISliderTrackConfiguration {
	NSArray<UISliderTick *> *_ticks;
}

+ (instancetype)configurationWithTicks:(NSArray<UISliderTick *> *)ticks
{
	UISliderTrackConfiguration *configuration = [[self alloc] init];
	configuration->_ticks = [ticks copy];
	configuration.allowsTickValuesOnly = YES;
	configuration.maximumEnabledValue = 1;
	return configuration;
}

+ (instancetype)configurationWithNumberOfTicks:(NSInteger)count
{
	NSMutableArray *ticks = [NSMutableArray array];
	for (NSInteger i = 0; i < count; i++)
		[ticks addObject:[UISliderTick tickWithPosition:count > 1 ? (float)i / (count - 1) : 0.5f title:nil image:nil]];
	return [self configurationWithTicks:ticks];
}

- (NSArray<UISliderTick *> *)ticks { return _ticks; }

- (id)copyWithZone:(NSZone *)zone
{
	UISliderTrackConfiguration *copy = [[self class] configurationWithTicks:_ticks];
	copy.allowsTickValuesOnly = _allowsTickValuesOnly;
	copy.neutralValue = _neutralValue;
	copy.minimumEnabledValue = _minimumEnabledValue;
	copy.maximumEnabledValue = _maximumEnabledValue;
	return copy;
}

@end

static char spacingKey;

@interface UIStackView (UIKitArrangement)
- (void)_arrangementChanged;
@end

@implementation UIStackView (UIKitCustomSpacing)

- (void)setCustomSpacing:(CGFloat)spacing afterView:(UIView *)view
{
	if ([self customSpacingAfterView:view] == spacing)
		return;
	NSMapTable *table = objc_getAssociatedObject(self, &spacingKey);
	if (table == nil) {
		table = [NSMapTable weakToStrongObjectsMapTable];
		objc_setAssociatedObject(self, &spacingKey, table, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[table setObject:@(spacing) forKey:view];
	[self _arrangementChanged];
}

- (CGFloat)customSpacingAfterView:(UIView *)view
{
	NSNumber *spacing = [objc_getAssociatedObject(self, &spacingKey) objectForKey:view];
	return spacing != nil ? spacing.doubleValue : UIStackViewSpacingUseDefault;
}

@end

@implementation NSString (UIKitDeprecatedDrawing)

static NSDictionary *attributesFor(UIFont *font, NSLineBreakMode mode, NSTextAlignment alignment)
{
	NSMutableParagraphStyle *style = [[NSMutableParagraphStyle alloc] init];
	style.lineBreakMode = mode;
	style.alignment = alignment;
	return @{NSFontAttributeName: font, NSParagraphStyleAttributeName: style};
}

- (CGSize)sizeWithFont:(UIFont *)font
{
	/* GUESS: a nil font gives CGSizeZero instead of an exception; not measured on macOS. */
	if (font == nil)
		return CGSizeZero;
	CGSize size = [self sizeWithAttributes:@{NSFontAttributeName: font}];
	return CGSizeMake(ceil(size.width), ceil(size.height));
}

/* GUESS: private selector observed at runtime; same as sizeWithFont:, not measured on macOS. */
- (CGSize)_legacy_sizeWithFont:(UIFont *)font
{
	return [self sizeWithFont:font];
}

- (CGSize)sizeWithFont:(UIFont *)font constrainedToSize:(CGSize)size lineBreakMode:(NSLineBreakMode)mode
{
	CGRect bounds = [self boundingRectWithSize:size options:NSStringDrawingUsesLineFragmentOrigin
	    attributes:attributesFor(font, mode, NSTextAlignmentLeft) context:nil];
	return CGSizeMake(MIN(ceil(bounds.size.width), size.width), MIN(ceil(bounds.size.height), size.height));
}

- (CGSize)sizeWithFont:(UIFont *)font constrainedToSize:(CGSize)size
{
	return [self sizeWithFont:font constrainedToSize:size lineBreakMode:NSLineBreakByWordWrapping];
}

/* One line. */
- (CGSize)sizeWithFont:(UIFont *)font forWidth:(CGFloat)width lineBreakMode:(NSLineBreakMode)mode
{
	CGSize size = [self sizeWithFont:font];
	size.width = MIN(size.width, width);
	return size;
}

/* The largest size from the font's own down to the minimum that fits. */
- (UIFont *)_uiFontFrom:(UIFont *)font minSize:(CGFloat)minSize forWidth:(CGFloat)width
{
	CGFloat size = font.pointSize;
	while (size > minSize && [self sizeWithFont:font].width > width) {
		size = MAX(size - 1, minSize);
		font = [font fontWithSize:size];
	}
	return font;
}

- (CGSize)sizeWithFont:(UIFont *)font minFontSize:(CGFloat)minSize actualFontSize:(CGFloat *)actual forWidth:(CGFloat)width lineBreakMode:(NSLineBreakMode)mode
{
	font = [self _uiFontFrom:font minSize:minSize forWidth:width];
	if (actual != NULL)
		*actual = font.pointSize;
	return [self sizeWithFont:font forWidth:width lineBreakMode:mode];
}

- (CGSize)drawAtPoint:(CGPoint)point withFont:(UIFont *)font
{
	[self drawAtPoint:point withAttributes:@{NSFontAttributeName: font}];
	return [self sizeWithFont:font];
}

- (CGSize)drawInRect:(CGRect)rect withFont:(UIFont *)font lineBreakMode:(NSLineBreakMode)mode alignment:(NSTextAlignment)alignment
{
	[self drawInRect:rect withAttributes:attributesFor(font, mode, alignment)];
	return [self sizeWithFont:font constrainedToSize:rect.size lineBreakMode:mode];
}

- (CGSize)drawInRect:(CGRect)rect withFont:(UIFont *)font lineBreakMode:(NSLineBreakMode)mode
{
	return [self drawInRect:rect withFont:font lineBreakMode:mode alignment:NSTextAlignmentLeft];
}

- (CGSize)drawInRect:(CGRect)rect withFont:(UIFont *)font
{
	return [self drawInRect:rect withFont:font lineBreakMode:NSLineBreakByWordWrapping];
}

- (CGSize)drawAtPoint:(CGPoint)point forWidth:(CGFloat)width withFont:(UIFont *)font lineBreakMode:(NSLineBreakMode)mode
{
	CGSize size = [self sizeWithFont:font forWidth:width lineBreakMode:mode];
	[self drawInRect:CGRectMake(point.x, point.y, size.width, size.height) withFont:font lineBreakMode:mode];
	return size;
}

- (CGSize)drawAtPoint:(CGPoint)point forWidth:(CGFloat)width withFont:(UIFont *)font fontSize:(CGFloat)fontSize lineBreakMode:(NSLineBreakMode)mode baselineAdjustment:(NSInteger)adjustment
{
	return [self drawAtPoint:point forWidth:width withFont:[font fontWithSize:fontSize] lineBreakMode:mode];
}

- (CGSize)drawAtPoint:(CGPoint)point forWidth:(CGFloat)width withFont:(UIFont *)font minFontSize:(CGFloat)minSize actualFontSize:(CGFloat *)actual lineBreakMode:(NSLineBreakMode)mode baselineAdjustment:(NSInteger)adjustment
{
	font = [self _uiFontFrom:font minSize:minSize forWidth:width];
	if (actual != NULL)
		*actual = font.pointSize;
	return [self drawAtPoint:point forWidth:width withFont:font lineBreakMode:mode];
}

@end

/* Deprecated background colors; which color each gives is a guess. */
@implementation UIColor (UIKitDeprecatedColors)

+ (UIColor *)groupTableViewBackgroundColor { return [UIColor systemGroupedBackgroundColor]; }
+ (UIColor *)viewFlipsideBackgroundColor { return [UIColor darkGrayColor]; }
+ (UIColor *)scrollViewTexturedBackgroundColor { return [UIColor grayColor]; }
+ (UIColor *)underPageBackgroundColor { return [UIColor grayColor]; }

@end

/* The sizes a Mac Catalyst process on macOS 26.7 reports. */
@implementation UIFont (UIKitSystemSizes)

+ (CGFloat)systemFontSize { return _UIKitHasMacIdiom() ? 10 : 14; }
+ (CGFloat)labelFontSize { return _UIKitHasMacIdiom() ? 13 : 17; }
+ (CGFloat)buttonFontSize { return _UIKitHasMacIdiom() ? 14 : 18; }
+ (CGFloat)smallSystemFontSize { return _UIKitHasMacIdiom() ? 9 : 12; }

@end
