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
#ifndef UIKIT_UIAPPEARANCE_H
#define UIKIT_UIAPPEARANCE_H

#import <UIKit/UIView.h>
#import <UIKit/UITraitCollection.h>

#define UI_APPEARANCE_SELECTOR __attribute__((annotate("ui_appearance_selector")))

NS_ASSUME_NONNULL_BEGIN

@protocol UIAppearanceContainer <NSObject>
@end

/* Customisations sent to the proxy are applied to each matching view when it
 * first enters a window. */
@protocol UIAppearance <NSObject>
+ (instancetype)appearance;
+ (instancetype)appearanceWhenContainedInInstancesOfClasses:(NSArray<Class<UIAppearanceContainer>> *)containerTypes NS_SWIFT_NAME(appearance(whenContainedInInstancesOf:));
+ (instancetype)appearanceForTraitCollection:(UITraitCollection *)trait;
+ (instancetype)appearanceForTraitCollection:(UITraitCollection *)trait
          whenContainedInInstancesOfClasses:(NSArray<Class<UIAppearanceContainer>> *)containerTypes NS_SWIFT_NAME(appearance(for:whenContainedInInstancesOf:));
@end

@interface UIView (UIAppearance) <UIAppearance, UIAppearanceContainer>
@end

@interface UIViewController (UIAppearanceContainer) <UIAppearanceContainer>
@end

NS_ASSUME_NONNULL_END

#endif
