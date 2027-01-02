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
/* Motion effects are kept but move nothing: a Mac has no tilt. */
#ifndef UIKIT_UIMOTIONEFFECT_H
#define UIKIT_UIMOTIONEFFECT_H

#import <UIKit/UIView.h>
#import <UIKit/UIGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIMotionEffect : NSObject <NSCopying, NSCoding>
- (nullable NSDictionary<NSString *, id> *)keyPathsAndRelativeValuesForViewerOffset:(UIOffset)viewerOffset;
@end

typedef NS_ENUM(NSInteger, UIInterpolatingMotionEffectType) {
	UIInterpolatingMotionEffectTypeTiltAlongHorizontalAxis,
	UIInterpolatingMotionEffectTypeTiltAlongVerticalAxis,
};

@interface UIInterpolatingMotionEffect : UIMotionEffect
- (instancetype)initWithKeyPath:(NSString *)keyPath type:(UIInterpolatingMotionEffectType)type;
@property (nonatomic, readonly) NSString *keyPath;
@property (nonatomic, readonly) UIInterpolatingMotionEffectType type;
@property (nullable, nonatomic, strong) id minimumRelativeValue;
@property (nullable, nonatomic, strong) id maximumRelativeValue;
@end

@interface UIMotionEffectGroup : UIMotionEffect
@property (nullable, nonatomic, copy) NSArray<__kindof UIMotionEffect *> *motionEffects;
@end

@interface UIView (UIViewMotionEffects)
- (void)addMotionEffect:(UIMotionEffect *)effect;
- (void)removeMotionEffect:(UIMotionEffect *)effect;
@property (nonatomic, copy) NSArray<__kindof UIMotionEffect *> *motionEffects;
@end

NS_ASSUME_NONNULL_END

#endif
