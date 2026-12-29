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
/* The parts of UIView that do not touch its storage: semantic content, mask,
 * tint adjustment, content size limits, property updates and snapshots. */
#import "UIViewExtrasPrivate.h"
#import <UIKit/UIViewExtras.h>
#import <UIKit/UIImageView.h>
#import <UIKit/UIImageExtras.h>
#import <UIKit/UIGraphicsImageRenderer.h>
#import <UIKit/UITraits.h>
#import "UITraitCollectionInternal.h"
#import "UIKitCoreAppearancePrivate.h"
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>

static const char semanticKey, exclusiveKey, maskViewKey, tintModeKey, updateKey, minCategoryKey, maxCategoryKey;

/* -renderInContext: is QuartzCore's. */
@interface CALayer (UIKitCoreRendering)
- (void)renderInContext:(CGContextRef)context;
@end

BOOL _UIKitViewTintIsDimmed(UIView *view)
{
	for (UIView *v = view; v != nil; v = [v superview]) {
		UIViewTintAdjustmentMode mode = [objc_getAssociatedObject(v, &tintModeKey) integerValue];
		if (mode != UIViewTintAdjustmentModeAutomatic)
			return mode == UIViewTintAdjustmentModeDimmed;
	}
	return NO;
}

UIColor *_UIKitDimmedColor(UIColor *color)
{
	CGFloat r = 0, g = 0, b = 0, a = 1;
	[color getRed:&r green:&g blue:&b alpha:&a];
	CGFloat gray = 0.299 * r + 0.587 * g + 0.114 * b;
	return [UIColor colorWithRed:gray green:gray blue:gray alpha:a];
}

static NSInteger categoryRank(UIContentSizeCategory category)
{
	NSArray *order = @[UIContentSizeCategoryExtraSmall, UIContentSizeCategorySmall, UIContentSizeCategoryMedium,
	                   UIContentSizeCategoryLarge, UIContentSizeCategoryExtraLarge, UIContentSizeCategoryExtraExtraLarge,
	                   UIContentSizeCategoryExtraExtraExtraLarge, UIContentSizeCategoryAccessibilityMedium,
	                   UIContentSizeCategoryAccessibilityLarge, UIContentSizeCategoryAccessibilityExtraLarge,
	                   UIContentSizeCategoryAccessibilityExtraExtraLarge, UIContentSizeCategoryAccessibilityExtraExtraExtraLarge];
	return category != nil ? (NSInteger)[order indexOfObject:category] : NSNotFound;
}

UITraitCollection *_UIKitViewLimitedTraits(UIView *view, UITraitCollection *traits)
{
	UIContentSizeCategory minimum = objc_getAssociatedObject(view, &minCategoryKey);
	UIContentSizeCategory maximum = objc_getAssociatedObject(view, &maxCategoryKey);
	if (minimum == nil && maximum == nil)
		return traits;
	NSInteger current = categoryRank([traits preferredContentSizeCategory]);
	UIContentSizeCategory clamped = nil;
	if (current == NSNotFound)
		return traits;
	if (minimum != nil && categoryRank(minimum) != NSNotFound && current < categoryRank(minimum))
		clamped = minimum;
	if (maximum != nil && categoryRank(maximum) != NSNotFound && current > categoryRank(maximum))
		clamped = maximum;
	if (clamped == nil)
		return traits;
	return [traits traitCollectionByModifyingTraits:^(id<UIMutableTraits> mutable) {
		[mutable setPreferredContentSizeCategory:clamped];
	}];
}

void _UIKitRenderView(UIView *view, CGContextRef context)
{
	CALayer *layer = [view layer];
	/* UIKit draws with the origin at the top left; a view that is not in a
	 * window has no flipped ancestor to say so. */
	BOOL wasFlipped = [layer isGeometryFlipped];
	BOOL flip = ![layer contentsAreFlipped];
	if (flip)
		[layer setGeometryFlipped:!wasFlipped];
	[view layoutIfNeeded];
	[layer renderInContext:context];
	if (flip)
		[layer setGeometryFlipped:wasFlipped];
}

@implementation UIView (UIViewExtras)

- (UISemanticContentAttribute)semanticContentAttribute
{
	return [objc_getAssociatedObject(self, &semanticKey) integerValue];
}

- (void)setSemanticContentAttribute:(UISemanticContentAttribute)attribute
{
	objc_setAssociatedObject(self, &semanticKey, @(attribute), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self setNeedsLayout];
}

+ (UIUserInterfaceLayoutDirection)userInterfaceLayoutDirectionForSemanticContentAttribute:(UISemanticContentAttribute)attribute
                                                              relativeToLayoutDirection:(UIUserInterfaceLayoutDirection)direction
{
	switch (attribute) {
		case UISemanticContentAttributeForceRightToLeft:
			return UIUserInterfaceLayoutDirectionRightToLeft;
		case UISemanticContentAttributeForceLeftToRight:
		/* Playback and spatial controls do not mirror. */
		case UISemanticContentAttributePlayback:
		case UISemanticContentAttributeSpatial:
			return UIUserInterfaceLayoutDirectionLeftToRight;
		default:
			return direction;
	}
}

+ (UIUserInterfaceLayoutDirection)userInterfaceLayoutDirectionForSemanticContentAttribute:(UISemanticContentAttribute)attribute
{
	return [self userInterfaceLayoutDirectionForSemanticContentAttribute:attribute
	                                          relativeToLayoutDirection:[[UIApplication sharedApplication] userInterfaceLayoutDirection]];
}

- (UIUserInterfaceLayoutDirection)effectiveUserInterfaceLayoutDirection
{
	return [UIView userInterfaceLayoutDirectionForSemanticContentAttribute:[self semanticContentAttribute]];
}

- (CATransform3D)transform3D { return [[self layer] transform]; }
- (void)setTransform3D:(CATransform3D)transform { [[self layer] setTransform:transform]; }
- (CGPoint)anchorPoint { return [[self layer] anchorPoint]; }
- (void)setAnchorPoint:(CGPoint)point { [[self layer] setAnchorPoint:point]; }

- (BOOL)isExclusiveTouch { return [objc_getAssociatedObject(self, &exclusiveKey) boolValue]; }
- (void)setExclusiveTouch:(BOOL)value
{
	objc_setAssociatedObject(self, &exclusiveKey, @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (CGRect)contentStretch { return [[self layer] contentsCenter]; }
- (void)setContentStretch:(CGRect)rect { [[self layer] setContentsCenter:rect]; }

- (UIView *)maskView { return objc_getAssociatedObject(self, &maskViewKey); }

/* The mask view's layer masks this view's layer; it is not a subview. */
- (void)setMaskView:(UIView *)mask
{
	[mask removeFromSuperview];
	objc_setAssociatedObject(self, &maskViewKey, mask, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[[self layer] setMask:[mask layer]];
}

/* Reports the effective mode when asked for Automatic. */
- (UIViewTintAdjustmentMode)tintAdjustmentMode
{
	return _UIKitViewTintIsDimmed(self) ? UIViewTintAdjustmentModeDimmed : UIViewTintAdjustmentModeNormal;
}

static void tintChanged(UIView *view)
{
	[view tintColorDidChange];
	for (UIView *subview in [view subviews])
		if ([objc_getAssociatedObject(subview, &tintModeKey) integerValue] == UIViewTintAdjustmentModeAutomatic)
			tintChanged(subview);
}

- (void)setTintAdjustmentMode:(UIViewTintAdjustmentMode)mode
{
	BOOL dimmed = _UIKitViewTintIsDimmed(self);
	objc_setAssociatedObject(self, &tintModeKey, @(mode), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if (dimmed != _UIKitViewTintIsDimmed(self))
		tintChanged(self);
}

- (void)setNeedsUpdateProperties
{
	if ([objc_getAssociatedObject(self, &updateKey) boolValue])
		return;
	objc_setAssociatedObject(self, &updateKey, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	__weak UIView *view = self;
	dispatch_async(dispatch_get_main_queue(), ^{ [view updatePropertiesIfNeeded]; });
}

- (void)updateProperties {}

- (void)updatePropertiesIfNeeded
{
	if (![objc_getAssociatedObject(self, &updateKey) boolValue])
		return;
	objc_setAssociatedObject(self, &updateKey, @NO, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self updateProperties];
}

- (UIView *)viewForBaselineLayout { return self; }
- (UIView *)viewForFirstBaselineLayout { return [self viewForBaselineLayout]; }
- (UIView *)viewForLastBaselineLayout { return [self viewForBaselineLayout]; }

- (UIContentSizeCategory)minimumContentSizeCategory { return objc_getAssociatedObject(self, &minCategoryKey); }
- (void)setMinimumContentSizeCategory:(UIContentSizeCategory)category
{
	objc_setAssociatedObject(self, &minCategoryKey, category, OBJC_ASSOCIATION_COPY_NONATOMIC);
	[self _traitsMayHaveChanged];
}
- (UIContentSizeCategory)maximumContentSizeCategory { return objc_getAssociatedObject(self, &maxCategoryKey); }
- (void)setMaximumContentSizeCategory:(UIContentSizeCategory)category
{
	objc_setAssociatedObject(self, &maxCategoryKey, category, OBJC_ASSOCIATION_COPY_NONATOMIC);
	[self _traitsMayHaveChanged];
}

- (NSString *)appliedContentSizeCategoryLimitsDescription
{
	return [NSString stringWithFormat:@"minimum: %@, maximum: %@",
	        [self minimumContentSizeCategory] ?: @"none", [self maximumContentSizeCategory] ?: @"none"];
}

- (BOOL)drawViewHierarchyInRect:(CGRect)rect afterScreenUpdates:(BOOL)afterUpdates
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGRect bounds = [self bounds];
	if (context == NULL || bounds.size.width <= 0 || bounds.size.height <= 0)
		return NO;
	CGContextSaveGState(context);
	CGContextTranslateCTM(context, rect.origin.x, rect.origin.y);
	CGContextScaleCTM(context, rect.size.width / bounds.size.width, rect.size.height / bounds.size.height);
	CGContextTranslateCTM(context, -bounds.origin.x, -bounds.origin.y);
	_UIKitRenderView(self, context);
	CGContextRestoreGState(context);
	return YES;
}

static UIImage *renderPart(UIView *view, CGRect rect)
{
	if (rect.size.width <= 0 || rect.size.height <= 0)
		return nil;
	UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithSize:rect.size];
	return [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
		CGContextTranslateCTM([context CGContext], -rect.origin.x, -rect.origin.y);
		_UIKitRenderView(view, [context CGContext]);
	}];
}

/* A snapshot is a static picture of the view as it is now. */
- (UIView *)snapshotViewAfterScreenUpdates:(BOOL)afterUpdates
{
	UIImage *image = renderPart(self, [self bounds]);
	if (image == nil)
		return nil;
	UIImageView *snapshot = [[UIImageView alloc] initWithImage:image];
	[snapshot setFrame:[self frame]];
	return snapshot;
}

- (UIView *)resizableSnapshotViewFromRect:(CGRect)rect afterScreenUpdates:(BOOL)afterUpdates
                            withCapInsets:(UIEdgeInsets)capInsets
{
	UIImage *image = renderPart(self, rect);
	if (image == nil)
		return nil;
	UIImageView *snapshot = [[UIImageView alloc] initWithFrame:CGRectMake(0, 0, rect.size.width, rect.size.height)];
	if (!UIEdgeInsetsEqualToEdgeInsets(capInsets, UIEdgeInsetsZero))
		image = [image resizableImageWithCapInsets:capInsets];
	[snapshot setImage:image];
	return snapshot;
}

@end
