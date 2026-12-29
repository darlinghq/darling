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

#ifndef UIKIT_UIPREVIEWINTERACTION_H
#define UIKIT_UIPREVIEWINTERACTION_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView;
@protocol UIPreviewInteractionDelegate;

/* Pressure previews: a Mac pointer has none, so no preview ever starts. */
@interface UIPreviewInteraction : NSObject
- (instancetype)initWithView:(UIView *)view;
@property (nonatomic, weak, readonly, nullable) UIView *view;
@property (nonatomic, weak, nullable) id<UIPreviewInteractionDelegate> delegate;
- (CGPoint)locationInCoordinateSpace:(nullable id)coordinateSpace;
- (void)cancelInteraction;
@end

@protocol UIPreviewInteractionDelegate <NSObject>
@optional
- (BOOL)previewInteractionShouldBegin:(UIPreviewInteraction *)previewInteraction;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPREVIEWINTERACTION_H */
