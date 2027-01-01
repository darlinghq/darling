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
#import <UIKit/UIPasteboard.h>
#import "UITextSupport.h"

@implementation UITextPosition
@end

@implementation UITextRange
- (BOOL)isEmpty { return YES; }
- (UITextPosition *)start { return [_UITextPosition positionWithIndex:0]; }
- (UITextPosition *)end { return [_UITextPosition positionWithIndex:0]; }
@end

@implementation UITextSelectionRect
- (CGRect)rect { return CGRectZero; }
- (BOOL)containsStart { return NO; }
- (BOOL)containsEnd { return NO; }
- (BOOL)isVertical { return NO; }
@end

@implementation _UITextPosition

+ (instancetype)positionWithIndex:(NSUInteger)index
{
	_UITextPosition *position = [[self alloc] init];
	position->_index = index;
	return position;
}

- (BOOL)isEqual:(id)other
{
	return [other isKindOfClass:[_UITextPosition class]] && [(_UITextPosition *)other index] == _index;
}

- (NSUInteger)hash { return _index; }

@end

@implementation _UITextRange

+ (instancetype)rangeWithRange:(NSRange)range
{
	_UITextRange *result = [[self alloc] init];
	result->_range = range;
	return result;
}

- (BOOL)isEmpty { return _range.length == 0; }
- (UITextPosition *)start { return [_UITextPosition positionWithIndex:_range.location]; }
- (UITextPosition *)end { return [_UITextPosition positionWithIndex:NSMaxRange(_range)]; }

- (BOOL)isEqual:(id)other
{
	return [other isKindOfClass:[_UITextRange class]] && NSEqualRanges([(_UITextRange *)other range], _range);
}

- (NSUInteger)hash { return _range.location ^ _range.length; }

@end

/* One undo step: the text at location, length long, takes the place of removed. */
__attribute__((visibility("hidden")))
@interface _UITextUndo : NSObject {
@public
	NSUInteger location, length;
	NSMutableAttributedString *removed;
	NSString *name;
}
@end
@implementation _UITextUndo
@end

@implementation _UITextEditor {
	__weak id<_UITextEditorHost> _host;
	NSMutableAttributedString *_text;
	NSRange _selected;
	NSRange _marked;
	/* The end of the selection that stays put while it is extended. */
	NSUInteger _anchor;
	BOOL _layoutValid;
	/* The step that typing goes on growing, until the selection moves. */
	_UITextUndo *_typing;
	NSUndoManager *_undoManager;
	/* The text that marked text replaced, for the undo of the whole composition. */
	NSAttributedString *_beforeMarked;
	/* Set while the editor itself writes the text storage. */
	BOOL _writing;
}

- (instancetype)initWithHost:(id<_UITextEditorHost>)host
{
	return [self initWithHost:host textContainer:nil];
}

- (instancetype)initWithHost:(id<_UITextEditorHost>)host textContainer:(NSTextContainer *)container
{
	if ((self = [super init])) {
		_host = host;
		_text = [[NSMutableAttributedString alloc] init];
		_marked = NSMakeRange(NSNotFound, 0);
		_textContainer = container
			?: [[NSTextContainer alloc] initWithContainerSize:CGSizeMake(1.0e7, 1.0e7)];
		_layoutManager = [_textContainer layoutManager];
		if (_layoutManager == nil) {
			_layoutManager = [[NSLayoutManager alloc] init];
			[_layoutManager addTextContainer:_textContainer];
		}
		_textStorage = [_layoutManager textStorage];
		if (_textStorage == nil) {
			_textStorage = [[NSTextStorage alloc] init];
			[_textStorage addLayoutManager:_layoutManager];
		} else if ([_textStorage length] > 0) {
			[_text setAttributedString:_textStorage];
			_selected = NSMakeRange([_text length], 0);
			_anchor = [_text length];
		}
		[[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_storageEdited:)
			name:NSTextStorageDidProcessEditingNotification object:_textStorage];
	}
	return self;
}

- (void)dealloc
{
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	[_undoManager removeAllActionsWithTarget:self];
}

/* An app that edits textStorage directly changes the view's text. */
- (void)_storageEdited:(NSNotification *)notification
{
	if (_writing)
		return;
	[_text setAttributedString:_textStorage];
	[self _forgetUndo];
	NSUInteger length = [_text length];
	_selected.location = MIN(_selected.location, length);
	_selected.length = MIN(_selected.length, length - _selected.location);
	_anchor = _selected.location;
	_marked = NSMakeRange(NSNotFound, 0);
	_layoutValid = NO;
	id<_UITextEditorHost> host = _host;
	if ([host respondsToSelector:@selector(_textStorageDidChangeExternally)])
		[host _textStorageDidChangeExternally];
}

- (void)ensureLayout { [self _layout]; }

- (NSString *)string { return [_text string]; }
- (NSAttributedString *)attributedText { return [_text copy]; }

- (void)setAttributedText:(NSAttributedString *)text
{
	[_text setAttributedString:text ?: [[NSAttributedString alloc] init]];
	[self _forgetUndo];
	_marked = NSMakeRange(NSNotFound, 0);
	_selected = NSMakeRange([_text length], 0);
	_anchor = [_text length];
	[self invalidateLayout];
}

- (NSRange)selectedRange { return _selected; }
- (NSRange)markedRange { return _marked; }

- (void)setSelectedRange:(NSRange)range
{
	NSUInteger length = [_text length];
	range.location = MIN(range.location, length);
	range.length = MIN(range.length, length - range.location);
	_anchor = range.location;
	[self _select:range];
}

- (void)_select:(NSRange)range
{
	if (NSEqualRanges(range, _selected))
		return;
	_typing = nil;
	_selected = range;
	[_host _selectionDidChange];
}

- (void)invalidateLayout { _layoutValid = NO; }

/* The layout copy: defaults filled in, UIFont values replaced by the font
 * they wrap (the typesetter needs a CTFont), secure text replaced by bullets. */
- (void)_layout
{
	if (_layoutValid)
		return;
	_layoutValid = YES;
	NSMutableAttributedString *shown;
	NSDictionary *defaults = [_host _defaultTextAttributes];
	if ([_host _isSecureText]) {
		NSString *bullets = [@"" stringByPaddingToLength:[_text length] withString:@"\u2022" startingAtIndex:0];
		shown = [[NSMutableAttributedString alloc] initWithString:bullets attributes:defaults];
	} else {
		shown = [_text mutableCopy];
		[defaults enumerateKeysAndObjectsUsingBlock:^(id key, id value, BOOL *stop) {
			[shown enumerateAttribute:key inRange:NSMakeRange(0, [shown length]) options:0
					usingBlock:^(id present, NSRange range, BOOL *inner) {
				if (present == nil)
					[shown addAttribute:key value:value range:range];
			}];
		}];
	}
	[shown enumerateAttribute:NSFontAttributeName inRange:NSMakeRange(0, [shown length]) options:0
			usingBlock:^(id font, NSRange range, BOOL *stop) {
		if ([font isKindOfClass:[UIFont class]])
			[shown addAttribute:NSFontAttributeName value:[(UIFont *)font _wrappedFont] range:range];
	}];
	id<_UITextEditorHost> host = _host;
	if ([host respondsToSelector:@selector(_decorateShownText:)])
		[host _decorateShownText:shown];
	[_textContainer setContainerSize:CGSizeMake(MAX(1, [_host _layoutWidth]), 1.0e7)];
	_writing = YES;
	[_textStorage setAttributedString:shown];
	_writing = NO;
}

- (CGFloat)_lineHeight
{
	UIFont *font = [_host _defaultTextAttributes][NSFontAttributeName];
	return font != nil ? [font lineHeight] : 14;
}

- (CGSize)usedSize
{
	[self _layout];
	if ([_text length] == 0)
		return CGSizeMake(0, [self _lineHeight]);
	[_layoutManager glyphRangeForTextContainer:_textContainer];
	return [_layoutManager usedRectForTextContainer:_textContainer].size;
}

- (CGRect)caretRectForIndex:(NSUInteger)index
{
	[self _layout];
	NSUInteger length = [_text length];
	CGFloat padding = [_textContainer lineFragmentPadding];
	if (length == 0)
		return CGRectMake(padding, 0, 2, [self _lineHeight]);
	BOOL afterLast = index >= length;
	NSUInteger character = afterLast ? length - 1 : index;
	NSUInteger glyph = [_layoutManager glyphRangeForCharacterRange:NSMakeRange(character, 1)
						  actualCharacterRange:NULL].location;
	CGRect box = [_layoutManager boundingRectForGlyphRange:NSMakeRange(glyph, 1) inTextContainer:_textContainer];
	if (afterLast && [[_text string] characterAtIndex:length - 1] == '\n')
		return CGRectMake(padding, CGRectGetMaxY(box), 2, box.size.height);
	return CGRectMake(afterLast ? CGRectGetMaxX(box) : box.origin.x, box.origin.y, 2, box.size.height);
}

- (NSArray<NSValue *> *)rectsForRange:(NSRange)range
{
	[self _layout];
	NSMutableArray *rects = [NSMutableArray array];
	if (NSMaxRange(range) > [_text length] || range.length == 0)
		return rects;
	/* One rectangle per line, from the characters' own boxes. */
	CGRect line = CGRectNull;
	for (NSUInteger i = range.location; i < NSMaxRange(range); i++) {
		NSUInteger glyph = [_layoutManager glyphRangeForCharacterRange:NSMakeRange(i, 1)
							  actualCharacterRange:NULL].location;
		CGRect box = [_layoutManager boundingRectForGlyphRange:NSMakeRange(glyph, 1)
						       inTextContainer:_textContainer];
		if (!CGRectIsNull(line) && box.origin.y > line.origin.y + line.size.height / 2) {
			[rects addObject:[NSValue valueWithRect:NSRectFromCGRect(line)]];
			line = CGRectNull;
		}
		line = CGRectUnion(line, box);
	}
	[rects addObject:[NSValue valueWithRect:NSRectFromCGRect(line)]];
	return rects;
}

- (NSUInteger)indexForPoint:(CGPoint)point
{
	[self _layout];
	if ([_text length] == 0)
		return 0;
	CGFloat fraction = 0;
	NSUInteger glyph = [_layoutManager glyphIndexForPoint:point inTextContainer:_textContainer
			       fractionOfDistanceThroughGlyph:&fraction];
	NSUInteger character = [_layoutManager characterIndexForGlyphAtIndex:glyph];
	if (character < [_text length] && fraction > 0.5 && [[_text string] characterAtIndex:character] != '\n')
		character = NSMaxRange([[_text string] rangeOfComposedCharacterSequenceAtIndex:character]);
	return MIN(character, [_text length]);
}

- (void)drawWithCaret:(BOOL)caret
{
	[self _layout];
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL)
		return;
	CGPoint origin = [_host _textOrigin];
	if (caret && _selected.length > 0) {
		CGContextSetRGBFillColor(context, 0.7, 0.84, 1, 1);
		for (NSValue *value in [self rectsForRange:_selected])
			CGContextFillRect(context, CGRectOffset(NSRectToCGRect([value rectValue]), origin.x, origin.y));
	}
	id<_UITextEditorHost> host = _host;
	if ([host respondsToSelector:@selector(_textHighlights)]) {
		for (NSDictionary *highlight in [host _textHighlights]) {
			CGContextSetFillColorWithColor(context, [(UIColor *)highlight[@"color"] CGColor]);
			for (NSValue *value in [self rectsForRange:[highlight[@"range"] rangeValue]])
				CGContextFillRect(context, CGRectOffset(NSRectToCGRect([value rectValue]), origin.x, origin.y));
		}
	}
	if ([_text length] > 0) {
		NSRange glyphs = [_layoutManager glyphRangeForTextContainer:_textContainer];
		[_layoutManager drawBackgroundForGlyphRange:glyphs atPoint:origin];
		[_layoutManager drawGlyphsForGlyphRange:glyphs atPoint:origin];
	}
}

#pragma mark - Editing

- (NSDictionary *)attributesAtIndex:(NSUInteger)index
{
	if ([_text length] == 0)
		return [_host _defaultTextAttributes];
	return [_text attributesAtIndex:index > 0 ? MIN(index, [_text length]) - 1 : 0 effectiveRange:NULL];
}

- (NSDictionary *)_typingAttributesAtIndex:(NSUInteger)index
{
	id<_UITextEditorHost> host = _host;
	if ([host respondsToSelector:@selector(_typingAttributesOverride)]) {
		NSDictionary *override = [host _typingAttributesOverride];
		if (override != nil)
			return override;
	}
	return [self attributesAtIndex:index];
}

- (void)addAttribute:(NSAttributedStringKey)key value:(id)value range:(NSRange)range
{
	if (range.length == 0 || NSMaxRange(range) > [_text length])
		return;
	if (value != nil)
		[_text addAttribute:key value:value range:range];
	else
		[_text removeAttribute:key range:range];
	[self invalidateLayout];
	[_host _textDidChangeByUser];
}

- (void)_replace:(NSRange)range with:(NSString *)text
{
	NSAttributedString *piece = [[NSAttributedString alloc] initWithString:text
								    attributes:[self _typingAttributesAtIndex:range.location]];
	[_text replaceCharactersInRange:range withAttributedString:piece];
	[self invalidateLayout];
}

#pragma mark - Undo

- (void)endUndoCoalescing { _typing = nil; }

/* A change the program made leaves the recorded ranges meaningless. */
- (void)_forgetUndo
{
	_typing = nil;
	_beforeMarked = nil;
	[_undoManager removeAllActionsWithTarget:self];
}

- (_UITextUndo *)_registerUndoAt:(NSUInteger)location length:(NSUInteger)length
			 removed:(NSAttributedString *)removed name:(NSString *)name
{
	id host = _host;
	NSUndoManager *manager = [host isKindOfClass:[UIResponder class]] ? [(UIResponder *)host undoManager] : nil;
	if (manager == nil || ![manager isUndoRegistrationEnabled])
		return nil;
	if (manager != _undoManager) {
		[_undoManager removeAllActionsWithTarget:self];
		_undoManager = manager;
	}
	_UITextUndo *step = [[_UITextUndo alloc] init];
	step->location = location;
	step->length = length;
	step->removed = [removed mutableCopy];
	step->name = name;
	[manager registerUndoWithTarget:self selector:@selector(_applyUndo:) object:step];
	[manager setActionName:name];
	return step;
}

/* Records that range is about to become length characters long.  Typing and
 * deleting backwards where typing left off are one step. */
- (void)_recordReplace:(NSRange)range length:(NSUInteger)length name:(NSString *)name
{
	_UITextUndo *step = _typing;
	if (step != nil && [name isEqualToString:@"Typing"] && _undoManager != nil && [_undoManager canUndo]) {
		if (range.length == 0 && range.location == step->location + step->length) {
			step->length += length;
			return;
		}
		if (length == 0 && range.length > 0 && NSMaxRange(range) == step->location + step->length) {
			if (range.length <= step->length) {
				step->length -= range.length;
			} else {
				NSRange before = NSMakeRange(range.location, range.length - step->length);
				[step->removed insertAttributedString:[_text attributedSubstringFromRange:before] atIndex:0];
				step->location = range.location;
				step->length = 0;
			}
			return;
		}
	}
	step = [self _registerUndoAt:range.location length:length
			     removed:[_text attributedSubstringFromRange:range] name:name];
	_typing = [name isEqualToString:@"Typing"] ? step : nil;
}

/* Undoes, or redoes, one step; the delegate is asked as for typing. */
- (void)_applyUndo:(_UITextUndo *)step
{
	_typing = nil;
	NSRange range = NSMakeRange(step->location, step->length);
	if (NSMaxRange(range) > [_text length]
	    || ![_host _shouldChangeTextInRange:range replacement:[step->removed string]]
	    || NSMaxRange(range) > [_text length])
		return;
	NSAttributedString *current = [_text attributedSubstringFromRange:range];
	NSUInteger restored = [step->removed length];
	BOOL undoing = [_undoManager isUndoing];
	[self _registerUndoAt:range.location length:restored removed:current name:step->name];
	[_text replaceCharactersInRange:range withAttributedString:step->removed];
	[self invalidateLayout];
	_marked = NSMakeRange(NSNotFound, 0);
	/* Undo selects what it brought back; redo leaves the caret after it. */
	_selected = undoing ? NSMakeRange(range.location, restored) : NSMakeRange(range.location + restored, 0);
	_anchor = _selected.location;
	[_host _textDidChangeByUser];
	[_host _selectionDidChange];
}

/* A change the user made: the host may refuse it and hears about it. */
- (void)_userReplace:(NSRange)range with:(NSString *)text
{
	[self _userReplace:range with:text name:@"Typing"];
}

- (void)_userReplace:(NSRange)range with:(NSString *)text name:(NSString *)name
{
	if (![_host _shouldChangeTextInRange:range replacement:text])
		return;
	/* The delegate may have changed the text. */
	if (NSMaxRange(range) > [_text length])
		return;
	if (_marked.location != NSNotFound && _beforeMarked != nil) {
		/* The composition is one step, from the text it started on. */
		_typing = nil;
		[self _registerUndoAt:range.location length:[text length] removed:_beforeMarked name:@"Typing"];
		_beforeMarked = nil;
	} else {
		[self _recordReplace:range length:[text length] name:name];
	}
	[self _replace:range with:text];
	_marked = NSMakeRange(NSNotFound, 0);
	_anchor = range.location + [text length];
	_selected = NSMakeRange(_anchor, 0);
	[_host _textDidChangeByUser];
	[_host _selectionDidChange];
}

- (void)insertText:(NSString *)text
{
	NSRange range = _marked.location != NSNotFound ? _marked : _selected;
	[self _userReplace:range with:text];
}

- (void)replaceRange:(NSRange)range withString:(NSString *)text
{
	if (NSMaxRange(range) > [_text length])
		return;
	[self _forgetUndo];
	[self _replace:range with:text];
	_marked = NSMakeRange(NSNotFound, 0);
	_anchor = range.location + [text length];
	[self _select:NSMakeRange(_anchor, 0)];
}

#pragma mark - Smart insert and delete

- (BOOL)_smartInsertDelete
{
	id host = _host;
	return [host respondsToSelector:@selector(smartInsertDeleteType)]
		&& [(id<UITextInputTraits>)host smartInsertDeleteType] != UITextSmartInsertDeleteTypeNo;
}

- (BOOL)_wordCharacterAt:(NSUInteger)index
{
	return [[NSCharacterSet alphanumericCharacterSet] characterIsMember:[[_text string] characterAtIndex:index]];
}

- (BOOL)_isWholeWords:(NSRange)range
{
	return range.length > 0 && [self _smartInsertDelete]
		&& [self _wordCharacterAt:range.location] && [self _wordCharacterAt:NSMaxRange(range) - 1]
		&& (range.location == 0 || ![self _wordCharacterAt:range.location - 1])
		&& (NSMaxRange(range) == [_text length] || ![self _wordCharacterAt:NSMaxRange(range)]);
}

/* Deleting whole words takes one of the spaces around them along.
 * QUIRK: not documented by UIKit beyond the trait's name.  Evidence: black-box
 * observation of Mac Catalyst on macOS 26.7.3 (tier 2).
 * Test: tests/src/uikit_input_text.m */
- (NSRange)_smartDeleteRange:(NSRange)range
{
	if (![self _isWholeWords:range])
		return range;
	NSString *string = [_text string];
	NSUInteger end = NSMaxRange(range);
	unichar before = range.location > 0 ? [string characterAtIndex:range.location - 1] : '\n';
	unichar after = end < [string length] ? [string characterAtIndex:end] : '\n';
	if (before == ' ' && ([[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember:after]
			      || [[NSCharacterSet punctuationCharacterSet] characterIsMember:after]))
		return NSMakeRange(range.location - 1, range.length + 1);
	if (before == '\n' && after == ' ')
		return NSMakeRange(range.location, range.length + 1);
	return range;
}

/* Pasted words get the spaces that keep them apart from their neighbours,
 * wherever the pasteboard got them. */
- (NSString *)_smartPaste:(NSString *)words into:(NSRange)range
{
	NSCharacterSet *word = [NSCharacterSet alphanumericCharacterSet];
	if (![self _smartInsertDelete] || [words length] == 0 || ![word characterIsMember:[words characterAtIndex:0]]
	    || ![word characterIsMember:[words characterAtIndex:[words length] - 1]])
		return words;
	NSString *string = [_text string];
	/* Not into the middle of a word. */
	if (range.length == 0 && range.location > 0 && range.location < [string length]
	    && [self _wordCharacterAt:range.location - 1] && [self _wordCharacterAt:range.location])
		return words;
	if (range.location > 0) {
		unichar before = [string characterAtIndex:range.location - 1];
		if (![[NSCharacterSet whitespaceAndNewlineCharacterSet] characterIsMember:before]
		    && ![[NSCharacterSet characterSetWithCharactersInString:@"([{\"'"] characterIsMember:before])
			words = [@" " stringByAppendingString:words];
	}
	if (NSMaxRange(range) < [string length] && [self _wordCharacterAt:NSMaxRange(range)])
		words = [words stringByAppendingString:@" "];
	return words;
}

- (void)deleteBackward
{
	NSRange range = _selected;
	if (range.length == 0) {
		if (range.location == 0)
			return;
		range = [[_text string] rangeOfComposedCharacterSequenceAtIndex:range.location - 1];
	} else {
		range = [self _smartDeleteRange:range];
	}
	[self _userReplace:range with:@""];
}

- (void)setMarkedText:(NSString *)text selectedRange:(NSRange)selected
{
	NSRange range = _marked.location != NSNotFound ? _marked : _selected;
	text = text ?: @"";
	if (_marked.location == NSNotFound && NSMaxRange(range) <= [_text length]) {
		_typing = nil;
		_beforeMarked = [_text attributedSubstringFromRange:range];
	}
	[self _replace:range with:text];
	_marked = [text length] > 0 ? NSMakeRange(range.location, [text length]) : NSMakeRange(NSNotFound, 0);
	NSUInteger caret = range.location + MIN(selected.location, [text length]);
	_anchor = caret;
	_selected = NSMakeRange(caret, MIN(selected.length, range.location + [text length] - caret));
	[_host _textDidChangeByUser];
}

- (void)unmarkText
{
	if (_marked.location != NSNotFound && _beforeMarked != nil)
		[self _registerUndoAt:_marked.location length:_marked.length removed:_beforeMarked name:@"Typing"];
	_beforeMarked = nil;
	_marked = NSMakeRange(NSNotFound, 0);
}

- (void)_moveTo:(NSUInteger)index extend:(BOOL)extend
{
	_typing = nil;
	if (!extend) {
		_anchor = index;
		[self _select:NSMakeRange(index, 0)];
		return;
	}
	[self _select:NSMakeRange(MIN(_anchor, index), MAX(_anchor, index) - MIN(_anchor, index))];
}

/* The end of the selection that moves. */
- (NSUInteger)_head
{
	return _selected.location < _anchor ? _selected.location : NSMaxRange(_selected);
}

- (NSUInteger)_index:(NSUInteger)index byCharacter:(NSInteger)step
{
	if (step < 0)
		return index == 0 ? 0 : [[_text string] rangeOfComposedCharacterSequenceAtIndex:index - 1].location;
	return index >= [_text length] ? [_text length]
				       : NSMaxRange([[_text string] rangeOfComposedCharacterSequenceAtIndex:index]);
}

- (NSUInteger)_index:(NSUInteger)index byWord:(NSInteger)step
{
	NSCharacterSet *word = [NSCharacterSet alphanumericCharacterSet];
	NSString *string = [_text string];
	BOOL seen = NO;
	while (step < 0 ? index > 0 : index < [string length]) {
		unichar c = [string characterAtIndex:step < 0 ? index - 1 : index];
		if ([word characterIsMember:c])
			seen = YES;
		else if (seen)
			break;
		index += step;
	}
	return index;
}

- (NSUInteger)_index:(NSUInteger)index byLine:(NSInteger)step
{
	CGRect caret = [self caretRectForIndex:index];
	CGFloat y = step < 0 ? caret.origin.y - 1 : CGRectGetMaxY(caret) + 1;
	if (y < 0)
		return 0;
	if (y > [self usedSize].height)
		return [_text length];
	return [self indexForPoint:CGPointMake(caret.origin.x, y)];
}

- (NSUInteger)_lineEdge:(NSUInteger)index forward:(BOOL)forward
{
	CGRect caret = [self caretRectForIndex:index];
	return [self indexForPoint:CGPointMake(forward ? 1.0e7 : 0, CGRectGetMidY(caret))];
}

- (NSUInteger)_paragraphEdge:(NSUInteger)index forward:(BOOL)forward
{
	NSString *string = [_text string];
	if (forward) {
		while (index < [string length] && [string characterAtIndex:index] != '\n')
			index++;
	} else {
		while (index > 0 && [string characterAtIndex:index - 1] != '\n')
			index--;
	}
	return index;
}

- (void)_deleteRange:(NSRange)range
{
	if (range.length > 0)
		[self _userReplace:range with:@""];
}

/* The word around index, or the one character there. */
- (NSRange)_wordRangeAt:(NSUInteger)index
{
	NSString *string = [_text string];
	NSCharacterSet *word = [NSCharacterSet alphanumericCharacterSet];
	NSUInteger length = [string length];
	if (length == 0)
		return NSMakeRange(0, 0);
	if (index >= length || (index > 0 && ![word characterIsMember:[string characterAtIndex:index]]
				&& [word characterIsMember:[string characterAtIndex:index - 1]]))
		index = MIN(index, length) - 1;
	if (![word characterIsMember:[string characterAtIndex:index]])
		return [string rangeOfComposedCharacterSequenceAtIndex:index];
	NSUInteger start = index, end = index;
	while (start > 0 && [word characterIsMember:[string characterAtIndex:start - 1]])
		start--;
	while (end < length && [word characterIsMember:[string characterAtIndex:end]])
		end++;
	return NSMakeRange(start, end - start);
}

/* A click at index: two in a row take the word, three the paragraph. */
/* QUIRK: a double click selects the word, a triple click the paragraph, and a
 * Shift-click extends the selection.  Not in the UIKit documentation.  Evidence:
 * black-box observation on macOS 26.7.3 (tier 2).  Test: tests/src/uikit_input_text.m */
- (void)selectAtIndex:(NSUInteger)index clicks:(NSUInteger)clicks extend:(BOOL)extend
{
	index = MIN(index, [_text length]);
	_typing = nil;
	if (extend) {
		[self _moveTo:index extend:YES];
	} else if (clicks == 2) {
		[self setSelectedRange:[self _wordRangeAt:index]];
	} else if (clicks >= 3) {
		NSUInteger start = [self _paragraphEdge:index forward:NO];
		[self setSelectedRange:NSMakeRange(start, [self _paragraphEdge:index forward:YES] - start)];
	} else {
		[self setSelectedRange:NSMakeRange(index, 0)];
	}
}

/* Commands are named by the AppKit key binding selectors that UIKitMacHelper
 * forwards. */
- (void)performCommand:(NSString *)command
{
	BOOL extend = [command hasSuffix:@"AndModifySelection:"];
	if (extend)
		command = [[command substringToIndex:[command length] - [@"AndModifySelection:" length]]
			stringByAppendingString:@":"];
	NSUInteger head = [self _head];
	BOOL collapse = !extend && _selected.length > 0;

	if ([command isEqualToString:@"deleteBackward:"]) {
		[self deleteBackward];
	} else if ([command isEqualToString:@"deleteForward:"]) {
		NSRange range = _selected;
		if (range.length == 0 && range.location < [_text length])
			range = [[_text string] rangeOfComposedCharacterSequenceAtIndex:range.location];
		else
			range = [self _smartDeleteRange:range];
		if (range.length > 0)
			[self _userReplace:range with:@""];
	} else if ([command isEqualToString:@"deleteWordBackward:"]) {
		NSRange range = _selected;
		if (range.length == 0) {
			NSUInteger start = [self _index:range.location byWord:-1];
			range = NSMakeRange(start, range.location - start);
		}
		if (range.length > 0)
			[self _userReplace:range with:@""];
	} else if ([command isEqualToString:@"moveLeft:"]) {
		[self _moveTo:collapse ? _selected.location : [self _index:head byCharacter:-1] extend:extend];
	} else if ([command isEqualToString:@"moveRight:"]) {
		[self _moveTo:collapse ? NSMaxRange(_selected) : [self _index:head byCharacter:1] extend:extend];
	} else if ([command isEqualToString:@"moveForward:"]) {
		[self _moveTo:collapse ? NSMaxRange(_selected) : [self _index:head byCharacter:1] extend:extend];
	} else if ([command isEqualToString:@"moveBackward:"]) {
		[self _moveTo:collapse ? _selected.location : [self _index:head byCharacter:-1] extend:extend];
	} else if ([command isEqualToString:@"moveToBeginningOfParagraph:"]
		   || [command isEqualToString:@"moveParagraphBackward:"]) {
		/* The paragraph move goes on to the paragraph before. */
		NSUInteger start = [self _paragraphEdge:head forward:NO];
		if (start == head && head > 0 && [command isEqualToString:@"moveParagraphBackward:"])
			start = [self _paragraphEdge:head - 1 forward:NO];
		[self _moveTo:start extend:extend];
	} else if ([command isEqualToString:@"moveToEndOfParagraph:"]
		   || [command isEqualToString:@"moveParagraphForward:"]) {
		NSUInteger end = [self _paragraphEdge:head forward:YES];
		if (end == head && head < [_text length] && [command isEqualToString:@"moveParagraphForward:"])
			end = [self _paragraphEdge:head + 1 forward:YES];
		[self _moveTo:end extend:extend];
	} else if ([command isEqualToString:@"deleteWordForward:"]) {
		NSRange range = _selected;
		if (range.length == 0)
			range.length = [self _index:range.location byWord:1] - range.location;
		[self _deleteRange:range];
	} else if ([command isEqualToString:@"deleteToBeginningOfLine:"]
		   || [command isEqualToString:@"deleteToBeginningOfParagraph:"]) {
		NSRange range = _selected;
		if (range.length == 0) {
			NSUInteger start = [command hasSuffix:@"Line:"] ? [self _lineEdge:range.location forward:NO]
								       : [self _paragraphEdge:range.location forward:NO];
			range = NSMakeRange(start, range.location - start);
		}
		[self _deleteRange:range];
	} else if ([command isEqualToString:@"deleteToEndOfLine:"]
		   || [command isEqualToString:@"deleteToEndOfParagraph:"]) {
		NSRange range = _selected;
		if (range.length == 0)
			range.length = ([command hasSuffix:@"Line:"] ? [self _lineEdge:range.location forward:YES]
								   : [self _paragraphEdge:range.location forward:YES]) - range.location;
		[self _deleteRange:range];
	} else if ([command isEqualToString:@"transpose:"]) {
		/* The characters on the two sides of the caret change places. */
		NSUInteger at = _selected.location;
		if (_selected.length == 0 && [_text length] > 1 && at > 0) {
			at = MIN(at, [_text length] - 1);
			NSString *pair = [[_text string] substringWithRange:NSMakeRange(at - 1, 2)];
			[self _userReplace:NSMakeRange(at - 1, 2)
				      with:[NSString stringWithFormat:@"%@%@", [pair substringFromIndex:1], [pair substringToIndex:1]]];
		}
	} else if ([command isEqualToString:@"undo:"] || [command isEqualToString:@"redo:"]) {
		_typing = nil;
		id host = _host;
		NSUndoManager *manager = [host isKindOfClass:[UIResponder class]] ? [(UIResponder *)host undoManager] : nil;
		if ([command isEqualToString:@"undo:"] && [manager canUndo])
			[manager undo];
		else if ([command isEqualToString:@"redo:"] && [manager canRedo])
			[manager redo];
	} else if ([command isEqualToString:@"moveWordLeft:"]) {
		[self _moveTo:[self _index:head byWord:-1] extend:extend];
	} else if ([command isEqualToString:@"moveWordRight:"]) {
		[self _moveTo:[self _index:head byWord:1] extend:extend];
	} else if ([command isEqualToString:@"moveUp:"]) {
		[self _moveTo:[self _index:head byLine:-1] extend:extend];
	} else if ([command isEqualToString:@"moveDown:"]) {
		[self _moveTo:[self _index:head byLine:1] extend:extend];
	} else if ([command isEqualToString:@"moveToBeginningOfLine:"]
		   || [command isEqualToString:@"moveToLeftEndOfLine:"]) {
		[self _moveTo:[self _lineEdge:head forward:NO] extend:extend];
	} else if ([command isEqualToString:@"moveToEndOfLine:"]
		   || [command isEqualToString:@"moveToRightEndOfLine:"]) {
		[self _moveTo:[self _lineEdge:head forward:YES] extend:extend];
	} else if ([command isEqualToString:@"moveToBeginningOfDocument:"]) {
		[self _moveTo:0 extend:extend];
	} else if ([command isEqualToString:@"moveToEndOfDocument:"]) {
		[self _moveTo:[_text length] extend:extend];
	} else if ([command isEqualToString:@"insertNewline:"]) {
		[_host _insertNewline];
	} else if ([command isEqualToString:@"insertTab:"]) {
		[self insertText:@"\t"];
	} else if ([command isEqualToString:@"selectAll:"]) {
		_anchor = 0;
		[self _select:NSMakeRange(0, [_text length])];
	} else if ([command isEqualToString:@"copy:"] || [command isEqualToString:@"cut:"]) {
		if (_selected.length == 0 || [_host _isSecureText])
			return;
		[[UIPasteboard generalPasteboard] setString:[[_text string] substringWithRange:_selected]];
		_typing = nil;
		if ([command isEqualToString:@"cut:"])
			[self _userReplace:[self _smartDeleteRange:_selected] with:@"" name:@"Cut"];
	} else if ([command isEqualToString:@"paste:"]) {
		NSString *string = [[UIPasteboard generalPasteboard] string];
		if (string != nil) {
			NSRange range = _marked.location != NSNotFound ? _marked : _selected;
			_typing = nil;
			[self _userReplace:range with:[self _smartPaste:string into:range] name:@"Paste"];
		}
	}
}

@end
