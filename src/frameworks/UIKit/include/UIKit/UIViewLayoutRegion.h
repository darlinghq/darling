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
#ifndef UIKIT_UIVIEWLAYOUTREGION_H
#define UIKIT_UIVIEWLAYOUTREGION_H

#import <Foundation/Foundation.h>
#import <UIKit/UIView.h>
#import <UIKit/UILayoutGuide.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, UIViewLayoutRegionAdaptivityAxis) {
	UIViewLayoutRegionAdaptivityAxisNone,
	UIViewLayoutRegionAdaptivityAxisHorizontal,
	UIViewLayoutRegionAdaptivityAxisVertical,
};

/* A part of a view (safe area, margins, readable content) that a layout guide can follow.
 * A Darling window has no rounded corners that content could run under, so corner
 * adaptation makes no difference. */
@interface UIViewLayoutRegion : NSObject
+ (UIViewLayoutRegion *)safeAreaLayoutRegionWithCornerAdaptation:(UIViewLayoutRegionAdaptivityAxis)adaptivityAxis;
+ (UIViewLayoutRegion *)marginsLayoutRegionWithCornerAdaptation:(UIViewLayoutRegionAdaptivityAxis)adaptivityAxis;
+ (UIViewLayoutRegion *)readableContentLayoutRegionWithCornerAdaptation:(UIViewLayoutRegionAdaptivityAxis)adaptivityAxis;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UIView (LayoutRegions)
- (UILayoutGuide *)layoutGuideForLayoutRegion:(UIViewLayoutRegion *)layoutRegion;
- (UIEdgeInsets)edgeInsetsForLayoutRegion:(UIViewLayoutRegion *)layoutRegion;
- (NSDirectionalEdgeInsets)directionalEdgeInsetsForLayoutRegion:(UIViewLayoutRegion *)layoutRegion;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIVIEWLAYOUTREGION_H */
