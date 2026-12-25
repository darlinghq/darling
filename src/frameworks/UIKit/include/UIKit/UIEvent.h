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

#ifndef UIKIT_UIEVENT_H
#define UIKIT_UIEVENT_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIWindow, UIView, UITouch;

typedef NS_ENUM(NSInteger, UIEventType) {
	UIEventTypeTouches,
	UIEventTypeMotion,
	UIEventTypeRemoteControl,
	UIEventTypePresses,
	UIEventTypeScroll = 10,
	UIEventTypeHover = 11,
	UIEventTypeTransform = 14,
};

typedef NS_ENUM(NSInteger, UIEventSubtype) {
	UIEventSubtypeNone = 0,
	UIEventSubtypeMotionShake = 1,
	UIEventSubtypeRemoteControlPlay = 100,
	UIEventSubtypeRemoteControlPause = 101,
	UIEventSubtypeRemoteControlStop = 102,
	UIEventSubtypeRemoteControlTogglePlayPause = 103,
	UIEventSubtypeRemoteControlNextTrack = 104,
	UIEventSubtypeRemoteControlPreviousTrack = 105,
	UIEventSubtypeRemoteControlBeginSeekingBackward = 106,
	UIEventSubtypeRemoteControlEndSeekingBackward = 107,
	UIEventSubtypeRemoteControlBeginSeekingForward = 108,
	UIEventSubtypeRemoteControlEndSeekingForward = 109,
};

typedef NS_OPTIONS(NSInteger, UIEventButtonMask) {
	UIEventButtonMaskPrimary   = 1 << 0,
	UIEventButtonMaskSecondary = 1 << 1,
};

typedef NS_OPTIONS(NSInteger, UIKeyModifierFlags) {
	UIKeyModifierAlphaShift = 1 << 16,
	UIKeyModifierShift      = 1 << 17,
	UIKeyModifierControl    = 1 << 18,
	UIKeyModifierAlternate  = 1 << 19,
	UIKeyModifierCommand    = 1 << 20,
	UIKeyModifierNumericPad = 1 << 21,
};

@interface UIEvent : NSObject

@property (nonatomic, readonly) UIEventType type;
@property (nonatomic, readonly) UIEventSubtype subtype;
@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nonatomic, readonly) UIKeyModifierFlags modifierFlags;
@property (nonatomic, readonly) UIEventButtonMask buttonMask;

@property (nonatomic, readonly, nullable) NSSet<UITouch *> *allTouches;
- (nullable NSSet<UITouch *> *)touchesForWindow:(UIWindow *)window;
- (nullable NSSet<UITouch *> *)touchesForView:(UIView *)view;

@end

FOUNDATION_EXPORT UIEventButtonMask UIEventButtonMaskForButtonNumber(NSInteger buttonNumber);

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIEVENT_H */
