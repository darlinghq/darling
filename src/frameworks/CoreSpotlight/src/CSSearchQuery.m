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
#import "CSSearchQueryInternal.h"

NSErrorDomain const CSSearchQueryErrorDomain = @"CSSearchQueryErrorDomain";

__attribute__((visibility("hidden")))
extern NSArray<CSSearchableItem *> *CSCopyAllIndexedItemsSnapshot(void);

__attribute__((visibility("hidden")))
static BOOL CSStringContainsInsensitive(NSString *haystack, NSString *needle)
{
    if (haystack == nil || needle == nil || [needle length] == 0) {
        return NO;
    }
    return [haystack rangeOfString:needle options:NSCaseInsensitiveSearch].location != NSNotFound;
}

BOOL CSItemContainsText(CSSearchableItem *item, NSString *text)
{
    CSSearchableItemAttributeSet *attrs = item.attributeSet;
    if (CSStringContainsInsensitive(attrs.title, text) ||
        CSStringContainsInsensitive(attrs.displayName, text) ||
        CSStringContainsInsensitive(attrs.contentDescription, text) ||
        CSStringContainsInsensitive(attrs.textContent, text) ||
        CSStringContainsInsensitive(attrs.subject, text)) {
        return YES;
    }
    for (NSString *kw in attrs.keywords) {
        if (CSStringContainsInsensitive(kw, text)) {
            return YES;
        }
    }
    return NO;
}

__attribute__((visibility("hidden")))
static BOOL CSItemMatchesQuery(CSSearchableItem *item, NSString *query)
{
    NSString *trimmed = [query stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
    if ([trimmed isEqualToString:@"*"] || [trimmed caseInsensitiveCompare:@"true"] == NSOrderedSame ||
        [trimmed isEqualToString:@"TRUEPREDICATE"]) {
        return YES;
    }
    CSSearchableItemAttributeSet *attrs = item.attributeSet;
    NSRange eqRange = [trimmed rangeOfString:@"=="];
    if (eqRange.location != NSNotFound) {
        NSString *lhs = [[trimmed substringToIndex:eqRange.location] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        NSString *rhs = [[trimmed substringFromIndex:NSMaxRange(eqRange)] stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        NSCharacterSet *quotes = [NSCharacterSet characterSetWithCharactersInString:@"\"'"];
        rhs = [rhs stringByTrimmingCharactersInSet:quotes];
        if ([lhs isEqualToString:@"title"]) {
            return [attrs.title isEqualToString:rhs];
        } else if ([lhs isEqualToString:@"displayName"]) {
            return [attrs.displayName isEqualToString:rhs];
        } else if ([lhs isEqualToString:@"contentType"]) {
            return [attrs.contentType isEqualToString:rhs];
        } else if ([lhs isEqualToString:@"domainIdentifier"]) {
            return [item.domainIdentifier isEqualToString:rhs];
        } else if ([lhs isEqualToString:@"uniqueIdentifier"]) {
            return [item.uniqueIdentifier isEqualToString:rhs];
        } else if ([lhs isEqualToString:@"subject"]) {
            return [attrs.subject isEqualToString:rhs];
        }
        return NO;
    }
    return CSItemContainsText(item, trimmed);
}

BOOL CSIsStringArray(id value)
{
    if (![value isKindOfClass:[NSArray class]]) {
        return NO;
    }
    for (id elem in (NSArray *)value) {
        if (![elem isKindOfClass:[NSString class]]) {
            return NO;
        }
    }
    return YES;
}

NSError *CSMakeSearchQueryError(CSSearchQueryErrorCode code, NSString *description)
{
    return [NSError errorWithDomain:CSSearchQueryErrorDomain
                               code:code
                           userInfo:@{ NSLocalizedDescriptionKey: description }];
}

void CSSortItemsByRank(NSMutableArray<CSSearchableItem *> *items)
{
    [items sortUsingComparator:^NSComparisonResult(CSSearchableItem *a, CSSearchableItem *b) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
        NSComparisonResult r = [a compareByRank:b];
#pragma clang diagnostic pop
        return r != NSOrderedSame ? r : [a.uniqueIdentifier compare:b.uniqueIdentifier];
    }];
}

@implementation CSSearchQueryContext

@synthesize keyboardLanguage = _keyboardLanguage;

+ (BOOL)supportsSecureCoding { return YES; }

- (void)dealloc
{
    [_fetchAttributes release];
    [_filterQueries release];
    [_keyboardLanguage release];
    [super dealloc];
}

- (instancetype)init
{
    if ((self = [super init])) {
        _fetchAttributes = [[NSArray alloc] init];
        _filterQueries = [[NSArray alloc] init];
    }
    return self;
}

- (NSArray<NSString *> *)fetchAttributes { return [[_fetchAttributes retain] autorelease]; }
- (void)setFetchAttributes:(NSArray<NSString *> *)fetchAttributes
{
    NSArray *next = fetchAttributes != nil ? [fetchAttributes copy] : [[NSArray alloc] init];
    [_fetchAttributes release];
    _fetchAttributes = next;
}

- (NSArray<NSString *> *)filterQueries { return [[_filterQueries retain] autorelease]; }
- (void)setFilterQueries:(NSArray<NSString *> *)filterQueries
{
    NSArray *next = filterQueries != nil ? [filterQueries copy] : [[NSArray alloc] init];
    [_filterQueries release];
    _filterQueries = next;
}

- (CSSearchQuerySourceOptions)sourceOptions { return (CSSearchQuerySourceOptions)_sourceOptions; }
- (void)setSourceOptions:(CSSearchQuerySourceOptions)sourceOptions { _sourceOptions = (NSUInteger)sourceOptions; }

- (id)copyWithZone:(NSZone *)zone
{
    CSSearchQueryContext *copy = [[[self class] allocWithZone:zone] init];
    [copy->_fetchAttributes release];
    copy->_fetchAttributes = [_fetchAttributes copyWithZone:zone];
    [copy->_filterQueries release];
    copy->_filterQueries = [_filterQueries copyWithZone:zone];
    copy->_keyboardLanguage = [_keyboardLanguage copyWithZone:zone];
    copy->_sourceOptions = _sourceOptions;
    return copy;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        return;
    }
    [coder encodeObject:_fetchAttributes forKey:@"fetchAttributes"];
    [coder encodeObject:_filterQueries forKey:@"filterQueries"];
    [coder encodeObject:_keyboardLanguage forKey:@"keyboardLanguage"];
    [coder encodeInteger:(NSInteger)_sourceOptions forKey:@"sourceOptions"];
}

- (nullable instancetype)initWithCoder:(NSCoder *)coder
{
    if (![coder allowsKeyedCoding]) {
        [self release];
        return nil;
    }
    NSSet *strArray = [NSSet setWithObjects:[NSArray class], [NSString class], nil];
    NSArray *fetch = [coder decodeObjectOfClasses:strArray forKey:@"fetchAttributes"];
    NSArray *filters = [coder decodeObjectOfClasses:strArray forKey:@"filterQueries"];
    NSString *lang = [coder decodeObjectOfClass:[NSString class] forKey:@"keyboardLanguage"];
    NSInteger srcOpts = [coder decodeIntegerForKey:@"sourceOptions"];
    if (([coder respondsToSelector:@selector(error)] && [coder error] != nil) ||
        (fetch != nil && !CSIsStringArray(fetch)) || (filters != nil && !CSIsStringArray(filters))) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _fetchAttributes = fetch != nil ? [fetch copy] : [[NSArray alloc] init];
        _filterQueries = filters != nil ? [filters copy] : [[NSArray alloc] init];
        _keyboardLanguage = [lang copy];
        _sourceOptions = (NSUInteger)srcOpts;
    }
    return self;
}

@end

@implementation CSSearchQuery

- (instancetype)init
{
    [self release];
    [NSException raise:NSInvalidArgumentException format:@"-[CSSearchQuery init] is unavailable"];
    return nil;
}

- (instancetype)initWithQueryString:(NSString * _Nonnull)queryString queryContext:(CSSearchQueryContext * _Nullable)queryContext
{
    if (![queryString isKindOfClass:[NSString class]]) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _queryString = [queryString copy];
        _queryContext = queryContext != nil ? [queryContext copy] : [[CSSearchQueryContext alloc] init];
        _protectionClasses = [[NSArray alloc] initWithObjects:NSFileProtectionCompleteUntilFirstUserAuthentication, nil];
        _lock = [[NSLock alloc] init];
        _queue = dispatch_queue_create("com.apple.corespotlight.query", DISPATCH_QUEUE_SERIAL);
    }
    return self;
}

- (instancetype)initWithQueryString:(NSString *)queryString attributes:(NSArray<NSString *> * _Nullable)attributes
{
    CSSearchQueryContext *ctx = [[CSSearchQueryContext alloc] init];
    ctx.fetchAttributes = attributes;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
    self = [self initWithQueryString:queryString queryContext:ctx];
#pragma clang diagnostic pop
    [ctx release];
    return self;
}

- (void)dealloc
{
    [_queryString release];
    [_queryContext release];
    if (_foundItemsHandler != NULL) {
        Block_release(_foundItemsHandler);
    }
    if (_completionHandler != NULL) {
        Block_release(_completionHandler);
    }
    [_protectionClasses release];
    [_lock release];
    if (_queue != NULL) {
        dispatch_release(_queue);
    }
    [super dealloc];
}

- (BOOL)isCancelled
{
    [_lock lock];
    BOOL val = _cancelled;
    [_lock unlock];
    return val;
}

- (NSUInteger)foundItemCount
{
    [_lock lock];
    NSUInteger count = _foundItemCount;
    [_lock unlock];
    return count;
}

- (void (^)(NSArray<CSSearchableItem *> *))foundItemsHandler
{
    [_lock lock];
    void (^copy)(NSArray<CSSearchableItem *> *) = _foundItemsHandler ? Block_copy(_foundItemsHandler) : NULL;
    [_lock unlock];
    return [(id)copy autorelease];
}

- (void)setFoundItemsHandler:(void (^)(NSArray<CSSearchableItem *> *))foundItemsHandler
{
    void (^copy)(NSArray<CSSearchableItem *> *) = foundItemsHandler ? Block_copy(foundItemsHandler) : NULL;
    [_lock lock];
    if (_foundItemsHandler != NULL) {
        Block_release(_foundItemsHandler);
    }
    _foundItemsHandler = copy;
    [_lock unlock];
}

- (void (^)(NSError * _Nullable))completionHandler
{
    [_lock lock];
    void (^copy)(NSError * _Nullable) = _completionHandler ? Block_copy(_completionHandler) : NULL;
    [_lock unlock];
    return [(id)copy autorelease];
}

- (void)setCompletionHandler:(void (^)(NSError * _Nullable))completionHandler
{
    void (^copy)(NSError * _Nullable) = completionHandler ? Block_copy(completionHandler) : NULL;
    [_lock lock];
    if (_completionHandler != NULL) {
        Block_release(_completionHandler);
    }
    _completionHandler = copy;
    [_lock unlock];
}

- (NSArray<NSFileProtectionType> *)protectionClasses
{
    [_lock lock];
    NSArray<NSFileProtectionType> *val = [[_protectionClasses retain] autorelease];
    [_lock unlock];
    return val;
}

- (void)setProtectionClasses:(NSArray<NSFileProtectionType> *)protectionClasses
{
    NSArray<NSFileProtectionType> *next = protectionClasses != nil ? [protectionClasses copy] : [[NSArray alloc] init];
    [_lock lock];
    [_protectionClasses release];
    _protectionClasses = next;
    [_lock unlock];
}

- (CSSearchQueryContext *)cs_queryContext
{
    return _queryContext;
}

- (NSArray<CSSearchableItem *> *)cs_resultsForQueryString:(NSString *)queryString
                                                  inItems:(NSArray<CSSearchableItem *> *)items
                                                    error:(NSError **)error
{
    if ([queryString length] == 0) {
        *error = CSMakeSearchQueryError(CSSearchQueryErrorCodeInvalidQuery, @"Empty query string");
        return nil;
    }
    NSMutableArray<CSSearchableItem *> *matches = [NSMutableArray array];
    for (CSSearchableItem *item in items) {
        if (CSItemMatchesQuery(item, queryString)) {
            [matches addObject:item];
        }
    }
    CSSortItemsByRank(matches);
    return matches;
}

- (BOOL)cs_claimStart
{
    [_lock lock];
    BOOL first = !_started;
    _started = YES;
    [_lock unlock];
    return first;
}

- (void)start
{
    if (![self cs_claimStart]) {
        // QUIRK: a second start raises NSGenericException. Not documented. Evidence: black-box
        // observation on macOS 26.7.3 (tier 2), of an immediate second start only.
        // Test: tests/src/test_corespotlight_userquery.m
        [NSException raise:NSGenericException format:@"The query was already started"];
    }
    [self cs_runClaimedStart];
}

- (void)cs_runClaimedStart
{
    [_lock lock];
    void (^foundHandler)(NSArray<CSSearchableItem *> *) = _foundItemsHandler ? Block_copy(_foundItemsHandler) : NULL;
    void (^completion)(NSError * _Nullable) = _completionHandler ? Block_copy(_completionHandler) : NULL;
    NSString *queryStr = [_queryString copy];
    [_lock unlock];

    dispatch_async(_queue, ^{
        @autoreleasepool {
            if ([self isCancelled]) {
                if (completion != NULL) {
                    completion([NSError errorWithDomain:CSSearchQueryErrorDomain
                                                   code:CSSearchQueryErrorCodeCancelled
                                               userInfo:@{ NSLocalizedDescriptionKey: @"Query cancelled" }]);
                }
                return;
            }
            NSArray<CSSearchableItem *> *snapshot = CSCopyAllIndexedItemsSnapshot();
            NSError *searchError = nil;
            NSArray<CSSearchableItem *> *matches = [[self cs_resultsForQueryString:queryStr
                                                                           inItems:snapshot
                                                                             error:&searchError] retain];
            [snapshot release];
            if (matches == nil) {
                if (completion != NULL) {
                    completion(searchError);
                }
                return;
            }

            if ([self isCancelled]) {
                [matches release];
                if (completion != NULL) {
                    completion([NSError errorWithDomain:CSSearchQueryErrorDomain
                                                   code:CSSearchQueryErrorCodeCancelled
                                               userInfo:@{ NSLocalizedDescriptionKey: @"Query cancelled" }]);
                }
                return;
            }

            [_lock lock];
            _foundItemCount = [matches count];
            [_lock unlock];

            if ([matches count] > 0 && foundHandler != NULL) {
                foundHandler(matches);
            }
            [matches release];

            if (completion != NULL) {
                NSError *err = [self isCancelled] ? [NSError errorWithDomain:CSSearchQueryErrorDomain
                                                                        code:CSSearchQueryErrorCodeCancelled
                                                                    userInfo:@{ NSLocalizedDescriptionKey: @"Query cancelled" }] : nil;
                completion(err);
            }
        }
    });

    if (foundHandler != NULL) {
        Block_release(foundHandler);
    }
    if (completion != NULL) {
        Block_release(completion);
    }
    [queryStr release];
}

- (void)cancel
{
    [_lock lock];
    _cancelled = YES;
    [_lock unlock];
}

@end
