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
#import "UITextEditor.h"
#import <UIKit/UITextView.h>
#import "UIKitNibCoding.h"

NSNotificationName const UITextViewTextDidBeginEditingNotification = @"UITextViewTextDidBeginEditingNotification";
NSNotificationName const UITextViewTextDidEndEditingNotification = @"UITextViewTextDidEndEditingNotification";
NSNotificationName const UITextViewTextDidChangeNotification = @"UITextViewTextDidChangeNotification";

@interface UITextView () <_UITextEditorHost>
@end

@implementation UITextView {
	_UITextEditor *_editor;
	__weak id<UITextInputDelegate> _inputDelegate;
	NSDictionary *_markedTextStyle;
	UITextAutocapitalizationType _autocapitalizationType;
	UITextAutocorrectionType _autocorrectionType;
	UITextSpellCheckingType _spellCheckingType;
	UITextSmartQuotesType _smartQuotesType;
	UITextSmartDashesType _smartDashesType;
	UITextSmartInsertDeleteType _smartInsertDeleteType;
	UIKeyboardType _keyboardType;
	UIKeyboardAppearance _keyboardAppearance;
	UIReturnKeyType _returnKeyType;
	BOOL _enablesReturnKeyAutomatically;
	BOOL _secureTextEntry;
	UITextContentType _textContentType;
	UIFont *_font;
	UIColor *_textColor;
	NSTextAlignment _textAlignment;
	BOOL _editing;
}

- (void)_textViewInit
{
	_editor = [[_UITextEditor alloc] initWithHost:self];
	_textAlignment = NSTextAlignmentNatural;
	_autocapitalizationType = UITextAutocapitalizationTypeSentences;
	_textContainerInset = UIEdgeInsetsMake(8, 0, 8, 0);
	_editable = YES;
	_selectable = YES;
	[self setOpaque:NO];
	[self setClipsToBounds:YES];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame textContainer:(NSTextContainer *)textContainer
{
	/* A caller-built text system is not adopted yet. */
	return [self initWithFrame:frame];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _textViewInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _textViewInit];
	if (self != nil)
		UINibDecodeTextView(self, coder);
	return self;
}

- (void)_changed
{
	[_editor invalidateLayout];
	[self invalidateIntrinsicContentSize];
	[self setNeedsDisplay];
}

- (NSTextContainer *)textContainer { return [_editor textContainer]; }
- (NSLayoutManager *)layoutManager { return [_editor layoutManager]; }
- (NSTextStorage *)textStorage { return [_editor textStorage]; }
- (NSString *)text { return [[_editor string] copy]; }

- (void)setText:(NSString *)text
{
	[_editor setAttributedText:[[NSAttributedString alloc] initWithString:text ?: @""]];
	[self _changed];
}

- (NSAttributedString *)attributedText { return [_editor attributedText]; }

- (void)setAttributedText:(NSAttributedString *)text
{
	[_editor setAttributedText:text];
	[self _changed];
}

- (UIFont *)font { return _font; }
- (void)setFont:(UIFont *)font { _font = font; [self _changed]; }
- (UIColor *)textColor { return _textColor; }
- (void)setTextColor:(UIColor *)color { _textColor = color; [self _changed]; }
- (NSTextAlignment)textAlignment { return _textAlignment; }
- (void)setTextAlignment:(NSTextAlignment)alignment { _textAlignment = alignment; [self _changed]; }
- (NSRange)selectedRange { return [_editor selectedRange]; }
- (void)setSelectedRange:(NSRange)range { [_editor setSelectedRange:range]; }
- (void)setTextContainerInset:(UIEdgeInsets)inset { _textContainerInset = inset; [self _changed]; }
- (NSDictionary *)typingAttributes { return _typingAttributes ?: [self _defaultTextAttributes]; }
- (void)scrollRangeToVisible:(NSRange)range {}

- (void)layoutSubviews
{
	[super layoutSubviews];
	[self _changed];
}

- (CGSize)sizeThatFits:(CGSize)size
{
	CGSize used = [_editor usedSize];
	return CGSizeMake(size.width, used.height + _textContainerInset.top + _textContainerInset.bottom);
}

- (NSDictionary *)_defaultTextAttributes
{
	NSMutableParagraphStyle *style = [[NSMutableParagraphStyle alloc] init];
	[style setAlignment:_textAlignment];
	return @{ NSFontAttributeName : _font ?: [UIFont systemFontOfSize:12],
		  NSForegroundColorAttributeName : _textColor ?: [UIColor blackColor],
		  NSParagraphStyleAttributeName : style };
}

- (BOOL)_isSecureText { return _secureTextEntry; }

- (CGFloat)_layoutWidth
{
	return [self bounds].size.width - _textContainerInset.left - _textContainerInset.right;
}

- (CGPoint)_textOrigin
{
	CGPoint origin = CGPointMake(_textContainerInset.left, _textContainerInset.top);
	/* Without scrolling views, keep the caret's line in sight. */
	if (_editing) {
		CGRect caret = [_editor caretRectForIndex:NSMaxRange([_editor selectedRange])];
		CGFloat overflow = CGRectGetMaxY(caret) + origin.y - [self bounds].size.height;
		if (overflow > 0)
			origin.y -= overflow;
	}
	return origin;
}

- (BOOL)_shouldChangeTextInRange:(NSRange)range replacement:(NSString *)text
{
	if (!_editable)
		return NO;
	if ([_delegate respondsToSelector:@selector(textView:shouldChangeTextInRange:replacementText:)])
		return [_delegate textView:self shouldChangeTextInRange:range replacementText:text];
	return YES;
}

- (void)_textDidChangeByUser
{
	[_inputDelegate textDidChange:self];
	[self invalidateIntrinsicContentSize];
	[self setNeedsDisplay];
	if ([_delegate respondsToSelector:@selector(textViewDidChange:)])
		[_delegate textViewDidChange:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidChangeNotification object:self];
}

- (void)_selectionDidChange
{
	[self setNeedsDisplay];
	[_inputDelegate selectionDidChange:self];
	if ([_delegate respondsToSelector:@selector(textViewDidChangeSelection:)])
		[_delegate textViewDidChangeSelection:self];
}

- (void)_insertNewline { [_editor insertText:@"\n"]; }

- (BOOL)canBecomeFirstResponder
{
	if (!_editable && !_selectable)
		return NO;
	if (_editable && [_delegate respondsToSelector:@selector(textViewShouldBeginEditing:)])
		return [_delegate textViewShouldBeginEditing:self];
	return YES;
}

- (BOOL)canResignFirstResponder
{
	if (_editing && [_delegate respondsToSelector:@selector(textViewShouldEndEditing:)])
		return [_delegate textViewShouldEndEditing:self];
	return YES;
}

- (BOOL)becomeFirstResponder
{
	if ([self isFirstResponder])
		return YES;
	if (![super becomeFirstResponder])
		return NO;
	if (!_editable)
		return YES;
	_editing = YES;
	[self setNeedsDisplay];
	if ([_delegate respondsToSelector:@selector(textViewDidBeginEditing:)])
		[_delegate textViewDidBeginEditing:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidBeginEditingNotification object:self];
	return YES;
}

- (BOOL)resignFirstResponder
{
	BOOL wasFirst = [self isFirstResponder];
	if (wasFirst && ![self canResignFirstResponder])
		return NO;
	if (![super resignFirstResponder])
		return NO;
	if (!wasFirst || !_editing)
		return YES;
	_editing = NO;
	[_editor unmarkText];
	[self setNeedsDisplay];
	if ([_delegate respondsToSelector:@selector(textViewDidEndEditing:)])
		[_delegate textViewDidEndEditing:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidEndEditingNotification object:self];
	return YES;
}

- (NSUInteger)_indexForTouch:(UITouch *)touch
{
	CGPoint point = [touch locationInView:self];
	CGPoint origin = [self _textOrigin];
	return [_editor indexForPoint:CGPointMake(point.x - origin.x, point.y - origin.y)];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if ([self becomeFirstResponder])
		[_editor setSelectedRange:NSMakeRange([self _indexForTouch:[touches anyObject]], 0)];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if (![self isFirstResponder])
		return;
	NSRange selected = [_editor selectedRange];
	NSUInteger index = [self _indexForTouch:[touches anyObject]];
	NSUInteger anchor = index < selected.location ? NSMaxRange(selected) : selected.location;
	[_editor setSelectedRange:NSMakeRange(MIN(anchor, index), MAX(anchor, index) - MIN(anchor, index))];
}

- (void)drawRect:(CGRect)rect
{
	[_editor drawWithCaret:_editing];
}

#include "UITextInputMethods.inc"

@end
