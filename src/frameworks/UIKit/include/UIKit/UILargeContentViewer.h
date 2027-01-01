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
#ifndef UIKIT_UILARGECONTENTVIEWER_H
#define UIKIT_UILARGECONTENTVIEWER_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIView.h>
#import <UIKit/UIImage.h>
#import <UIKit/UIGeometry.h>

#if __has_include(<UIKit/UIInteraction.h>)
#import <UIKit/UIInteraction.h>
#define UIKIT_LARGE_CONTENT_PROTOCOLS <UIInteraction>
#else
#define UIKIT_LARGE_CONTENT_PROTOCOLS
#endif

NS_ASSUME_NONNULL_BEGIN


@class UILargeContentViewerInteraction, UIViewController, UIGestureRecognizer;

@protocol UILargeContentViewerItem <NSObject>
@property (nonatomic, assign, readonly) BOOL showsLargeContentViewer;
@property (nullable, nonatomic, copy, readonly) NSString *largeContentTitle;
@property (nullable, nonatomic, strong, readonly) UIImage *largeContentImage;
@property (nonatomic, assign, readonly) BOOL scalesLargeContentImage;
@property (nonatomic, assign, readonly) UIEdgeInsets largeContentImageInsets;
@end

@interface UIView (UILargeContentViewer) <UILargeContentViewerItem>
@property (nonatomic, assign, readwrite) BOOL showsLargeContentViewer;
@property (nullable, nonatomic, copy, readwrite) NSString *largeContentTitle;
@property (nullable, nonatomic, strong, readwrite) UIImage *largeContentImage;
@property (nonatomic, assign, readwrite) BOOL scalesLargeContentImage;
@property (nonatomic, assign, readwrite) UIEdgeInsets largeContentImageInsets;
@end

@protocol UILargeContentViewerInteractionDelegate <NSObject>
@optional
- (void)largeContentViewerInteraction:(UILargeContentViewerInteraction *)interaction didEndOnItem:(nullable id<UILargeContentViewerItem>)item atPoint:(CGPoint)point;
- (nullable id<UILargeContentViewerItem>)largeContentViewerInteraction:(UILargeContentViewerInteraction *)interaction itemAtPoint:(CGPoint)point;
- (UIViewController *)viewControllerForLargeContentViewerInteraction:(UILargeContentViewerInteraction *)interaction;
@end

/* Conforms to UIInteraction where UIView has interactions. */
@interface UILargeContentViewerInteraction : NSObject UIKIT_LARGE_CONTENT_PROTOCOLS
- (instancetype)initWithDelegate:(nullable id<UILargeContentViewerInteractionDelegate>)delegate NS_DESIGNATED_INITIALIZER;
@property (nonatomic, nullable, weak, readonly) id<UILargeContentViewerInteractionDelegate> delegate;
@property (nonatomic, strong, readonly) UIGestureRecognizer *gestureRecognizerForExclusionRelationship;
@property (class, nonatomic, readonly, getter=isEnabled) BOOL enabled;
@end

UIKIT_EXTERN NSNotificationName const UILargeContentViewerInteractionEnabledStatusDidChangeNotification;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UILARGECONTENTVIEWER_H */
