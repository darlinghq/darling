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
#import <UIKit/UIScreenMode.h>

NS_ASSUME_NONNULL_BEGIN

UIKIT_EXTERN NSNotificationName const UIScreenDidConnectNotification NS_SWIFT_NAME(UIScreen.didConnectNotification);
UIKIT_EXTERN NSNotificationName const UIScreenDidDisconnectNotification NS_SWIFT_NAME(UIScreen.didDisconnectNotification);
UIKIT_EXTERN NSNotificationName const UIScreenModeDidChangeNotification NS_SWIFT_NAME(UIScreen.modeDidChangeNotification);
UIKIT_EXTERN NSNotificationName const UIScreenBrightnessDidChangeNotification NS_SWIFT_NAME(UIScreen.brightnessDidChangeNotification);
UIKIT_EXTERN NSNotificationName const UIScreenCapturedDidChangeNotification NS_SWIFT_NAME(UIScreen.capturedDidChangeNotification);

@protocol UICoordinateSpace;
@class CADisplayLink, UIView;

@interface UIScreen : NSObject
@property (class, nonatomic, readonly) UIScreen *mainScreen;
/* The main screen first, then one UIScreen per other attached display. */
@property (class, nonatomic, readonly) NSArray<UIScreen *> *screens;
@property (nonatomic, readonly) CGRect bounds;
@property (nonatomic, readonly) CGFloat scale;
@property (nonatomic, readonly) CGRect nativeBounds;
@property (nonatomic, readonly) CGFloat nativeScale;
@property (nonatomic, readonly) NSInteger maximumFramesPerSecond;
@end

@interface UIScreen (UIScreenDisplay)

@property (nonatomic, readonly, copy) NSArray<UIScreenMode *> *availableModes;
@property (nullable, nonatomic, readonly, strong) UIScreenMode *preferredMode;
@property (nullable, nonatomic, strong) UIScreenMode *currentMode;
/* -1 when the display has no brightness control. */
@property (nonatomic) CGFloat brightness;
@property (nonatomic) BOOL wantsSoftwareDimming;
@property (nullable, nonatomic, readonly, strong) UIScreen *mirroredScreen;
@property (nonatomic, readonly, getter=isCaptured) BOOL captured;
@property (nonatomic, readonly) CFTimeInterval calibratedLatency;
@property (nonatomic, readonly) CGFloat currentEDRHeadroom;
@property (nonatomic, readonly) CGFloat potentialEDRHeadroom;
@property (nonatomic, readonly) id<UICoordinateSpace> coordinateSpace;
@property (nonatomic, readonly) id<UICoordinateSpace> fixedCoordinateSpace;
/* The bounds without the menu bar and the Dock. */
@property (nonatomic, readonly) CGRect applicationFrame;
- (nullable CADisplayLink *)displayLinkWithTarget:(id)target selector:(SEL)selector;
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
