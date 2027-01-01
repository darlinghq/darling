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
/*
 * UISearchController: activates when its search bar begins editing, shows the
 * results controller over the presenter and calls the results updater as the
 * text changes.
 */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

@interface UISearchController () <UISearchBarDelegate>
@end

@interface UINavigationItem (UIKitCoreChanged)
- (void)_changed;
@end

/* The search bar the controller owns: an application's delegate hears the same
 * messages as the controller, which keeps its own delegate slot. */
@interface _UISearchControllerBar : UISearchBar
@end

@implementation _UISearchControllerBar {
	__weak id<UISearchBarDelegate> _clientDelegate;
	__weak UISearchController *_controller;
}

- (void)_setController:(UISearchController *)controller
{
	_controller = controller;
	[super setDelegate:(id<UISearchBarDelegate>)self];
}

- (id<UISearchBarDelegate>)delegate { return _clientDelegate; }
- (void)setDelegate:(id<UISearchBarDelegate>)delegate { _clientDelegate = delegate; }

- (BOOL)searchBarShouldBeginEditing:(UISearchBar *)searchBar
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	return ![delegate respondsToSelector:_cmd] || [delegate searchBarShouldBeginEditing:searchBar];
}

- (BOOL)searchBarShouldEndEditing:(UISearchBar *)searchBar
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	return ![delegate respondsToSelector:_cmd] || [delegate searchBarShouldEndEditing:searchBar];
}

- (BOOL)searchBar:(UISearchBar *)searchBar shouldChangeTextInRange:(NSRange)range replacementText:(NSString *)text
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	return ![delegate respondsToSelector:_cmd]
	       || [delegate searchBar:searchBar shouldChangeTextInRange:range replacementText:text];
}

- (void)searchBarTextDidBeginEditing:(UISearchBar *)searchBar
{
	[_controller setActive:YES];
	id<UISearchBarDelegate> delegate = _clientDelegate;
	if ([delegate respondsToSelector:_cmd])
		[delegate searchBarTextDidBeginEditing:searchBar];
}

- (void)searchBarTextDidEndEditing:(UISearchBar *)searchBar
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	if ([delegate respondsToSelector:_cmd])
		[delegate searchBarTextDidEndEditing:searchBar];
}

- (void)searchBar:(UISearchBar *)searchBar textDidChange:(NSString *)searchText
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	if ([delegate respondsToSelector:_cmd])
		[delegate searchBar:searchBar textDidChange:searchText];
	[[_controller searchResultsUpdater] updateSearchResultsForSearchController:_controller];
}

- (void)searchBarSearchButtonClicked:(UISearchBar *)searchBar
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	if ([delegate respondsToSelector:_cmd])
		[delegate searchBarSearchButtonClicked:searchBar];
}

- (void)searchBarCancelButtonClicked:(UISearchBar *)searchBar
{
	id<UISearchBarDelegate> delegate = _clientDelegate;
	if ([delegate respondsToSelector:_cmd])
		[delegate searchBarCancelButtonClicked:searchBar];
	[_controller setActive:NO];
}

@end

@implementation UISearchController {
	UIViewController *_results;
	_UISearchControllerBar *_searchBar;
	__weak id<UISearchResultsUpdating> _updater;
	__weak id<UISearchControllerDelegate> _searchDelegate;
	BOOL _active;
	BOOL _obscures;
	BOOL _hidesNavigationBar;
	BOOL _showsResults;
	BOOL _manualResults;
	BOOL _manualCancel;
}

- (instancetype)initWithSearchResultsController:(UIViewController *)searchResultsController
{
	if ((self = [super initWithNibName:nil bundle:nil])) {
		/* Under Mac Catalyst the background is not obscured and the
		 * navigation bar stays (observed on macOS 27.3): both NO.  On iOS
		 * the documentation says YES for the navigation bar. */
		_hidesNavigationBar = _UIKitIsIOS();
		_results = searchResultsController;
		/* QUIRK: neither the cancel button nor the scope bar comes by itself, where the documentation of iOS says YES.
		 * Evidence: black-box observation of Mac Catalyst on macOS 26.7.3, both idioms (tier 2).
		 * Test: tests/src/uikit_documents_pickers_more.m */
		_manualCancel = !_UIKitIsIOS();
		_automaticallyShowsScopeBar = _UIKitIsIOS();
	}
	return self;
}

- (UIViewController *)searchResultsController { return _results; }
- (id<UISearchResultsUpdating>)searchResultsUpdater { return _updater; }
- (void)setSearchResultsUpdater:(id<UISearchResultsUpdating>)updater { _updater = updater; }
- (id<UISearchControllerDelegate>)delegate { return _searchDelegate; }
- (void)setDelegate:(id<UISearchControllerDelegate>)delegate { _searchDelegate = delegate; }
- (BOOL)obscuresBackgroundDuringPresentation { return _obscures; }
- (void)setObscuresBackgroundDuringPresentation:(BOOL)obscures { _obscures = obscures; }
- (BOOL)hidesNavigationBarDuringPresentation { return _hidesNavigationBar; }
- (void)setHidesNavigationBarDuringPresentation:(BOOL)hides { _hidesNavigationBar = hides; }
- (BOOL)showsSearchResultsController { return _showsResults; }
- (void)setShowsSearchResultsController:(BOOL)shows { _showsResults = shows; _manualResults = YES; [self _updateResults]; }
- (BOOL)automaticallyShowsSearchResultsController { return !_manualResults; }
- (void)setAutomaticallyShowsSearchResultsController:(BOOL)automatic { _manualResults = !automatic; [self _updateResults]; }
- (BOOL)automaticallyShowsCancelButton { return !_manualCancel; }
- (void)setAutomaticallyShowsCancelButton:(BOOL)automatic { _manualCancel = !automatic; }
- (BOOL)dimsBackgroundDuringPresentation { return _obscures; }
- (void)setDimsBackgroundDuringPresentation:(BOOL)dims { _obscures = dims; }

/* 2 is UINavigationItemSearchBarPlacementStacked and 0 Automatic. */
- (NSInteger)searchBarPlacement
{
	return [[[self searchBar] superview] isKindOfClass:[UINavigationBar class]] ? 2 : 0;
}

/* Presented like any view controller, the search bar is at the top of the
 * controller's own view. */
- (void)viewWillAppear:(BOOL)animated
{
	[super viewWillAppear:animated];
	UISearchBar *bar = [self searchBar];
	if ([bar superview] == nil) {
		[bar setFrame:CGRectMake(0, 0, [[self view] bounds].size.width, 56)];
		[bar setAutoresizingMask:UIViewAutoresizingFlexibleWidth];
		[[self view] addSubview:bar];
		[self setActive:YES];
	}
}

- (void)viewDidDisappear:(BOOL)animated
{
	[super viewDidDisappear:animated];
	if ([[self searchBar] superview] == [self viewIfLoaded]) {
		[self setActive:NO];
		[[self searchBar] removeFromSuperview];
	}
}
- (BOOL)isActive { return _active; }

- (UISearchBar *)searchBar
{
	if (_searchBar == nil) {
		_searchBar = [[_UISearchControllerBar alloc] initWithFrame:CGRectMake(0, 0, 320, 56)];
		/* As observed on macOS 27.3; a search bar without a controller has no placeholder. */
		[_searchBar setPlaceholder:@"Search"];
		[_searchBar _setController:self];
	}
	return _searchBar;
}

/* The results controller's view goes below the search bar, in the view that
 * holds it. */
- (void)_updateResults
{
	UIView *view = [_results viewIfLoaded];
	BOOL shown = _active && (_manualResults ? _showsResults : [[[self searchBar] text] length] > 0);
	if (!shown) {
		[view removeFromSuperview];
		return;
	}
	UIView *host = [[self searchBar] superview];
	if (host == nil || _results == nil)
		return;
	view = [_results view];
	CGFloat top = CGRectGetMaxY([[self searchBar] frame]);
	/* In a navigation bar, the results cover the content below the bar. */
	if ([host isKindOfClass:[UINavigationBar class]]) {
		top = CGRectGetMaxY([host frame]);
		host = [host superview];
	}
	CGRect bounds = [host bounds];
	[view setFrame:CGRectMake(0, top, bounds.size.width, MAX(bounds.size.height - top, 0))];
	[host addSubview:view];
}

- (void)setActive:(BOOL)active
{
	if (_active == active)
		return;
	id<UISearchControllerDelegate> delegate = _searchDelegate;
	if (active) {
		if ([delegate respondsToSelector:@selector(willPresentSearchController:)])
			[delegate willPresentSearchController:self];
		_active = YES;
		if (!_manualCancel)
			[[self searchBar] setShowsCancelButton:YES animated:YES];
		[self _updateResults];
		if ([delegate respondsToSelector:@selector(didPresentSearchController:)])
			[delegate didPresentSearchController:self];
	} else {
		if ([delegate respondsToSelector:@selector(willDismissSearchController:)])
			[delegate willDismissSearchController:self];
		_active = NO;
		if (!_manualCancel)
			[[self searchBar] setShowsCancelButton:NO animated:YES];
		[[self searchBar] setText:nil];
		[[self searchBar] resignFirstResponder];
		[self _updateResults];
		if ([delegate respondsToSelector:@selector(didDismissSearchController:)])
			[delegate didDismissSearchController:self];
	}
	[_updater updateSearchResultsForSearchController:self];
}

@end

@implementation UISearchContainerViewController {
	UISearchController *_searchController;
}

- (instancetype)initWithSearchController:(UISearchController *)searchController
{
	if ((self = [super initWithNibName:nil bundle:nil]))
		_searchController = searchController;
	return self;
}

- (UISearchController *)searchController { return _searchController; }

- (void)viewDidLoad
{
	[super viewDidLoad];
	UISearchBar *bar = [_searchController searchBar];
	[bar setFrame:CGRectMake(0, 0, [[self view] bounds].size.width, 56)];
	[bar setAutoresizingMask:UIViewAutoresizingFlexibleWidth];
	[[self view] addSubview:bar];
}

@end

static const void *searchControllerKey = &searchControllerKey;
static const void *hidesSearchBarKey = &hidesSearchBarKey;

@implementation UINavigationItem (UISearchController)

- (UISearchController *)searchController
{
	return objc_getAssociatedObject(self, searchControllerKey);
}

- (void)setSearchController:(UISearchController *)controller
{
	objc_setAssociatedObject(self, searchControllerKey, controller, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[self _changed];
}

- (BOOL)hidesSearchBarWhenScrolling
{
	NSNumber *value = objc_getAssociatedObject(self, hidesSearchBarKey);
	return value == nil || [value boolValue];
}

- (void)setHidesSearchBarWhenScrolling:(BOOL)hides
{
	objc_setAssociatedObject(self, hidesSearchBarKey, [NSNumber numberWithBool:hides],
	                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

@end
