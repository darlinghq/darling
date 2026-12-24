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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSInteger, UIInputViewStyle) {
	UIInputViewStyleDefault = 0,
	UIInputViewStyleKeyboard = 1,
};

#import <UIKit/UIView.h>
#import <UIKit/UIViewController.h>

#import <UIKit/UITextInput.h>

NS_ASSUME_NONNULL_BEGIN

@class UIEvent, UILexicon, UITextInputMode;
@protocol UIKeyInput, UITextDocumentProxy;

@protocol UIInputViewAudioFeedback <NSObject>
@optional
@property (nonatomic, readonly) BOOL enableInputClicksWhenVisible;
@end

@interface UIInputView : UIView
- (instancetype)initWithFrame:(CGRect)frame inputViewStyle:(UIInputViewStyle)inputViewStyle;
@property (nonatomic, readonly) UIInputViewStyle inputViewStyle;
@property (nonatomic) BOOL allowsSelfSizing;
@end

@interface UILexiconEntry : NSObject <NSCopying>
@property (nonatomic, readonly) NSString *documentText;
@property (nonatomic, readonly) NSString *userInput;
@end

@interface UILexicon : NSObject <NSCopying>
@property (nonatomic, readonly) NSArray<UILexiconEntry *> *entries;
@end

@interface UIDictationPhrase : NSObject
@property (nonatomic, readonly) NSString *text;
@property (nullable, nonatomic, readonly) NSArray<NSString *> *alternativeInterpretations;
@end

@interface UIInputViewController : UIViewController <UITextInputDelegate>
@property (nullable, nonatomic, strong) UIInputView *inputView;
@property (nonatomic, readonly) id<UITextDocumentProxy> textDocumentProxy;
@property (nullable, nonatomic, copy) NSString *primaryLanguage;
@property (nonatomic) BOOL hasDictationKey;
@property (nonatomic, readonly) BOOL hasFullAccess;
@property (nonatomic, readonly) BOOL needsInputModeSwitchKey;
- (void)dismissKeyboard;
- (void)advanceToNextInputMode;
- (void)handleInputModeListFromView:(UIView *)view withEvent:(UIEvent *)event;
- (void)requestSupplementaryLexiconWithCompletion:(void (^)(UILexicon *lexicon))completionHandler;
@end

@protocol UITextDocumentProxy <UIKeyInput>
@property (nullable, nonatomic, readonly) NSString *documentContextBeforeInput;
@property (nullable, nonatomic, readonly) NSString *documentContextAfterInput;
@property (nullable, nonatomic, readonly) NSString *selectedText;
@property (nullable, nonatomic, readonly) UITextInputMode *documentInputMode;
@property (nonatomic, readonly, copy) NSUUID *documentIdentifier;
- (void)adjustTextPositionByCharacterOffset:(NSInteger)offset;
- (void)setMarkedText:(NSString *)markedText selectedRange:(NSRange)selectedRange;
- (void)unmarkText;
@end

NS_ASSUME_NONNULL_END
