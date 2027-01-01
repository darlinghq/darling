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

#ifndef UIKIT_UIPOINTERINTERACTION_H
#define UIKIT_UIPOINTERINTERACTION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIEvent.h>
#import <UIKit/UIInteraction.h>

NS_ASSUME_NONNULL_BEGIN

@class UIPointerInteraction, UIPointerStyle, UIPointerRegion, UIPointerRegionRequest;

@protocol UIPointerInteractionDelegate <NSObject>
@optional
- (nullable UIPointerRegion *)pointerInteraction:(UIPointerInteraction *)interaction
	regionForRequest:(UIPointerRegionRequest *)request defaultRegion:(UIPointerRegion *)defaultRegion;
- (nullable UIPointerStyle *)pointerInteraction:(UIPointerInteraction *)interaction
	styleForRegion:(UIPointerRegion *)region;
@end

@interface UIPointerRegion : NSObject <NSCopying>
+ (instancetype)regionWithRect:(CGRect)rect identifier:(nullable id<NSObject>)identifier NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) CGRect rect;
@property (nullable, nonatomic, readonly) id<NSObject> identifier NS_REFINED_FOR_SWIFT;
@end

@interface UIPointerRegionRequest : NSObject
@property (nonatomic, readonly) CGPoint location;
@property (nonatomic, readonly) UIKeyModifierFlags modifiers;
@end

@interface UIPointerStyle : NSObject <NSCopying>
+ (instancetype)hiddenPointerStyle;
+ (instancetype)systemPointerStyle;
@end

@interface UIPointerInteraction : NSObject <UIInteraction>
- (instancetype)initWithDelegate:(nullable id<UIPointerInteractionDelegate>)delegate;
@property (nullable, nonatomic, readonly, weak) id<UIPointerInteractionDelegate> delegate;
@property (nonatomic, getter=isEnabled) BOOL enabled;
- (void)invalidate;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPOINTERINTERACTION_H */
