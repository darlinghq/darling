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

#ifndef UIKIT_UIMENUCONTROLLER_H
#define UIKIT_UIMENUCONTROLLER_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView;

@interface UIMenuItem : NSObject
- (instancetype)initWithTitle:(NSString *)title action:(SEL)action;
@property (nonatomic, copy) NSString *title;
@property (nonatomic) SEL action;
@end

@interface UIMenuController : NSObject
@property (class, nonatomic, readonly) UIMenuController *sharedMenuController;
@property (nonatomic, getter=isMenuVisible, readonly) BOOL menuVisible;
@property (nullable, nonatomic, copy) NSArray<UIMenuItem *> *menuItems;
@property (nonatomic, readonly) CGRect menuFrame;
- (void)showMenuFromView:(UIView *)targetView rect:(CGRect)targetRect;
- (void)hideMenuFromView:(UIView *)targetView;
- (void)hideMenu;
- (void)setTargetRect:(CGRect)targetRect inView:(UIView *)targetView;
- (void)setMenuVisible:(BOOL)menuVisible animated:(BOOL)animated;
- (void)update;
@end

UIKIT_EXTERN NSNotificationName const UIMenuControllerWillShowMenuNotification;
UIKIT_EXTERN NSNotificationName const UIMenuControllerDidShowMenuNotification;
UIKIT_EXTERN NSNotificationName const UIMenuControllerWillHideMenuNotification;
UIKIT_EXTERN NSNotificationName const UIMenuControllerDidHideMenuNotification;
UIKIT_EXTERN NSNotificationName const UIMenuControllerMenuFrameDidChangeNotification;

typedef NS_ENUM(NSInteger, UIMenuControllerArrowDirection) {
	UIMenuControllerArrowDefault = 0,
	UIMenuControllerArrowUp = 1,
	UIMenuControllerArrowDown = 2,
	UIMenuControllerArrowLeft = 3,
	UIMenuControllerArrowRight = 4,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIMENUCONTROLLER_H */
