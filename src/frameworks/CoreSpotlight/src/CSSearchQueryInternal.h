/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <CoreSpotlight/CSSearchQuery.h>
#import <CoreSpotlight/CSSearchableItem.h>

NS_ASSUME_NONNULL_BEGIN

#define CS_HIDDEN __attribute__((visibility("hidden")))

CS_HIDDEN BOOL CSIsStringArray(id _Nullable value);
CS_HIDDEN BOOL CSItemContainsText(CSSearchableItem *item, NSString *text);
CS_HIDDEN void CSSortItemsByRank(NSMutableArray<CSSearchableItem *> *items);
CS_HIDDEN NSError *CSMakeSearchQueryError(CSSearchQueryErrorCode code, NSString *description);

@interface CSSearchQuery (CSInternal)

- (CSSearchQueryContext *)cs_queryContext;

/* -start in two steps, for the Swift API: NO if the query was started before, then the run. */
- (BOOL)cs_claimStart;
- (void)cs_runClaimedStart;

/* What -start delivers, in delivery order; nil with an error when the query cannot be run. */
- (nullable NSArray<CSSearchableItem *> *)cs_resultsForQueryString:(NSString *)queryString
                                                           inItems:(NSArray<CSSearchableItem *> *)items
                                                             error:(NSError * _Nullable * _Nonnull)error;

@end

NS_ASSUME_NONNULL_END
