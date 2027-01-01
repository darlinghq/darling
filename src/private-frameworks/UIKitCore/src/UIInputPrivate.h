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

#ifndef UIKITCORE_UIINPUTPRIVATE_H
#define UIKITCORE_UIINPUTPRIVATE_H

#import "UIKitPrivate.h"

/* Runs the key command matching a key press, if any responder from the given
 * one up has it. */
FOUNDATION_EXPORT BOOL _UIKitPerformKeyCommand(UIWindow *window, UIResponder *responder, UIMHKeyEvent *event)
	__attribute__((visibility("hidden")));
/* Shows the context menu offered at a point of the view or its ancestors. */
FOUNDATION_EXPORT BOOL _UIKitPresentContextMenu(UIView *view, UIMHHostWindow *host, CGPoint location)
	__attribute__((visibility("hidden")));
/* Shows the menu of a control that has it as its primary action; the location is that of the touch in the window. */
FOUNDATION_EXPORT BOOL _UIKitPresentControlMenu(UIControl *control, CGPoint location)
	__attribute__((visibility("hidden")));
/* The native items for the children of a menu; actions and commands start at
 * the responder (the first responder when nil). */
FOUNDATION_EXPORT NSArray<UIMHMenuItem *> *_UIKitMenuItems(NSArray<UIMenuElement *> *elements,
                                                           UIResponder * _Nullable responder)
	__attribute__((visibility("hidden")));
/* Where responder chain messages without a target start. */
FOUNDATION_EXPORT UIResponder *_UIKitCommandResponder(UIWindow * _Nullable window)
	__attribute__((visibility("hidden")));

/* What the key "textInputTraits" of a text view gives. */
@interface UITextInputTraits : NSObject
- (instancetype)_initWithOwner:(UIView<UITextInputTraits> *)owner;
- (void)_colorCaret:(UIView *)caret;
@property (nonatomic, retain) UIColor *insertionPointColor;
@end

#endif
