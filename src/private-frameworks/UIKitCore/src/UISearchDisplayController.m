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
/* The search bar above a view controller's content with a table of results, as
 * UISearchController later replaced it. */
#import "UIKitPrivate.h"
#import "UISearchDisplayPrivate.h"
#import <objc/runtime.h>

static const char controllerKey, barKey;

@implementation UIViewController (UISearchDisplayController)
- (UISearchDisplayController *)searchDisplayController { return objc_getAssociatedObject(self, &controllerKey); }
@end

@implementation UISearchDisplayController {
	UISearchBar *_searchBar;
	__weak UIViewController *_contents;
	UITableView *_results;
	UIView *_dimming;
	BOOL _active;
	BOOL _shown;
}

- (instancetype)initWithSearchBar:(UISearchBar *)searchBar contentsController:(UIViewController *)viewController
{
	if ((self = [super init])) {
		_searchBar = searchBar;
		_contents = viewController;
		objc_setAssociatedObject(searchBar, &barKey, [NSValue valueWithNonretainedObject:self],
		    OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		/* The contents controller owns the controller. */
		objc_setAssociatedObject(viewController, &controllerKey, self, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return self;
}

- (void)dealloc
{
	objc_setAssociatedObject(_searchBar, &barKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (UISearchBar *)searchBar { return _searchBar; }
- (UIViewController *)searchContentsController { return _contents; }
- (UINavigationItem *)navigationItem { return _displaysSearchBarInNavigationBar ? [_contents navigationItem] : nil; }

- (UITableView *)searchResultsTableView
{
	if (_results == nil) {
		_results = [[UITableView alloc] initWithFrame:CGRectZero style:UITableViewStylePlain];
		[_results setDataSource:_searchResultsDataSource];
		[_results setDelegate:_searchResultsDelegate];
		[_results setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		if ([_delegate respondsToSelector:@selector(searchDisplayController:didLoadSearchResultsTableView:)])
			[_delegate searchDisplayController:self didLoadSearchResultsTableView:_results];
	}
	return _results;
}

- (void)setSearchResultsDataSource:(id<UITableViewDataSource>)source
{
	_searchResultsDataSource = source;
	[_results setDataSource:source];
}

- (void)setSearchResultsDelegate:(id<UITableViewDelegate>)delegate
{
	_searchResultsDelegate = delegate;
	[_results setDelegate:delegate];
}

- (CGRect)_resultsFrame
{
	UIView *view = [_contents view];
	CGRect bounds = [view bounds];
	CGFloat top = CGRectGetMaxY([_searchBar convertRect:[_searchBar bounds] toView:view]);
	top = MAX(top, CGRectGetMinY(bounds));
	return CGRectMake(bounds.origin.x, top, bounds.size.width, MAX(0, CGRectGetMaxY(bounds) - top));
}

- (void)_showResults:(BOOL)show
{
	if (show == _shown)
		return;
	_shown = show;
	UITableView *table = [self searchResultsTableView];
	id<UISearchDisplayDelegate> delegate = _delegate;
	if (show) {
		if ([delegate respondsToSelector:@selector(searchDisplayController:willShowSearchResultsTableView:)])
			[delegate searchDisplayController:self willShowSearchResultsTableView:table];
		[table setFrame:[self _resultsFrame]];
		[[_contents view] addSubview:table];
		if ([delegate respondsToSelector:@selector(searchDisplayController:didShowSearchResultsTableView:)])
			[delegate searchDisplayController:self didShowSearchResultsTableView:table];
	} else {
		if ([delegate respondsToSelector:@selector(searchDisplayController:willHideSearchResultsTableView:)])
			[delegate searchDisplayController:self willHideSearchResultsTableView:table];
		[table removeFromSuperview];
		if ([delegate respondsToSelector:@selector(searchDisplayController:didHideSearchResultsTableView:)])
			[delegate searchDisplayController:self didHideSearchResultsTableView:table];
	}
}

- (BOOL)isActive { return _active; }
- (void)setActive:(BOOL)active { [self setActive:active animated:NO]; }

- (void)setActive:(BOOL)active animated:(BOOL)animated
{
	if (active == _active)
		return;
	id<UISearchDisplayDelegate> delegate = _delegate;
	_active = active;
	if (active) {
		if ([delegate respondsToSelector:@selector(searchDisplayControllerWillBeginSearch:)])
			[delegate searchDisplayControllerWillBeginSearch:self];
		[_searchBar setShowsCancelButton:YES animated:animated];
		_dimming = [[UIView alloc] initWithFrame:[self _resultsFrame]];
		[_dimming setBackgroundColor:[UIColor colorWithWhite:0 alpha:0.4]];
		[[_contents view] addSubview:_dimming];
		[_searchBar becomeFirstResponder];
		if ([delegate respondsToSelector:@selector(searchDisplayControllerDidBeginSearch:)])
			[delegate searchDisplayControllerDidBeginSearch:self];
		if ([[_searchBar text] length] != 0)
			[self _searchTextChanged];
	} else {
		if ([delegate respondsToSelector:@selector(searchDisplayControllerWillEndSearch:)])
			[delegate searchDisplayControllerWillEndSearch:self];
		[self _showResults:NO];
		[_dimming removeFromSuperview];
		_dimming = nil;
		[_searchBar setShowsCancelButton:NO animated:animated];
		[_searchBar setText:nil];
		[_searchBar resignFirstResponder];
		if ([delegate respondsToSelector:@selector(searchDisplayControllerDidEndSearch:)])
			[delegate searchDisplayControllerDidEndSearch:self];
	}
}

- (void)_searchTextChanged
{
	if (!_active)
		return;
	NSString *text = [_searchBar text];
	if ([text length] == 0) {
		[self _showResults:NO];
		return;
	}
	[self _showResults:YES];
	if (![_delegate respondsToSelector:@selector(searchDisplayController:shouldReloadTableForSearchString:)]
	    || [_delegate searchDisplayController:self shouldReloadTableForSearchString:text])
		[[self searchResultsTableView] reloadData];
}

- (void)_searchScopeChanged
{
	if (![_delegate respondsToSelector:@selector(searchDisplayController:shouldReloadTableForSearchScope:)]
	    || [_delegate searchDisplayController:self shouldReloadTableForSearchScope:[_searchBar selectedScopeButtonIndex]])
		[_results reloadData];
}

@end

void _UIKitSearchBarDidChange(UISearchBar *searchBar, UIKitSearchBarEvent event)
{
	UISearchDisplayController *controller = [objc_getAssociatedObject(searchBar, &barKey) nonretainedObjectValue];
	switch (event) {
	case UIKitSearchBarBeganEditing:
		[controller setActive:YES animated:YES];
		break;
	case UIKitSearchBarTextChanged:
		[controller _searchTextChanged];
		break;
	case UIKitSearchBarScopeChanged:
		[controller _searchScopeChanged];
		break;
	case UIKitSearchBarCancelled:
		[controller setActive:NO animated:YES];
		break;
	}
}
