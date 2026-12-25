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
#ifndef UIKIT_UISEARCHCONTROLLER_H
#define UIKIT_UISEARCHCONTROLLER_H

#import <UIKit/UIViewController.h>
#import <UIKit/UISearchBar.h>
#import <UIKit/UIBars.h>

NS_ASSUME_NONNULL_BEGIN

@class UISearchController;
@protocol UISearchSuggestion;

typedef NS_ENUM(NSInteger, UISearchControllerScopeBarActivation) {
	UISearchControllerScopeBarActivationAutomatic,
	UISearchControllerScopeBarActivationManual,
	UISearchControllerScopeBarActivationOnTextEntry,
	UISearchControllerScopeBarActivationOnSearchActivation,
};

@protocol UISearchResultsUpdating <NSObject>
@required
- (void)updateSearchResultsForSearchController:(UISearchController *)searchController;
@end

@protocol UISearchControllerDelegate <NSObject>
@optional
- (void)willPresentSearchController:(UISearchController *)searchController;
- (void)didPresentSearchController:(UISearchController *)searchController;
- (void)willDismissSearchController:(UISearchController *)searchController;
- (void)didDismissSearchController:(UISearchController *)searchController;
@end

@interface UISearchController : UIViewController
- (instancetype)initWithSearchResultsController:(nullable UIViewController *)searchResultsController;
@property (nullable, nonatomic, weak) id<UISearchResultsUpdating> searchResultsUpdater;
@property (nonatomic, getter=isActive) BOOL active;
@property (nullable, nonatomic, weak) id<UISearchControllerDelegate> delegate;
@property (nonatomic) BOOL obscuresBackgroundDuringPresentation;
@property (nonatomic) BOOL hidesNavigationBarDuringPresentation;
@property (nonatomic) BOOL showsSearchResultsController;
@property (nullable, nonatomic, readonly, strong) UIViewController *searchResultsController;
@property (nonatomic, readonly, strong) UISearchBar *searchBar;
/* The deprecated name of obscuresBackgroundDuringPresentation. */
@property (nonatomic) BOOL dimsBackgroundDuringPresentation;
/* A UINavigationItemSearchBarPlacement, declared with the navigation item's
 * properties. */
@property (nonatomic, readonly) NSInteger searchBarPlacement;
@property (nonatomic) BOOL automaticallyShowsSearchResultsController;
@property (nonatomic) BOOL automaticallyShowsCancelButton;
/* Darling's search bar has no scope bar and no suggestion list yet, so the
 * following are only kept. */
@property (nonatomic) BOOL automaticallyShowsScopeBar;
@property (nonatomic) UISearchControllerScopeBarActivation scopeBarActivation;
@property (nullable, nonatomic, copy) NSArray<id<UISearchSuggestion>> *searchSuggestions;
@property (nonatomic) BOOL ignoresSearchSuggestionsForSearchBarPlacementStacked;
@end

@interface UISearchContainerViewController : UIViewController
- (instancetype)initWithSearchController:(UISearchController *)searchController;
@property (nonatomic, readonly, strong) UISearchController *searchController;
@end

/* The navigation bar's part in this is its own code. */
@interface UINavigationItem (UISearchController)
@property (nullable, nonatomic, retain) UISearchController *searchController;
@property (nonatomic) BOOL hidesSearchBarWhenScrolling;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISEARCHCONTROLLER_H */
