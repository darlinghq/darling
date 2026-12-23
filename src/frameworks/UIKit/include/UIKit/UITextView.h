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
#ifndef UIKIT_UITEXTVIEW_H
#define UIKIT_UITEXTVIEW_H

#import <UIKit/UIView.h>
#import <UIKit/UIColor.h>
#import <UIKit/NSText.h>
#import <UIKit/UIFont.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/NSStringDrawing.h>
#import <UIKit/UITextInput.h>
/* The text system is UIFoundation's; its declarations are in AppKit's headers. */
#import <AppKit/NSTextContainer.h>
#import <AppKit/NSLayoutManager.h>
#import <AppKit/NSTextStorage.h>

NS_ASSUME_NONNULL_BEGIN

@class UITextView;

@protocol UITextViewDelegate <NSObject>
@optional
- (BOOL)textViewShouldBeginEditing:(UITextView *)textView;
- (BOOL)textViewShouldEndEditing:(UITextView *)textView;
- (void)textViewDidBeginEditing:(UITextView *)textView;
- (void)textViewDidEndEditing:(UITextView *)textView;
- (BOOL)textView:(UITextView *)textView shouldChangeTextInRange:(NSRange)range replacementText:(NSString *)text;
- (void)textViewDidChange:(UITextView *)textView;
- (void)textViewDidChangeSelection:(UITextView *)textView;
@end

/* UIScrollView is the superclass on iOS; until Darling's UIKit has it, this is
 * a plain view and does not scroll. */
@interface UITextView : UIView <UITextInput>
- (instancetype)initWithFrame:(CGRect)frame textContainer:(nullable NSTextContainer *)textContainer;
@property (null_resettable, nonatomic, copy) NSString *text;
@property (null_resettable, nonatomic, copy) NSAttributedString *attributedText;
@property (nullable, nonatomic, strong) UIFont *font;
@property (nullable, nonatomic, strong) UIColor *textColor;
@property (nonatomic) NSTextAlignment textAlignment;
@property (nonatomic) NSRange selectedRange;
@property (nonatomic, getter=isEditable) BOOL editable;
@property (nonatomic, getter=isSelectable) BOOL selectable;
@property (nullable, nonatomic, weak) id<UITextViewDelegate> delegate;
@property (nonatomic, readonly) NSTextContainer *textContainer;
@property (nonatomic) UIEdgeInsets textContainerInset;
@property (nonatomic, readonly) NSLayoutManager *layoutManager;
@property (nonatomic, readonly, strong) NSTextStorage *textStorage;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *typingAttributes;
- (void)scrollRangeToVisible:(NSRange)range;
@end

UIKIT_EXTERN NSNotificationName const UITextViewTextDidBeginEditingNotification;
UIKIT_EXTERN NSNotificationName const UITextViewTextDidEndEditingNotification;
UIKIT_EXTERN NSNotificationName const UITextViewTextDidChangeNotification;

NS_ASSUME_NONNULL_END

#endif
