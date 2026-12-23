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
#ifndef UIKIT_UIKEYBOARDLAYOUTGUIDE_H
#define UIKIT_UIKEYBOARDLAYOUTGUIDE_H

#import <UIKit/UIFocus.h>
#import <UIKit/UILayoutGuide.h>
#import <UIKit/UIViewLayout.h>

NS_ASSUME_NONNULL_BEGIN

/* The edges a keyboard can be near or away from. */
typedef NS_OPTIONS(NSUInteger, UITrackingLayoutGuideEdge) {
	UITrackingLayoutGuideEdgeTop    = 1 << 0,
	UITrackingLayoutGuideEdgeLeft   = 1 << 1,
	UITrackingLayoutGuideEdgeBottom = 1 << 2,
	UITrackingLayoutGuideEdgeRight  = 1 << 3,
};

@interface UITrackingLayoutGuide : UILayoutGuide
- (void)setConstraints:(NSArray<NSLayoutConstraint *> *)constraints activeWhenNearEdge:(UITrackingLayoutGuideEdge)edge;
- (void)setConstraints:(NSArray<NSLayoutConstraint *> *)constraints activeWhenAwayFromEdge:(UITrackingLayoutGuideEdge)edge;
- (NSArray<NSLayoutConstraint *> *)constraintsActiveWhenNearEdge:(UITrackingLayoutGuideEdge)edge;
- (NSArray<NSLayoutConstraint *> *)constraintsActiveWhenAwayFromEdge:(UITrackingLayoutGuideEdge)edge;
- (void)removeAllTrackedConstraints;
@end

/* No on-screen keyboard appears on a Mac, so the guide stays where UIKit puts
 * it for an offscreen keyboard: from the bottom of the safe area down. */
@interface UIKeyboardLayoutGuide : UITrackingLayoutGuide
@property (nonatomic) BOOL followsUndockedKeyboard;
@property (nonatomic) BOOL usesBottomSafeArea;
@property (nonatomic) CGFloat keyboardDismissPadding;
@end

@interface UIView (UIKeyboardLayoutGuide)
@property (nonatomic, readonly, strong) UIKeyboardLayoutGuide *keyboardLayoutGuide;
@end

@interface UIFocusGuide : UILayoutGuide
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (null_resettable, nonatomic, copy) NSArray<id<UIFocusEnvironment>> *preferredFocusEnvironments;
@property (nullable, nonatomic, weak) UIView *preferredFocusedView;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIKEYBOARDLAYOUTGUIDE_H */
