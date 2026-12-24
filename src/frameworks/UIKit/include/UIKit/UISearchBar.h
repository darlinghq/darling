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
#import <UIKit/UITextInputSupport.h>
#import <UIKit/UIGeometry.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, UISearchBarStyle) {
	UISearchBarStyleDefault,
	UISearchBarStyleProminent,
	UISearchBarStyleMinimal,
};

@class UISearchBar, UISearchToken;
@protocol UISearchSuggestion;

typedef NS_ENUM(NSInteger, UISearchBarIcon) {
	UISearchBarIconSearch,
	UISearchBarIconClear,
	UISearchBarIconBookmark,
	UISearchBarIconResultsList,
};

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
- (void)searchBarBookmarkButtonClicked:(UISearchBar *)searchBar;
- (void)searchBarResultsListButtonClicked:(UISearchBar *)searchBar;
- (void)searchBar:(UISearchBar *)searchBar selectedScopeButtonIndexDidChange:(NSInteger)selectedScope;
@end

@protocol UISearchTextFieldDelegate <UITextFieldDelegate>
@end

@interface UISearchToken : NSObject
+ (UISearchToken *)tokenWithIcon:(nullable UIImage *)icon text:(NSString *)text;
@property (nullable, nonatomic, strong) id representedObject;
@end

@protocol UISearchSuggestion <NSObject>
@property (nullable, nonatomic, readonly) NSString *localizedSuggestion;
@property (nullable, nonatomic, readonly) NSString *localizedDescription;
@property (nullable, nonatomic, readonly) UIImage *iconImage;
@property (nullable, nonatomic, strong) id representedObject;
@optional
@property (nullable, nonatomic, readonly) NSAttributedString *localizedAttributedSuggestion;
@end

@interface UISearchSuggestionItem : NSObject <UISearchSuggestion>
+ (instancetype)suggestionWithLocalizedSuggestion:(NSString *)suggestion;
+ (instancetype)suggestionWithLocalizedSuggestion:(NSString *)suggestion descriptionString:(nullable NSString *)description;
+ (instancetype)suggestionWithLocalizedSuggestion:(NSString *)suggestion descriptionString:(nullable NSString *)description
	iconImage:(nullable UIImage *)icon;
+ (instancetype)suggestionWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion;
+ (instancetype)suggestionWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
	descriptionString:(nullable NSString *)description;
+ (instancetype)suggestionWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
	descriptionString:(nullable NSString *)description iconImage:(nullable UIImage *)icon;
- (instancetype)initWithLocalizedSuggestion:(NSString *)suggestion;
- (instancetype)initWithLocalizedSuggestion:(NSString *)suggestion localizedDescription:(nullable NSString *)description;
- (instancetype)initWithLocalizedSuggestion:(NSString *)suggestion localizedDescription:(nullable NSString *)description
	iconImage:(nullable UIImage *)icon;
- (instancetype)initWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion;
- (instancetype)initWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
	localizedDescription:(nullable NSString *)description;
- (instancetype)initWithLocalizedAttributedSuggestion:(NSAttributedString *)suggestion
	localizedDescription:(nullable NSString *)description iconImage:(nullable UIImage *)icon;
@end

@interface UISearchTextField : UITextField
@property (nonatomic, copy) NSArray<UISearchToken *> *tokens;
- (void)insertToken:(UISearchToken *)token atIndex:(NSInteger)tokenIndex;
- (void)removeTokenAtIndex:(NSInteger)tokenIndex;
- (UITextPosition *)positionOfTokenAtIndex:(NSInteger)tokenIndex;
- (NSArray<UISearchToken *> *)tokensInRange:(UITextRange *)textRange;
@property (nonatomic, readonly) UITextRange *textualRange;
- (void)replaceTextualPortionOfRange:(UITextRange *)textRange withToken:(UISearchToken *)token
	atIndex:(NSUInteger)tokenIndex;
@property (null_resettable, nonatomic, strong) UIColor *tokenBackgroundColor;
@property (nonatomic) BOOL allowsDeletingTokens;
@property (nonatomic) BOOL allowsCopyingTokens;
@property (nullable, nonatomic, copy) NSArray<id<UISearchSuggestion>> *searchSuggestions;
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
@property (nonatomic) NSInteger barStyle;
@property (nonatomic, getter=isTranslucent) BOOL translucent;
@property (nonatomic) BOOL showsBookmarkButton;
@property (nonatomic) BOOL showsSearchResultsButton;
@property (nonatomic, getter=isSearchResultsButtonSelected) BOOL searchResultsButtonSelected;
@property (nullable, nonatomic, copy) NSArray<NSString *> *scopeButtonTitles;
@property (nonatomic) NSInteger selectedScopeButtonIndex;
@property (nonatomic) BOOL showsScopeBar;
- (void)setShowsScopeBar:(BOOL)show animated:(BOOL)animate;
@property (nullable, nonatomic, strong) UIView *inputAccessoryView;
@property (nonatomic, readonly, strong) UITextInputAssistantItem *inputAssistantItem;
@property (nonatomic, getter=isEnabled) BOOL enabled;
@property (nonatomic, getter=isLookToDictateEnabled) BOOL lookToDictateEnabled;
@property (nullable, nonatomic, strong) UIImage *backgroundImage;
@property (nullable, nonatomic, strong) UIImage *scopeBarBackgroundImage;
@property (nonatomic) UIOffset searchFieldBackgroundPositionAdjustment;
@property (nonatomic) UIOffset searchTextPositionAdjustment;
- (void)setBackgroundImage:(nullable UIImage *)image forBarPosition:(NSInteger)position barMetrics:(NSInteger)metrics;
- (nullable UIImage *)backgroundImageForBarPosition:(NSInteger)position barMetrics:(NSInteger)metrics;
- (void)setSearchFieldBackgroundImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)searchFieldBackgroundImageForState:(UIControlState)state;
- (void)setImage:(nullable UIImage *)image forSearchBarIcon:(UISearchBarIcon)icon state:(UIControlState)state;
- (nullable UIImage *)imageForSearchBarIcon:(UISearchBarIcon)icon state:(UIControlState)state;
- (void)setScopeBarButtonBackgroundImage:(nullable UIImage *)image forState:(UIControlState)state;
- (nullable UIImage *)scopeBarButtonBackgroundImageForState:(UIControlState)state;
- (void)setScopeBarButtonDividerImage:(nullable UIImage *)image forLeftSegmentState:(UIControlState)left
	rightSegmentState:(UIControlState)right;
- (nullable UIImage *)scopeBarButtonDividerImageForLeftSegmentState:(UIControlState)left
	rightSegmentState:(UIControlState)right;
- (void)setScopeBarButtonTitleTextAttributes:(nullable NSDictionary<NSAttributedStringKey, id> *)attributes
	forState:(UIControlState)state;
- (nullable NSDictionary<NSAttributedStringKey, id> *)scopeBarButtonTitleTextAttributesForState:(UIControlState)state;
- (void)setPositionAdjustment:(UIOffset)adjustment forSearchBarIcon:(UISearchBarIcon)icon;
- (UIOffset)positionAdjustmentForSearchBarIcon:(UISearchBarIcon)icon;
@end

NS_ASSUME_NONNULL_END

#endif
