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

#ifndef UIKIT_UITOUCH_H
#define UIKIT_UITOUCH_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

@class UIWindow, UIView;

typedef NS_ENUM(NSInteger, UITouchPhase) {
	UITouchPhaseBegan,
	UITouchPhaseMoved,
	UITouchPhaseStationary,
	UITouchPhaseEnded,
	UITouchPhaseCancelled,
	UITouchPhaseRegionEntered,
	UITouchPhaseRegionMoved,
	UITouchPhaseRegionExited,
};

typedef NS_ENUM(NSInteger, UITouchType) {
	UITouchTypeDirect,
	UITouchTypeIndirect,
	UITouchTypePencil,
	UITouchTypeStylus = UITouchTypePencil,
	UITouchTypeIndirectPointer,
};

@interface UITouch : NSObject

@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nonatomic, readonly) UITouchPhase phase;
@property (nonatomic, readonly) NSUInteger tapCount;
@property (nonatomic, readonly) UITouchType type;
@property (nonatomic, readonly) CGFloat majorRadius;
@property (nonatomic, readonly) CGFloat force;
@property (nonatomic, readonly) CGFloat maximumPossibleForce;

@property (nullable, nonatomic, readonly, strong) UIWindow *window;
@property (nullable, nonatomic, readonly, strong) UIView *view;

- (CGPoint)locationInView:(nullable UIView *)view;
- (CGPoint)previousLocationInView:(nullable UIView *)view;

@end

typedef NS_ENUM(NSInteger, UIForceTouchCapability) {
	UIForceTouchCapabilityUnknown = 0,
	UIForceTouchCapabilityUnavailable = 1,
	UIForceTouchCapabilityAvailable = 2,
};

typedef NS_OPTIONS(NSInteger, UITouchProperties) {
	UITouchPropertyForce = 1,
	UITouchPropertyAzimuth = 2,
	UITouchPropertyAltitude = 4,
	UITouchPropertyLocation = 1UL << 3,
	UITouchPropertyRoll = 1UL << 4,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UITOUCH_H */
