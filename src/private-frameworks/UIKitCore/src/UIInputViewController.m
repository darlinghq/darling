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

/* Custom keyboards are app extensions that macOS does not run for Catalyst
 * hosts; the classes exist so that code naming them loads and can be
 * instantiated.  There is no host document, hence no document proxy. */

@implementation UIInputView {
	UIInputViewStyle _inputViewStyle;
}

- (instancetype)initWithFrame:(CGRect)frame inputViewStyle:(UIInputViewStyle)inputViewStyle
{
	if ((self = [super initWithFrame:frame]))
		_inputViewStyle = inputViewStyle;
	return self;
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

@implementation UIInputViewController {
	UIInputView *_inputView;
}

- (UIInputView *)inputView { return _inputView; }

- (void)setInputView:(UIInputView *)inputView
{
	_inputView = inputView;
	self.view = inputView;
}

- (id<UITextDocumentProxy>)textDocumentProxy { return (id<UITextDocumentProxy> _Nonnull)nil; }
- (BOOL)hasFullAccess { return NO; }
- (BOOL)needsInputModeSwitchKey { return NO; }
- (void)dismissKeyboard {}
- (void)advanceToNextInputMode {}
- (void)handleInputModeListFromView:(UIView *)view withEvent:(UIEvent *)event {}

- (void)requestSupplementaryLexiconWithCompletion:(void (^)(UILexicon *))completionHandler
{
	dispatch_async(dispatch_get_main_queue(), ^{
		completionHandler([[UILexicon alloc] init]);
	});
}

@end
