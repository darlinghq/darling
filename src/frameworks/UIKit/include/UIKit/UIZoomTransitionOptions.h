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
#ifndef UIKIT_UIZOOMTRANSITIONOPTIONS_H
#define UIKIT_UIZOOMTRANSITIONOPTIONS_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIView.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

@class UIBlurEffect, UIViewController, UIZoomTransitionInteractionContext, UIZoomTransitionAlignmentRectContext;

__attribute__((visibility("default")))
@interface UIZoomTransitionOptions : NSObject <NSCopying>
@property (nullable, nonatomic, copy) BOOL (^interactiveDismissShouldBegin)(UIZoomTransitionInteractionContext *context);
/* The part of the zoomed view that lines up with the source view. */
@property (nullable, nonatomic, copy) CGRect (^alignmentRectProvider)(UIZoomTransitionAlignmentRectContext *context)
    NS_REFINED_FOR_SWIFT;
@property (nullable, nonatomic, strong) UIColor *dimmingColor;
@property (nullable, nonatomic, strong) UIBlurEffect *dimmingVisualEffect;
@end

__attribute__((visibility("default")))
@interface UIZoomTransitionInteractionContext : NSObject
@property (nonatomic, readonly) CGPoint location;
@property (nonatomic, readonly) CGVector velocity;
@property (nonatomic, readonly) BOOL willBegin;
@end

__attribute__((visibility("default")))
@interface UIZoomTransitionAlignmentRectContext : NSObject
@property (nonatomic, readonly) UIView *sourceView;
@property (nonatomic, readonly) UIViewController *zoomedViewController;
@end

NS_ASSUME_NONNULL_END

#endif
