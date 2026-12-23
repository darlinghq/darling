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
#ifndef UIKIT_UISEARCHBAR_H
#define UIKIT_UISEARCHBAR_H

#import <UIKit/UIView.h>
#import <UIKit/UIColor.h>
#import <UIKit/UITextField.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, UISearchBarStyle) {
	UISearchBarStyleDefault,
	UISearchBarStyleProminent,
	UISearchBarStyleMinimal,
};

@class UISearchBar;

@protocol UISearchBarDelegate <NSObject>
@optional
- (BOOL)searchBarShouldBeginEditing:(UISearchBar *)searchBar;
- (void)searchBarTextDidBeginEditing:(UISearchBar *)searchBar;
- (BOOL)searchBarShouldEndEditing:(UISearchBar *)searchBar;
- (void)searchBarTextDidEndEditing:(UISearchBar *)searchBar;
- (void)searchBar:(UISearchBar *)searchBar textDidChange:(NSString *)searchText;
- (BOOL)searchBar:(UISearchBar *)searchBar shouldChangeTextInRange:(NSRange)range replacementText:(NSString *)text;
- (void)searchBarSearchButtonClicked:(UISearchBar *)searchBar;
- (void)searchBarCancelButtonClicked:(UISearchBar *)searchBar;
@end

/* Search tokens are not provided yet. */
@interface UISearchTextField : UITextField
@end

@interface UISearchBar : UIView <UITextInputTraits>
@property (nullable, nonatomic, weak) id<UISearchBarDelegate> delegate;
@property (nullable, nonatomic, copy) NSString *text;
@property (nullable, nonatomic, copy) NSString *prompt;
@property (nullable, nonatomic, copy) NSString *placeholder;
@property (nonatomic) BOOL showsCancelButton;
@property (nonatomic) UISearchBarStyle searchBarStyle;
@property (nullable, nonatomic, strong) UIColor *barTintColor;
@property (nonatomic, readonly) UISearchTextField *searchTextField;
- (void)setShowsCancelButton:(BOOL)showsCancelButton animated:(BOOL)animated;
@end

NS_ASSUME_NONNULL_END

#endif
