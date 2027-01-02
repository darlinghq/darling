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


#import <UIKit/UIKit.h>
#import "UIKitPrivate.h"

/* Custom keyboards are app extensions that macOS does not run for Catalyst
 * hosts; the classes exist so that code naming them loads and can be
 * instantiated.  The document proxy edits the first responder. */

@implementation UIInputView {
	UIInputViewStyle _inputViewStyle;
}

- (instancetype)initWithFrame:(CGRect)frame inputViewStyle:(UIInputViewStyle)inputViewStyle
{
	if ((self = [super initWithFrame:frame]))
		_inputViewStyle = inputViewStyle;
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	return [self initWithFrame:frame inputViewStyle:UIInputViewStyleDefault];
}

- (UIInputViewStyle)inputViewStyle { return _inputViewStyle; }

@end

@implementation UILexiconEntry
- (NSString *)documentText { return @""; }
- (NSString *)userInput { return @""; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

@implementation UILexicon
- (NSArray<UILexiconEntry *> *)entries { return @[]; }
- (id)copyWithZone:(NSZone *)zone { return self; }
@end

@implementation UIDictationPhrase
- (NSString *)text { return @""; }
- (NSArray<NSString *> *)alternativeInterpretations { return nil; }
@end

/* A keyboard extension's controller.  Darling loads no keyboard extensions,
 * so its document proxy is the current first responder. */
__attribute__((visibility("hidden")))
@interface _UITextDocumentProxy : NSObject <UITextDocumentProxy>
@end

@implementation _UITextDocumentProxy {
	NSUUID *_identifier;
}

- (id<UITextInput>)_input
{
	UIResponder *responder = _UIKitCurrentFirstResponder();
	return [responder conformsToProtocol:@protocol(UITextInput)] ? (id<UITextInput>)responder : nil;
}

- (BOOL)hasText { return [[self _input] hasText]; }
- (void)insertText:(NSString *)text { [[self _input] insertText:text]; }
- (void)deleteBackward { [[self _input] deleteBackward]; }
- (void)setMarkedText:(NSString *)text selectedRange:(NSRange)range { [[self _input] setMarkedText:text selectedRange:range]; }
- (void)unmarkText { [[self _input] unmarkText]; }

- (NSString *)_from:(UITextPosition *)from to:(UITextPosition *)to
{
	id<UITextInput> input = [self _input];
	UITextRange *range = from && to ? [input textRangeFromPosition:from toPosition:to] : nil;
	return range != nil ? [input textInRange:range] : nil;
}

- (NSString *)documentContextBeforeInput
{
	id<UITextInput> input = [self _input];
	return [self _from:[input beginningOfDocument] to:[[input selectedTextRange] start]];
}

- (NSString *)documentContextAfterInput
{
	id<UITextInput> input = [self _input];
	return [self _from:[[input selectedTextRange] end] to:[input endOfDocument]];
}

- (NSString *)selectedText
{
	id<UITextInput> input = [self _input];
	UITextRange *range = [input selectedTextRange];
	return range != nil && ![range isEmpty] ? [input textInRange:range] : nil;
}

- (UITextInputMode *)documentInputMode { return [UITextInputMode currentInputMode]; }

- (NSUUID *)documentIdentifier
{
	if (_identifier == nil)
		_identifier = [NSUUID UUID];
	return _identifier;
}

- (void)adjustTextPositionByCharacterOffset:(NSInteger)offset
{
	id<UITextInput> input = [self _input];
	UITextPosition *position = [[input selectedTextRange] end];
	UITextPosition *moved = position != nil ? [input positionFromPosition:position offset:offset] : nil;
	if (moved != nil)
		[input setSelectedTextRange:[input textRangeFromPosition:moved toPosition:moved]];
}

- (UITextAutocapitalizationType)autocapitalizationType { return UITextAutocapitalizationTypeSentences; }

@end

@implementation UIInputViewController {
	UIInputView *_inputView;
	_UITextDocumentProxy *_proxy;
}

- (UIInputView *)inputView { return _inputView; }
- (void)setInputView:(UIInputView *)view { _inputView = view; }
- (void)loadView
{
	if (_inputView == nil)
		_inputView = [[UIInputView alloc] initWithFrame:CGRectMake(0, 0, 320, 200) inputViewStyle:UIInputViewStyleKeyboard];
	[self setView:_inputView];
}
- (id<UITextDocumentProxy>)textDocumentProxy
{
	if (_proxy == nil)
		_proxy = [[_UITextDocumentProxy alloc] init];
	return _proxy;
}
- (BOOL)hasFullAccess { return NO; }
- (BOOL)needsInputModeSwitchKey { return NO; }
- (void)dismissKeyboard { [_UIKitCurrentFirstResponder() resignFirstResponder]; }
- (void)advanceToNextInputMode {}
- (void)handleInputModeListFromView:(UIView *)view withEvent:(UIEvent *)event {}
- (void)requestSupplementaryLexiconWithCompletion:(void (^)(UILexicon *))completionHandler
{
	completionHandler([[UILexicon alloc] init]);
}
- (void)selectionWillChange:(id<UITextInput>)textInput {}
- (void)selectionDidChange:(id<UITextInput>)textInput {}
- (void)textWillChange:(id<UITextInput>)textInput {}
- (void)textDidChange:(id<UITextInput>)textInput {}

@end
