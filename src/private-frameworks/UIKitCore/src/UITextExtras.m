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

#import "UITextSupport.h"
#import <UIKit/UITextExtras.h>

NSAttributedStringKey const UITextItemTagAttributeName = @"UITextItemTagAttribute";

#pragma mark - Text items

@implementation UITextItem

- (instancetype)_initWithType:(UITextItemContentType)type range:(NSRange)range link:(NSURL *)link
		   attachment:(NSTextAttachment *)attachment tag:(NSString *)tag
{
	if ((self = [super init])) {
		_contentType = type;
		_range = range;
		_link = link;
		_textAttachment = attachment;
		_tagIdentifier = [tag copy];
	}
	return self;
}

@end

@implementation UITextItemMenuPreview {
	UIView *_view;
}
+ (instancetype)defaultPreview { return [[self alloc] init]; }
- (instancetype)initWithView:(UIView *)view
{
	if ((self = [super init]))
		_view = view;
	return self;
}
@end

@implementation UITextItemMenuConfiguration {
	UIMenu *_menu;
	UITextItemMenuPreview *_preview;
}
+ (instancetype)configurationWithMenu:(UIMenu *)menu
{
	return [self configurationWithPreview:[UITextItemMenuPreview defaultPreview] menu:menu];
}
+ (instancetype)configurationWithPreview:(UITextItemMenuPreview *)preview menu:(UIMenu *)menu
{
	UITextItemMenuConfiguration *configuration = [[self alloc] init];
	configuration->_preview = preview;
	configuration->_menu = menu;
	return configuration;
}
- (UIMenu *)_menu { return _menu; }
@end

#pragma mark - Writing Tools

/* Writing Tools is not part of Darling: it reports itself unavailable, never
 * leaves the inactive state and asks its delegate for nothing. */
@implementation UIWritingToolsCoordinator {
	__weak id<UIWritingToolsCoordinatorDelegate> _delegate;
	__weak UIView *_view;
}

+ (BOOL)isWritingToolsAvailable { return NO; }

- (instancetype)initWithDelegate:(id<UIWritingToolsCoordinatorDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (id<UIWritingToolsCoordinatorDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }
- (UIWritingToolsCoordinatorState)state { return UIWritingToolsCoordinatorStateInactive; }
- (UIWritingToolsBehavior)behavior { return UIWritingToolsBehaviorNone; }
- (UIWritingToolsResultOptions)resultOptions { return UIWritingToolsResultDefault; }
- (void)stopWritingTools {}
- (void)updateRange:(NSRange)range withText:(NSAttributedString *)replacementText
	     reason:(UIWritingToolsCoordinatorTextUpdateReason)reason forContextWithIdentifier:(NSUUID *)contextID {}
- (void)updateForReflowedTextInContextWithIdentifier:(NSUUID *)contextID {}

@end

@implementation UIWritingToolsCoordinatorContext

- (instancetype)initWithAttributedString:(NSAttributedString *)attributedString range:(NSRange)range
{
	if ((self = [super init])) {
		_attributedString = [attributedString copy];
		_range = range;
		_resolvedRange = range;
		_identifier = [NSUUID UUID];
	}
	return self;
}

@end

@implementation UIWritingToolsCoordinatorAnimationParameters
@end

#pragma mark - Text formatting

@implementation UITextFormattingCoordinator {
	__weak UIWindowScene *_scene;
	NSDictionary *_attributes;
}

+ (instancetype)textFormattingCoordinatorForWindowScene:(UIWindowScene *)windowScene
{
	UITextFormattingCoordinator *coordinator = objc_getAssociatedObject(windowScene, @selector(initWithWindowScene:));
	if (coordinator == nil) {
		coordinator = [[self alloc] initWithWindowScene:windowScene];
		objc_setAssociatedObject(windowScene, @selector(initWithWindowScene:), coordinator,
					 OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return coordinator;
}

- (instancetype)initWithWindowScene:(UIWindowScene *)windowScene
{
	if ((self = [super init]))
		_scene = windowScene;
	return self;
}

+ (BOOL)isFontPanelVisible { return [UIMHTextServices isFontPanelVisible]; }

/* The font panel changes the selection of the first responder through the
 * coordinator's delegate, or through the text view itself. */
- (void)_fontPanelChanged
{
	id current = _attributes[NSFontAttributeName];
	UITextAttributesConversionHandler convert = ^(NSDictionary *attributes) {
		NSMutableDictionary *result = [attributes mutableCopy];
		id font = attributes[NSFontAttributeName] ?: current;
		if ([font respondsToSelector:@selector(_wrappedFont)])
			font = [font _wrappedFont];
		id changed = [UIMHTextServices convertFont:font];
		if (changed != nil)
			result[NSFontAttributeName] = changed;
		return (NSDictionary *)result;
	};
	if (_delegate != nil) {
		[_delegate updateTextAttributesWithConversionHandler:convert];
	} else {
		UIResponder *responder = _UIKitCurrentFirstResponder();
		if ([responder respondsToSelector:@selector(updateTextAttributesWithConversionHandler:)])
			[(id<UITextFormattingCoordinatorDelegate>)responder updateTextAttributesWithConversionHandler:convert];
	}
}

- (void)setSelectedAttributes:(NSDictionary<NSAttributedStringKey, id> *)attributes isMultiple:(BOOL)flag
{
	_attributes = [attributes copy];
	id font = attributes[NSFontAttributeName];
	if ([font respondsToSelector:@selector(_wrappedFont)])
		font = [font _wrappedFont];
	__weak UITextFormattingCoordinator *weakSelf = self;
	[UIMHTextServices setSelectedFont:font isMultiple:flag changeHandler:^{ [weakSelf _fontPanelChanged]; }];
}

+ (void)toggleFontPanel:(id)sender { [UIMHTextServices toggleFontPanel]; }

@end

#pragma mark - Spelling

@implementation UITextChecker

- (NSRange)rangeOfMisspelledWordInString:(NSString *)string range:(NSRange)range startingAt:(NSInteger)startingOffset
				    wrap:(BOOL)wrapFlag language:(NSString *)language
{
	NSRange end = NSMakeRange(NSNotFound, 0);
	if (startingOffset < 0 || NSMaxRange(range) > [string length])
		return end;
	NSUInteger offset = MAX((NSUInteger)startingOffset, range.location);
	for (int pass = 0; pass < 2; pass++) {
		NSUInteger limit = pass == 0 ? NSMaxRange(range) : (NSUInteger)startingOffset;
		while (offset < limit) {
			NSRange found = [UIMHTextServices misspelledRangeInString:string startingAt:offset language:language];
			if (found.location == NSNotFound || found.location < offset || found.location >= limit)
				break;
			if (![_ignoredWords containsObject:[string substringWithRange:found]])
				return found;
			offset = NSMaxRange(found);
		}
		if (!wrapFlag)
			break;
		offset = range.location;
	}
	return end;
}

- (NSArray<NSString *> *)guessesForWordRange:(NSRange)range inString:(NSString *)string language:(NSString *)language
{
	return [UIMHTextServices guessesForWordRange:range inString:string language:language];
}

- (NSArray<NSString *> *)completionsForPartialWordRange:(NSRange)range inString:(NSString *)string
					       language:(NSString *)language
{
	return [UIMHTextServices completionsForPartialWordRange:range inString:string language:language];
}

- (void)ignoreWord:(NSString *)word
{
	_ignoredWords = [(_ignoredWords ?: @[]) arrayByAddingObject:word];
}

+ (void)learnWord:(NSString *)word { [UIMHTextServices learnWord:word]; }
+ (BOOL)hasLearnedWord:(NSString *)word { return [UIMHTextServices hasLearnedWord:word]; }
+ (void)unlearnWord:(NSString *)word { [UIMHTextServices unlearnWord:word]; }
+ (NSArray<NSString *> *)availableLanguages { return [UIMHTextServices availableLanguages]; }

@end

#pragma mark - Paste control

@implementation UIPasteControlConfiguration

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_displayMode = [coder decodeIntegerForKey:@"displayMode"];
		_cornerStyle = [coder decodeIntegerForKey:@"cornerStyle"];
		_cornerRadius = [coder decodeDoubleForKey:@"cornerRadius"];
		_imagePlacement = [coder decodeIntegerForKey:@"imagePlacement"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:_displayMode forKey:@"displayMode"];
	[coder encodeInteger:_cornerStyle forKey:@"cornerStyle"];
	[coder encodeDouble:_cornerRadius forKey:@"cornerRadius"];
	[coder encodeInteger:_imagePlacement forKey:@"imagePlacement"];
}

@end

/* A button that pastes into its target.  It is drawn as a filled rounded
 * rectangle with the label "Paste"; a tap is the user's consent. */
@implementation UIPasteControl {
	__weak id _target;
}

- (instancetype)initWithConfiguration:(UIPasteControlConfiguration *)configuration
{
	if ((self = [super initWithFrame:CGRectMake(0, 0, 80, 34)])) {
		_configuration = configuration;
		[self setOpaque:NO];
		[self setContentMode:UIViewContentModeRedraw];
		[self addTarget:self action:@selector(_paste) forControlEvents:UIControlEventTouchUpInside];
	}
	return self;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [self initWithConfiguration:[[UIPasteControlConfiguration alloc] init]]))
		[self setFrame:frame];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder])) {
		_configuration = [[UIPasteControlConfiguration alloc] init];
		[self addTarget:self action:@selector(_paste) forControlEvents:UIControlEventTouchUpInside];
	}
	return self;
}

- (id)target { return _target; }
- (void)setTarget:(id)target { _target = target; }
- (CGSize)intrinsicContentSize { return CGSizeMake(80, 34); }

- (void)_paste
{
	id target = _target ?: _UIKitCurrentFirstResponder();
	if ([target respondsToSelector:@selector(paste:)])
		[target performSelector:@selector(paste:) withObject:self];
}

- (void)drawRect:(CGRect)rect
{
	CGRect bounds = [self bounds];
	UIColor *fill = _configuration.baseBackgroundColor ?: [UIColor colorWithRed:0 green:0.48 blue:1 alpha:1];
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGFloat radius = _configuration.cornerRadius > 0 ? _configuration.cornerRadius : 6;
	CGPathRef path = CGPathCreateWithRoundedRect(bounds, radius, radius, NULL);
	CGContextSetFillColorWithColor(context, [fill CGColor]);
	CGContextAddPath(context, path);
	CGContextFillPath(context);
	CGPathRelease(path);
	NSDictionary *attributes = @{ NSFontAttributeName : [UIFont systemFontOfSize:15],
		NSForegroundColorAttributeName : _configuration.baseForegroundColor ?: [UIColor whiteColor] };
	CGSize size = [@"Paste" sizeWithAttributes:attributes];
	[@"Paste" drawAtPoint:CGPointMake((bounds.size.width - size.width) / 2, (bounds.size.height - size.height) / 2)
	       withAttributes:attributes];
}

@end

#pragma mark - Pencil

/* A Mac has no Apple Pencil, so the delegate is never called.  The preference
 * values are those a Catalyst process reads on macOS 27.3. */
@implementation UIPencilHoverPose
@end
@implementation UIPencilInteractionTap
@end
@implementation UIPencilInteractionSqueeze
@end

@implementation UIPencilInteraction {
	__weak UIView *_view;
}

+ (UIPencilPreferredAction)preferredTapAction { return UIPencilPreferredActionSwitchEraser; }
+ (UIPencilPreferredAction)preferredSqueezeAction { return UIPencilPreferredActionShowContextualPalette; }
+ (BOOL)prefersPencilOnlyDrawing { return NO; }
+ (BOOL)prefersHoverToolPreview { return YES; }

- (instancetype)init
{
	if ((self = [super init]))
		_enabled = YES;
	return self;
}

- (instancetype)initWithDelegate:(id<UIPencilInteractionDelegate>)delegate
{
	if ((self = [self init]))
		_delegate = delegate;
	return self;
}

- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

@end

#pragma mark - Scribble

@implementation UIScribbleInteraction {
	__weak id<UIScribbleInteractionDelegate> _delegate;
	__weak UIView *_view;
}
- (instancetype)initWithDelegate:(id<UIScribbleInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}
- (id<UIScribbleInteractionDelegate>)delegate { return _delegate; }
- (BOOL)isHandlingWriting { return NO; }
+ (BOOL)isPencilInputExpected { return NO; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }
@end

@implementation UIIndirectScribbleInteraction {
	__weak id<UIIndirectScribbleInteractionDelegate> _delegate;
	__weak UIView *_view;
}
- (instancetype)initWithDelegate:(id<UIIndirectScribbleInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}
- (id<UIIndirectScribbleInteractionDelegate>)delegate { return _delegate; }
- (BOOL)isHandlingWriting { return NO; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }
@end

#pragma mark - Input views

@implementation UIInputView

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

#pragma mark - Drag and drop of text

@implementation UITextDropProposal

- (id)copyWithZone:(NSZone *)zone
{
	UITextDropProposal *copy = [[UITextDropProposal alloc] initWithDropOperation:[self operation]];
	copy.dropAction = _dropAction;
	copy.dropProgressMode = _dropProgressMode;
	copy.useFastSameViewOperations = _useFastSameViewOperations;
	copy.dropPerformer = _dropPerformer;
	[copy setPrefersFullSizePreview:[self prefersFullSizePreview]];
	return copy;
}

@end

@implementation UITextDragPreviewRenderer {
	NSLayoutManager *_layoutManager;
	NSRange _range;
	BOOL _unify;
}

- (instancetype)initWithLayoutManager:(NSLayoutManager *)layoutManager range:(NSRange)range
{
	return [self initWithLayoutManager:layoutManager range:range unifyRects:NO];
}

- (instancetype)initWithLayoutManager:(NSLayoutManager *)layoutManager range:(NSRange)range unifyRects:(BOOL)unify
{
	if ((self = [super init])) {
		_layoutManager = layoutManager;
		_range = range;
		_unify = unify;
		NSTextContainer *container = [[layoutManager textContainers] firstObject];
		NSRange glyphs = [layoutManager glyphRangeForCharacterRange:range actualCharacterRange:NULL];
		CGRect all = NSRectToCGRect([layoutManager boundingRectForGlyphRange:glyphs inTextContainer:container]);
		_firstLineRect = _bodyRect = _lastLineRect = all;
	}
	return self;
}

- (NSLayoutManager *)layoutManager { return _layoutManager; }

- (UIImage *)image
{
	CGSize size = CGSizeMake(MAX(1, _bodyRect.size.width), MAX(1, _bodyRect.size.height));
	UIGraphicsBeginImageContextWithOptions(size, NO, 0);
	NSRange glyphs = [_layoutManager glyphRangeForCharacterRange:_range actualCharacterRange:NULL];
	[_layoutManager drawGlyphsForGlyphRange:glyphs atPoint:NSMakePoint(-_bodyRect.origin.x, -_bodyRect.origin.y)];
	UIImage *image = UIGraphicsGetImageFromCurrentImageContext();
	UIGraphicsEndImageContext();
	return image;
}

- (void)adjustFirstLineRect:(CGRect *)firstLineRect bodyRect:(CGRect *)bodyRect
	       lastLineRect:(CGRect *)lastLineRect textOrigin:(CGPoint)origin
{
	*firstLineRect = CGRectOffset(*firstLineRect, origin.x, origin.y);
	*bodyRect = CGRectOffset(*bodyRect, origin.x, origin.y);
	*lastLineRect = CGRectOffset(*lastLineRect, origin.x, origin.y);
}

@end

#pragma mark - Fonts

@implementation UIFont (UIFontWidth)

+ (UIFont *)systemFontOfSize:(CGFloat)fontSize weight:(CGFloat)weight width:(CGFloat)width
{
	UIFont *font = [UIFont systemFontOfSize:fontSize weight:weight];
	if (width == 0)
		return font;
	UIFontDescriptorSymbolicTraits traits = [[font fontDescriptor] symbolicTraits]
		| (width > 0 ? UIFontDescriptorTraitExpanded : UIFontDescriptorTraitCondensed);
	UIFontDescriptor *descriptor = (UIFontDescriptor *)[[font fontDescriptor] fontDescriptorWithSymbolicTraits:traits];
	UIFont *wide = descriptor != nil ? [UIFont fontWithDescriptor:descriptor size:fontSize] : nil;
	return wide ?: font;
}

@end
