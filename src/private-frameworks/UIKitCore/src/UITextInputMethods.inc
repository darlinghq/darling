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
/* The UIKeyInput and UITextInput members UITextField and UITextView share;
 * included inside each @implementation. */

- (UITextInputTraits *)textInputTraits
{
	if (_inputTraits == nil)
		_inputTraits = [[UITextInputTraits alloc] _initWithOwner:self];
	return _inputTraits;
}

- (BOOL)hasText { return [[_editor string] length] > 0; }
- (void)insertText:(NSString *)text { [_editor insertText:text]; }
- (void)deleteBackward { [_editor deleteBackward]; }

/* Escape ends editing; the paging keys move a view's text, not its caret. */
- (void)_performTextCommand:(NSString *)command
{
	/* QUIRK: Escape ends editing of a field.  Not documented.  Evidence:
	 * black-box observation on macOS 26.7.3 (tier 2).  Test: tests/src/uikit_input_text.m */
	if ([command isEqualToString:@"cancelOperation:"]) {
		[self resignFirstResponder];
		return;
	}
	if ([self _scrollTextByCommand:command])
		return;
	[_editor performCommand:command];
}

static NSUInteger indexOf(UITextPosition *position)
{
	return [(_UITextPosition *)position index];
}

- (NSString *)textInRange:(UITextRange *)range
{
	NSRange r = [(_UITextRange *)range range];
	return NSMaxRange(r) <= [[_editor string] length] ? [[_editor string] substringWithRange:r] : nil;
}

- (void)replaceRange:(UITextRange *)range withText:(NSString *)text
{
	[_editor replaceRange:[(_UITextRange *)range range] withString:text];
	[self setNeedsDisplay];
}

- (UITextRange *)selectedTextRange { return [_UITextRange rangeWithRange:[_editor selectedRange]]; }

- (void)setSelectedTextRange:(UITextRange *)range
{
	if (range != nil)
		[_editor setSelectedRange:[(_UITextRange *)range range]];
}

- (UITextRange *)markedTextRange
{
	NSRange marked = [_editor markedRange];
	return marked.location == NSNotFound ? nil : [_UITextRange rangeWithRange:marked];
}

- (NSDictionary *)markedTextStyle { return _markedTextStyle; }
- (void)setMarkedTextStyle:(NSDictionary *)style { _markedTextStyle = [style copy]; }
- (void)setMarkedText:(NSString *)text selectedRange:(NSRange)range { [_editor setMarkedText:text selectedRange:range]; }
- (void)unmarkText { [_editor unmarkText]; }
- (UITextPosition *)beginningOfDocument { return [_UITextPosition positionWithIndex:0]; }
- (UITextPosition *)endOfDocument { return [_UITextPosition positionWithIndex:[[_editor string] length]]; }

- (UITextRange *)textRangeFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)to
{
	NSUInteger a = indexOf(from), b = indexOf(to);
	return [_UITextRange rangeWithRange:NSMakeRange(MIN(a, b), MAX(a, b) - MIN(a, b))];
}

- (UITextPosition *)positionFromPosition:(UITextPosition *)position offset:(NSInteger)offset
{
	NSInteger index = (NSInteger)indexOf(position) + offset;
	if (index < 0 || index > (NSInteger)[[_editor string] length])
		return nil;
	return [_UITextPosition positionWithIndex:index];
}

- (UITextPosition *)positionFromPosition:(UITextPosition *)position inDirection:(UITextLayoutDirection)direction
				   offset:(NSInteger)offset
{
	if (direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionRight)
		return [self positionFromPosition:position
					   offset:direction == UITextLayoutDirectionLeft ? -offset : offset];
	CGRect caret = [_editor caretRectForIndex:indexOf(position)];
	CGFloat lines = direction == UITextLayoutDirectionUp ? -offset : offset;
	CGPoint point = CGPointMake(caret.origin.x, CGRectGetMidY(caret) + lines * caret.size.height);
	if (point.y < 0 || point.y > [_editor usedSize].height)
		return nil;
	return [_UITextPosition positionWithIndex:[_editor indexForPoint:point]];
}

- (NSComparisonResult)comparePosition:(UITextPosition *)position toPosition:(UITextPosition *)other
{
	NSUInteger a = indexOf(position), b = indexOf(other);
	return a < b ? NSOrderedAscending : a > b ? NSOrderedDescending : NSOrderedSame;
}

- (NSInteger)offsetFromPosition:(UITextPosition *)from toPosition:(UITextPosition *)to
{
	return (NSInteger)indexOf(to) - (NSInteger)indexOf(from);
}

- (id<UITextInputDelegate>)inputDelegate { return _inputDelegate; }
- (void)setInputDelegate:(id<UITextInputDelegate>)delegate { _inputDelegate = delegate; }

- (CGRect)caretRectForPosition:(UITextPosition *)position
{
	CGPoint origin = [self _textOrigin];
	return CGRectOffset([_editor caretRectForIndex:indexOf(position)], origin.x, origin.y);
}

- (CGRect)firstRectForRange:(UITextRange *)range
{
	NSArray<NSValue *> *rects = [_editor rectsForRange:[(_UITextRange *)range range]];
	if ([rects count] == 0)
		return [self caretRectForPosition:[range start]];
	CGPoint origin = [self _textOrigin];
	return CGRectOffset(NSRectToCGRect([rects[0] rectValue]), origin.x, origin.y);
}

- (NSArray<UITextSelectionRect *> *)selectionRectsForRange:(UITextRange *)range
{
	CGPoint origin = [self _textOrigin];
	NSArray<NSValue *> *rects = [_editor rectsForRange:[(_UITextRange *)range range]];
	NSMutableArray<UITextSelectionRect *> *result = [NSMutableArray array];
	for (NSUInteger i = 0; i < [rects count]; i++)
		[result addObject:[_UITextSelectionRect
			rectWithRect:CGRectOffset(NSRectToCGRect([rects[i] rectValue]), origin.x, origin.y)
			       start:i == 0 end:i + 1 == [rects count]]];
	return result;
}

- (id<UITextInputTokenizer>)tokenizer
{
	if (_tokenizer == nil)
		_tokenizer = [[UITextInputStringTokenizer alloc] initWithTextInput:(id)self];
	return _tokenizer;
}

- (UITextPosition *)positionWithinRange:(UITextRange *)range farthestInDirection:(UITextLayoutDirection)direction
{
	return direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionUp ? [range start] : [range end];
}

- (UITextRange *)characterRangeByExtendingPosition:(UITextPosition *)position inDirection:(UITextLayoutDirection)direction
{
	NSRange line = NSMakeRange(indexOf(position), 0);
	NSString *string = [_editor string];
	if (direction == UITextLayoutDirectionLeft || direction == UITextLayoutDirectionUp) {
		if (line.location == 0)
			return nil;
		return [_UITextRange rangeWithRange:[string rangeOfComposedCharacterSequenceAtIndex:line.location - 1]];
	}
	if (line.location >= [string length])
		return nil;
	return [_UITextRange rangeWithRange:[string rangeOfComposedCharacterSequenceAtIndex:line.location]];
}

/* The direction is the paragraph style's, as set on the text. */
- (NSWritingDirection)baseWritingDirectionForPosition:(UITextPosition *)position
					   inDirection:(UITextStorageDirection)direction
{
	NSParagraphStyle *style = [_editor attributesAtIndex:indexOf(position)][NSParagraphStyleAttributeName];
	return style != nil ? [style baseWritingDirection] : NSWritingDirectionNatural;
}

- (void)setBaseWritingDirection:(NSWritingDirection)writingDirection forRange:(UITextRange *)range
{
	NSString *string = [_editor string];
	NSRange paragraphs = [string paragraphRangeForRange:[(_UITextRange *)range range]];
	NSMutableParagraphStyle *style = [[[_editor attributesAtIndex:paragraphs.location]
		objectForKey:NSParagraphStyleAttributeName] mutableCopy] ?: [[NSMutableParagraphStyle alloc] init];
	[style setBaseWritingDirection:writingDirection];
	[_editor addAttribute:NSParagraphStyleAttributeName value:style range:paragraphs];
	[self setNeedsDisplay];
}

- (UIView *)textInputView { return (UIView *)self; }

#pragma mark - Standard edit actions

- (void)copy:(id)sender { [_editor performCommand:@"copy:"]; }
- (void)cut:(id)sender { [_editor performCommand:@"cut:"]; }
- (void)paste:(id)sender { [_editor performCommand:@"paste:"]; }
- (void)delete:(id)sender { if ([_editor selectedRange].length > 0) [_editor deleteBackward]; }
- (void)selectAll:(id)sender { [_editor performCommand:@"selectAll:"]; }
- (void)undo:(id)sender { [_editor performCommand:@"undo:"]; }
- (void)redo:(id)sender { [_editor performCommand:@"redo:"]; }

- (void)select:(id)sender
{
	UITextPosition *here = [_UITextPosition positionWithIndex:[_editor selectedRange].location];
	UITextRange *word = [[self tokenizer] rangeEnclosingPosition:here withGranularity:UITextGranularityWord
							 inDirection:UITextStorageDirectionForward];
	if (word != nil)
		[self setSelectedTextRange:word];
}

/* The insertion point is a cursor view placed over the text. */
- (void)_updateCursor
{
	NSRange selected = [_editor selectedRange];
	BOOL show = [self _showsCursor] && selected.length == 0;
	if (!show) {
		[_cursor setHidden:YES];
		return;
	}
	if (_cursor == nil) {
		_cursor = [[UIStandardTextCursorView alloc] initWithFrame:CGRectZero];
		[self addSubview:_cursor];
		[(UITextInputTraits *)[self textInputTraits] _colorCaret:_cursor];
	}
	CGPoint origin = [self _textOrigin];
	[_cursor setFrame:CGRectOffset([_editor caretRectForIndex:selected.location], origin.x, origin.y)];
	[_cursor setHidden:NO];
}

- (UITextPosition *)closestPositionToPoint:(CGPoint)point
{
	CGPoint origin = [self _textOrigin];
	return [_UITextPosition positionWithIndex:
		[_editor indexForPoint:CGPointMake(point.x - origin.x, point.y - origin.y)]];
}

- (UITextPosition *)closestPositionToPoint:(CGPoint)point withinRange:(UITextRange *)range
{
	NSRange r = [(_UITextRange *)range range];
	NSUInteger index = indexOf([self closestPositionToPoint:point]);
	return [_UITextPosition positionWithIndex:MIN(MAX(index, r.location), NSMaxRange(r))];
}

- (UITextRange *)characterRangeAtPoint:(CGPoint)point
{
	NSUInteger index = indexOf([self closestPositionToPoint:point]);
	if (index >= [[_editor string] length])
		return nil;
	return [_UITextRange rangeWithRange:[[_editor string] rangeOfComposedCharacterSequenceAtIndex:index]];
}

#pragma mark - Drag and drop of text

/* Text is not dragged or dropped yet, so there are no interactions. */
- (id<UITextDragDelegate>)textDragDelegate { return _textDragDelegate; }
- (void)setTextDragDelegate:(id<UITextDragDelegate>)delegate { _textDragDelegate = delegate; }
- (UIDragInteraction *)textDragInteraction { return nil; }
- (BOOL)isTextDragActive { return NO; }
- (id<UITextDropDelegate>)textDropDelegate { return _textDropDelegate; }
- (void)setTextDropDelegate:(id<UITextDropDelegate>)delegate { _textDropDelegate = delegate; }
- (UIDropInteraction *)textDropInteraction { return nil; }
- (BOOL)isTextDropActive { return NO; }
- (UITextDragOptions)textDragOptions { return _textDragOptions; }
- (void)setTextDragOptions:(UITextDragOptions)options { _textDragOptions = options; }
- (id<UITextPasteDelegate>)pasteDelegate { return _pasteDelegate; }
- (void)setPasteDelegate:(id<UITextPasteDelegate>)delegate { _pasteDelegate = delegate; }

#pragma mark - Edit menu and floating cursor

/* nil asks for the usual menu.  The rest is for a subclass to call super. */
- (UIMenu *)editMenuForTextRange:(UITextRange *)range suggestedActions:(NSArray<UIMenuElement *> *)actions { return nil; }
- (void)willPresentEditMenuWithAnimator:(id<UIEditMenuInteractionAnimating>)animator {}
- (void)willDismissEditMenuWithAnimator:(id<UIEditMenuInteractionAnimating>)animator {}
- (void)beginFloatingCursorAtPoint:(CGPoint)point {}
- (void)updateFloatingCursorAtPoint:(CGPoint)point {}
- (void)endFloatingCursor {}

#pragma mark - UITextInputTraits

- (UITextAutocapitalizationType)autocapitalizationType { return _autocapitalizationType; }
- (void)setAutocapitalizationType:(UITextAutocapitalizationType)value { _autocapitalizationType = value; }
- (UITextAutocorrectionType)autocorrectionType { return _autocorrectionType; }
- (void)setAutocorrectionType:(UITextAutocorrectionType)value { _autocorrectionType = value; }
- (UITextSpellCheckingType)spellCheckingType { return _spellCheckingType; }
- (void)setSpellCheckingType:(UITextSpellCheckingType)value { _spellCheckingType = value; }
- (UITextSmartQuotesType)smartQuotesType { return _smartQuotesType; }
- (void)setSmartQuotesType:(UITextSmartQuotesType)value { _smartQuotesType = value; }
- (UITextSmartDashesType)smartDashesType { return _smartDashesType; }
- (void)setSmartDashesType:(UITextSmartDashesType)value { _smartDashesType = value; }
- (UITextSmartInsertDeleteType)smartInsertDeleteType { return _smartInsertDeleteType; }
- (void)setSmartInsertDeleteType:(UITextSmartInsertDeleteType)value { _smartInsertDeleteType = value; }
- (UIKeyboardType)keyboardType { return _keyboardType; }
- (void)setKeyboardType:(UIKeyboardType)value { _keyboardType = value; }
- (UIKeyboardAppearance)keyboardAppearance { return _keyboardAppearance; }
- (void)setKeyboardAppearance:(UIKeyboardAppearance)value { _keyboardAppearance = value; }
- (UIReturnKeyType)returnKeyType { return _returnKeyType; }
- (void)setReturnKeyType:(UIReturnKeyType)value { _returnKeyType = value; }
- (BOOL)enablesReturnKeyAutomatically { return _enablesReturnKeyAutomatically; }
- (void)setEnablesReturnKeyAutomatically:(BOOL)value { _enablesReturnKeyAutomatically = value; }
- (UITextContentType)textContentType { return _textContentType; }
- (void)setTextContentType:(UITextContentType)value { _textContentType = [value copy]; }
/* Nothing predicts, completes or rewrites text; the settings are kept. */
- (UITextInlinePredictionType)inlinePredictionType { return _inlinePredictionType; }
- (void)setInlinePredictionType:(UITextInlinePredictionType)value { _inlinePredictionType = value; }
- (UITextMathExpressionCompletionType)mathExpressionCompletionType { return _mathExpressionCompletionType; }
- (void)setMathExpressionCompletionType:(UITextMathExpressionCompletionType)value { _mathExpressionCompletionType = value; }
- (UITextInputPasswordRules *)passwordRules { return _passwordRules; }
- (void)setPasswordRules:(UITextInputPasswordRules *)value { _passwordRules = [value copy]; }
- (UIWritingToolsBehavior)writingToolsBehavior { return _writingToolsBehavior; }
- (void)setWritingToolsBehavior:(UIWritingToolsBehavior)value { _writingToolsBehavior = value; }
- (UIWritingToolsResultOptions)allowedWritingToolsResultOptions { return _allowedWritingToolsResultOptions; }
- (void)setAllowedWritingToolsResultOptions:(UIWritingToolsResultOptions)value { _allowedWritingToolsResultOptions = value; }
- (BOOL)allowsNumberPadPopover { return _allowsNumberPadPopover; }
- (void)setAllowsNumberPadPopover:(BOOL)value { _allowsNumberPadPopover = value; }
/* Left out of the public headers for Mac Catalyst, but answered there
 * (observed on macOS 26.7.3).  The class of the value is the caller's. */
- (id)conversationContext { return _conversationContext; }
- (void)setConversationContext:(id)value { _conversationContext = value; }
- (BOOL)isSecureTextEntry { return _secureTextEntry; }

- (void)setSecureTextEntry:(BOOL)value
{
	_secureTextEntry = value;
	/* QUIRK: turning secure entry on also turns off capitalization, correction,
	 * spell checking, the smart substitutions, prediction, math completion and
	 * the number pad popover.  Turning it off restores none of them, and they can
	 * be set again afterwards.  Not documented.  Evidence: black-box observation
	 * on macOS 26.7.3, Mac Catalyst (tier 2).  Test: tests/src/uikit_text_input.m */
	if (value) {
		_autocapitalizationType = UITextAutocapitalizationTypeNone;
		_autocorrectionType = UITextAutocorrectionTypeNo;
		_spellCheckingType = UITextSpellCheckingTypeNo;
		_smartQuotesType = UITextSmartQuotesTypeNo;
		_smartDashesType = UITextSmartDashesTypeNo;
		_smartInsertDeleteType = UITextSmartInsertDeleteTypeNo;
		_inlinePredictionType = UITextInlinePredictionTypeNo;
		_mathExpressionCompletionType = UITextMathExpressionCompletionTypeNo;
		_allowsNumberPadPopover = NO;
	}
	[_editor invalidateLayout];
	[self setNeedsDisplay];
}
