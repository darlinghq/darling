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
#import <UIKit/UIVisualExtras.h>
#import <UIKit/UITraits.h>
#import <objc/runtime.h>

@implementation UIVibrancyEffect (UIKitCoreStyle)
/* The style does not change what is drawn. */
+ (UIVibrancyEffect *)effectForBlurEffect:(UIBlurEffect *)blurEffect style:(UIVibrancyEffectStyle)style
{
	return [self effectForBlurEffect:blurEffect];
}
@end

@implementation UIBackgroundExtensionView

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		_automaticallyPlacesContentView = YES;
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		_automaticallyPlacesContentView = YES;
	return self;
}

- (void)setContentView:(UIView *)view
{
	if (view == _contentView)
		return;
	[_contentView removeFromSuperview];
	_contentView = view;
	if (view != nil)
		[self addSubview:view];
	[self setNeedsLayout];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	if (_automaticallyPlacesContentView)
		[_contentView setFrame:[self bounds]];
}

@end

@implementation UIFocusEffect
+ (instancetype)effect { return [[self alloc] init]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

@implementation UIFocusHaloEffect
+ (instancetype)effectWithRect:(CGRect)rect { return [self effect]; }
+ (instancetype)effectWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)radius curve:(CALayerCornerCurve)curve
{
	return [self effect];
}
+ (instancetype)effectWithPath:(UIBezierPath *)path { return [self effect]; }
@end

static const char focusEffectKey, focusGroupKey, focusPriorityKey;

@implementation UIView (UIKitCoreFocus)
- (UIFocusEffect *)focusEffect { return objc_getAssociatedObject(self, &focusEffectKey); }
- (void)setFocusEffect:(UIFocusEffect *)effect
{
	objc_setAssociatedObject(self, &focusEffectKey, effect, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
- (NSString *)focusGroupIdentifier { return objc_getAssociatedObject(self, &focusGroupKey); }
- (void)setFocusGroupIdentifier:(NSString *)identifier
{
	objc_setAssociatedObject(self, &focusGroupKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
}
- (UIFocusGroupPriority)focusGroupPriority { return [objc_getAssociatedObject(self, &focusPriorityKey) integerValue]; }
- (void)setFocusGroupPriority:(UIFocusGroupPriority)priority
{
	objc_setAssociatedObject(self, &focusPriorityKey, @(priority), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
@end

BOOL UIContentSizeCategoryIsAccessibilityCategory(UIContentSizeCategory category)
{
	return [category hasPrefix:@"UICTContentSizeCategoryAccessibility"];
}

/* The categories from smallest to largest; an unspecified or unknown one sorts
 * first. */
static NSInteger sizeRank(UIContentSizeCategory category)
{
	NSArray<NSString *> *order = @[
		UIContentSizeCategoryExtraSmall, UIContentSizeCategorySmall, UIContentSizeCategoryMedium,
		UIContentSizeCategoryLarge, UIContentSizeCategoryExtraLarge, UIContentSizeCategoryExtraExtraLarge,
		UIContentSizeCategoryExtraExtraExtraLarge, UIContentSizeCategoryAccessibilityMedium,
		UIContentSizeCategoryAccessibilityLarge, UIContentSizeCategoryAccessibilityExtraLarge,
		UIContentSizeCategoryAccessibilityExtraExtraLarge, UIContentSizeCategoryAccessibilityExtraExtraExtraLarge ];
	NSUInteger index = [order indexOfObject:category];
	return index == NSNotFound ? -1 : (NSInteger)index;
}

NSComparisonResult UIContentSizeCategoryCompareToCategory(UIContentSizeCategory lhs, UIContentSizeCategory rhs)
{
	NSInteger a = sizeRank(lhs), b = sizeRank(rhs);
	return a < b ? NSOrderedAscending : a > b ? NSOrderedDescending : NSOrderedSame;
}
