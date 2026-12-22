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

#import <CoreSpotlight/CSUserQuery.h>
#import "CSSearchQueryInternal.h"

/*
 Stored but not read by a search: the context's enableRankedResults,
 maxRankedResultCount, maxSuggestionCount, disableSemanticSearch, current
 suggestion, fetchAttributes, keyboardLanguage and sourceOptions, and the
 query's protectionClasses.
 */
@implementation CSUserQuery

@synthesize foundSuggestionsHandler = _foundSuggestionsHandler;

- (instancetype)initWithUserQueryString:(NSString *)userQueryString userQueryContext:(CSUserQueryContext *)userQueryContext
{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
    // GUESS: a nil string searches like an empty one.
    return [super initWithQueryString:userQueryString != nil ? userQueryString : @""
                         queryContext:userQueryContext != nil ? userQueryContext : [CSUserQueryContext userQueryContext]];
#pragma clang diagnostic pop
}

- (void)dealloc
{
    [_foundSuggestionsHandler release];
    [super dealloc];
}

// Nothing has to be loaded ahead of a search here.
+ (void)prepare
{
}

+ (void)prepareProtectionClasses:(NSArray<NSString *> *)protectionClasses
{
}

// Darling produces no suggestions, so the handler is never called.
- (NSInteger)foundSuggestionCount
{
    return 0;
}

// Darling ranks by rankingHint only and keeps no record of what a person chose.
- (void)userEngagedWithItem:(CSSearchableItem *)item
               visibleItems:(NSArray<CSSearchableItem *> *)visibleItems
        userInteractionType:(CSUserInteraction)userInteractionType
{
}

- (void)userEngagedWithSuggestion:(CSSuggestion *)suggestion
               visibleSuggestions:(NSArray<CSSuggestion *> *)visibleSuggestions
              userInteractionType:(CSUserInteraction)userInteractionType
{
}

// The string is what a person typed, never a predicate.
- (NSArray<CSSearchableItem *> *)cs_resultsForQueryString:(NSString *)queryString
                                                  inItems:(NSArray<CSSearchableItem *> *)items
                                                    error:(NSError **)error
{
    CSSearchQueryContext *context = [self cs_queryContext];
    // Filters cannot be evaluated here; returning unfiltered items would be wrong.
    if ([context.filterQueries count] > 0) {
        *error = CSMakeSearchQueryError(CSSearchQueryErrorCodeUnknown, @"Filter queries are not supported");
        return nil;
    }
    // GUESS: every typed word, less the punctuation around it, must occur in the item's text, so an
    // empty string matches every item, and "C#" matches any "C". Case is ignored; accents must match.
    NSCharacterSet *punctuation = [NSCharacterSet punctuationCharacterSet];
    NSArray<NSString *> *words = [queryString componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    NSMutableArray<CSSearchableItem *> *matches = [NSMutableArray array];
    for (CSSearchableItem *item in items) {
        BOOL matchesAll = YES;
        for (NSString *typed in words) {
            NSString *word = [typed stringByTrimmingCharactersInSet:punctuation];
            // A word of punctuation only is searched as typed.
            if ([word length] == 0) {
                word = typed;
            }
            if ([word length] > 0 && !CSItemContainsText(item, word)) {
                matchesAll = NO;
                break;
            }
        }
        if (matchesAll) {
            [matches addObject:item];
        }
    }
    CSSortItemsByRank(matches);
    if ([context isKindOfClass:[CSUserQueryContext class]]) {
        NSInteger limit = ((CSUserQueryContext *)context).maxResultCount;
        // GUESS for a negative value: no limit, like 0.
        if (limit > 0 && (NSUInteger)limit < [matches count]) {
            [matches removeObjectsInRange:NSMakeRange(limit, [matches count] - limit)];
        }
    }
    return matches;
}

@end
