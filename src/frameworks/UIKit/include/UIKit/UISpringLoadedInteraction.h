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

typedef NS_ENUM(NSInteger, UISpringLoadedInteractionEffectState) {
	UISpringLoadedInteractionEffectStateInactive = 0,
	UISpringLoadedInteractionEffectStatePossible = 1,
	UISpringLoadedInteractionEffectStateActivating = 2,
	UISpringLoadedInteractionEffectStateActivated = 3,
};

#import <UIKit/UIInteraction.h>
#import <CoreGraphics/CGGeometry.h>

NS_ASSUME_NONNULL_BEGIN

@class UISpringLoadedInteraction;

@protocol UISpringLoadedInteractionContext <NSObject>
@property (nonatomic, readonly) UISpringLoadedInteractionEffectState state;
@property (nullable, nonatomic, strong) UIView *targetView;
@property (nullable, nonatomic, strong) id targetItem;
- (CGPoint)locationInView:(nullable UIView *)view;
@end

@protocol UISpringLoadedInteractionBehavior <NSObject>
- (BOOL)shouldAllowInteraction:(UISpringLoadedInteraction *)interaction withContext:(id<UISpringLoadedInteractionContext>)context;
@optional
- (void)interactionDidFinish:(UISpringLoadedInteraction *)interaction;
@end

@protocol UISpringLoadedInteractionEffect <NSObject>
- (void)interaction:(UISpringLoadedInteraction *)interaction didChangeWithContext:(id<UISpringLoadedInteractionContext>)context;
@end

@protocol UISpringLoadedInteractionSupporting <NSObject>
@property (nonatomic, getter=isSpringLoaded) BOOL springLoaded;
@end

@interface UISpringLoadedInteraction : NSObject <UIInteraction>
- (instancetype)initWithInteractionBehavior:(nullable id<UISpringLoadedInteractionBehavior>)interactionBehavior
                          interactionEffect:(nullable id<UISpringLoadedInteractionEffect>)interactionEffect
                          activationHandler:(void (^)(UISpringLoadedInteraction *interaction, id<UISpringLoadedInteractionContext> context))handler;
- (instancetype)initWithActivationHandler:(void (^)(UISpringLoadedInteraction *interaction, id<UISpringLoadedInteractionContext> context))handler;
@property (nullable, nonatomic, readonly, strong) id<UISpringLoadedInteractionBehavior> interactionBehavior;
@property (nullable, nonatomic, readonly, strong) id<UISpringLoadedInteractionEffect> interactionEffect;
@end

NS_ASSUME_NONNULL_END
