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
#import "UITextSupport.h"
#import <UIKit/UITextInputSupport.h>

NSNotificationName const UITextInputCurrentInputModeDidChangeNotification = @"UITextInputCurrentInputModeDidChangeNotification";
NSString *const UITextInputTextBackgroundColorKey = @"NSBackgroundColor";
NSString *const UITextInputTextColorKey = @"NSColor";
NSString *const UITextInputTextFontKey = @"NSFont";

/* The document of a text input as one string; positions are offsets from the
 * start of the document. */
static NSString *documentText(id<UITextInput> input)
{
	UITextRange *all = [input textRangeFromPosition:[input beginningOfDocument] toPosition:[input endOfDocument]];
	return all != nil ? [input textInRange:all] ?: @"" : @"";
}

static BOOL isForward(UITextDirection direction)
{
	return direction == UITextStorageDirectionForward || direction == UITextLayoutDirectionRight
	       || direction == UITextLayoutDirectionDown;
}

/* The units of the given granularity, in order. */
static NSArray<NSValue *> *unitsOfText(id<UITextInput> input, NSString *text, UITextGranularity granularity)
{
	NSMutableArray<NSValue *> *units = [NSMutableArray array];
	NSUInteger length = [text length];
	if (length == 0)
		return units;
	if (granularity == UITextGranularityDocument)
		return @[ [NSValue valueWithRange:NSMakeRange(0, length)] ];
	if (granularity == UITextGranularityLine) {
		/* Lines are where the layout broke them: a change of caret height. */
		NSUInteger start = 0;
		CGFloat y = CGFLOAT_MAX;
		for (NSUInteger i = 0; i <= length; i++) {
			UITextPosition *p = [input positionFromPosition:[input beginningOfDocument] offset:i];
			CGFloat here = p != nil ? [input caretRectForPosition:p].origin.y : y;
			if (y == CGFLOAT_MAX)
				y = here;
			BOOL hard = i > 0 && [text characterAtIndex:i - 1] == '\n';
			if (i > start && (hard || fabs(here - y) > 0.5 || i == length)) {
				[units addObject:[NSValue valueWithRange:NSMakeRange(start, i - start)]];
				start = i;
				y = here;
			}
		}
		return units;
	}
	NSStringEnumerationOptions options =
		granularity == UITextGranularityWord ? NSStringEnumerationByWords
		: granularity == UITextGranularitySentence ? NSStringEnumerationBySentences
		: granularity == UITextGranularityParagraph ? NSStringEnumerationByParagraphs
		: NSStringEnumerationByComposedCharacterSequences;
	[text enumerateSubstringsInRange:NSMakeRange(0, length) options:options
			      usingBlock:^(NSString *piece, NSRange range, NSRange enclosing, BOOL *stop) {
		/* A sentence or paragraph ends before its newline. */
		NSRange unit = range;
		while (unit.length > 1 && [[NSCharacterSet newlineCharacterSet]
			       characterIsMember:[text characterAtIndex:NSMaxRange(unit) - 1]])
			unit.length--;
		[units addObject:[NSValue valueWithRange:unit]];
	}];
	return units;
}

@implementation UITextInputStringTokenizer {
	__weak UIResponder<UITextInput> *_input;
}

- (instancetype)initWithTextInput:(UIResponder<UITextInput> *)textInput
{
	if ((self = [super init]))
		_input = textInput;
	return self;
}

- (NSUInteger)_offset:(UITextPosition *)position
{
	return [_input offsetFromPosition:[_input beginningOfDocument] toPosition:position];
}

- (UITextPosition *)_position:(NSUInteger)offset
{
	return [_input positionFromPosition:[_input beginningOfDocument] offset:offset];
}

/* The unit holding offset when looking in direction: forward includes its
 * start, backward its end. */
- (NSRange)_unit:(UITextGranularity)granularity at:(NSUInteger)offset direction:(UITextDirection)direction
{
	BOOL forward = isForward(direction);
	for (NSValue *value in unitsOfText(_input, documentText(_input), granularity)) {
		NSRange unit = [value rangeValue];
		if (forward ? (offset >= unit.location && offset < NSMaxRange(unit))
			    : (offset > unit.location && offset <= NSMaxRange(unit)))
			return unit;
	}
	return NSMakeRange(NSNotFound, 0);
}

- (UITextRange *)rangeEnclosingPosition:(UITextPosition *)position withGranularity:(UITextGranularity)granularity
			    inDirection:(UITextDirection)direction
{
	NSRange unit = [self _unit:granularity at:[self _offset:position] direction:direction];
	if (unit.location == NSNotFound)
		return nil;
	return [_input textRangeFromPosition:[self _position:unit.location] toPosition:[self _position:NSMaxRange(unit)]];
}

- (BOOL)isPosition:(UITextPosition *)position atBoundary:(UITextGranularity)granularity
       inDirection:(UITextDirection)direction
{
	NSUInteger offset = [self _offset:position];
	for (NSValue *value in unitsOfText(_input, documentText(_input), granularity)) {
		NSRange unit = [value rangeValue];
		if (offset == (isForward(direction) ? NSMaxRange(unit) : unit.location))
			return YES;
	}
	return NO;
}

/* The next edge of a unit, start or end, beyond the position; as observed in a
 * Mac Catalyst process on macOS 27.3. */
- (UITextPosition *)positionFromPosition:(UITextPosition *)position toBoundary:(UITextGranularity)granularity
			     inDirection:(UITextDirection)direction
{
	NSUInteger offset = [self _offset:position];
	BOOL forward = isForward(direction);
	NSUInteger best = NSNotFound;
	for (NSValue *value in unitsOfText(_input, documentText(_input), granularity)) {
		NSRange unit = [value rangeValue];
		NSUInteger edges[2] = { unit.location, NSMaxRange(unit) };
		for (int i = 0; i < 2; i++) {
			if (forward ? edges[i] > offset && (best == NSNotFound || edges[i] < best)
				    : edges[i] < offset && (best == NSNotFound || edges[i] > best))
				best = edges[i];
		}
	}
	return best != NSNotFound ? [self _position:best] : nil;
}

- (BOOL)isPosition:(UITextPosition *)position withinTextUnit:(UITextGranularity)granularity
       inDirection:(UITextDirection)direction
{
	return [self _unit:granularity at:[self _offset:position] direction:direction].location != NSNotFound;
}

@end

@implementation UITextPlaceholder {
	@public
	NSArray<UITextSelectionRect *> *_rects;
}
- (NSArray<UITextSelectionRect *> *)rects { return _rects ?: @[]; }
@end

@implementation UIDictationPhrase {
	NSString *_text;
	NSArray<NSString *> *_alternatives;
}
- (NSString *)text { return _text ?: @""; }
- (NSArray<NSString *> *)alternativeInterpretations { return _alternatives; }
@end

@implementation UITextInputAssistantItem

- (instancetype)init
{
	if ((self = [super init])) {
		_allowsHidingShortcuts = YES;
		_leadingBarButtonGroups = @[];
		_trailingBarButtonGroups = @[];
	}
	return self;
}

@end

/* The one input mode of a Mac: the user's first preferred language. */
@implementation UITextInputMode {
	NSString *_language;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)_initWithLanguage:(NSString *)language
{
	if ((self = [super init]))
		_language = [language copy];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self _initWithLanguage:[coder decodeObjectOfClass:[NSString class] forKey:@"primaryLanguage"]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_language forKey:@"primaryLanguage"];
}

- (NSString *)primaryLanguage { return _language; }

+ (NSArray<UITextInputMode *> *)activeInputModes
{
	static NSArray<UITextInputMode *> *modes;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSString *language = [[NSLocale preferredLanguages] firstObject] ?: @"en-US";
		modes = @[ [[UITextInputMode alloc] _initWithLanguage:language] ];
	});
	return modes;
}

+ (UITextInputMode *)currentInputMode { return [[self activeInputModes] firstObject]; }

@end

@implementation UITextInputPasswordRules {
	NSString *_descriptor;
}

+ (BOOL)supportsSecureCoding { return YES; }

+ (instancetype)passwordRulesWithDescriptor:(NSString *)descriptor
{
	UITextInputPasswordRules *rules = [[self alloc] init];
	rules->_descriptor = [descriptor copy];
	return rules;
}

- (NSString *)passwordRulesDescriptor { return _descriptor; }
- (id)copyWithZone:(NSZone *)zone { return self; }
- (void)encodeWithCoder:(NSCoder *)coder { [coder encodeObject:_descriptor forKey:@"passwordRulesDescriptor"]; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init]))
		_descriptor = [[coder decodeObjectOfClass:[NSString class] forKey:@"passwordRulesDescriptor"] copy];
	return self;
}

@end

/* No pencil or dictation input is expected.  Catalyst on macOS 27.3 also
 * answers NO for the hardware keyboard. */
@implementation UITextInputContext

+ (instancetype)current
{
	static UITextInputContext *context;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		context = [[self alloc] init];
	});
	return context;
}

@end

@implementation UIResponder (UITextInputContext)

- (__kindof UIView *)inputView { return nil; }
- (__kindof UIView *)inputAccessoryView { return nil; }
- (UIInputViewController *)inputViewController { return nil; }
- (UIInputViewController *)inputAccessoryViewController { return nil; }
- (NSString *)textInputContextIdentifier { return nil; }
- (void)reloadInputViews {}
+ (void)clearTextInputContextIdentifier:(NSString *)identifier {}
/* There is no camera text capture to offer. */
- (void)captureTextFromCamera:(id)sender {}
- (UIEditingInteractionConfiguration)editingInteractionConfiguration { return UIEditingInteractionConfigurationDefault; }

- (UITextInputAssistantItem *)inputAssistantItem
{
	UITextInputAssistantItem *item = objc_getAssociatedObject(self, @selector(inputAssistantItem));
	if (item == nil) {
		item = [[UITextInputAssistantItem alloc] init];
		objc_setAssociatedObject(self, @selector(inputAssistantItem), item, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return item;
}

- (UITextInputMode *)textInputMode { return [UITextInputMode currentInputMode]; }

@end

BOOL _UIKitForcingEndEditing = NO;

static UIView *firstResponderIn(UIView *view)
{
	if ([view isFirstResponder])
		return view;
	for (UIView *child in [view subviews]) {
		UIView *found = firstResponderIn(child);
		if (found != nil)
			return found;
	}
	return nil;
}

@implementation UIView (UIViewEndEditing)

/* With force, the responder resigns even if its delegate would refuse. */
- (BOOL)endEditing:(BOOL)force
{
	UIView *responder = firstResponderIn(self);
	if (responder == nil)
		return YES;
	BOOL previous = _UIKitForcingEndEditing;
	_UIKitForcingEndEditing = force;
	BOOL resigned = [responder resignFirstResponder];
	_UIKitForcingEndEditing = previous;
	return resigned;
}

@end
