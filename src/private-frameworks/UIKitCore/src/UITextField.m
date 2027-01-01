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
#import "UIKitPrivate.h"
#import "UIInputPrivate.h"
#import "UITextEditor.h"
#import <UIKit/UITextField.h>
#import "UIKitNibCoding.h"
#import <UIKit/UITextSelectionDisplayInteraction.h>
#import "UITextSupport.h"

NSNotificationName const UITextFieldTextDidBeginEditingNotification = @"UITextFieldTextDidBeginEditingNotification";
NSNotificationName const UITextFieldTextDidEndEditingNotification = @"UITextFieldTextDidEndEditingNotification";
NSNotificationName const UITextFieldTextDidChangeNotification = @"UITextFieldTextDidChangeNotification";
NSString *const UITextFieldDidEndEditingReasonKey = @"UITextFieldEndEditingReasonKey";

@interface UITextField () <_UITextEditorHost>
@end

/* The text and the placeholder are in a view of their own, as on macOS: a view that a program inserts below the others, as a
 * background, must not cover them. */
@interface _UITextFieldCanvas : UIView {
@public
	__weak UITextField *_field;
}
@end

@interface UITextField ()
- (void)_drawContentInRect:(CGRect)bounds;
@end

@implementation _UITextFieldCanvas
- (void)drawRect:(CGRect)dirty { [_field _drawContentInRect:[self bounds]]; }
@end

@implementation UITextField {
	_UITextEditor *_editor;
	__weak id<UITextInputDelegate> _inputDelegate;
	id<UITextInputTokenizer> _tokenizer;
	UIStandardTextCursorView *_cursor;
	UITextInputTraits *_inputTraits;
	NSDictionary *_typingAttributes;
	NSDictionary *_defaultAttributes;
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
	UITextInlinePredictionType _inlinePredictionType;
	UITextMathExpressionCompletionType _mathExpressionCompletionType;
	UITextInputPasswordRules *_passwordRules;
	UIWritingToolsBehavior _writingToolsBehavior;
	UIWritingToolsResultOptions _allowedWritingToolsResultOptions;
	BOOL _allowsNumberPadPopover;
	id _conversationContext;
	__weak id<UITextDragDelegate> _textDragDelegate;
	__weak id<UITextDropDelegate> _textDropDelegate;
	__weak id<UITextPasteDelegate> _pasteDelegate;
	UITextDragOptions _textDragOptions;
	UIFont *_font;
	UIColor *_textColor;
	NSTextAlignment _textAlignment;
	UITextBorderStyle _borderStyle;
	NSAttributedString *_attributedPlaceholder;
	NSString *_placeholder;
	BOOL _editing;
	CGFloat _scroll;
	BOOL _dragSelects;
	_UITextFieldCanvas *_canvas;
}

- (void)_fieldInit
{
	_editor = [[_UITextEditor alloc] initWithHost:self];
	_textAlignment = NSTextAlignmentNatural;
	_autocapitalizationType = UITextAutocapitalizationTypeSentences;
	_allowsNumberPadPopover = YES;
	_minimumFontSize = 0;
	[self setOpaque:NO];
	[self setContentMode:UIViewContentModeRedraw];
	_canvas = [[_UITextFieldCanvas alloc] initWithFrame:[self bounds]];
	_canvas->_field = self;
	[_canvas setOpaque:NO];
	[_canvas setBackgroundColor:nil];
	[_canvas setUserInteractionEnabled:NO];
	[_canvas setContentMode:UIViewContentModeRedraw];
	[_canvas setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[self addSubview:_canvas];
}

- (void)setNeedsDisplay
{
	[super setNeedsDisplay];
	[_canvas setNeedsDisplay];
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _fieldInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _fieldInit];
	if (self != nil)
		UINibDecodeTextField(self, coder);
	return self;
}

- (void)_changed
{
	[_editor invalidateLayout];
	[self invalidateIntrinsicContentSize];
	[self setNeedsDisplay];
	[self _updateCursor];
}

#pragma mark - Content

/* Font and colour set here; other attributes apply to all of the text. */
- (NSDictionary *)defaultTextAttributes { return [self _defaultTextAttributes]; }

- (void)setDefaultTextAttributes:(NSDictionary *)attributes
{
	_defaultAttributes = [attributes copy];
	_font = attributes[NSFontAttributeName] ?: _font;
	_textColor = attributes[NSForegroundColorAttributeName] ?: _textColor;
	_typingAttributes = nil;
	[_editor setAttributedText:[[NSAttributedString alloc] initWithString:[_editor string]
								   attributes:attributes]];
	[self _changed];
}

- (NSDictionary *)typingAttributes
{
	return _editing ? (_typingAttributes ?: [_editor attributesAtIndex:[_editor selectedRange].location]) : nil;
}

- (void)setTypingAttributes:(NSDictionary *)attributes { _typingAttributes = [attributes copy]; }
- (NSDictionary *)_typingAttributesOverride { return _typingAttributes; }
- (void)setBackground:(UIImage *)image { _background = image; [self setNeedsDisplay]; }
- (void)setDisabledBackground:(UIImage *)image { _disabledBackground = image; [self setNeedsDisplay]; }

- (id)interactionState { return @{ @"selection" : [NSValue valueWithRange:[_editor selectedRange]] }; }

- (void)setInteractionState:(id)state
{
	if ([state isKindOfClass:[NSDictionary class]])
		[_editor setSelectedRange:[state[@"selection"] rangeValue]];
}

- (BOOL)_showsCursor { return _editing; }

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

- (UIFont *)font { return _font ?: [UIFont systemFontOfSize:[UIFont labelFontSize]]; }
- (void)setFont:(UIFont *)font { _font = font; [self _changed]; }
- (UIColor *)textColor { return _textColor ?: [UIColor blackColor]; }
- (void)setTextColor:(UIColor *)color { _textColor = color; [self _changed]; }
- (NSTextAlignment)textAlignment { return _textAlignment; }
- (void)setTextAlignment:(NSTextAlignment)alignment { _textAlignment = alignment; [self setNeedsDisplay]; }
- (UITextBorderStyle)borderStyle { return _borderStyle; }
- (void)setBorderStyle:(UITextBorderStyle)style { _borderStyle = style; [self _changed]; }
- (NSString *)placeholder { return _placeholder ?: [_attributedPlaceholder string]; }
- (void)setPlaceholder:(NSString *)value { _placeholder = [value copy]; _attributedPlaceholder = nil; [self _changed]; }
- (NSAttributedString *)attributedPlaceholder { return _attributedPlaceholder; }

- (void)setAttributedPlaceholder:(NSAttributedString *)value
{
	_attributedPlaceholder = [value copy];
	_placeholder = nil;
	[self _changed];
}

- (void)setLeftView:(UIView *)view
{
	[_leftView removeFromSuperview];
	_leftView = view;
	if (view != nil)
		[self addSubview:view];
	[self setNeedsLayout];
}

- (void)setRightView:(UIView *)view
{
	[_rightView removeFromSuperview];
	_rightView = view;
	if (view != nil)
		[self addSubview:view];
	[self setNeedsLayout];
}

#pragma mark - Geometry

- (BOOL)_shows:(UITextFieldViewMode)mode
{
	return mode == UITextFieldViewModeAlways || (mode == UITextFieldViewModeWhileEditing && _editing)
	       || (mode == UITextFieldViewModeUnlessEditing && !_editing);
}

- (BOOL)_showsClearButton
{
	return [self _shows:_clearButtonMode] && [self hasText];
}

- (CGRect)borderRectForBounds:(CGRect)bounds { return bounds; }

- (CGRect)clearButtonRectForBounds:(CGRect)bounds
{
	return CGRectMake(CGRectGetMaxX(bounds) - 24, bounds.origin.y + ceil((bounds.size.height - 19) / 2), 19, 19);
}

- (CGRect)leftViewRectForBounds:(CGRect)bounds
{
	CGSize size = _leftView != nil ? [_leftView bounds].size : CGSizeZero;
	return CGRectMake(bounds.origin.x, bounds.origin.y + floor((bounds.size.height - size.height) / 2),
			  size.width, size.height);
}

- (CGRect)rightViewRectForBounds:(CGRect)bounds
{
	CGSize size = _rightView != nil ? [_rightView bounds].size : CGSizeZero;
	return CGRectMake(CGRectGetMaxX(bounds) - size.width,
			  bounds.origin.y + floor((bounds.size.height - size.height) / 2), size.width, size.height);
}

/* The insets of the four border styles were observed in a Mac Catalyst
 * process on macOS 27.3.  GUESS: on iOS the same; not measured. */
- (CGRect)textRectForBounds:(CGRect)bounds
{
	CGRect rect = bounds;
	switch (_borderStyle) {
	case UITextBorderStyleLine:
		rect = CGRectInset(bounds, 2, 2);
		break;
	case UITextBorderStyleBezel:
		rect = CGRectMake(bounds.origin.x + 7, bounds.origin.y + 4, bounds.size.width - 14, bounds.size.height - 5);
		break;
	case UITextBorderStyleRoundedRect:
		rect = CGRectMake(bounds.origin.x + 7, bounds.origin.y + 2, bounds.size.width - 14, bounds.size.height - 4);
		break;
	default:
		break;
	}
	if (_leftView != nil && [self _shows:_leftViewMode]) {
		CGFloat edge = CGRectGetMaxX([self leftViewRectForBounds:bounds]) + 4;
		rect.size.width -= MAX(0, edge - rect.origin.x);
		rect.origin.x = MAX(rect.origin.x, edge);
	}
	if (_rightView != nil && [self _shows:_rightViewMode])
		rect.size.width = MIN(rect.size.width, [self rightViewRectForBounds:bounds].origin.x - 4 - rect.origin.x);
	else if ([self _showsClearButton])
		rect.size.width = MIN(rect.size.width, [self clearButtonRectForBounds:bounds].origin.x - 4 - rect.origin.x);
	rect.size.width = MAX(0, rect.size.width);
	return rect;
}

- (CGRect)placeholderRectForBounds:(CGRect)bounds { return [self textRectForBounds:bounds]; }
- (CGRect)editingRectForBounds:(CGRect)bounds { return [self textRectForBounds:bounds]; }

- (CGSize)intrinsicContentSize
{
	static const CGFloat horizontal[] = { 0, 2, 7, 7 };
	static const CGFloat vertical[] = { 0, 8, 10, 12.5 };
	NSInteger style = MIN(MAX(_borderStyle, 0), 3);
	CGFloat width = [_editor usedSize].width;
	if (![self hasText] && [self placeholder] != nil)
		width = [[self placeholder] sizeWithAttributes:@{ NSFontAttributeName : [self font] }].width;
	return CGSizeMake(MAX(ceil(width), 5) + 2 * horizontal[style],
			  ceil([[self font] lineHeight]) + 0.5 + vertical[style]);
}

- (CGSize)sizeThatFits:(CGSize)size { return [self intrinsicContentSize]; }

- (void)layoutSubviews
{
	[super layoutSubviews];
	[_leftView setFrame:[self leftViewRectForBounds:[self bounds]]];
	[_leftView setHidden:![self _shows:_leftViewMode]];
	[_rightView setFrame:[self rightViewRectForBounds:[self bounds]]];
	[_rightView setHidden:![self _shows:_rightViewMode]];
	[self _updateCursor];
}

#pragma mark - Editor host

- (NSDictionary *)_defaultTextAttributes
{
	NSMutableDictionary *attributes = [_defaultAttributes mutableCopy] ?: [NSMutableDictionary dictionary];
	attributes[NSFontAttributeName] = [self font];
	attributes[NSForegroundColorAttributeName] = [self textColor];
	return attributes;
}

- (BOOL)_isSecureText { return _secureTextEntry; }
- (CGFloat)_layoutWidth { return 1.0e7; }

/* One line, vertically centred, scrolled so the caret stays visible. */
- (CGPoint)_textOrigin
{
	CGRect rect = _editing ? [self editingRectForBounds:[self bounds]] : [self textRectForBounds:[self bounds]];
	CGFloat padding = [[_editor textContainer] lineFragmentPadding];
	CGSize used = [_editor usedSize];
	CGFloat width = used.width - 2 * padding;
	CGFloat x = rect.origin.x - padding;
	if (width < rect.size.width) {
		_scroll = 0;
		if (_textAlignment == NSTextAlignmentCenter)
			x += floor((rect.size.width - width) / 2);
		else if (_textAlignment == NSTextAlignmentRight)
			x += rect.size.width - width;
	} else if (_editing) {
		CGFloat caret = [_editor caretRectForIndex:NSMaxRange([_editor selectedRange])].origin.x - padding;
		_scroll = MAX(MIN(_scroll, caret), caret - rect.size.width + 2);
		x -= _scroll;
	}
	return CGPointMake(x, rect.origin.y + floor((rect.size.height - used.height) / 2));
}

- (BOOL)_shouldChangeTextInRange:(NSRange)range replacement:(NSString *)text
{
	if ([_delegate respondsToSelector:@selector(textField:shouldChangeCharactersInRange:replacementString:)])
		return [_delegate textField:self shouldChangeCharactersInRange:range replacementString:text];
	return YES;
}

- (void)_textDidChangeByUser
{
	[_inputDelegate textDidChange:self];
	[self invalidateIntrinsicContentSize];
	[self setNeedsDisplay];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextFieldTextDidChangeNotification object:self];
	[self sendActionsForControlEvents:UIControlEventEditingChanged];
}

- (void)_selectionDidChange
{
	_typingAttributes = nil;
	[self setNeedsDisplay];
	[self _updateCursor];
	[_inputDelegate selectionDidChange:self];
	if ([_delegate respondsToSelector:@selector(textFieldDidChangeSelection:)])
		[_delegate textFieldDidChangeSelection:self];
}

- (void)_insertNewline
{
	if ([_delegate respondsToSelector:@selector(textFieldShouldReturn:)] && ![_delegate textFieldShouldReturn:self])
		return;
	BOOL exits = ([self allControlEvents] & UIControlEventEditingDidEndOnExit) != 0;
	[self sendActionsForControlEvents:UIControlEventEditingDidEndOnExit];
	[self sendActionsForControlEvents:UIControlEventPrimaryActionTriggered];
	if (exits)
		[self resignFirstResponder];
}

#pragma mark - First responder

- (BOOL)isEditing { return _editing; }

- (BOOL)canBecomeFirstResponder
{
	if (![self isEnabled])
		return NO;
	if ([_delegate respondsToSelector:@selector(textFieldShouldBeginEditing:)])
		return [_delegate textFieldShouldBeginEditing:self];
	return YES;
}

- (BOOL)canResignFirstResponder
{
	if (_editing && !_UIKitForcingEndEditing
	    && [_delegate respondsToSelector:@selector(textFieldShouldEndEditing:)])
		return [_delegate textFieldShouldEndEditing:self];
	return YES;
}

- (BOOL)becomeFirstResponder
{
	if ([self isFirstResponder])
		return YES;
	if (![super becomeFirstResponder])
		return NO;
	_editing = YES;
	if (_clearsOnBeginEditing || _secureTextEntry)
		[self setText:@""];
	/* QUIRK: focus from the program selects all of a field's text.  Not
	 * documented.  Evidence: black-box observation on macOS 26.7.3 (tier 2).
	 * GUESS: on iOS the same; public reports about it disagree.
	 * Test: tests/src/uikit_input_text.m */
	[_editor setSelectedRange:NSMakeRange(0, [[_editor string] length])];
	[self setNeedsDisplay];
	[self setNeedsLayout];
	if ([_delegate respondsToSelector:@selector(textFieldDidBeginEditing:)])
		[_delegate textFieldDidBeginEditing:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextFieldTextDidBeginEditingNotification object:self];
	[self sendActionsForControlEvents:UIControlEventEditingDidBegin];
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
	_scroll = 0;
	[_editor unmarkText];
	[_editor endUndoCoalescing];
	[self setNeedsDisplay];
	[self setNeedsLayout];
	if ([_delegate respondsToSelector:@selector(textFieldDidEndEditing:reason:)])
		[_delegate textFieldDidEndEditing:self reason:UITextFieldDidEndEditingReasonCommitted];
	else if ([_delegate respondsToSelector:@selector(textFieldDidEndEditing:)])
		[_delegate textFieldDidEndEditing:self];
	[[NSNotificationCenter defaultCenter]
		postNotificationName:UITextFieldTextDidEndEditingNotification object:self
			    userInfo:@{ UITextFieldDidEndEditingReasonKey : @(UITextFieldDidEndEditingReasonCommitted) }];
	[self sendActionsForControlEvents:UIControlEventEditingDidEnd];
	return YES;
}

#pragma mark - Touches

- (NSUInteger)_indexForTouch:(UITouch *)touch
{
	CGPoint point = [touch locationInView:self];
	CGPoint origin = [self _textOrigin];
	return [_editor indexForPoint:CGPointMake(point.x - origin.x, [_editor usedSize].height / 2)];
}

- (BOOL)beginTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	if ([self _showsClearButton]
	    && CGRectContainsPoint([self clearButtonRectForBounds:[self bounds]], [touch locationInView:self])) {
		if (![_delegate respondsToSelector:@selector(textFieldShouldClear:)] || [_delegate textFieldShouldClear:self]) {
			[_editor setAttributedText:[[NSAttributedString alloc] init]];
			[self _textDidChangeByUser];
		}
		return NO;
	}
	BOOL wasEditing = _editing;
	if (_editing || [self becomeFirstResponder]) {
		/* A field's paragraph is all of its text. */
		[_editor selectAtIndex:[self _indexForTouch:touch] clicks:[touch tapCount]
				extend:wasEditing && ([event modifierFlags] & UIKeyModifierShift) != 0];
	}
	_dragSelects = [touch tapCount] < 2 && ([event modifierFlags] & UIKeyModifierShift) == 0;
	return _editing;
}

- (BOOL)continueTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	if (!_dragSelects)
		return YES;
	NSRange selected = [_editor selectedRange];
	NSUInteger index = [self _indexForTouch:touch];
	NSUInteger anchor = index < selected.location ? NSMaxRange(selected) : selected.location;
	[_editor setSelectedRange:NSMakeRange(MIN(anchor, index), MAX(anchor, index) - MIN(anchor, index))];
	return YES;
}

#pragma mark - Drawing

- (void)drawTextInRect:(CGRect)rect
{
	[_editor drawWithCaret:_editing];
}

/* An attributed placeholder takes the field's font and the placeholder colour
 * where it has none of its own, as on macOS 26.7.3 (Mac Catalyst). */
- (void)drawPlaceholderInRect:(CGRect)rect
{
	NSString *string = [self placeholder];
	if (string == nil)
		return;
	NSDictionary *defaults = @{ NSFontAttributeName : [self font],
				    NSForegroundColorAttributeName : [UIColor placeholderTextColor] };
	NSMutableAttributedString *text = [[NSMutableAttributedString alloc] initWithString:string attributes:defaults];
	[_attributedPlaceholder enumerateAttributesInRange:NSMakeRange(0, [string length]) options:0
						usingBlock:^(NSDictionary *attributes, NSRange range, BOOL *stop) {
		[text addAttributes:attributes range:range];
	}];
	CGFloat height = [text size].height;
	[text drawInRect:CGRectMake(rect.origin.x, rect.origin.y + floor((rect.size.height - height) / 2),
				    rect.size.width, ceil(height))];
}

- (CGFloat)_borderRadius { return 6; }

- (void)drawRect:(CGRect)dirty
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGRect bounds = [self bounds];
	CGContextSaveGState(context);
	UIImage *image = ![self isEnabled] && _disabledBackground != nil ? _disabledBackground : _background;
	/* A background image replaces the border, except for the rounded style. */
	if (_borderStyle != UITextBorderStyleRoundedRect && image != nil) {
		[image drawInRect:[self borderRectForBounds:bounds]];
	} else if (_borderStyle == UITextBorderStyleRoundedRect) {
		CGFloat radius = MIN([self _borderRadius], MAX(MIN(bounds.size.width, bounds.size.height) - 1, 0) / 2);
		CGPathRef path = CGPathCreateWithRoundedRect(CGRectInset(bounds, 0.5, 0.5), radius, radius, NULL);
		CGContextSetRGBFillColor(context, 1, 1, 1, 1);
		CGContextSetRGBStrokeColor(context, 0.8, 0.8, 0.8, 1);
		CGContextAddPath(context, path);
		CGContextDrawPath(context, kCGPathFillStroke);
		CGPathRelease(path);
	} else if (_borderStyle != UITextBorderStyleNone) {
		CGContextSetRGBStrokeColor(context, 0.5, 0.5, 0.5, 1);
		CGContextStrokeRect(context, CGRectInset(bounds, 0.5, 0.5));
	}
	CGContextRestoreGState(context);
}

- (void)_drawContentInRect:(CGRect)bounds
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGContextSaveGState(context);
	CGRect textRect = [self textRectForBounds:bounds];
	CGContextClipToRect(context, CGRectInset(textRect, -1, 0));
	if (![self hasText])
		[self drawPlaceholderInRect:[self placeholderRectForBounds:bounds]];
	if ([self hasText] || _editing)
		[self drawTextInRect:textRect];
	CGContextRestoreGState(context);
	if ([self _showsClearButton]) {
		CGRect button = CGRectInset([self clearButtonRectForBounds:bounds], 2, 2);
		CGContextSetRGBFillColor(context, 0.7, 0.7, 0.7, 1);
		CGContextFillEllipseInRect(context, button);
		CGRect cross = CGRectInset(button, 4.5, 4.5);
		CGContextSetRGBStrokeColor(context, 1, 1, 1, 1);
		CGContextSetLineWidth(context, 1.5);
		CGContextMoveToPoint(context, CGRectGetMinX(cross), CGRectGetMinY(cross));
		CGContextAddLineToPoint(context, CGRectGetMaxX(cross), CGRectGetMaxY(cross));
		CGContextMoveToPoint(context, CGRectGetMaxX(cross), CGRectGetMinY(cross));
		CGContextAddLineToPoint(context, CGRectGetMinX(cross), CGRectGetMaxY(cross));
		CGContextStrokePath(context);
	}
}

- (BOOL)_scrollTextByCommand:(NSString *)command { return NO; }

#include "UITextInputMethods.inc"

@end
