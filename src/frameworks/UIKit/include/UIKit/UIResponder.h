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

#ifndef UIKIT_UIRESPONDER_H
#define UIKIT_UIRESPONDER_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

@class UIEvent, UITouch, UIPress, UIPressesEvent;

@interface UIResponder : NSObject

@property (nonatomic, readonly, nullable) UIResponder *nextResponder;

@property (nonatomic, readonly) BOOL canBecomeFirstResponder;
- (BOOL)becomeFirstResponder;
@property (nonatomic, readonly) BOOL canResignFirstResponder;
- (BOOL)resignFirstResponder;
@property (nonatomic, readonly) BOOL isFirstResponder;

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event;
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event;
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event;
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(nullable UIEvent *)event;

- (void)pressesBegan:(NSSet<UIPress *> *)presses withEvent:(nullable UIPressesEvent *)event;
- (void)pressesChanged:(NSSet<UIPress *> *)presses withEvent:(nullable UIPressesEvent *)event;
- (void)pressesEnded:(NSSet<UIPress *> *)presses withEvent:(nullable UIPressesEvent *)event;
- (void)pressesCancelled:(NSSet<UIPress *> *)presses withEvent:(nullable UIPressesEvent *)event;

- (BOOL)canPerformAction:(SEL)action withSender:(nullable id)sender;
- (nullable id)targetForAction:(SEL)action withSender:(nullable id)sender;

@end

/* Input strings that identify special keys (UIKeyCommand, UIKey.charactersIgnoringModifiers). */
UIKIT_EXTERN NSString *const UIKeyInputUpArrow;
UIKIT_EXTERN NSString *const UIKeyInputDownArrow;
UIKIT_EXTERN NSString *const UIKeyInputLeftArrow;
UIKIT_EXTERN NSString *const UIKeyInputRightArrow;
UIKIT_EXTERN NSString *const UIKeyInputEscape;
UIKIT_EXTERN NSString *const UIKeyInputPageUp;
UIKIT_EXTERN NSString *const UIKeyInputHome;
UIKIT_EXTERN NSString *const UIKeyInputEnd;
UIKIT_EXTERN NSString *const UIKeyInputDelete;

typedef NSDictionary<NSAttributedStringKey, id> *_Nonnull (^UITextAttributesConversionHandler)(NSDictionary<NSAttributedStringKey, id> *textAttributes);

typedef NS_ENUM(NSInteger, UIEditingInteractionConfiguration) {
	UIEditingInteractionConfigurationNone = 0,
	UIEditingInteractionConfigurationDefault = 1,
};

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIRESPONDER_H */
