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
#ifndef UIKIT_UIVIEWCONTROLLERTRANSITION_H
#define UIKIT_UIVIEWCONTROLLERTRANSITION_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIZoomTransitionOptions.h>
#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

@class UIBarButtonItem, UIZoomTransitionSourceViewProviderContext;

__attribute__((visibility("default")))
@interface UIViewControllerTransition : NSObject
+ (instancetype)zoomWithOptions:(nullable UIZoomTransitionOptions *)options
             sourceViewProvider:(UIView * _Nullable (^)(UIZoomTransitionSourceViewProviderContext *context))sourceViewProvider
    NS_REFINED_FOR_SWIFT;
+ (instancetype)zoomWithOptions:(nullable UIZoomTransitionOptions *)options
    sourceBarButtonItemProvider:(UIBarButtonItem * _Nullable (^)(UIZoomTransitionSourceViewProviderContext *context))sourceBarButtonItemProvider
    NS_REFINED_FOR_SWIFT;
+ (instancetype)coverVerticalTransition NS_REFINED_FOR_SWIFT;
+ (instancetype)flipHorizontalTransition NS_REFINED_FOR_SWIFT;
+ (instancetype)crossDissolveTransition NS_REFINED_FOR_SWIFT;
+ (instancetype)partialCurlTransition NS_REFINED_FOR_SWIFT;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;
@end

__attribute__((visibility("default")))
@interface UIZoomTransitionSourceViewProviderContext : NSObject
@property (nonatomic, strong, readonly) UIViewController *sourceViewController;
@property (nonatomic, strong, readonly) UIViewController *zoomedViewController;
@end

@interface UIViewController (UIViewControllerPreferredTransition)
@property (nullable, nonatomic, strong) UIViewControllerTransition *preferredTransition;
@end

NS_ASSUME_NONNULL_END

#endif
