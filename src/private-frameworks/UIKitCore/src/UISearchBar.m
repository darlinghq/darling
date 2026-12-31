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
#import "UISearchDisplayPrivate.h"
#import "UIKitPrivate.h"
#import <UIKit/UISearchBar.h>
#import <UIKit/UIButton.h>
#import "UIKitNibCoding.h"
#import <UIKit/UISegmentedControl.h>
#import <UIKit/UILabel.h>
#import "UITextSupport.h"

/* The magnifying glass at the left of a search field. */
__attribute__((visibility("hidden")))
@interface _UISearchGlassView : UIView
@end

@implementation _UISearchGlassView

- (void)drawRect:(CGRect)rect
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	CGContextSetRGBStrokeColor(context, 0.55, 0.55, 0.55, 1);
	CGContextTranslateCTM(context, 0, ([self bounds].size.height - [self bounds].size.width * 16 / 18) / 2);
	CGContextScaleCTM(context, [self bounds].size.width / 18, [self bounds].size.width / 18);
	CGContextSetLineWidth(context, 1.5);
	CGContextStrokeEllipseInRect(context, CGRectMake(3, 3, 9, 9));
	CGContextMoveToPoint(context, 11, 11);
	CGContextAddLineToPoint(context, 15, 15);
	CGContextStrokePath(context);
}

@end

@implementation UISearchToken {
@public
	UIImage *_icon;
	NSString *_text;
}

+ (UISearchToken *)tokenWithIcon:(UIImage *)icon text:(NSString *)text
{
	UISearchToken *token = [[self alloc] init];
	token->_icon = icon;
	token->_text = [text copy];
	return token;
}

@end

@implementation UISearchSuggestionItem {
	NSString *_suggestion, *_description;
	NSAttributedString *_attributed;
	UIImage *_icon;
}

@synthesize representedObject = _representedObject;

- (instancetype)_initWith:(NSString *)suggestion attributed:(NSAttributedString *)attributed
	      description:(NSString *)description icon:(UIImage *)icon
{
	if ((self = [super init])) {
		_suggestion = [suggestion copy];
		_attributed = [attributed copy];
		_description = [description copy];
		_icon = icon;
	}
	return self;
}

- (instancetype)initWithLocalizedSuggestion:(NSString *)suggestion
{
	return [self _initWith:suggestion attributed:nil description:nil icon:nil];
}
- (instancetype)initWithLocalizedSuggestion:(NSString *)suggestion localizedDescription:(NSString *)description
{
	return [self _initWith:suggestion attributed:nil description:description icon:nil];
}
- (instancetype)initWithLocalizedSuggestion:(NSString *)suggestion localizedDescription:(NSString *)description
				  iconImage:(UIImage *)icon
{
	return [self _initWith:suggestion attributed:nil description:description icon:icon];
}
- (instancetype)initWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
{
	return [self _initWith:nil attributed:suggestion description:nil icon:nil];
}
- (instancetype)initWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
				 localizedDescription:(NSString *)description
{
	return [self _initWith:nil attributed:suggestion description:description icon:nil];
}
- (instancetype)initWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
				 localizedDescription:(NSString *)description iconImage:(UIImage *)icon
{
	return [self _initWith:nil attributed:suggestion description:description icon:icon];
}

+ (instancetype)suggestionWithLocalizedSuggestion:(NSString *)s
{
	return [[self alloc] initWithLocalizedSuggestion:s];
}
+ (instancetype)suggestionWithLocalizedSuggestion:(NSString *)s descriptionString:(NSString *)d
{
	return [[self alloc] initWithLocalizedSuggestion:s localizedDescription:d];
}
+ (instancetype)suggestionWithLocalizedSuggestion:(NSString *)s descriptionString:(NSString *)d iconImage:(UIImage *)i
{
	return [[self alloc] initWithLocalizedSuggestion:s localizedDescription:d iconImage:i];
}
+ (instancetype)suggestionWithLocalizedAttributedSuggestion:(NSAttributedString *)s
{
	return [[self alloc] initWithLocalizedAttributedSuggestion:s];
}
+ (instancetype)suggestionWithLocalizedAttributedSuggestion:(NSAttributedString *)s descriptionString:(NSString *)d
{
	return [[self alloc] initWithLocalizedAttributedSuggestion:s localizedDescription:d];
}
+ (instancetype)suggestionWithLocalizedAttributedSuggestion:(NSAttributedString *)s descriptionString:(NSString *)d
						  iconImage:(UIImage *)i
{
	return [[self alloc] initWithLocalizedAttributedSuggestion:s localizedDescription:d iconImage:i];
}

- (NSString *)localizedSuggestion { return _suggestion ?: [_attributed string]; }
- (NSAttributedString *)localizedAttributedSuggestion { return _attributed; }
- (NSString *)localizedDescription { return _description; }
- (UIImage *)iconImage { return _icon; }

@end

/* The tokens of a search field, drawn as rounded labels before the text.  They
 * are kept beside the text rather than as positions within it. */
/* Answered by every text field, declared by no public Catalyst header. */
@interface UITextField (UIKitConversationContext)
- (id)conversationContext;
- (void)setConversationContext:(id)context;
@end

@interface UITextField ()
- (CGFloat)_borderRadius;
@end

@implementation UISearchTextField {
	NSMutableArray<UISearchToken *> *_tokens;
	NSMutableArray<UILabel *> *_chips;
	UIColor *_tokenBackgroundColor;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		_tokens = [NSMutableArray array];
		_chips = [NSMutableArray array];
		_allowsDeletingTokens = _allowsCopyingTokens = YES;
		[self setBorderStyle:UITextBorderStyleRoundedRect];
		_UISearchGlassView *glass = [[_UISearchGlassView alloc] initWithFrame:_UIKitHasMacIdiom() ? CGRectMake(0, 0, 15, 15) : CGRectMake(0, 0, 21, 19)];
		[glass setOpaque:NO];
		[glass setUserInteractionEnabled:NO];
		[self setLeftView:glass];
		[self setLeftViewMode:UITextFieldViewModeAlways];
		[self setClearButtonMode:UITextFieldViewModeAlways];
	}
	return self;
}

- (CGRect)leftViewRectForBounds:(CGRect)bounds
{
	/* The places of the glass and the text, and the size of a search bar below, are those
	 * of macOS 26.7.3 (measured, mac-probes/uikit-search-field.m). */
	CGRect rect = [super leftViewRectForBounds:bounds];
	rect.origin.x += _UIKitHasMacIdiom() ? 13 : 12;
	return rect;
}

/* GUESS: half the height, as in pictures of macOS 26 and later. */
- (CGFloat)_borderRadius { return _UIKitIsIOS() ? [super _borderRadius] : [self bounds].size.height / 2; }

- (CGFloat)_chipsWidth
{
	CGFloat width = 0;
	for (UILabel *chip in _chips)
		width += [chip bounds].size.width + 4;
	return width;
}

- (CGRect)textRectForBounds:(CGRect)bounds
{
	CGRect rect = [super textRectForBounds:bounds];
	CGFloat width = [self _chipsWidth];
	if ([self leftView] != nil && [self leftViewMode] == UITextFieldViewModeAlways)
		width += _UIKitHasMacIdiom() ? 2 : 3;
	rect.origin.x += width;
	rect.size.width = MAX(0, rect.size.width - width);
	return rect;
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGFloat x = CGRectGetMaxX([self leftViewRectForBounds:[self bounds]]) + 4;
	for (UILabel *chip in _chips) {
		CGSize size = [chip bounds].size;
		[chip setFrame:CGRectMake(x, floor(([self bounds].size.height - size.height) / 2), size.width, size.height)];
		x += size.width + 4;
	}
}

- (void)_rebuildChips
{
	[_chips makeObjectsPerformSelector:@selector(removeFromSuperview)];
	[_chips removeAllObjects];
	for (UISearchToken *token in _tokens) {
		UILabel *chip = [[UILabel alloc] initWithFrame:CGRectZero];
		[chip setText:token->_text];
		[chip setTextColor:[UIColor whiteColor]];
		[chip setTextAlignment:NSTextAlignmentCenter];
		[chip setBackgroundColor:[self tokenBackgroundColor]];
		CGSize size = [chip sizeThatFits:CGSizeMake(200, 24)];
		[chip setFrame:CGRectMake(0, 0, size.width + 12, MAX(size.height, 22))];
		[self addSubview:chip];
		[_chips addObject:chip];
	}
	[self setNeedsLayout];
	[self setNeedsDisplay];
}

- (NSArray<UISearchToken *> *)tokens { return [_tokens copy]; }

- (void)setTokens:(NSArray<UISearchToken *> *)tokens
{
	[_tokens setArray:tokens];
	[self _rebuildChips];
}

- (void)insertToken:(UISearchToken *)token atIndex:(NSInteger)index
{
	[_tokens insertObject:token atIndex:index];
	[self _rebuildChips];
}

- (void)removeTokenAtIndex:(NSInteger)index
{
	[_tokens removeObjectAtIndex:index];
	[self _rebuildChips];
}

- (UITextPosition *)positionOfTokenAtIndex:(NSInteger)index { return [self beginningOfDocument]; }

- (NSArray<UISearchToken *> *)tokensInRange:(UITextRange *)range
{
	return [self comparePosition:[range start] toPosition:[self beginningOfDocument]] == NSOrderedSame
		       && ![range isEmpty] ? [self tokens] : @[];
}

- (UITextRange *)textualRange
{
	return [self textRangeFromPosition:[self beginningOfDocument] toPosition:[self endOfDocument]];
}

- (void)replaceTextualPortionOfRange:(UITextRange *)range withToken:(UISearchToken *)token atIndex:(NSUInteger)index
{
	[self replaceRange:range withText:@""];
	[self insertToken:token atIndex:index];
}

/* Deleting backward at the start of the text removes the last token. */
- (void)deleteBackward
{
	UITextRange *selected = [self selectedTextRange];
	if (_allowsDeletingTokens && [_tokens count] > 0 && [selected isEmpty]
	    && [self comparePosition:[selected start] toPosition:[self beginningOfDocument]] == NSOrderedSame) {
		[self removeTokenAtIndex:[_tokens count] - 1];
		return;
	}
	[super deleteBackward];
}

- (UIColor *)tokenBackgroundColor
{
	return _tokenBackgroundColor ?: [UIColor colorWithRed:0 green:0.48 blue:1 alpha:1];
}

- (void)setTokenBackgroundColor:(UIColor *)color
{
	_tokenBackgroundColor = color;
	[self _rebuildChips];
}

@end

@interface UISearchBar () <UITextFieldDelegate>
@end

@implementation UISearchBar {
	UISearchTextField *_field;
	UIButton *_cancel;
	BOOL _showsCancelButton;
	UIButton *_bookmark, *_results;
	UILabel *_prompt;
	UISegmentedControl *_scope;
	NSMutableDictionary *_images;
	UITextInputAssistantItem *_assistant;
}

- (void)_searchBarInit
{
	_field = [[UISearchTextField alloc] initWithFrame:CGRectZero];
	/* A search bar's defaults differ from a text field's (observed on
	 * macOS 26.7.3, Mac Catalyst). */
	[_field setAutocorrectionType:UITextAutocorrectionTypeNo];
	[_field setReturnKeyType:UIReturnKeySearch];
	[_field setEnablesReturnKeyAutomatically:YES];
	[_field setDelegate:self];
	[_field addTarget:self action:@selector(_fieldChanged) forControlEvents:UIControlEventEditingChanged];
	[self addSubview:_field];
	[self setOpaque:NO];
	_images = [NSMutableDictionary dictionary];
	_enabled = YES;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _searchBarInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _searchBarInit];
	if (self != nil)
		UINibDecodeSearchBar(self, coder);
	return self;
}

- (BOOL)_hasScopeBar { return _showsScopeBar && [_scopeButtonTitles count] >= 2; }

/* QUIRK: a program with the Pad idiom has no cancel button in a search bar, although -showsCancelButton answers YES.  With
 * the Mac idiom it is a button of 36 points with a picture instead of a title, 11 points from the field.  Which picture is
 * not known; the cross is a GUESS.  Evidence: black-box observation of Mac Catalyst on macOS 26.7.3 (tier 2).
 * On iOS the button has a title.  Test: tests/src/uikit_table_index_headings.m */
- (BOOL)_hasCancelButton { return _showsCancelButton && (_UIKitHasMacIdiom() || _UIKitIsIOS()); }

/* The height is 44 under Mac Catalyst and 56 on iOS, since iOS 11 (https://stackoverflow.com/a/46353872).  GUESS: not
 * looked up for iOS 26 and later. */
- (CGFloat)_height
{
	return (_UIKitIsIOS() ? 56 : 44) + ([_prompt isHidden] || _prompt == nil ? 0 : 20) + ([self _hasScopeBar] ? 36 : 0);
}

- (CGSize)intrinsicContentSize { return CGSizeMake(UIViewNoIntrinsicMetric, [self _height]); }
- (CGSize)sizeThatFits:(CGSize)size { return CGSizeMake(size.width, [self _height]); }

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGSize size = [self bounds].size;
	CGFloat top = _prompt == nil || [_prompt isHidden] ? 0 : 20;
	[_prompt setFrame:CGRectMake(8, 2, size.width - 16, 18)];
	CGFloat margin = _UIKitHasMacIdiom() ? 0 : 8, outside = 0;
	/* The margins below the title of a navigation bar are those of macOS 27.3 (measured, tests/src/uikit_search_bar_stacked.m). */
	if (!_UIKitIsIOS() && [[self superview] isKindOfClass:[UINavigationBar class]]) {
		margin = outside = _UIKitHasMacIdiom() ? 12 : 20;
		top += 10;
	}
	/* GUESS: on iOS the field is in the middle of the higher bar. */
	if (_UIKitIsIOS() && ![[self superview] isKindOfClass:[UINavigationBar class]])
		top += 10;
	CGFloat right = size.width - margin;
	if ([self _hasCancelButton]) {
		CGFloat width = _UIKitIsIOS() ? 68 : 36, gap = _UIKitIsIOS() ? 4 : 11;
		right = size.width - outside - width - gap;
		[_cancel setFrame:CGRectMake(size.width - outside - width, top, width, 36)];
	}
	for (UIButton *button in @[ _results ?: (id)[NSNull null], _bookmark ?: (id)[NSNull null] ]) {
		if (![button isKindOfClass:[UIButton class]] || [button isHidden])
			continue;
		right -= 34;
		[button setFrame:CGRectMake(right + 2, top, 32, 36)];
	}
	[_field setFrame:CGRectMake(margin, top, MAX(0, right - margin), 36)];
	[_scope setFrame:CGRectMake(8, top + 44, size.width - 16, 30)];
}

- (void)drawRect:(CGRect)rect
{
	[_backgroundImage drawInRect:[self bounds]];
}

- (void)setBackgroundImage:(UIImage *)image { _backgroundImage = image; [self setNeedsDisplay]; }

- (NSString *)prompt { return [_prompt text]; }

- (void)setPrompt:(NSString *)prompt
{
	if (_prompt == nil) {
		_prompt = [[UILabel alloc] initWithFrame:CGRectZero];
		[_prompt setTextAlignment:NSTextAlignmentCenter];
		[self addSubview:_prompt];
	}
	[_prompt setText:prompt];
	[_prompt setHidden:prompt == nil];
	[self invalidateIntrinsicContentSize];
	[self setNeedsLayout];
}

- (UIButton *)_extraButton:(NSString *)title action:(SEL)action
{
	UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
	[button setTitle:title forState:UIControlStateNormal];
	[button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
	[self addSubview:button];
	return button;
}

- (void)setShowsBookmarkButton:(BOOL)shows
{
	_showsBookmarkButton = shows;
	if (shows && _bookmark == nil)
		_bookmark = [self _extraButton:@"B" action:@selector(_bookmarked)];
	[_bookmark setHidden:!shows];
	[self setNeedsLayout];
}

- (void)setShowsSearchResultsButton:(BOOL)shows
{
	_showsSearchResultsButton = shows;
	if (shows && _results == nil)
		_results = [self _extraButton:@"R" action:@selector(_resultsList)];
	[_results setHidden:!shows];
	[self setNeedsLayout];
}

- (void)setSearchResultsButtonSelected:(BOOL)selected
{
	_searchResultsButtonSelected = selected;
	[_results setSelected:selected];
}

- (void)_bookmarked
{
	if ([_delegate respondsToSelector:@selector(searchBarBookmarkButtonClicked:)])
		[_delegate searchBarBookmarkButtonClicked:self];
}

- (void)_resultsList
{
	if ([_delegate respondsToSelector:@selector(searchBarResultsListButtonClicked:)])
		[_delegate searchBarResultsListButtonClicked:self];
}

- (void)_updateScopeBar
{
	[_scope removeFromSuperview];
	_scope = nil;
	if ([self _hasScopeBar]) {
		_scope = [[UISegmentedControl alloc] initWithItems:_scopeButtonTitles];
		[_scope setSelectedSegmentIndex:_selectedScopeButtonIndex];
		[_scope addTarget:self action:@selector(_scopeChanged) forControlEvents:UIControlEventValueChanged];
		[self addSubview:_scope];
	}
	[self invalidateIntrinsicContentSize];
	[self setNeedsLayout];
}

- (void)setScopeButtonTitles:(NSArray<NSString *> *)titles
{
	_scopeButtonTitles = [titles copy];
	[self _updateScopeBar];
}

- (void)setShowsScopeBar:(BOOL)shows
{
	_showsScopeBar = shows;
	[self _updateScopeBar];
}

- (void)setShowsScopeBar:(BOOL)shows animated:(BOOL)animated { [self setShowsScopeBar:shows]; }

- (void)setSelectedScopeButtonIndex:(NSInteger)index
{
	if (index < 0 || index >= (NSInteger)[_scopeButtonTitles count])
		return;
	_selectedScopeButtonIndex = index;
	[_scope setSelectedSegmentIndex:index];
}

- (void)_scopeChanged
{
	_selectedScopeButtonIndex = [_scope selectedSegmentIndex];
	_UIKitSearchBarDidChange(self, UIKitSearchBarScopeChanged);
	_selectedScopeButtonIndex = [_scope selectedSegmentIndex];
	if ([_delegate respondsToSelector:@selector(searchBar:selectedScopeButtonIndexDidChange:)])
		[_delegate searchBar:self selectedScopeButtonIndexDidChange:_selectedScopeButtonIndex];
}

- (void)setEnabled:(BOOL)enabled
{
	_enabled = enabled;
	[_field setEnabled:enabled];
	[_scope setEnabled:enabled];
}

- (UIView *)inputAccessoryView { return [_field inputAccessoryView]; }
- (void)setInputAccessoryView:(UIView *)view { [_field setInputAccessoryView:view]; }
- (UITextInputAssistantItem *)inputAssistantItem { return [_field inputAssistantItem]; }

#pragma mark - Appearance images, stored by their key

- (void)_setValue:(id)value forKey:(NSString *)key
{
	if (value != nil)
		_images[key] = value;
	else
		[_images removeObjectForKey:key];
}

#define KEY(name, a, b) [NSString stringWithFormat:@name "%ld/%ld", (long)(a), (long)(b)]

- (void)setBackgroundImage:(UIImage *)image forBarPosition:(NSInteger)position barMetrics:(NSInteger)metrics
{
	[self _setValue:image forKey:KEY("background", position, metrics)];
	[self setBackgroundImage:image];
}
- (UIImage *)backgroundImageForBarPosition:(NSInteger)position barMetrics:(NSInteger)metrics
{
	return _images[KEY("background", position, metrics)];
}
- (void)setSearchFieldBackgroundImage:(UIImage *)image forState:(UIControlState)state
{
	[self _setValue:image forKey:KEY("field", state, 0)];
	if (state == UIControlStateNormal) {
		[_field setBorderStyle:image != nil ? UITextBorderStyleNone : UITextBorderStyleRoundedRect];
		[_field setBackground:image];
	}
}
- (UIImage *)searchFieldBackgroundImageForState:(UIControlState)state { return _images[KEY("field", state, 0)]; }
- (void)setImage:(UIImage *)image forSearchBarIcon:(UISearchBarIcon)icon state:(UIControlState)state
{
	[self _setValue:image forKey:KEY("icon", icon, state)];
}
- (UIImage *)imageForSearchBarIcon:(UISearchBarIcon)icon state:(UIControlState)state { return _images[KEY("icon", icon, state)]; }
- (void)setScopeBarButtonBackgroundImage:(UIImage *)image forState:(UIControlState)state
{
	[self _setValue:image forKey:KEY("scope", state, 0)];
}
- (UIImage *)scopeBarButtonBackgroundImageForState:(UIControlState)state { return _images[KEY("scope", state, 0)]; }
- (void)setScopeBarButtonDividerImage:(UIImage *)image forLeftSegmentState:(UIControlState)left
		    rightSegmentState:(UIControlState)right
{
	[self _setValue:image forKey:KEY("divider", left, right)];
}
- (UIImage *)scopeBarButtonDividerImageForLeftSegmentState:(UIControlState)left rightSegmentState:(UIControlState)right
{
	return _images[KEY("divider", left, right)];
}
- (void)setScopeBarButtonTitleTextAttributes:(NSDictionary *)attributes forState:(UIControlState)state
{
	[self _setValue:attributes forKey:KEY("title", state, 0)];
}
- (NSDictionary *)scopeBarButtonTitleTextAttributesForState:(UIControlState)state { return _images[KEY("title", state, 0)]; }
- (void)setPositionAdjustment:(UIOffset)adjustment forSearchBarIcon:(UISearchBarIcon)icon
{
	_images[KEY("offset", icon, 0)] = [NSValue valueWithSize:NSMakeSize(adjustment.horizontal, adjustment.vertical)];
}
- (UIOffset)positionAdjustmentForSearchBarIcon:(UISearchBarIcon)icon
{
	NSSize size = [_images[KEY("offset", icon, 0)] sizeValue];
	return UIOffsetMake(size.width, size.height);
}

#undef KEY

- (UISearchTextField *)searchTextField { return _field; }
- (NSString *)text { return [_field text]; }
- (void)setText:(NSString *)text { [_field setText:text]; }
- (NSString *)placeholder { return [_field placeholder]; }
- (void)setPlaceholder:(NSString *)placeholder { [_field setPlaceholder:placeholder]; }
- (BOOL)showsCancelButton { return _showsCancelButton; }

- (void)setShowsCancelButton:(BOOL)shows { [self setShowsCancelButton:shows animated:NO]; }

- (void)setShowsCancelButton:(BOOL)shows animated:(BOOL)animated
{
	_showsCancelButton = shows;
	if ([self _hasCancelButton] && _cancel == nil) {
		_cancel = [UIButton buttonWithType:UIButtonTypeSystem];
		if (_UIKitIsIOS())
			[_cancel setTitle:@"Cancel" forState:UIControlStateNormal];
		else
			[_cancel setImage:[UIImage systemImageNamed:@"xmark"] forState:UIControlStateNormal];
		[_cancel setAccessibilityLabel:@"Cancel"];
		[_cancel addTarget:self action:@selector(_cancelled) forControlEvents:UIControlEventTouchUpInside];
		[self addSubview:_cancel];
	}
	[_cancel setHidden:!shows];
	[self setNeedsLayout];
}

- (BOOL)canBecomeFirstResponder { return [_field isEnabled]; }
- (BOOL)becomeFirstResponder { return [_field becomeFirstResponder]; }
- (BOOL)resignFirstResponder { return [_field resignFirstResponder]; }
- (BOOL)isFirstResponder { return [_field isFirstResponder]; }

- (void)_cancelled
{
	_UIKitSearchBarDidChange(self, UIKitSearchBarCancelled);
	if ([_delegate respondsToSelector:@selector(searchBarCancelButtonClicked:)])
		[_delegate searchBarCancelButtonClicked:self];
}

- (void)_fieldChanged
{
	_UIKitSearchBarDidChange(self, UIKitSearchBarTextChanged);
	if ([_delegate respondsToSelector:@selector(searchBar:textDidChange:)])
		[_delegate searchBar:self textDidChange:[_field text]];
}

#pragma mark - UITextInputTraits, those of the search field

- (id)textInputTraits { return [_field valueForKey:@"textInputTraits"]; }

- (UITextAutocapitalizationType)autocapitalizationType { return [_field autocapitalizationType]; }
- (void)setAutocapitalizationType:(UITextAutocapitalizationType)value { [_field setAutocapitalizationType:value]; }
- (UITextAutocorrectionType)autocorrectionType { return [_field autocorrectionType]; }
- (void)setAutocorrectionType:(UITextAutocorrectionType)value { [_field setAutocorrectionType:value]; }
- (UITextSpellCheckingType)spellCheckingType { return [_field spellCheckingType]; }
- (void)setSpellCheckingType:(UITextSpellCheckingType)value { [_field setSpellCheckingType:value]; }
- (UITextSmartQuotesType)smartQuotesType { return [_field smartQuotesType]; }
- (void)setSmartQuotesType:(UITextSmartQuotesType)value { [_field setSmartQuotesType:value]; }
- (UITextSmartDashesType)smartDashesType { return [_field smartDashesType]; }
- (void)setSmartDashesType:(UITextSmartDashesType)value { [_field setSmartDashesType:value]; }
- (UITextSmartInsertDeleteType)smartInsertDeleteType { return [_field smartInsertDeleteType]; }
- (void)setSmartInsertDeleteType:(UITextSmartInsertDeleteType)value { [_field setSmartInsertDeleteType:value]; }
- (UITextInlinePredictionType)inlinePredictionType { return [_field inlinePredictionType]; }
- (void)setInlinePredictionType:(UITextInlinePredictionType)value { [_field setInlinePredictionType:value]; }
- (UITextMathExpressionCompletionType)mathExpressionCompletionType { return [_field mathExpressionCompletionType]; }
- (void)setMathExpressionCompletionType:(UITextMathExpressionCompletionType)value { [_field setMathExpressionCompletionType:value]; }
- (UIKeyboardType)keyboardType { return [_field keyboardType]; }
- (void)setKeyboardType:(UIKeyboardType)value { [_field setKeyboardType:value]; }
- (UIKeyboardAppearance)keyboardAppearance { return [_field keyboardAppearance]; }
- (void)setKeyboardAppearance:(UIKeyboardAppearance)value { [_field setKeyboardAppearance:value]; }
- (UIReturnKeyType)returnKeyType { return [_field returnKeyType]; }
- (void)setReturnKeyType:(UIReturnKeyType)value { [_field setReturnKeyType:value]; }
- (BOOL)enablesReturnKeyAutomatically { return [_field enablesReturnKeyAutomatically]; }
- (void)setEnablesReturnKeyAutomatically:(BOOL)value { [_field setEnablesReturnKeyAutomatically:value]; }
- (UITextContentType)textContentType { return [_field textContentType]; }
- (void)setTextContentType:(UITextContentType)value { [_field setTextContentType:value]; }
- (UITextInputPasswordRules *)passwordRules { return [_field passwordRules]; }
- (void)setPasswordRules:(UITextInputPasswordRules *)value { [_field setPasswordRules:value]; }
- (UIWritingToolsBehavior)writingToolsBehavior { return [_field writingToolsBehavior]; }
- (void)setWritingToolsBehavior:(UIWritingToolsBehavior)value { [_field setWritingToolsBehavior:value]; }
- (UIWritingToolsResultOptions)allowedWritingToolsResultOptions { return [_field allowedWritingToolsResultOptions]; }
- (void)setAllowedWritingToolsResultOptions:(UIWritingToolsResultOptions)value { [_field setAllowedWritingToolsResultOptions:value]; }
- (BOOL)allowsNumberPadPopover { return [_field allowsNumberPadPopover]; }
- (void)setAllowsNumberPadPopover:(BOOL)value { [_field setAllowsNumberPadPopover:value]; }
- (BOOL)isSecureTextEntry { return [_field isSecureTextEntry]; }
- (void)setSecureTextEntry:(BOOL)value { [_field setSecureTextEntry:value]; }
- (id)conversationContext { return [_field conversationContext]; }
- (void)setConversationContext:(id)value { [_field setConversationContext:value]; }

#pragma mark - UITextFieldDelegate

- (BOOL)textFieldShouldBeginEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarShouldBeginEditing:)])
		return [_delegate searchBarShouldBeginEditing:self];
	return YES;
}

- (void)textFieldDidBeginEditing:(UITextField *)textField
{
	_UIKitSearchBarDidChange(self, UIKitSearchBarBeganEditing);
	if ([_delegate respondsToSelector:@selector(searchBarTextDidBeginEditing:)])
		[_delegate searchBarTextDidBeginEditing:self];
}

- (BOOL)textFieldShouldEndEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarShouldEndEditing:)])
		return [_delegate searchBarShouldEndEditing:self];
	return YES;
}

- (void)textFieldDidEndEditing:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarTextDidEndEditing:)])
		[_delegate searchBarTextDidEndEditing:self];
}

- (BOOL)textField:(UITextField *)textField shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString *)string
{
	if ([_delegate respondsToSelector:@selector(searchBar:shouldChangeTextInRange:replacementText:)])
		return [_delegate searchBar:self shouldChangeTextInRange:range replacementText:string];
	return YES;
}

- (BOOL)textFieldShouldClear:(UITextField *)textField { return YES; }

- (BOOL)textFieldShouldReturn:(UITextField *)textField
{
	if ([_delegate respondsToSelector:@selector(searchBarSearchButtonClicked:)])
		[_delegate searchBarSearchButtonClicked:self];
	return YES;
}

@end
