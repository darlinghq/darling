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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSInteger, UIPointerEffectTintMode) {
	UIPointerEffectTintModeNone = 0,
	UIPointerEffectTintModeOverlay = 1,
	UIPointerEffectTintModeUnderlay = 2,
};

#import <CoreGraphics/CGGeometry.h>
#import <UIKit/UIPointerAccessory.h>
#import <UIKit/UIPointerInteraction.h>

@class UIBezierPath, UITargetedPreview;

typedef NS_OPTIONS(NSUInteger, UIAxis) {
	UIAxisNeither = 0,
	UIAxisHorizontal = 1 << 0,
	UIAxisVertical = 1 << 1,
	UIAxisBoth = UIAxisHorizontal | UIAxisVertical,
};

NS_ASSUME_NONNULL_BEGIN

@interface UIPointerShape : NSObject <NSCopying>
+ (instancetype)shapeWithPath:(UIBezierPath *)path;
+ (instancetype)shapeWithRoundedRect:(CGRect)rect;
+ (instancetype)shapeWithRoundedRect:(CGRect)rect cornerRadius:(CGFloat)cornerRadius;
+ (instancetype)beamWithPreferredLength:(CGFloat)length axis:(UIAxis)axis;
@end

@interface UIPointerEffect : NSObject <NSCopying>
+ (instancetype)effectWithPreview:(UITargetedPreview *)preview;
@property (nonatomic, readonly, copy) UITargetedPreview *preview;
@end

@interface UIPointerHighlightEffect : UIPointerEffect
@end
@interface UIPointerLiftEffect : UIPointerEffect
@end
@interface UIPointerHoverEffect : UIPointerEffect
@property (nonatomic) UIPointerEffectTintMode preferredTintMode;
@property (nonatomic) BOOL prefersShadow;
@property (nonatomic) BOOL prefersScaledContent;
@end

@interface UIPointerAccessory : NSObject <NSCopying>
+ (instancetype)accessoryWithShape:(UIPointerShape *)shape position:(UIPointerAccessoryPosition)position;
+ (instancetype)arrowAccessoryWithPosition:(UIPointerAccessoryPosition)position;
@property (nonatomic, readonly, copy) UIPointerShape *shape;
@property (nonatomic, readonly) UIPointerAccessoryPosition position;
@property (nonatomic) BOOL orientationMatchesAngle;
@end

@interface UIPointerStyle (UIKitEffects)
+ (instancetype)styleWithEffect:(UIPointerEffect *)effect shape:(nullable UIPointerShape *)shape;
+ (instancetype)styleWithShape:(UIPointerShape *)shape constrainedAxes:(UIAxis)axes;
@property (nonatomic, copy) NSArray<UIPointerAccessory *> *accessories;
@end

@interface UIPointerLockState : NSObject
@property (nonatomic, readonly, getter=isLocked) BOOL locked;
@end

NS_ASSUME_NONNULL_END
