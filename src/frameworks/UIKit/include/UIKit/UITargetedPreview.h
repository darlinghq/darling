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

#ifndef UIKIT_UITARGETEDPREVIEW_H
#define UIKIT_UITARGETEDPREVIEW_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView, UIColor, UIBezierPath;

@interface UIPreviewParameters : NSObject <NSCopying>
@property (nonatomic, copy, null_resettable) UIColor *backgroundColor;
@property (nonatomic, copy, nullable) UIBezierPath *visiblePath;
@property (nonatomic, copy, nullable) UIBezierPath *shadowPath;
@end

@interface UIPreviewTarget : NSObject <NSCopying>
- (instancetype)initWithContainer:(UIView *)container center:(CGPoint)center
                        transform:(CGAffineTransform)transform;
- (instancetype)initWithContainer:(UIView *)container center:(CGPoint)center;
@property (nonatomic, readonly) UIView *container;
@property (nonatomic, readonly) CGPoint center;
@property (nonatomic, readonly) CGAffineTransform transform;
@end

@interface UITargetedPreview : NSObject <NSCopying>
- (instancetype)initWithView:(UIView *)view parameters:(UIPreviewParameters *)parameters
                      target:(UIPreviewTarget *)target;
- (instancetype)initWithView:(UIView *)view parameters:(UIPreviewParameters *)parameters;
- (instancetype)initWithView:(UIView *)view;
@property (nonatomic, readonly) UIView *view;
@property (nonatomic, readonly) UIPreviewParameters *parameters;
@property (nonatomic, readonly) UIPreviewTarget *target;
@property (nonatomic, readonly) CGSize size;
- (UITargetedPreview *)retargetedPreviewWithTarget:(UIPreviewTarget *)newTarget;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UITARGETEDPREVIEW_H */
