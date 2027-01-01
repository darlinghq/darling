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

#ifndef UIKIT_UITEXTSELECTIONDISPLAYINTERACTION_H
#define UIKIT_UITEXTSELECTIONDISPLAYINTERACTION_H

#import <UIKit/UITextInput.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIView.h>

NS_ASSUME_NONNULL_BEGIN

@protocol UITextCursorView <NSObject>
@property (nonatomic, getter=isBlinking) BOOL blinking;
- (void)resetBlinkAnimation;
@end

@protocol UITextSelectionHighlightView <NSObject>
@property (nonatomic, copy) NSArray<UITextSelectionRect *> *selectionRects;
@end

@protocol UITextSelectionHandleView <NSObject>
@property (nonatomic, getter=isVertical) BOOL vertical;
@end

@interface UIStandardTextCursorView : UIView <UITextCursorView>
@end

@class UITextSelectionDisplayInteraction;

@protocol UITextSelectionDisplayInteractionDelegate <NSObject>
@optional
- (nullable UIView *)selectionContainerViewBelowTextForSelectionDisplayInteraction:(UITextSelectionDisplayInteraction *)interaction;
@end

@interface UITextSelectionDisplayInteraction : NSObject <UIInteraction>
@property (nonatomic, getter=isActivated) BOOL activated;
@property (nullable, nonatomic, weak, readonly) id<UITextInput> textInput;
@property (nullable, nonatomic, weak, readonly) id<UITextSelectionDisplayInteractionDelegate> delegate;
@property (nonatomic, strong) UIView<UITextCursorView> *cursorView;
@property (nonatomic, strong) UIView<UITextSelectionHighlightView> *highlightView;
@property (nonatomic, strong) NSArray<UIView<UITextSelectionHandleView> *> *handleViews;
- (instancetype)initWithTextInput:(id<UITextInput>)textInput
	delegate:(id<UITextSelectionDisplayInteractionDelegate>)delegate;
- (void)layoutManagedSubviews;
- (void)setNeedsSelectionUpdate;
@end

@interface UITextLoupeSession : NSObject
+ (nullable instancetype)beginLoupeSessionAtPoint:(CGPoint)point
	fromSelectionWidgetView:(nullable UIView *)selectionWidget inView:(UIView *)interactionView;
- (void)moveToPoint:(CGPoint)point withCaretRect:(CGRect)caretRect trackingCaret:(BOOL)tracksCaret;
- (void)invalidate;
@end

@interface UITextCursorDropPositionAnimator : NSObject
- (instancetype)initWithTextCursorView:(UIView<UITextCursorView> *)cursorView textInput:(UIView<UITextInput> *)textInput;
- (void)setCursorVisible:(BOOL)visible animated:(BOOL)animated;
- (void)placeCursorAtPosition:(UITextPosition *)position animated:(BOOL)animated;
- (void)animateAlongsideChanges:(void (^)(void))animations completion:(void (^_Nullable)(BOOL finished))completion;
@property (nonatomic, readonly) UIView<UITextCursorView> *cursorView;
@property (nonatomic, readonly) UIView<UITextInput> *textInput;
@end

NS_ASSUME_NONNULL_END

#endif
