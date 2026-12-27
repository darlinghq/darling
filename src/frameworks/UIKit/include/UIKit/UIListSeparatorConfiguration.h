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
#ifndef UIKIT_UILISTSEPARATORCONFIGURATION_H
#define UIKIT_UILISTSEPARATORCONFIGURATION_H

#import <UIKit/UICollectionLayoutList.h>
#import <UIKit/UIColor.h>
#import <UIKit/UIVisualEffectView.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIListSeparatorVisibility) {
	UIListSeparatorVisibilityAutomatic,
	UIListSeparatorVisibilityVisible,
	UIListSeparatorVisibilityHidden,
};

UIKIT_EXTERN const NSDirectionalEdgeInsets UIListSeparatorAutomaticInsets;

@interface UIListSeparatorConfiguration : NSObject <NSCopying, NSSecureCoding>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithListAppearance:(UICollectionLayoutListAppearance)listAppearance NS_DESIGNATED_INITIALIZER;
@property (nonatomic) UIListSeparatorVisibility topSeparatorVisibility;
@property (nonatomic) UIListSeparatorVisibility bottomSeparatorVisibility;
@property (nonatomic) NSDirectionalEdgeInsets topSeparatorInsets;
@property (nonatomic) NSDirectionalEdgeInsets bottomSeparatorInsets;
@property (nonatomic, strong) UIColor *color;
@property (nonatomic, strong) UIColor *multipleSelectionColor;
@property (nonatomic, copy, nullable) UIVisualEffect *visualEffect;
@end

NS_ASSUME_NONNULL_END

#endif
