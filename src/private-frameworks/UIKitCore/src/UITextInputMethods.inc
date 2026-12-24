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

- (BOOL)hasText { return [[_editor string] length] > 0; }
- (void)insertText:(NSString *)text { [_editor insertText:text]; }
- (void)deleteBackward { [_editor deleteBackward]; }
- (void)_performTextCommand:(NSString *)command { [_editor performCommand:command]; }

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
	return @[];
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
- (BOOL)isSecureTextEntry { return _secureTextEntry; }

- (void)setSecureTextEntry:(BOOL)value
{
	_secureTextEntry = value;
	[_editor invalidateLayout];
	[self setNeedsDisplay];
}
