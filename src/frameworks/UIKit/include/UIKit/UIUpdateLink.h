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
#ifndef UIKIT_UIUPDATELINK_H
#define UIKIT_UIUPDATELINK_H

#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIView.h>
#import <UIKit/UIUpdateInfo.h>
#import <UIKit/UIUpdateActionPhase.h>

NS_ASSUME_NONNULL_BEGIN

@class UIWindowScene;

/* Calls its actions once per display refresh while it is enabled and its view
 * is in a window (or for its window scene), in the order of the phases. */
__attribute__((visibility("default")))
@interface UIUpdateLink : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (UIUpdateLink *)updateLinkForWindowScene:(UIWindowScene *)windowScene;
+ (UIUpdateLink *)updateLinkForView:(UIView *)view;
- (void)addActionToPhase:(UIUpdateActionPhase *)phase
                 handler:(void (^)(UIUpdateLink *updateLink, UIUpdateInfo *updateInfo))handler;
- (void)addActionToPhase:(UIUpdateActionPhase *)phase target:(id)target selector:(SEL)selector;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic) BOOL requiresContinuousUpdates;
@property (nonatomic) BOOL wantsLowLatencyEventDispatch;
@property (nonatomic) BOOL wantsImmediatePresentation;
@property (nonatomic) CAFrameRateRange preferredFrameRateRange;
- (nullable UIUpdateInfo *)currentUpdateInfo;
@end

@interface UIUpdateLink (Convenience)
- (void)addActionWithHandler:(void (^)(UIUpdateLink *updateLink, UIUpdateInfo *updateInfo))handler;
- (void)addActionWithTarget:(id)target selector:(SEL)selector;
+ (UIUpdateLink *)updateLinkForWindowScene:(UIWindowScene *)windowScene
                             actionHandler:(void (^)(UIUpdateLink *updateLink, UIUpdateInfo *updateInfo))handler;
+ (UIUpdateLink *)updateLinkForWindowScene:(UIWindowScene *)windowScene actionTarget:(id)target selector:(SEL)selector;
+ (UIUpdateLink *)updateLinkForView:(UIView *)view
                      actionHandler:(void (^)(UIUpdateLink *updateLink, UIUpdateInfo *updateInfo))handler;
+ (UIUpdateLink *)updateLinkForView:(UIView *)view actionTarget:(id)target selector:(SEL)selector;
@end

NS_ASSUME_NONNULL_END

#endif
