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

typedef NS_ENUM(NSUInteger, UIDropSessionProgressIndicatorStyle) {
	UIDropSessionProgressIndicatorStyleNone = 0,
	UIDropSessionProgressIndicatorStyleDefault = 1,
};

#import <UIKit/UITargetedPreview.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIDragPreviewParameters : UIPreviewParameters
@end

@interface UIDragPreviewTarget : UIPreviewTarget
@end

@interface UIDragPreview : NSObject <NSCopying>
- (instancetype)initWithView:(UIView *)view parameters:(UIDragPreviewParameters *)parameters;
- (instancetype)initWithView:(UIView *)view;
+ (instancetype)previewForURL:(NSURL *)url;
+ (instancetype)previewForURL:(NSURL *)url title:(nullable NSString *)title;
@property (nonatomic, readonly) UIView *view;
@property (nonatomic, readonly, copy) UIDragPreviewParameters *parameters;
@end

@interface UITargetedDragPreview : UITargetedPreview
- (UITargetedDragPreview *)retargetedPreviewWithTarget:(UIDragPreviewTarget *)newTarget;
+ (instancetype)previewForURL:(NSURL *)url target:(UIDragPreviewTarget *)target;
+ (instancetype)previewForURL:(NSURL *)url title:(nullable NSString *)title target:(UIDragPreviewTarget *)target;
@end

NS_ASSUME_NONNULL_END
