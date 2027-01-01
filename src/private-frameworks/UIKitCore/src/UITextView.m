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
#import "UIInputPrivate.h"
#import "UITextEditor.h"
#import "UITextSupport.h"
#import <UIKit/UITextView.h>
#import "UIKitNibCoding.h"
#import <UIKit/UITextSelectionDisplayInteraction.h>
#import <UIKit/UIApplication.h>

NSNotificationName const UITextViewTextDidBeginEditingNotification = @"UITextViewTextDidBeginEditingNotification";
NSNotificationName const UITextViewTextDidEndEditingNotification = @"UITextViewTextDidEndEditingNotification";
NSNotificationName const UITextViewTextDidChangeNotification = @"UITextViewTextDidChangeNotification";

@interface UITextView () <_UITextEditorHost, UIFindInteractionDelegate>
@end

/* Declared by the application services part of UIKit. */
@interface UIApplication (UITextViewOpenURL)
- (void)openURL:(NSURL *)url options:(NSDictionary *)options completionHandler:(void (^ _Nullable)(BOOL))completion;
@end

@implementation UITextView {
	_UITextEditor *_editor;
	__weak id<UITextInputDelegate> _inputDelegate;
	id<UITextInputTokenizer> _tokenizer;
	UIStandardTextCursorView *_cursor;
	UITextInputTraits *_inputTraits;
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
	BOOL _editing;
	NSDictionary *_typingAttributes;
	NSDictionary *_linkTextAttributes;
	UIFindInteraction *_findInteraction;
	/* Found text to decorate, by range. */
	NSMutableDictionary<NSValue *, NSNumber *> *_found;
	CGFloat _laidOutWidth;
	BOOL _dragSelects;
	BOOL _focusingByClick;
}

@dynamic delegate;
@synthesize textContainerInset = _textContainerInset;
@synthesize editable = _editable;
@synthesize selectable = _selectable;

- (void)_textViewInitWithContainer:(NSTextContainer *)container
{
	_editor = [[_UITextEditor alloc] initWithHost:self textContainer:container];
	_textAlignment = NSTextAlignmentNatural;
	_autocapitalizationType = UITextAutocapitalizationTypeSentences;
	_allowsNumberPadPopover = YES;
	_textContainerInset = UIEdgeInsetsMake(8, 0, 8, 0);
	_editable = YES;
	_selectable = YES;
	_found = [NSMutableDictionary dictionary];
	[self setOpaque:NO];
	[self setClipsToBounds:YES];
	[self setContentMode:UIViewContentModeRedraw];
}

- (instancetype)initWithFrame:(CGRect)frame textContainer:(NSTextContainer *)textContainer
{
	if ((self = [super initWithFrame:frame]))
		[self _textViewInitWithContainer:textContainer];
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	return [self initWithFrame:frame textContainer:nil];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _textViewInitWithContainer:nil];
	if (self != nil)
		UINibDecodeTextView(self, coder);
	return self;
}

+ (instancetype)textViewUsingTextLayoutManager:(BOOL)usingTextLayoutManager
{
	return [[self alloc] initWithFrame:CGRectZero textContainer:nil];
}

- (id<UITextViewDelegate>)_textDelegate { return (id<UITextViewDelegate>)[super delegate]; }

- (void)_updateContentSize
{
	CGFloat width = [self bounds].size.width;
	if (width <= 0)
		return;
	CGSize used = [_editor usedSize];
	[self setContentSize:CGSizeMake(width, used.height + _textContainerInset.top + _textContainerInset.bottom)];
}

- (void)_changed
{
	[_editor invalidateLayout];
	[self invalidateIntrinsicContentSize];
	[self _updateContentSize];
	[self setNeedsDisplay];
	[self _updateCursor];
}

- (NSTextContainer *)textContainer { return [_editor textContainer]; }
- (NSLayoutManager *)layoutManager { [_editor ensureLayout]; return [_editor layoutManager]; }
- (NSTextStorage *)textStorage { [_editor ensureLayout]; return [_editor textStorage]; }
- (NSTextLayoutManager *)textLayoutManager { return nil; }
- (NSString *)text { return [[_editor string] copy]; }

/* What the text has at the caret, or at the start of the selection. */
- (id)_textAttribute:(NSAttributedStringKey)key
{
	if (_typingAttributes != nil)
		return _typingAttributes[key];
	NSAttributedString *text = [_editor attributedText];
	if ([text length] == 0)
		return nil;
	NSRange selected = [_editor selectedRange];
	NSUInteger index = selected.length > 0 ? selected.location : selected.location > 0 ? selected.location - 1 : 0;
	return [text attribute:key atIndex:MIN(index, [text length] - 1) effectiveRange:NULL];
}

/* New text: a caret in the same text stays, else it goes to the end. */
- (void)_replaceText:(NSAttributedString *)text
{
	NSRange selected = [_editor selectedRange];
	BOOL same = [[_editor string] isEqualToString:[text string]];
	_typingAttributes = nil;
	[_editor setAttributedText:text];
	if (same)
		[_editor setSelectedRange:selected];
	[self _changed];
}

/* Plain text takes the font and the color at the caret of the text before it. */
- (void)setText:(NSString *)text
{
	_font = [self font];
	_textColor = [self textColor];
	[self _replaceText:[[NSAttributedString alloc] initWithString:text ?: @""]];
}

- (NSAttributedString *)attributedText
{
	NSMutableAttributedString *text = [[_editor attributedText] mutableCopy];
	NSMutableDictionary *own = [NSMutableDictionary dictionary];
	own[NSFontAttributeName] = _font;
	own[NSForegroundColorAttributeName] = _textColor;
	[own enumerateKeysAndObjectsUsingBlock:^(id key, id value, BOOL *stop) {
		[text enumerateAttribute:key inRange:NSMakeRange(0, [text length]) options:0
		              usingBlock:^(id present, NSRange range, BOOL *inner) {
			if (present == nil)
				[text addAttribute:key value:value range:range];
		}];
	}];
	return [text copy];
}

/* Text with attributes brings its own font and color, or none. Empty text leaves those of the first character that was
 * there (macOS 26.7.3, mac-probes/uikit-text-view-font.m and uikit-text-view-caret.m). */
- (void)setAttributedText:(NSAttributedString *)text
{
	if ([text length] > 0) {
		_font = nil;
		_textColor = nil;
	} else if ([[_editor string] length] > 0) {
		NSDictionary *first = [[_editor attributedText] attributesAtIndex:0 effectiveRange:NULL];
		_font = first[NSFontAttributeName] ?: _font;
		_textColor = first[NSForegroundColorAttributeName] ?: _textColor;
	}
	[self _replaceText:text ?: [[NSAttributedString alloc] init]];
}

/* All of the text takes the value, which then is the view's own. */
- (void)_removeTextAttribute:(NSAttributedStringKey)key
{
	NSMutableAttributedString *text = [[_editor attributedText] mutableCopy];
	[text removeAttribute:key range:NSMakeRange(0, [text length])];
	NSRange selected = [_editor selectedRange];
	[_editor setAttributedText:text];
	[_editor setSelectedRange:selected];
	NSMutableDictionary *typing = [_typingAttributes mutableCopy];
	[typing removeObjectForKey:key];
	_typingAttributes = typing;
}

- (UIFont *)font { return [self _textAttribute:NSFontAttributeName] ?: _font; }

- (void)setFont:(UIFont *)font
{
	[self _removeTextAttribute:NSFontAttributeName];
	_font = font;
	[self _changed];
}

- (UIColor *)textColor { return [self _textAttribute:NSForegroundColorAttributeName] ?: _textColor; }

- (void)setTextColor:(UIColor *)color
{
	[self _removeTextAttribute:NSForegroundColorAttributeName];
	_textColor = color;
	[self _changed];
}

- (NSTextAlignment)textAlignment { return _textAlignment; }
- (void)setTextAlignment:(NSTextAlignment)alignment { _textAlignment = alignment; [self _changed]; }
- (NSRange)selectedRange { return [_editor selectedRange]; }
- (void)setSelectedRange:(NSRange)range { [_editor setSelectedRange:range]; }
- (NSArray<NSValue *> *)selectedRanges { return @[ [NSValue valueWithRange:[_editor selectedRange]] ]; }

/* One selection only: the first range. */
- (void)setSelectedRanges:(NSArray<NSValue *> *)ranges
{
	if ([ranges count] > 0)
		[_editor setSelectedRange:[ranges[0] rangeValue]];
}

- (void)setTextContainerInset:(UIEdgeInsets)inset { _textContainerInset = inset; [self _changed]; }

- (NSDictionary *)typingAttributes
{
	return _typingAttributes ?: [_editor attributesAtIndex:[_editor selectedRange].location];
}

- (void)setTypingAttributes:(NSDictionary *)attributes { _typingAttributes = [attributes copy]; }
- (NSDictionary *)_typingAttributesOverride { return _typingAttributes; }

- (NSDictionary *)linkTextAttributes
{
	return _linkTextAttributes ?: @{ NSForegroundColorAttributeName :
		[UIColor colorWithRed:0 green:0.48 blue:1 alpha:1] };
}

- (void)setLinkTextAttributes:(NSDictionary *)attributes { _linkTextAttributes = [attributes copy]; [self _changed]; }
- (void)setDataDetectorTypes:(UIDataDetectorTypes)types { _dataDetectorTypes = types; [self _changed]; }
- (void)setEditable:(BOOL)editable { _editable = editable; [self _changed]; }
- (void)setBorderStyle:(UITextViewBorderStyle)style { _borderStyle = style; [self setNeedsDisplay]; }
- (BOOL)isWritingToolsActive { return NO; }
- (UIWritingToolsCoordinator *)writingToolsCoordinator { return nil; }
- (Class)subclassForWritingToolsCoordinator { return Nil; }

/* The saved selection and scroll position. */
- (id)interactionState
{
	return @{ @"selection" : [NSValue valueWithRange:[_editor selectedRange]],
		  @"offset" : [NSValue valueWithPoint:NSPointFromCGPoint([self contentOffset])] };
}

- (void)setInteractionState:(id)state
{
	if (![state isKindOfClass:[NSDictionary class]])
		return;
	[_editor setSelectedRange:[state[@"selection"] rangeValue]];
	[self setContentOffset:NSPointToCGPoint([state[@"offset"] pointValue])];
}

- (void)drawTextHighlightBackgroundForTextRange:(NSTextRange *)textRange origin:(CGPoint)origin {}

- (void)scrollRangeToVisible:(NSRange)range
{
	if (range.location == NSNotFound)
		return;
	CGRect rect = [_editor caretRectForIndex:range.location];
	if (range.length > 0)
		rect = CGRectUnion(rect, [_editor caretRectForIndex:NSMaxRange(range)]);
	CGPoint origin = [self _textOrigin];
	[self scrollRectToVisible:CGRectOffset(rect, origin.x, origin.y) animated:NO];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGFloat width = [self bounds].size.width;
	if (width != _laidOutWidth) {
		_laidOutWidth = width;
		[_editor invalidateLayout];
		[self _updateContentSize];
		[self setNeedsDisplay];
	}
	[self _updateCursor];
}

- (void)setBounds:(CGRect)bounds
{
	CGRect old = [self bounds];
	[super setBounds:bounds];
	if (!CGPointEqualToPoint(old.origin, bounds.origin))
		[self setNeedsDisplay];
}

- (CGSize)sizeThatFits:(CGSize)size
{
	CGSize used = [_editor usedSize];
	return CGSizeMake(size.width, used.height + _textContainerInset.top + _textContainerInset.bottom);
}

/* Without scrolling, the view is as tall as its text. */
- (CGSize)intrinsicContentSize
{
	if ([self isScrollEnabled])
		return CGSizeMake(UIViewNoIntrinsicMetric, UIViewNoIntrinsicMetric);
	return CGSizeMake(UIViewNoIntrinsicMetric, [self sizeThatFits:[self bounds].size].height);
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
	return CGPointMake(_textContainerInset.left, _textContainerInset.top);
}

- (BOOL)_shouldChangeTextInRange:(NSRange)range replacement:(NSString *)text
{
	if (!_editable)
		return NO;
	if ([[self _textDelegate] respondsToSelector:@selector(textView:shouldChangeTextInRange:replacementText:)])
		return [[self _textDelegate] textView:self shouldChangeTextInRange:range replacementText:text];
	return YES;
}

- (void)_textDidChangeByUser
{
	[_inputDelegate textDidChange:self];
	[self invalidateIntrinsicContentSize];
	[self _updateContentSize];
	[self setNeedsDisplay];
	if ([[self _textDelegate] respondsToSelector:@selector(textViewDidChange:)])
		[[self _textDelegate] textViewDidChange:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidChangeNotification object:self];
}

- (void)_textStorageDidChangeExternally
{
	[self invalidateIntrinsicContentSize];
	[self _updateContentSize];
	[self setNeedsDisplay];
	[self setNeedsLayout];
}

- (void)_selectionDidChange
{
	/* Typing attributes last until the selection moves. */
	_typingAttributes = nil;
	[self setNeedsDisplay];
	[self _updateCursor];
	if (_editing)
		[self scrollRangeToVisible:NSMakeRange(NSMaxRange([_editor selectedRange]), 0)];
	[_inputDelegate selectionDidChange:self];
	if ([[self _textDelegate] respondsToSelector:@selector(textViewDidChangeSelection:)])
		[[self _textDelegate] textViewDidChangeSelection:self];
}

- (void)_insertNewline { [_editor insertText:@"\n"]; }
- (BOOL)_showsCursor { return _editing; }

- (BOOL)canBecomeFirstResponder
{
	if (!_editable && !_selectable)
		return NO;
	if (_editable && [[self _textDelegate] respondsToSelector:@selector(textViewShouldBeginEditing:)])
		return [[self _textDelegate] textViewShouldBeginEditing:self];
	return YES;
}

- (BOOL)canResignFirstResponder
{
	if (_editing && !_UIKitForcingEndEditing
	    && [[self _textDelegate] respondsToSelector:@selector(textViewShouldEndEditing:)])
		return [[self _textDelegate] textViewShouldEndEditing:self];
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
	if (_clearsOnInsertion)
		[_editor setSelectedRange:NSMakeRange(0, [[_editor string] length])];
	/* Focus from the program shows where typing will go; a click places the
	 * caret where it already is visible. */
	if (!_focusingByClick)
		[self scrollRangeToVisible:NSMakeRange(NSMaxRange([_editor selectedRange]), 0)];
	[self setNeedsDisplay];
	[self _updateCursor];
	if ([[self _textDelegate] respondsToSelector:@selector(textViewDidBeginEditing:)])
		[[self _textDelegate] textViewDidBeginEditing:self];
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
	[self _updateCursor];
	if ([[self _textDelegate] respondsToSelector:@selector(textViewDidEndEditing:)])
		[[self _textDelegate] textViewDidEndEditing:self];
	[[NSNotificationCenter defaultCenter] postNotificationName:UITextViewTextDidEndEditingNotification object:self];
	return YES;
}

#pragma mark - Links and detected data

- (void)_decorateShownText:(NSMutableAttributedString *)shown
{
	NSRange all = NSMakeRange(0, [shown length]);
	/* Detection applies only to text that cannot be edited. */
	if (!_editable && _dataDetectorTypes != UIDataDetectorTypeNone && all.length > 0) {
		NSTextCheckingTypes types = 0;
		if (_dataDetectorTypes & UIDataDetectorTypeLink)
			types |= NSTextCheckingTypeLink;
		if (_dataDetectorTypes & UIDataDetectorTypePhoneNumber)
			types |= NSTextCheckingTypePhoneNumber;
		if (_dataDetectorTypes & UIDataDetectorTypeAddress)
			types |= NSTextCheckingTypeAddress;
		if (_dataDetectorTypes & UIDataDetectorTypeCalendarEvent)
			types |= NSTextCheckingTypeDate;
		NSDataDetector *detector = types != 0 ? [NSDataDetector dataDetectorWithTypes:types error:NULL] : nil;
		for (NSTextCheckingResult *match in [detector matchesInString:[shown string] options:0 range:all]) {
			NSURL *url = [match resultType] == NSTextCheckingTypeLink ? [match URL] : nil;
			if ([match resultType] == NSTextCheckingTypePhoneNumber)
				url = [NSURL URLWithString:[@"tel:" stringByAppendingString:
					[[match phoneNumber] stringByReplacingOccurrencesOfString:@" " withString:@""]]];
			if (url != nil && [shown attribute:NSLinkAttributeName atIndex:[match range].location effectiveRange:NULL] == nil)
				[shown addAttribute:NSLinkAttributeName value:url range:[match range]];
		}
	}
	[shown enumerateAttribute:NSLinkAttributeName inRange:all options:0
			usingBlock:^(id link, NSRange range, BOOL *stop) {
		if (link != nil)
			[shown addAttributes:[self linkTextAttributes] range:range];
	}];
}

/* The link, attachment or tag under point, in the view's coordinates. */
- (UITextItem *)_textItemAtPoint:(CGPoint)point
{
	[_editor ensureLayout];
	NSTextStorage *shown = [_editor textStorage];
	if ([shown length] == 0)
		return nil;
	CGPoint origin = [self _textOrigin];
	NSLayoutManager *manager = [_editor layoutManager];
	NSPoint in = NSMakePoint(point.x - origin.x, point.y - origin.y);
	NSUInteger glyph = [manager glyphIndexForPoint:in inTextContainer:[_editor textContainer]];
	CGRect box = NSRectToCGRect([manager boundingRectForGlyphRange:NSMakeRange(glyph, 1)
							inTextContainer:[_editor textContainer]]);
	if (!CGRectContainsPoint(box, NSPointToCGPoint(in)))
		return nil;
	NSUInteger index = [manager characterIndexForGlyphAtIndex:glyph];
	if (index >= [shown length])
		return nil;
	NSRange range;
	id link = [shown attribute:NSLinkAttributeName atIndex:index effectiveRange:&range];
	if (link != nil) {
		NSURL *url = [link isKindOfClass:[NSURL class]] ? link : [NSURL URLWithString:[link description]];
		return [[UITextItem alloc] _initWithType:UITextItemContentTypeLink range:range link:url
					      attachment:nil tag:nil];
	}
	id attachment = [shown attribute:NSAttachmentAttributeName atIndex:index effectiveRange:&range];
	if (attachment != nil)
		return [[UITextItem alloc] _initWithType:UITextItemContentTypeTextAttachment range:range link:nil
					      attachment:attachment tag:nil];
	id tag = [shown attribute:UITextItemTagAttributeName atIndex:index effectiveRange:&range];
	if (tag != nil)
		return [[UITextItem alloc] _initWithType:UITextItemContentTypeTag range:range link:nil
					      attachment:nil tag:tag];
	return nil;
}

/* A tap on an item of text that is not being edited runs its primary action. */
- (BOOL)_activateTextItemAtPoint:(CGPoint)point
{
	UITextItem *item = [self _textItemAtPoint:point];
	if (item == nil)
		return NO;
	id<UITextViewDelegate> delegate = [self _textDelegate];
	NSURL *url = [item link];
	UIAction *action = [UIAction actionWithHandler:^(UIAction *ignored) {
		UIApplication *application = [UIApplication sharedApplication];
		if (url != nil && [application respondsToSelector:@selector(openURL:options:completionHandler:)])
			[application openURL:url options:@{} completionHandler:nil];
	}];
	if ([delegate respondsToSelector:@selector(textView:primaryActionForTextItem:defaultAction:)]) {
		action = [delegate textView:self primaryActionForTextItem:item defaultAction:action];
	} else if (url != nil && [delegate respondsToSelector:@selector(textView:shouldInteractWithURL:inRange:interaction:)]) {
		if (![delegate textView:self shouldInteractWithURL:url inRange:[item range]
			    interaction:UITextItemInteractionInvokeDefaultAction])
			action = nil;
	} else if ([item textAttachment] != nil
		   && [delegate respondsToSelector:@selector(textView:shouldInteractWithTextAttachment:inRange:interaction:)]) {
		if (![delegate textView:self shouldInteractWithTextAttachment:[item textAttachment] inRange:[item range]
			    interaction:UITextItemInteractionInvokeDefaultAction])
			action = nil;
	}
	[action performWithSender:self target:nil];
	return YES;
}

#pragma mark - Text attributes

- (void)_toggleTrait:(UIFontDescriptorSymbolicTraits)trait
{
	if (!_allowsEditingTextAttributes || !_editable)
		return;
	NSRange range = [_editor selectedRange];
	NSMutableDictionary *attributes = [[self typingAttributes] mutableCopy];
	UIFont *font = attributes[NSFontAttributeName];
	if ([font respondsToSelector:@selector(_wrappedFont)] == NO && font != nil)
		return;
	font = font ?: [UIFont systemFontOfSize:12];
	UIFontDescriptorSymbolicTraits traits = [[font fontDescriptor] symbolicTraits] ^ trait;
	UIFontDescriptor *descriptor = (UIFontDescriptor *)[[font fontDescriptor] fontDescriptorWithSymbolicTraits:traits];
	UIFont *changed = descriptor != nil ? [UIFont fontWithDescriptor:descriptor size:[font pointSize]] : nil;
	if (changed == nil)
		return;
	if (range.length > 0)
		[_editor addAttribute:NSFontAttributeName value:changed range:range];
	else {
		attributes[NSFontAttributeName] = changed;
		[self setTypingAttributes:attributes];
	}
	[self setNeedsDisplay];
}

- (void)toggleBoldface:(id)sender { [self _toggleTrait:UIFontDescriptorTraitBold]; }
- (void)toggleItalics:(id)sender { [self _toggleTrait:UIFontDescriptorTraitItalic]; }

- (void)toggleUnderline:(id)sender
{
	if (!_allowsEditingTextAttributes || !_editable)
		return;
	NSRange range = [_editor selectedRange];
	NSMutableDictionary *attributes = [[self typingAttributes] mutableCopy];
	BOOL on = [attributes[NSUnderlineStyleAttributeName] integerValue] == 0;
	if (range.length > 0) {
		[_editor addAttribute:NSUnderlineStyleAttributeName value:on ? @1 : @0 range:range];
	} else {
		attributes[NSUnderlineStyleAttributeName] = on ? @1 : @0;
		[self setTypingAttributes:attributes];
	}
	[self setNeedsDisplay];
}

- (void)updateTextAttributesWithConversionHandler:(NS_NOESCAPE UITextAttributesConversionHandler)handler
{
	NSRange range = [_editor selectedRange];
	NSDictionary *changed = handler([self typingAttributes]);
	if (range.length == 0) {
		[self setTypingAttributes:changed];
		return;
	}
	[changed enumerateKeysAndObjectsUsingBlock:^(id key, id value, BOOL *stop) {
		[_editor addAttribute:key value:value range:range];
	}];
	[self setNeedsDisplay];
}

#pragma mark - Find and replace

- (void)setFindInteractionEnabled:(BOOL)enabled
{
	_findInteractionEnabled = enabled;
	if (enabled && _findInteraction == nil) {
		_findInteraction = [[UIFindInteraction alloc] initWithSessionDelegate:self];
		[self addInteraction:_findInteraction];
	} else if (!enabled && _findInteraction != nil) {
		[self removeInteraction:_findInteraction];
		_findInteraction = nil;
	}
}

- (UIFindInteraction *)findInteraction { return _findInteraction; }

- (UIFindSession *)findInteraction:(UIFindInteraction *)interaction sessionForView:(UIView *)view
{
	return [[UITextSearchingFindSession alloc] initWithSearchableObject:self];
}

- (void)find:(id)sender { [_findInteraction presentFindNavigatorShowingReplace:NO]; }
- (void)findAndReplace:(id)sender { [_findInteraction presentFindNavigatorShowingReplace:YES]; }
- (void)findNext:(id)sender { [_findInteraction findNext]; }
- (void)findPrevious:(id)sender { [_findInteraction findPrevious]; }

- (BOOL)supportsTextReplacement { return _editable; }

- (NSComparisonResult)compareFoundRange:(UITextRange *)foundRange toRange:(UITextRange *)toRange
			     inDocument:(UITextSearchDocumentIdentifier)document
{
	return [self comparePosition:[foundRange start] toPosition:[toRange start]];
}

- (void)performTextSearchWithQueryString:(NSString *)query usingOptions:(UITextSearchOptions *)options
			resultAggregator:(id<UITextSearchAggregator>)aggregator
{
	NSString *string = [_editor string];
	NSCharacterSet *word = [NSCharacterSet alphanumericCharacterSet];
	NSRange rest = NSMakeRange(0, [string length]);
	while ([query length] > 0) {
		NSRange found = [string rangeOfString:query options:[options stringCompareOptions] & ~NSBackwardsSearch
						range:rest];
		if (found.location == NSNotFound || found.length == 0)
			break;
		rest = NSMakeRange(NSMaxRange(found), [string length] - NSMaxRange(found));
		BOOL startsWord = found.location == 0
			|| ![word characterIsMember:[string characterAtIndex:found.location - 1]];
		BOOL endsWord = NSMaxRange(found) == [string length]
			|| ![word characterIsMember:[string characterAtIndex:NSMaxRange(found)]];
		if ([options wordMatchMethod] == UITextSearchMatchMethodStartsWith && !startsWord)
			continue;
		if ([options wordMatchMethod] == UITextSearchMatchMethodFullWord && !(startsWord && endsWord))
			continue;
		[aggregator foundRange:[_UITextRange rangeWithRange:found] forSearchString:query inDocument:nil];
	}
	[aggregator finishedSearching];
}

- (void)decorateFoundTextRange:(UITextRange *)range inDocument:(UITextSearchDocumentIdentifier)document
		    usingStyle:(UITextSearchFoundTextStyle)style
{
	NSValue *key = [NSValue valueWithRange:[(_UITextRange *)range range]];
	if (style == UITextSearchFoundTextStyleNormal)
		[_found removeObjectForKey:key];
	else
		_found[key] = @(style);
	[self setNeedsDisplay];
}

- (void)clearAllDecoratedFoundText
{
	[_found removeAllObjects];
	[self setNeedsDisplay];
}

- (NSArray<NSDictionary *> *)_textHighlights
{
	NSMutableArray *highlights = [NSMutableArray array];
	[_found enumerateKeysAndObjectsUsingBlock:^(NSValue *range, NSNumber *style, BOOL *stop) {
		BOOL current = [style integerValue] == UITextSearchFoundTextStyleHighlighted;
		[highlights addObject:@{ @"range" : range, @"color" :
			current ? [UIColor colorWithRed:1 green:0.8 blue:0 alpha:1]
				: [UIColor colorWithRed:1 green:0.95 blue:0.6 alpha:1] }];
	}];
	return highlights;
}

- (void)replaceFoundTextInRange:(UITextRange *)range inDocument:(UITextSearchDocumentIdentifier)document
		       withText:(NSString *)replacementText
{
	NSRange r = [(_UITextRange *)range range];
	if (![self _shouldChangeTextInRange:r replacement:replacementText])
		return;
	[_editor replaceRange:r withString:replacementText];
	[_found removeAllObjects];
	[self _textDidChangeByUser];
}

- (void)scrollRangeToVisible:(UITextRange *)range inDocument:(UITextSearchDocumentIdentifier)document
{
	[self scrollRangeToVisible:[(_UITextRange *)range range]];
}

#pragma mark - Touches

- (NSUInteger)_indexForTouch:(UITouch *)touch
{
	CGPoint point = [touch locationInView:self];
	CGPoint origin = [self _textOrigin];
	return [_editor indexForPoint:CGPointMake(point.x - origin.x, point.y - origin.y)];
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UITouch *touch = [touches anyObject];
	if (!_editable && [self _activateTextItemAtPoint:[touch locationInView:self]])
		return;
	BOOL wasFirst = [self isFirstResponder];
	_focusingByClick = YES;
	BOOL focused = [self becomeFirstResponder];
	_focusingByClick = NO;
	if (focused)
		[_editor selectAtIndex:[self _indexForTouch:touch] clicks:[touch tapCount]
				extend:wasFirst && ([event modifierFlags] & UIKeyModifierShift) != 0];
	_dragSelects = [touch tapCount] < 2 && ([event modifierFlags] & UIKeyModifierShift) == 0;
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if (![self isFirstResponder] || !_dragSelects)
		return;
	NSRange selected = [_editor selectedRange];
	NSUInteger index = [self _indexForTouch:[touches anyObject]];
	NSUInteger anchor = index < selected.location ? NSMaxRange(selected) : selected.location;
	[_editor setSelectedRange:NSMakeRange(MIN(anchor, index), MAX(anchor, index) - MIN(anchor, index))];
}

- (void)drawRect:(CGRect)rect
{
	if (_borderStyle == UITextViewBorderStyleRoundedRect) {
		CGContextRef context = UIGraphicsGetCurrentContext();
		CGPathRef path = CGPathCreateWithRoundedRect(CGRectInset([self bounds], 0.5, 0.5), 6, 6, NULL);
		CGContextSetRGBStrokeColor(context, 0.8, 0.8, 0.8, 1);
		CGContextAddPath(context, path);
		CGContextStrokePath(context);
		CGPathRelease(path);
	}
	[_editor drawWithCaret:_editing];
}

/* QUIRK: the paging keys scroll the view by 0.8 of its visible height and leave
 * the caret.  Not documented.  Evidence: black-box observation on macOS 26.7.3
 * (tier 2).  Test: tests/src/uikit_input_text.m */
- (BOOL)_scrollTextByCommand:(NSString *)command
{
	CGPoint offset = [self contentOffset];
	UIEdgeInsets inset = [self adjustedContentInset];
	CGFloat page = ([self bounds].size.height - inset.top - inset.bottom) * 0.8;
	if ([command isEqualToString:@"scrollPageUp:"])
		offset.y -= page;
	else if ([command isEqualToString:@"scrollPageDown:"])
		offset.y += page;
	else if ([command isEqualToString:@"scrollToBeginningOfDocument:"])
		offset.y = -CGFLOAT_MAX;
	else if ([command isEqualToString:@"scrollToEndOfDocument:"])
		offset.y = CGFLOAT_MAX;
	else
		return NO;
	CGFloat top = -inset.top;
	CGFloat bottom = MAX(top, [self contentSize].height + inset.bottom - [self bounds].size.height);
	offset.y = MIN(MAX(offset.y, top), bottom);
	[self setContentOffset:offset animated:YES];
	return YES;
}

#include "UITextInputMethods.inc"

@end
