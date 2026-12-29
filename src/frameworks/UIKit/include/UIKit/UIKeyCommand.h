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

#ifndef UIKIT_UIKEYCOMMAND_H
#define UIKIT_UIKEYCOMMAND_H

#import <UIKit/UICommand.h>
#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIKeyCommand : UICommand
+ (instancetype)keyCommandWithInput:(NSString *)input modifierFlags:(UIKeyModifierFlags)modifierFlags action:(SEL)action;
+ (instancetype)keyCommandWithInput:(NSString *)input modifierFlags:(UIKeyModifierFlags)modifierFlags action:(SEL)action
               discoverabilityTitle:(NSString *)discoverabilityTitle;
+ (instancetype)commandWithTitle:(NSString *)title image:(nullable UIImage *)image action:(SEL)action
                           input:(NSString *)input modifierFlags:(UIKeyModifierFlags)modifierFlags
                    propertyList:(nullable id)propertyList;
+ (instancetype)commandWithTitle:(NSString *)title image:(nullable UIImage *)image action:(SEL)action
                           input:(NSString *)input modifierFlags:(UIKeyModifierFlags)modifierFlags
                    propertyList:(nullable id)propertyList alternates:(NSArray<UICommandAlternate *> *)alternates;
@property (nullable, nonatomic, readonly) NSString *input;
@property (nonatomic, readonly) UIKeyModifierFlags modifierFlags;
@property (nonatomic) BOOL wantsPriorityOverSystemBehavior;
@property (nonatomic) BOOL allowsAutomaticLocalization;
@property (nonatomic) BOOL allowsAutomaticMirroring;
@property (nonatomic) UIMenuElementRepeatBehavior repeatBehavior;
@end

UIKIT_EXTERN NSString *const UIKeyInputUpArrow NS_SWIFT_NAME(UIKeyCommand.inputUpArrow);
UIKIT_EXTERN NSString *const UIKeyInputDownArrow NS_SWIFT_NAME(UIKeyCommand.inputDownArrow);
UIKIT_EXTERN NSString *const UIKeyInputLeftArrow NS_SWIFT_NAME(UIKeyCommand.inputLeftArrow);
UIKIT_EXTERN NSString *const UIKeyInputRightArrow NS_SWIFT_NAME(UIKeyCommand.inputRightArrow);
UIKIT_EXTERN NSString *const UIKeyInputEscape NS_SWIFT_NAME(UIKeyCommand.inputEscape);
UIKIT_EXTERN NSString *const UIKeyInputPageUp NS_SWIFT_NAME(UIKeyCommand.inputPageUp);
UIKIT_EXTERN NSString *const UIKeyInputPageDown NS_SWIFT_NAME(UIKeyCommand.inputPageDown);
UIKIT_EXTERN NSString *const UIKeyInputF1;
UIKIT_EXTERN NSString *const UIKeyInputF2;
UIKIT_EXTERN NSString *const UIKeyInputF3;
UIKIT_EXTERN NSString *const UIKeyInputF4;
UIKIT_EXTERN NSString *const UIKeyInputF5;
UIKIT_EXTERN NSString *const UIKeyInputF6;
UIKIT_EXTERN NSString *const UIKeyInputF7;
UIKIT_EXTERN NSString *const UIKeyInputF8;
UIKIT_EXTERN NSString *const UIKeyInputF9;
UIKIT_EXTERN NSString *const UIKeyInputF10;
UIKIT_EXTERN NSString *const UIKeyInputF11;
UIKIT_EXTERN NSString *const UIKeyInputF12;

@interface UIResponder (UIResponderKeyCommands)
@property (nullable, nonatomic, readonly) NSArray<UIKeyCommand *> *keyCommands;
@end

@interface UIViewController (UIViewControllerKeyCommands)
- (void)addKeyCommand:(UIKeyCommand *)keyCommand;
- (void)removeKeyCommand:(UIKeyCommand *)keyCommand;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIKEYCOMMAND_H */
