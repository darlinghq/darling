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
#ifndef UIKIT_UISCREEN_H
#define UIKIT_UISCREEN_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

UIKIT_EXTERN NSNotificationName const UIScreenDidConnectNotification;
UIKIT_EXTERN NSNotificationName const UIScreenDidDisconnectNotification;
UIKIT_EXTERN NSNotificationName const UIScreenModeDidChangeNotification;
UIKIT_EXTERN NSNotificationName const UIScreenBrightnessDidChangeNotification;
UIKIT_EXTERN NSNotificationName const UIScreenCapturedDidChangeNotification;

@interface UIScreen : NSObject
+ (UIScreen *)mainScreen;
/* The main screen first, then one UIScreen per other attached display. */
+ (NSArray<UIScreen *> *)screens;
@property (nonatomic, readonly) CGRect bounds;
@property (nonatomic, readonly) CGFloat scale;
@property (nonatomic, readonly) CGRect nativeBounds;
@property (nonatomic, readonly) CGFloat nativeScale;
@property (nonatomic, readonly) NSInteger maximumFramesPerSecond;
@end

typedef NS_ENUM(NSInteger, UIScreenOverscanCompensation) {
	UIScreenOverscanCompensationScale = 0,
	UIScreenOverscanCompensationInsetBounds = 1,
	UIScreenOverscanCompensationNone = 2,
	UIScreenOverscanCompensationInsetApplicationFrame = 2,
};

typedef NS_ENUM(NSInteger, UIScreenReferenceDisplayModeStatus) {
	UIScreenReferenceDisplayModeStatusNotSupported = 0,
	UIScreenReferenceDisplayModeStatusNotEnabled = 1,
	UIScreenReferenceDisplayModeStatusLimited = 2,
	UIScreenReferenceDisplayModeStatusEnabled = 3,
};

FOUNDATION_EXPORT NSNotificationName const UIScreenReferenceDisplayModeStatusDidChangeNotification;

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISCREEN_H */
