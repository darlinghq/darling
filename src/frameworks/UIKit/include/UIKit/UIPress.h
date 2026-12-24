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

#ifndef UIKIT_UIPRESS_H
#define UIKIT_UIPRESS_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>
#import <CoreGraphics/CoreGraphics.h>

NS_ASSUME_NONNULL_BEGIN

@class UIWindow, UIResponder, UIKey;

typedef NS_ENUM(NSInteger, UIPressPhase) {
	UIPressPhaseBegan,
	UIPressPhaseChanged,
	UIPressPhaseStationary,
	UIPressPhaseEnded,
	UIPressPhaseCancelled,
};

typedef NS_ENUM(NSInteger, UIPressType) {
	UIPressTypeUpArrow,
	UIPressTypeDownArrow,
	UIPressTypeLeftArrow,
	UIPressTypeRightArrow,
	UIPressTypeSelect,
	UIPressTypeMenu,
	UIPressTypePlayPause,
	UIPressTypePageUp = 30,
	UIPressTypePageDown = 31,
};

@interface UIPress : NSObject
@property (nonatomic, readonly) NSTimeInterval timestamp;
@property (nonatomic, readonly) UIPressPhase phase;
@property (nonatomic, readonly) UIPressType type;
@property (nullable, nonatomic, readonly, strong) UIWindow *window;
@property (nullable, nonatomic, readonly, strong) UIResponder *responder;
@property (nonatomic, readonly) CGFloat force;
@property (nullable, nonatomic, readonly) UIKey *key;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIPRESS_H */
