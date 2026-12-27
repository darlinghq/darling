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

#ifndef UIKIT_UIFINDINTERACTION_H
#define UIKIT_UIFINDINTERACTION_H

#import <UIKit/UITextInput.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIMenu.h>
#import <UIKit/UIColor.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIFindSessionSearchResultDisplayStyle) {
	UIFindSessionSearchResultDisplayStyleCurrentAndTotal,
	UIFindSessionSearchResultDisplayStyleTotal,
	UIFindSessionSearchResultDisplayStyleNone,
};

typedef NS_ENUM(NSInteger, UITextSearchMatchMethod) {
	UITextSearchMatchMethodContains,
	UITextSearchMatchMethodStartsWith,
	UITextSearchMatchMethodFullWord,
};

typedef NS_ENUM(NSInteger, UITextSearchFoundTextStyle) {
	UITextSearchFoundTextStyleNormal,
	UITextSearchFoundTextStyleFound,
	UITextSearchFoundTextStyleHighlighted,
};

typedef id<NSObject, NSCopying> UITextSearchDocumentIdentifier;

@interface UITextSearchOptions : NSObject
@property (nonatomic, readonly) UITextSearchMatchMethod wordMatchMethod;
@property (nonatomic, readonly) NSStringCompareOptions stringCompareOptions;
@end

@protocol UITextSearchAggregator <NSObject>
@property (nonatomic, readonly) NSOrderedSet<UITextRange *> *allFoundRanges;
- (void)foundRange:(UITextRange *)range forSearchString:(NSString *)string
	inDocument:(nullable UITextSearchDocumentIdentifier)document;
- (void)invalidateFoundRange:(UITextRange *)range inDocument:(nullable UITextSearchDocumentIdentifier)document;
- (void)invalidate;
- (void)finishedSearching;
@end

@protocol UITextSearching <NSObject>
@property (nullable, readonly) UITextRange *selectedTextRange;
- (NSComparisonResult)compareFoundRange:(UITextRange *)foundRange toRange:(UITextRange *)toRange
	inDocument:(nullable UITextSearchDocumentIdentifier)document;
- (void)performTextSearchWithQueryString:(NSString *)string usingOptions:(UITextSearchOptions *)options
	resultAggregator:(id<UITextSearchAggregator>)aggregator;
- (void)decorateFoundTextRange:(UITextRange *)range inDocument:(nullable UITextSearchDocumentIdentifier)document
	usingStyle:(UITextSearchFoundTextStyle)style;
- (void)clearAllDecoratedFoundText;
@optional
@property (nonatomic, readonly) BOOL supportsTextReplacement;
- (BOOL)shouldReplaceFoundTextInRange:(UITextRange *)range inDocument:(nullable UITextSearchDocumentIdentifier)document
	withText:(NSString *)replacementText;
- (void)replaceFoundTextInRange:(UITextRange *)range inDocument:(nullable UITextSearchDocumentIdentifier)document
	withText:(NSString *)replacementText;
- (void)replaceAllOccurrencesOfQueryString:(NSString *)queryString usingOptions:(UITextSearchOptions *)options
	withText:(NSString *)replacementText;
- (void)willHighlightFoundTextRange:(UITextRange *)range inDocument:(nullable UITextSearchDocumentIdentifier)document;
- (void)scrollRangeToVisible:(UITextRange *)range inDocument:(nullable UITextSearchDocumentIdentifier)document;
@property (nullable, readonly) UITextSearchDocumentIdentifier selectedTextSearchDocument;
- (NSComparisonResult)compareOrderFromDocument:(UITextSearchDocumentIdentifier)fromDocument
	toDocument:(UITextSearchDocumentIdentifier)toDocument;
@end

/* Abstract: subclasses answer for one searchable body of text. */
@interface UIFindSession : NSObject
@property (nonatomic, readonly) NSInteger resultCount;
@property (nonatomic, readonly) NSInteger highlightedResultIndex;
@property (nonatomic) UIFindSessionSearchResultDisplayStyle searchResultDisplayStyle;
@property (nonatomic, readonly) BOOL supportsReplacement;
@property (nonatomic, readonly) BOOL allowsReplacement;
@property (nonatomic, readonly) BOOL allowsReplacementForCurrentlyHighlightedResult;
- (void)performSearchWithQuery:(NSString *)query options:(nullable UITextSearchOptions *)options;
- (void)performSingleReplacementWithSearchQuery:(NSString *)searchQuery
	replacementString:(NSString *)replacementString options:(nullable UITextSearchOptions *)options;
- (void)replaceAllInstancesOfSearchQuery:(NSString *)searchQuery
	withReplacementString:(NSString *)replacementString options:(nullable UITextSearchOptions *)options;
- (void)highlightNextResultInDirection:(UITextStorageDirection)direction;
- (void)invalidateFoundResults;
@end

@interface UITextSearchingFindSession : UIFindSession
@property (nullable, nonatomic, readonly, weak) id<UITextSearching> searchableObject;
- (instancetype)initWithSearchableObject:(id<UITextSearching>)searchableObject;
@end

@class UIFindInteraction;

@protocol UIFindInteractionDelegate <NSObject>
- (nullable UIFindSession *)findInteraction:(UIFindInteraction *)interaction sessionForView:(UIView *)view;
@optional
- (void)findInteraction:(UIFindInteraction *)interaction didBeginFindSession:(UIFindSession *)session;
- (void)findInteraction:(UIFindInteraction *)interaction didEndFindSession:(UIFindSession *)session;
@end

@interface UIFindInteraction : NSObject <UIInteraction>
@property (nonatomic, readonly, getter=isFindNavigatorVisible) BOOL findNavigatorVisible;
@property (nullable, nonatomic, readonly) UIFindSession *activeFindSession;
@property (nullable, nonatomic, copy) NSString *searchText;
@property (nullable, nonatomic, copy) NSString *replacementText;
@property (nullable, nonatomic, copy) UIMenu *_Nullable (^optionsMenuProvider)(NSArray<UIMenuElement *> *defaultOptions);
@property (nullable, nonatomic, weak, readonly) id<UIFindInteractionDelegate> delegate;
- (instancetype)initWithSessionDelegate:(id<UIFindInteractionDelegate>)sessionDelegate;
- (void)presentFindNavigatorShowingReplace:(BOOL)showingReplace;
- (void)dismissFindNavigator;
- (void)findNext;
- (void)findPrevious;
- (void)updateResultCount;
@end

NS_ASSUME_NONNULL_END

#endif
