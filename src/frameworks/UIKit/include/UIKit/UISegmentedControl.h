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
#ifndef UIKIT_UISEGMENTEDCONTROL_H
#define UIKIT_UISEGMENTEDCONTROL_H

#import <UIKit/UIControl.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIImage.h>

NS_ASSUME_NONNULL_BEGIN

enum { UISegmentedControlNoSegment = -1 };

@interface UISegmentedControl : UIControl
/* The items are NSString titles or UIImages. */
- (instancetype)initWithItems:(nullable NSArray *)items;
@property (nonatomic, readonly) NSUInteger numberOfSegments;
@property (nonatomic) NSInteger selectedSegmentIndex;
@property (nonatomic, getter=isMomentary) BOOL momentary;
@property (nonatomic) BOOL apportionsSegmentWidthsByContent;
@property (nullable, nonatomic, strong) UIColor *selectedSegmentTintColor;
- (void)insertSegmentWithTitle:(nullable NSString *)title atIndex:(NSUInteger)segment animated:(BOOL)animated;
- (void)insertSegmentWithImage:(nullable UIImage *)image atIndex:(NSUInteger)segment animated:(BOOL)animated;
- (void)removeSegmentAtIndex:(NSUInteger)segment animated:(BOOL)animated;
- (void)removeAllSegments;
- (void)setTitle:(nullable NSString *)title forSegmentAtIndex:(NSUInteger)segment;
- (nullable NSString *)titleForSegmentAtIndex:(NSUInteger)segment;
- (void)setImage:(nullable UIImage *)image forSegmentAtIndex:(NSUInteger)segment;
- (nullable UIImage *)imageForSegmentAtIndex:(NSUInteger)segment;
- (void)setWidth:(CGFloat)width forSegmentAtIndex:(NSUInteger)segment;
- (CGFloat)widthForSegmentAtIndex:(NSUInteger)segment;
- (void)setEnabled:(BOOL)enabled forSegmentAtIndex:(NSUInteger)segment;
- (BOOL)isEnabledForSegmentAtIndex:(NSUInteger)segment;
- (void)setTitleTextAttributes:(nullable NSDictionary<NSAttributedStringKey, id> *)attributes forState:(UIControlState)state;
- (nullable NSDictionary<NSAttributedStringKey, id> *)titleTextAttributesForState:(UIControlState)state;
@end

typedef NS_ENUM(NSInteger, UISegmentedControlSegment) {
	UISegmentedControlSegmentAny = 0,
	UISegmentedControlSegmentLeft = 1,
	UISegmentedControlSegmentCenter = 2,
	UISegmentedControlSegmentRight = 3,
	UISegmentedControlSegmentAlone = 4,
};

typedef NS_ENUM(NSInteger, UISegmentedControlStyle) {
	UISegmentedControlStylePlain = 0,
	UISegmentedControlStyleBordered = 1,
	UISegmentedControlStyleBar = 2,
	UISegmentedControlStyleBezeled = 3,
};

NS_ASSUME_NONNULL_END

#endif
