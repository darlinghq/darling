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
#import <UIKit/UIFindInteraction.h>
#import <UIKit/UITextField.h>
#import <UIKit/UIButton.h>
#import <UIKit/UILabel.h>

@implementation UITextSearchOptions

- (instancetype)_initWithMethod:(UITextSearchMatchMethod)method compare:(NSStringCompareOptions)options
{
	if ((self = [super init])) {
		_wordMatchMethod = method;
		_stringCompareOptions = options;
	}
	return self;
}

@end

@implementation UIFindSession
/* The base class holds no text: a subclass does the searching. */
- (NSInteger)resultCount { return 0; }
- (NSInteger)highlightedResultIndex { return NSNotFound; }
- (BOOL)supportsReplacement { return NO; }
- (BOOL)allowsReplacement { return [self supportsReplacement]; }
- (BOOL)allowsReplacementForCurrentlyHighlightedResult
{
	return [self supportsReplacement] && [self highlightedResultIndex] != NSNotFound;
}
- (void)performSearchWithQuery:(NSString *)query options:(UITextSearchOptions *)options {}
- (void)performSingleReplacementWithSearchQuery:(NSString *)searchQuery replacementString:(NSString *)replacementString
					options:(UITextSearchOptions *)options {}
- (void)replaceAllInstancesOfSearchQuery:(NSString *)searchQuery withReplacementString:(NSString *)replacementString
				 options:(UITextSearchOptions *)options {}
- (void)highlightNextResultInDirection:(UITextStorageDirection)direction {}
- (void)invalidateFoundResults {}
@end

@interface UITextSearchingFindSession () <UITextSearchAggregator>
@end

@implementation UITextSearchingFindSession {
	__weak id<UITextSearching> _searchable;
	NSMutableOrderedSet<UITextRange *> *_ranges;
	NSMapTable<UITextRange *, id> *_documents;
	NSInteger _index;
	/* Told when the results change. */
	void (^_Nullable _changed)(void);
}

- (instancetype)initWithSearchableObject:(id<UITextSearching>)searchableObject
{
	if ((self = [super init])) {
		_searchable = searchableObject;
		_ranges = [NSMutableOrderedSet orderedSet];
		_documents = [NSMapTable strongToStrongObjectsMapTable];
		_index = NSNotFound;
	}
	return self;
}

- (id<UITextSearching>)searchableObject { return _searchable; }
- (void)_setChangeHandler:(void (^)(void))handler { _changed = [handler copy]; }
- (NSInteger)resultCount { return [_ranges count]; }
- (NSInteger)highlightedResultIndex { return _index; }

- (BOOL)supportsReplacement
{
	id<UITextSearching> object = _searchable;
	return [object respondsToSelector:@selector(supportsTextReplacement)] && [object supportsTextReplacement];
}

- (NSOrderedSet<UITextRange *> *)allFoundRanges { return _ranges; }

- (void)foundRange:(UITextRange *)range forSearchString:(NSString *)string
	inDocument:(UITextSearchDocumentIdentifier)document
{
	[_ranges addObject:range];
	if (document != nil)
		[_documents setObject:document forKey:range];
}

- (void)invalidateFoundRange:(UITextRange *)range inDocument:(UITextSearchDocumentIdentifier)document
{
	[_ranges removeObject:range];
}

- (void)invalidate { [self invalidateFoundResults]; }

- (void)finishedSearching
{
	id<UITextSearching> object = _searchable;
	__weak typeof(self) weakSelf = self;
	[_ranges sortUsingComparator:^NSComparisonResult(UITextRange *a, UITextRange *b) {
		typeof(self) session = weakSelf;
		id first = [session->_documents objectForKey:a], second = [session->_documents objectForKey:b];
		if (first != second && first != nil && second != nil
		    && [object respondsToSelector:@selector(compareOrderFromDocument:toDocument:)])
			return [object compareOrderFromDocument:first toDocument:second];
		return [object compareFoundRange:a toRange:b inDocument:first];
	}];
	for (UITextRange *range in _ranges)
		[object decorateFoundTextRange:range inDocument:[_documents objectForKey:range]
				    usingStyle:UITextSearchFoundTextStyleFound];
	_index = NSNotFound;
	if ([_ranges count] > 0)
		[self highlightNextResultInDirection:UITextStorageDirectionForward];
	else if (_changed != nil)
		_changed();
}

- (void)performSearchWithQuery:(NSString *)query options:(UITextSearchOptions *)options
{
	[self invalidateFoundResults];
	if ([query length] == 0)
		return;
	if (options == nil)
		options = [[UITextSearchOptions alloc] _initWithMethod:UITextSearchMatchMethodContains
							       compare:NSCaseInsensitiveSearch];
	[_searchable performTextSearchWithQueryString:query usingOptions:options resultAggregator:self];
}

- (void)invalidateFoundResults
{
	[_searchable clearAllDecoratedFoundText];
	[_ranges removeAllObjects];
	[_documents removeAllObjects];
	_index = NSNotFound;
	if (_changed != nil)
		_changed();
}

- (void)highlightNextResultInDirection:(UITextStorageDirection)direction
{
	id<UITextSearching> object = _searchable;
	NSInteger count = [_ranges count];
	if (count == 0)
		return;
	if (_index != NSNotFound) {
		UITextRange *old = _ranges[_index];
		[object decorateFoundTextRange:old inDocument:[_documents objectForKey:old]
				    usingStyle:UITextSearchFoundTextStyleFound];
		_index = (_index + (direction == UITextStorageDirectionForward ? 1 : count - 1)) % count;
	} else {
		/* The first result at or after the selection, wrapping around. */
		_index = direction == UITextStorageDirectionForward ? 0 : count - 1;
		UITextRange *selection = [object selectedTextRange];
		for (NSInteger i = 0; selection != nil && i < count; i++) {
			if ([object compareFoundRange:_ranges[i] toRange:selection
					   inDocument:[_documents objectForKey:_ranges[i]]] != NSOrderedAscending) {
				_index = direction == UITextStorageDirectionForward ? i : (i + count - 1) % count;
				break;
			}
		}
	}
	UITextRange *range = _ranges[_index];
	id document = [_documents objectForKey:range];
	if ([object respondsToSelector:@selector(willHighlightFoundTextRange:inDocument:)])
		[object willHighlightFoundTextRange:range inDocument:document];
	[object decorateFoundTextRange:range inDocument:document usingStyle:UITextSearchFoundTextStyleHighlighted];
	if ([object respondsToSelector:@selector(scrollRangeToVisible:inDocument:)])
		[object scrollRangeToVisible:range inDocument:document];
	if (_changed != nil)
		_changed();
}

- (BOOL)_replaceRange:(UITextRange *)range withString:(NSString *)string
{
	id<UITextSearching> object = _searchable;
	id document = [_documents objectForKey:range];
	if (![object respondsToSelector:@selector(replaceFoundTextInRange:inDocument:withText:)])
		return NO;
	if ([object respondsToSelector:@selector(shouldReplaceFoundTextInRange:inDocument:withText:)]
	    && ![object shouldReplaceFoundTextInRange:range inDocument:document withText:string])
		return NO;
	[object replaceFoundTextInRange:range inDocument:document withText:string];
	return YES;
}

- (void)performSingleReplacementWithSearchQuery:(NSString *)searchQuery replacementString:(NSString *)replacementString
					options:(UITextSearchOptions *)options
{
	if (![self supportsReplacement] || _index == NSNotFound)
		return;
	if ([self _replaceRange:_ranges[_index] withString:replacementString])
		[self performSearchWithQuery:searchQuery options:options];
}

- (void)replaceAllInstancesOfSearchQuery:(NSString *)searchQuery withReplacementString:(NSString *)replacementString
				 options:(UITextSearchOptions *)options
{
	if (![self supportsReplacement])
		return;
	id<UITextSearching> object = _searchable;
	if ([object respondsToSelector:@selector(replaceAllOccurrencesOfQueryString:usingOptions:withText:)]) {
		[object replaceAllOccurrencesOfQueryString:searchQuery
					      usingOptions:options ?: [[UITextSearchOptions alloc]
						      _initWithMethod:UITextSearchMatchMethodContains
							      compare:NSCaseInsensitiveSearch]
						  withText:replacementString];
	} else {
		/* From the last result, so that earlier ranges stay valid. */
		[self performSearchWithQuery:searchQuery options:options];
		for (UITextRange *range in [[_ranges array] reverseObjectEnumerator])
			[self _replaceRange:range withString:replacementString];
	}
	[self performSearchWithQuery:searchQuery options:options];
}

@end

#pragma mark - Navigator

/* The bar with the search field, the result count and, optionally, the
 * replacement field. */
__attribute__((visibility("hidden")))
@interface _UIFindNavigatorView : UIView <UITextFieldDelegate>
@property (nonatomic, readonly) UITextField *searchField;
@property (nonatomic, readonly) UITextField *replaceField;
@property (nonatomic, readonly) UILabel *countLabel;
@property (nonatomic) BOOL showsReplace;
@property (nonatomic, weak) UIFindInteraction *interaction;
@end

@interface UIFindInteraction (Navigator)
- (void)_searchTextEdited;
- (void)_replace;
- (void)_replaceAll;
@end

@implementation _UIFindNavigatorView {
	NSArray<UIView *> *_row1, *_row2;
}

- (UIButton *)_button:(NSString *)title action:(SEL)action
{
	UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
	[button setTitle:title forState:UIControlStateNormal];
	[button addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
	[self addSubview:button];
	return button;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[self setBackgroundColor:[UIColor colorWithWhite:0.95 alpha:1]];
		_searchField = [[UITextField alloc] initWithFrame:CGRectZero];
		_replaceField = [[UITextField alloc] initWithFrame:CGRectZero];
		for (UITextField *field in @[ _searchField, _replaceField ]) {
			[field setBorderStyle:UITextBorderStyleRoundedRect];
			[field setDelegate:self];
			[self addSubview:field];
		}
		[_searchField setPlaceholder:@"Search"];
		[_replaceField setPlaceholder:@"Replace"];
		[_searchField addTarget:self action:@selector(_edited) forControlEvents:UIControlEventEditingChanged];
		_countLabel = [[UILabel alloc] initWithFrame:CGRectZero];
		[self addSubview:_countLabel];
		_row1 = @[ [self _button:@"Previous" action:@selector(_previous)], [self _button:@"Next" action:@selector(_next)],
			   [self _button:@"Done" action:@selector(_done)] ];
		_row2 = @[ [self _button:@"Replace" action:@selector(_replaceOne)],
			   [self _button:@"All" action:@selector(_replaceEvery)] ];
	}
	return self;
}

- (CGSize)sizeThatFits:(CGSize)size { return CGSizeMake(size.width, _showsReplace ? 76 : 40); }

- (void)setShowsReplace:(BOOL)shows
{
	_showsReplace = shows;
	[_replaceField setHidden:!shows];
	for (UIView *view in _row2)
		[view setHidden:!shows];
	[self setNeedsLayout];
}

- (void)layoutSubviews
{
	[super layoutSubviews];
	CGFloat width = [self bounds].size.width;
	CGFloat x = width - 4;
	for (UIView *button in [_row1 reverseObjectEnumerator]) {
		x -= 70;
		[button setFrame:CGRectMake(x, 6, 68, 28)];
	}
	[_countLabel setFrame:CGRectMake(x - 74, 6, 70, 28)];
	CGFloat fieldWidth = MAX(40, x - 74 - 12);
	[_searchField setFrame:CGRectMake(8, 6, fieldWidth, 28)];
	[_replaceField setFrame:CGRectMake(8, 42, fieldWidth, 28)];
	CGFloat bx = fieldWidth + 12;
	for (UIView *button in _row2) {
		[button setFrame:CGRectMake(bx, 42, 68, 28)];
		bx += 70;
	}
}

- (void)_edited { [_interaction _searchTextEdited]; }
- (void)_previous { [_interaction findPrevious]; }
- (void)_next { [_interaction findNext]; }
- (void)_done { [_interaction dismissFindNavigator]; }
- (void)_replaceOne { [_interaction _replace]; }
- (void)_replaceEvery { [_interaction _replaceAll]; }

- (BOOL)textFieldShouldReturn:(UITextField *)field
{
	if (field == _replaceField)
		[_interaction _replace];
	else
		[_interaction findNext];
	return NO;
}

@end

#pragma mark - UIFindInteraction

@implementation UIFindInteraction {
	__weak UIView *_view;
	__weak id<UIFindInteractionDelegate> _delegate;
	_UIFindNavigatorView *_navigator;
	UIFindSession *_session;
	NSString *_searchText;
	NSString *_replacementText;
}

- (instancetype)initWithSessionDelegate:(id<UIFindInteractionDelegate>)sessionDelegate
{
	if ((self = [super init]))
		_delegate = sessionDelegate;
	return self;
}

- (id<UIFindInteractionDelegate>)delegate { return _delegate; }
- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view
{
	if (view == nil)
		[self dismissFindNavigator];
}
- (void)didMoveToView:(UIView *)view { _view = view; }
- (BOOL)isFindNavigatorVisible { return _navigator != nil; }
- (UIFindSession *)activeFindSession { return _session; }

- (NSString *)searchText { return _navigator != nil ? [[_navigator searchField] text] : _searchText; }

- (void)setSearchText:(NSString *)text
{
	_searchText = [text copy];
	[[_navigator searchField] setText:text];
	if (_session != nil)
		[_session performSearchWithQuery:text ?: @"" options:nil];
}

- (NSString *)replacementText { return _navigator != nil ? [[_navigator replaceField] text] : _replacementText; }

- (void)setReplacementText:(NSString *)text
{
	_replacementText = [text copy];
	[[_navigator replaceField] setText:text];
}

- (BOOL)_startSession
{
	if (_session != nil)
		return YES;
	UIView *view = _view;
	if (view == nil)
		return NO;
	_session = [_delegate findInteraction:self sessionForView:view];
	if (_session == nil)
		return NO;
	if ([_session isKindOfClass:[UITextSearchingFindSession class]]) {
		__weak UIFindInteraction *weakSelf = self;
		[(UITextSearchingFindSession *)_session _setChangeHandler:^{ [weakSelf updateResultCount]; }];
	}
	if ([_delegate respondsToSelector:@selector(findInteraction:didBeginFindSession:)])
		[_delegate findInteraction:self didBeginFindSession:_session];
	return YES;
}

- (void)presentFindNavigatorShowingReplace:(BOOL)showingReplace
{
	if (![self _startSession])
		return;
	UIView *view = _view;
	if (_navigator == nil) {
		_navigator = [[_UIFindNavigatorView alloc] initWithFrame:CGRectZero];
		[_navigator setInteraction:self];
		[[_navigator searchField] setText:_searchText];
		[[_navigator replaceField] setText:_replacementText];
	}
	[_navigator setShowsReplace:showingReplace && [_session supportsReplacement]];
	/* Across the top of the view, in front of its content. */
	UIView *host = [view superview] ?: view;
	CGRect area = host == view ? [view bounds] : [view frame];
	CGSize size = [_navigator sizeThatFits:area.size];
	[_navigator setFrame:CGRectMake(area.origin.x, area.origin.y, area.size.width, size.height)];
	[host addSubview:_navigator];
	[[_navigator searchField] becomeFirstResponder];
	if ([_searchText length] > 0)
		[_session performSearchWithQuery:_searchText options:nil];
	[self updateResultCount];
}

- (void)dismissFindNavigator
{
	if (_session == nil)
		return;
	_searchText = [[[_navigator searchField] text] copy] ?: _searchText;
	_replacementText = [[[_navigator replaceField] text] copy] ?: _replacementText;
	UIFindSession *session = _session;
	[session invalidateFoundResults];
	[_navigator removeFromSuperview];
	_navigator = nil;
	_session = nil;
	if ([_delegate respondsToSelector:@selector(findInteraction:didEndFindSession:)])
		[_delegate findInteraction:self didEndFindSession:session];
}

- (void)_searchTextEdited
{
	_searchText = [[[_navigator searchField] text] copy];
	[_session performSearchWithQuery:_searchText ?: @"" options:nil];
	[self updateResultCount];
}

- (void)findNext { if ([self _startSession]) [_session highlightNextResultInDirection:UITextStorageDirectionForward]; }
- (void)findPrevious { if ([self _startSession]) [_session highlightNextResultInDirection:UITextStorageDirectionBackward]; }

- (void)_replace
{
	[_session performSingleReplacementWithSearchQuery:[self searchText] ?: @""
					replacementString:[self replacementText] ?: @"" options:nil];
}

- (void)_replaceAll
{
	[_session replaceAllInstancesOfSearchQuery:[self searchText] ?: @""
			     withReplacementString:[self replacementText] ?: @"" options:nil];
}

- (void)updateResultCount
{
	NSInteger count = [_session resultCount], index = [_session highlightedResultIndex];
	NSString *text = @"";
	if ([_session searchResultDisplayStyle] != UIFindSessionSearchResultDisplayStyleNone
	    && [[self searchText] length] > 0) {
		if ([_session searchResultDisplayStyle] == UIFindSessionSearchResultDisplayStyleTotal
		    || index == NSNotFound)
			text = [NSString stringWithFormat:@"%ld", (long)count];
		else
			text = [NSString stringWithFormat:@"%ld/%ld", (long)index + 1, (long)count];
	}
	[[_navigator countLabel] setText:text];
}

@end
