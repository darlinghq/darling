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

#import <UIKit/UIScrollView.h>
#import <UIKit/UITextInputSupport.h>
#import <UIKit/UIFindInteraction.h>
#import <UIKit/UITextItem.h>
#import <UIKit/UITextExtras.h>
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
#import <AppKit/NSTextRange.h>
#import <UIKit/UIAction.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_OPTIONS(NSUInteger, UIDataDetectorTypes) {
	UIDataDetectorTypePhoneNumber = 1 << 0,
	UIDataDetectorTypeLink = 1 << 1,
	UIDataDetectorTypeAddress = 1 << 2,
	UIDataDetectorTypeCalendarEvent = 1 << 3,
	UIDataDetectorTypeShipmentTrackingNumber = 1 << 4,
	UIDataDetectorTypeFlightNumber = 1 << 5,
	UIDataDetectorTypeLookupSuggestion = 1 << 6,
	UIDataDetectorTypeMoney = 1 << 7,
	UIDataDetectorTypePhysicalValue = 1 << 8,
	UIDataDetectorTypeNone = 0,
	UIDataDetectorTypeAll = NSUIntegerMax,
};

typedef NS_ENUM(NSInteger, UITextViewBorderStyle) {
	UITextViewBorderStyleNone,
	UITextViewBorderStyleRoundedRect,
};

@class UITextView, NSTextLayoutManager;

@protocol UITextViewDelegate <NSObject, UIScrollViewDelegate>
@optional
- (BOOL)textViewShouldBeginEditing:(UITextView *)textView;
- (BOOL)textViewShouldEndEditing:(UITextView *)textView;
- (void)textViewDidBeginEditing:(UITextView *)textView;
- (void)textViewDidEndEditing:(UITextView *)textView;
- (BOOL)textView:(UITextView *)textView shouldChangeTextInRange:(NSRange)range replacementText:(NSString *)text;
- (void)textViewDidChange:(UITextView *)textView;
- (void)textViewDidChangeSelection:(UITextView *)textView;
- (nullable UIAction *)textView:(UITextView *)textView primaryActionForTextItem:(UITextItem *)textItem
	defaultAction:(UIAction *)defaultAction;
- (nullable UITextItemMenuConfiguration *)textView:(UITextView *)textView
	menuConfigurationForTextItem:(UITextItem *)textItem defaultMenu:(UIMenu *)defaultMenu;
- (BOOL)textView:(UITextView *)textView shouldInteractWithURL:(NSURL *)URL inRange:(NSRange)characterRange
	interaction:(UITextItemInteraction)interaction;
- (BOOL)textView:(UITextView *)textView shouldInteractWithTextAttachment:(NSTextAttachment *)textAttachment
	inRange:(NSRange)characterRange interaction:(UITextItemInteraction)interaction;
@end

@interface UITextView : UIScrollView <UITextInput, UITextSearching>
- (instancetype)initWithFrame:(CGRect)frame textContainer:(nullable NSTextContainer *)textContainer;
+ (instancetype)textViewUsingTextLayoutManager:(BOOL)usingTextLayoutManager;
@property (null_resettable, nonatomic, copy) NSString *text;
@property (null_resettable, nonatomic, copy) NSAttributedString *attributedText;
@property (nullable, nonatomic, strong) UIFont *font;
@property (nullable, nonatomic, strong) UIColor *textColor;
@property (nonatomic) NSTextAlignment textAlignment;
@property (nonatomic) NSRange selectedRange;
@property (nonatomic, copy) NSArray<NSValue *> *selectedRanges;
@property (nonatomic, getter=isEditable) BOOL editable;
@property (nonatomic, getter=isSelectable) BOOL selectable;
@property (nullable, nonatomic, weak) id<UITextViewDelegate> delegate;
@property (nonatomic, readonly) NSTextContainer *textContainer;
@property (nonatomic) UIEdgeInsets textContainerInset;
@property (nonatomic, readonly) NSLayoutManager *layoutManager;
@property (nonatomic, readonly, strong) NSTextStorage *textStorage;
/* nil: the text view lays out with the NSLayoutManager text system. */
@property (nullable, nonatomic, readonly) NSTextLayoutManager *textLayoutManager;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *typingAttributes;
@property (nonatomic) BOOL allowsEditingTextAttributes;
@property (nonatomic) UIDataDetectorTypes dataDetectorTypes;
@property (null_resettable, nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *linkTextAttributes;
@property (nonatomic, copy) NSDictionary<NSAttributedStringKey, id> *textHighlightAttributes;
@property (nonatomic) BOOL clearsOnInsertion;
@property (nonatomic) BOOL usesStandardTextScaling;
@property (nonatomic) UITextViewBorderStyle borderStyle;
@property (nullable, readwrite, strong) UIView *inputView;
@property (nullable, readwrite, strong) UIView *inputAccessoryView;
@property (nonatomic, getter=isFindInteractionEnabled) BOOL findInteractionEnabled;
@property (nullable, nonatomic, readonly) UIFindInteraction *findInteraction;
@property (nonatomic) UIWritingToolsBehavior writingToolsBehavior;
@property (nonatomic) UIWritingToolsResultOptions allowedWritingToolsResultOptions;
@property (nonatomic, readonly, getter=isWritingToolsActive) BOOL writingToolsActive;
@property (nullable, nonatomic, readonly) UIWritingToolsCoordinator *writingToolsCoordinator;
@property (nullable, nonatomic, strong) id interactionState;
- (void)scrollRangeToVisible:(NSRange)range;
- (void)drawTextHighlightBackgroundForTextRange:(NSTextRange *)textRange origin:(CGPoint)origin;
@end

UIKIT_EXTERN NSNotificationName const UITextViewTextDidBeginEditingNotification;
UIKIT_EXTERN NSNotificationName const UITextViewTextDidEndEditingNotification;
UIKIT_EXTERN NSNotificationName const UITextViewTextDidChangeNotification;

NS_ASSUME_NONNULL_END

#endif
