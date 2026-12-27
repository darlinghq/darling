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
#ifndef UIKIT_UIVIEWEXTRAS_H
#define UIKIT_UIVIEWEXTRAS_H

#import <UIKit/UIView.h>
#import <UIKit/UIContentSizeCategory.h>
#import <UIKit/UIApplicationServices.h>
#import <QuartzCore/CATransform3D.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIViewTintAdjustmentMode) {
	UIViewTintAdjustmentModeAutomatic,
	UIViewTintAdjustmentModeNormal,
	UIViewTintAdjustmentModeDimmed,
};

typedef NS_ENUM(NSInteger, UISemanticContentAttribute) {
	UISemanticContentAttributeUnspecified,
	UISemanticContentAttributePlayback,
	UISemanticContentAttributeSpatial,
	UISemanticContentAttributeForceLeftToRight,
	UISemanticContentAttributeForceRightToLeft,
};

typedef NS_ENUM(NSInteger, UIViewAnimationTransition) {
	UIViewAnimationTransitionNone,
	UIViewAnimationTransitionFlipFromLeft,
	UIViewAnimationTransitionFlipFromRight,
	UIViewAnimationTransitionCurlUp,
	UIViewAnimationTransitionCurlDown,
};

/* The older calls between beginAnimations:context: and commitAnimations. */
@interface UIView (UIViewAnimationLegacy)
+ (void)setAnimationWillStartSelector:(nullable SEL)selector;
+ (void)setAnimationStartDate:(NSDate *)startDate;
+ (void)setAnimationRepeatCount:(float)repeatCount;
+ (void)setAnimationRepeatAutoreverses:(BOOL)repeatAutoreverses;
+ (void)setAnimationBeginsFromCurrentState:(BOOL)fromCurrentState;
+ (void)setAnimationTransition:(UIViewAnimationTransition)transition forView:(UIView *)view cache:(BOOL)cache;
@end

@interface UIView (UIViewExtras)
@property (nonatomic) UISemanticContentAttribute semanticContentAttribute;
@property (nonatomic, readonly) UIUserInterfaceLayoutDirection effectiveUserInterfaceLayoutDirection;
+ (UIUserInterfaceLayoutDirection)userInterfaceLayoutDirectionForSemanticContentAttribute:(UISemanticContentAttribute)attribute;
+ (UIUserInterfaceLayoutDirection)userInterfaceLayoutDirectionForSemanticContentAttribute:(UISemanticContentAttribute)attribute
                                                              relativeToLayoutDirection:(UIUserInterfaceLayoutDirection)direction;
@property (nonatomic) CATransform3D transform3D;
@property (nonatomic) CGPoint anchorPoint;
@property (nonatomic, getter=isExclusiveTouch) BOOL exclusiveTouch;
@property (nonatomic) CGRect contentStretch;
@property (nullable, nonatomic, strong) UIView *maskView;
@property (nonatomic) UIViewTintAdjustmentMode tintAdjustmentMode;

- (void)setNeedsUpdateProperties;
- (void)updateProperties;
- (void)updatePropertiesIfNeeded;

@property (nonatomic, readonly, strong) UIView *viewForBaselineLayout;
@property (nonatomic, readonly, strong) UIView *viewForFirstBaselineLayout;
@property (nonatomic, readonly, strong) UIView *viewForLastBaselineLayout;

@property (nullable, nonatomic, copy) UIContentSizeCategory minimumContentSizeCategory;
@property (nullable, nonatomic, copy) UIContentSizeCategory maximumContentSizeCategory;
@property (nonatomic, readonly) NSString *appliedContentSizeCategoryLimitsDescription;

- (nullable UIView *)snapshotViewAfterScreenUpdates:(BOOL)afterUpdates;
- (nullable UIView *)resizableSnapshotViewFromRect:(CGRect)rect afterScreenUpdates:(BOOL)afterUpdates
                                     withCapInsets:(UIEdgeInsets)capInsets;
- (BOOL)drawViewHierarchyInRect:(CGRect)rect afterScreenUpdates:(BOOL)afterUpdates;
@end

NS_ASSUME_NONNULL_END

#endif
