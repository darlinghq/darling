/*
 This file is part of Darling.

 Copyright (C) 2020 Lubos Dolezel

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

#import <MobileAsset/MAAssetQuery.h>
#import <darling-stub-forwarding.h>
#import <dispatch/dispatch.h>

@implementation MAAssetQuery

@synthesize assetType = _assetType;

- (instancetype)initWithType:(NSString *)assetType {
    self = [super init];
    if (self) {
        _assetType = [assetType copy];
        _results = nil;
    }
    return self;
}

- (void)dealloc {
    [_assetType release];
    [_results release];
    [super dealloc];
}

// Darling has no mobileassetd daemon, so completed queries report MAQuerySuccessful
// with an empty results array (matching existing queryMetaDataSync and callers).
- (void)_populateEmptyResults {
    @synchronized(self) {
        if (!_results) {
            _results = [[NSArray alloc] init];
        }
    }
}

- (NSArray<MAAsset *> *)results {
    NSArray<MAAsset *> *res = nil;
    @synchronized(self) {
        res = [[_results retain] autorelease];
    }
    return res;
}

- (void)returnTypes:(NSInteger)returnTypes {
    (void)returnTypes;
}

- (void)augmentResultsWithState:(BOOL)augment {
    (void)augment;
}

- (NSInteger)addKeyValuePair:(NSString *)key with:(NSString *)value {
    if (![key isKindOfClass:[NSString class]] || ![value isKindOfClass:[NSString class]]) {
        return 1;
    }
    return MAQuerySuccessful;
}

- (NSInteger)addKeyValueArray:(NSString *)key with:(NSMutableArray *)values {
    if (![key isKindOfClass:[NSString class]] || ![values isKindOfClass:[NSMutableArray class]]) {
        return 1;
    }
    return MAQuerySuccessful;
}

- (NSInteger)addKeyValueNull:(NSString *)key {
    if (![key isKindOfClass:[NSString class]]) {
        return 1;
    }
    return MAQuerySuccessful;
}

- (MAQueryResult)queryMetaDataSync {
    [self _populateEmptyResults];
    return MAQuerySuccessful;
}

- (void)queryMetaData:(void (^)(MAQueryResult result))completion {
    void (^copied)(MAQueryResult) = [completion copy];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            [self _populateEmptyResults];
            if (copied) {
                copied(MAQuerySuccessful);
            }
        }
    });
    [copied release];
}

- (void)queryMetaDataWithError:(void (^)(MAQueryResult result, NSError *error))completion {
    void (^copied)(MAQueryResult, NSError *) = [completion copy];
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            [self _populateEmptyResults];
            if (copied) {
                copied(MAQuerySuccessful, nil);
            }
        }
    });
    [copied release];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
