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

#ifndef UIKIT_UITEXTINTERACTION_H
#define UIKIT_UITEXTINTERACTION_H

#import <UIKit/UITextInputSupport.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIGestureRecognizer.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UITextInteractionMode) {
	UITextInteractionModeEditable,
	UITextInteractionModeNonEditable,
};

@class UITextInteraction;

@protocol UITextInteractionDelegate <NSObject>
@optional
- (BOOL)interactionShouldBegin:(UITextInteraction *)interaction atPoint:(CGPoint)point;
- (void)interactionWillBegin:(UITextInteraction *)interaction;
- (void)interactionDidEnd:(UITextInteraction *)interaction;
@end

@interface UITextInteraction : NSObject <UIInteraction>
@property (nullable, nonatomic, weak) id<UITextInteractionDelegate> delegate;
@property (nullable, nonatomic, weak) UIResponder<UITextInput> *textInput;
@property (nonatomic, readonly) UITextInteractionMode textInteractionMode;
@property (nonatomic, readonly) NSArray<UIGestureRecognizer *> *gesturesForFailureRequirements;
+ (instancetype)textInteractionForMode:(UITextInteractionMode)mode;
@end

NS_ASSUME_NONNULL_END

#endif
