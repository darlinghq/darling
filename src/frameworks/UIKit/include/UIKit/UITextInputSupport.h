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

#ifndef UIKIT_UITEXTINPUTSUPPORT_H
#define UIKIT_UITEXTINPUTSUPPORT_H

#import <UIKit/UITextInput.h>
#import <UIKit/UIView.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UITextGranularity) {
	UITextGranularityCharacter,
	UITextGranularityWord,
	UITextGranularitySentence,
	UITextGranularityParagraph,
	UITextGranularityLine,
	UITextGranularityDocument,
};

typedef NS_ENUM(NSInteger, UITextAlternativeStyle) {
	UITextAlternativeStyleNone,
	UITextAlternativeStyleLowConfidence,
};

typedef NSWritingDirection UITextWritingDirection;
static const UITextWritingDirection UITextWritingDirectionNatural = NSWritingDirectionNatural;
static const UITextWritingDirection UITextWritingDirectionLeftToRight = NSWritingDirectionLeftToRight;
static const UITextWritingDirection UITextWritingDirectionRightToLeft = NSWritingDirectionRightToLeft;

@protocol UITextInputTokenizer <NSObject>
- (nullable UITextRange *)rangeEnclosingPosition:(UITextPosition *)position
	withGranularity:(UITextGranularity)granularity inDirection:(UITextDirection)direction;
- (BOOL)isPosition:(UITextPosition *)position atBoundary:(UITextGranularity)granularity
	inDirection:(UITextDirection)direction;
- (nullable UITextPosition *)positionFromPosition:(UITextPosition *)position
	toBoundary:(UITextGranularity)granularity inDirection:(UITextDirection)direction;
- (BOOL)isPosition:(UITextPosition *)position withinTextUnit:(UITextGranularity)granularity
	inDirection:(UITextDirection)direction;
@end

@interface UITextInputStringTokenizer : NSObject <UITextInputTokenizer>
- (instancetype)initWithTextInput:(UIResponder<UITextInput> *)textInput;
@end

@interface UITextPlaceholder : NSObject
@property (nonatomic, readonly) NSArray<UITextSelectionRect *> *rects;
@end


@class UIBarButtonItemGroup, UIBarButtonItem;

@interface UITextInputAssistantItem : NSObject
@property (nonatomic) BOOL allowsHidingShortcuts;
@property (nonatomic, copy) NSArray<UIBarButtonItemGroup *> *leadingBarButtonGroups;
@property (nonatomic, copy) NSArray<UIBarButtonItemGroup *> *trailingBarButtonGroups;
@property (nullable, nonatomic, strong) UIBarButtonItem *keyboardActionButtonItem;
@end

@interface UITextInputMode : NSObject <NSSecureCoding>
@property (nullable, nonatomic, readonly, strong) NSString *primaryLanguage;
+ (nullable UITextInputMode *)currentInputMode;
@property (class, nonatomic, readonly) NSArray<UITextInputMode *> *activeInputModes;
@end

UIKIT_EXTERN NSNotificationName const UITextInputCurrentInputModeDidChangeNotification;
UIKIT_EXTERN NSString *const UITextInputTextBackgroundColorKey;
UIKIT_EXTERN NSString *const UITextInputTextColorKey;
UIKIT_EXTERN NSString *const UITextInputTextFontKey;

@interface UITextInputPasswordRules : NSObject <NSCopying, NSSecureCoding>
@property (nonatomic, readonly) NSString *passwordRulesDescriptor;
+ (instancetype)passwordRulesWithDescriptor:(NSString *)passwordRulesDescriptor;
@end

@interface UITextInputContext : NSObject
+ (instancetype)current;
@property (nonatomic, getter=isPencilInputExpected) BOOL pencilInputExpected;
@property (nonatomic, getter=isDictationInputExpected) BOOL dictationInputExpected;
@property (nonatomic, getter=isHardwareKeyboardInputExpected) BOOL hardwareKeyboardInputExpected;
@end

@protocol UIResponderStandardEditActions <NSObject>
@optional
- (void)cut:(nullable id)sender;
- (void)copy:(nullable id)sender;
- (void)paste:(nullable id)sender;
- (void)delete:(nullable id)sender;
- (void)select:(nullable id)sender;
- (void)selectAll:(nullable id)sender;
- (void)toggleBoldface:(nullable id)sender;
- (void)toggleItalics:(nullable id)sender;
- (void)toggleUnderline:(nullable id)sender;
- (void)makeTextWritingDirectionLeftToRight:(nullable id)sender;
- (void)makeTextWritingDirectionRightToLeft:(nullable id)sender;
- (void)increaseSize:(nullable id)sender;
- (void)decreaseSize:(nullable id)sender;
- (void)find:(nullable id)sender;
- (void)findAndReplace:(nullable id)sender;
- (void)findNext:(nullable id)sender;
- (void)findPrevious:(nullable id)sender;
- (void)useSelectionForFind:(nullable id)sender;
- (void)duplicate:(nullable id)sender;
- (void)move:(nullable id)sender;
- (void)rename:(nullable id)sender;
- (void)export:(nullable id)sender;
- (void)print:(nullable id)sender;
- (void)pasteAndMatchStyle:(nullable id)sender;
- (void)pasteAndGo:(nullable id)sender;
- (void)pasteAndSearch:(nullable id)sender;
- (void)newFromPasteboard:(nullable id)sender;
- (void)alignLeft:(nullable id)sender;
- (void)alignCenter:(nullable id)sender;
- (void)alignJustified:(nullable id)sender;
- (void)alignRight:(nullable id)sender;
- (void)toggleSidebar:(nullable id)sender;
@end

@class UIInputViewController;

@interface UIResponder (UITextInputContext)
@property (nullable, nonatomic, readonly) __kindof UIView *inputView;
@property (nullable, nonatomic, readonly) __kindof UIView *inputAccessoryView;
@property (nonatomic, readonly) UITextInputAssistantItem *inputAssistantItem;
@property (nullable, nonatomic, readonly) UIInputViewController *inputViewController;
@property (nullable, nonatomic, readonly) UIInputViewController *inputAccessoryViewController;
@property (nullable, nonatomic, readonly) UITextInputMode *textInputMode;
@property (nullable, nonatomic, readonly) NSString *textInputContextIdentifier;
@property (nonatomic, readonly) UIEditingInteractionConfiguration editingInteractionConfiguration;
- (void)reloadInputViews;
+ (void)clearTextInputContextIdentifier:(NSString *)identifier;
- (void)captureTextFromCamera:(nullable id)sender;
@end

@interface UIView (UIViewEndEditing)
- (BOOL)endEditing:(BOOL)force;
@end

NS_ASSUME_NONNULL_END

#endif
