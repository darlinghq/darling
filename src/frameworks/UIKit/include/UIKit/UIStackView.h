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
#ifndef UIKIT_UISTACKVIEW_H
#define UIKIT_UISTACKVIEW_H

#import <UIKit/NSLayoutConstraint.h>
#import <UIKit/UIView.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIStackViewDistribution) {
	UIStackViewDistributionFill = 0,
	UIStackViewDistributionFillEqually,
	UIStackViewDistributionFillProportionally,
	UIStackViewDistributionEqualSpacing,
	UIStackViewDistributionEqualCentering,
};

typedef NS_ENUM(NSInteger, UIStackViewAlignment) {
	UIStackViewAlignmentFill,
	UIStackViewAlignmentLeading,
	UIStackViewAlignmentTop = UIStackViewAlignmentLeading,
	UIStackViewAlignmentFirstBaseline,
	UIStackViewAlignmentCenter,
	UIStackViewAlignmentTrailing,
	UIStackViewAlignmentBottom = UIStackViewAlignmentTrailing,
	UIStackViewAlignmentLastBaseline,
};

/* Lays out its arranged subviews in a row or column with Auto Layout
 * constraints of its own. */
@interface UIStackView : UIView
- (instancetype)initWithFrame:(CGRect)frame NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithArrangedSubviews:(NSArray<__kindof UIView *> *)views;
@property (nonatomic, readonly, copy) NSArray<__kindof UIView *> *arrangedSubviews;
- (void)addArrangedSubview:(UIView *)view;
- (void)removeArrangedSubview:(UIView *)view;
- (void)insertArrangedSubview:(UIView *)view atIndex:(NSUInteger)stackIndex;
@property (nonatomic) UILayoutConstraintAxis axis;
@property (nonatomic) UIStackViewDistribution distribution;
@property (nonatomic) UIStackViewAlignment alignment;
@property (nonatomic) CGFloat spacing;
@property (nonatomic, getter=isLayoutMarginsRelativeArrangement) BOOL layoutMarginsRelativeArrangement;
@property (nonatomic, getter=isBaselineRelativeArrangement) BOOL baselineRelativeArrangement;
@end

static const CGFloat UIStackViewSpacingUseDefault = FLT_MAX;
static const CGFloat UIStackViewSpacingUseSystem = FLT_MIN;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISTACKVIEW_H */
