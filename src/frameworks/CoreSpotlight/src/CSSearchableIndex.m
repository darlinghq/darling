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

#import <CoreSpotlight/CSSearchableIndex.h>
#import <dispatch/dispatch.h>

NSString * const CSIndexErrorDomain = @"CSIndexErrorDomain";

static NSString * const kCSDefaultIndexName = @"__CSDefaultSearchableIndex__";

__attribute__((visibility("hidden")))
@interface CSInMemoryIndexStore : NSObject
{
@public
    NSMutableDictionary<NSString *, CSSearchableItem *> *_items;
    NSData *_clientState;
    NSLock *_lock;
    dispatch_queue_t _queue;
}
@end

@implementation CSInMemoryIndexStore

- (instancetype)init
{
    if ((self = [super init])) {
        _items = [[NSMutableDictionary alloc] init];
        _lock = [[NSLock alloc] init];
        _queue = dispatch_queue_create("com.apple.corespotlight.index", DISPATCH_QUEUE_SERIAL);
    }
    return self;
}

- (void)dealloc
{
    [_items release];
    [_clientState release];
    [_lock release];
    if (_queue != NULL) {
        dispatch_release(_queue);
    }
    [super dealloc];
}

@end

__attribute__((visibility("hidden")))
static CSInMemoryIndexStore *CSStoreForName(NSString *name)
{
    static NSMutableDictionary<NSString *, CSInMemoryIndexStore *> *stores = nil;
    static NSLock *registryLock = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        stores = [[NSMutableDictionary alloc] init];
        registryLock = [[NSLock alloc] init];
    });
    [registryLock lock];
    CSInMemoryIndexStore *store = [stores objectForKey:name];
    if (store == nil) {
        store = [[[CSInMemoryIndexStore alloc] init] autorelease];
        [stores setObject:store forKey:name];
    }
    [store retain];
    [registryLock unlock];
    return [store autorelease];
}

__attribute__((visibility("hidden")))
NSArray<CSSearchableItem *> *CSCopyIndexedItemsSnapshot(NSString *indexName)
{
    NSString *key = (indexName != nil && [indexName length] > 0) ? indexName : kCSDefaultIndexName;
    CSInMemoryIndexStore *store = CSStoreForName(key);
    NSMutableArray<CSSearchableItem *> *result = [[NSMutableArray alloc] init];
    [store->_lock lock];
    for (NSString *itemKey in store->_items) {
        CSSearchableItem *itemCopy = [[store->_items objectForKey:itemKey] copy];
        if (itemCopy != nil) {
            [result addObject:itemCopy];
            [itemCopy release];
        }
    }
    [store->_lock unlock];
    return result;
}

__attribute__((visibility("hidden")))
static NSError *CSIndexError(CSIndexErrorCode code, NSString *description)
{
    NSDictionary *info = description != nil ? @{ NSLocalizedDescriptionKey: description } : nil;
    return [NSError errorWithDomain:CSIndexErrorDomain code:code userInfo:info];
}

__attribute__((visibility("hidden")))
static void CSDispatchIndexCompletion(dispatch_queue_t queue,
                                      void (^ __nullable completionHandler)(NSError * __nullable error),
                                      NSError * __nullable error)
{
    if (completionHandler == NULL) {
        return;
    }
    void (^handlerCopy)(NSError *) = Block_copy(completionHandler);
    NSError *retainedError = [error retain];
    dispatch_async(queue, ^{
        handlerCopy(retainedError);
    });
    Block_release(handlerCopy);
    [retainedError release];
}

@implementation CSSearchableIndex

@synthesize indexDelegate = _indexDelegate;

+ (BOOL)isIndexingAvailable
{
    return YES;
}

+ (instancetype)defaultSearchableIndex
{
    static CSSearchableIndex *defaultIndex = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        defaultIndex = [[CSSearchableIndex alloc] initWithName:kCSDefaultIndexName protectionClass:nil];
    });
    return defaultIndex;
}

- (instancetype)init
{
    return [self initWithName:kCSDefaultIndexName protectionClass:nil];
}

- (instancetype)initWithName:(NSString *)name
{
    return [self initWithName:name protectionClass:nil];
}

- (instancetype)initWithName:(NSString *)name protectionClass:(nullable NSFileProtectionType)protectionClass
{
    if (![name isKindOfClass:[NSString class]] || [name length] == 0) {
        [self release];
        return nil;
    }
    if ((self = [super init])) {
        _name = [name copy];
        _protectionClass = [protectionClass copy];
        _store = [CSStoreForName(_name) retain];
    }
    return self;
}

- (void)dealloc
{
    [_name release];
    [_protectionClass release];
    [_store release];
    [super dealloc];
}

- (void)indexSearchableItems:(NSArray<CSSearchableItem *> *)items
           completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler
{
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    if (![items isKindOfClass:[NSArray class]]) {
        CSDispatchIndexCompletion(store->_queue, completionHandler,
                                  CSIndexError(CSIndexErrorCodeInvalidItemError, @"Items array must not be nil"));
        return;
    }
    for (id obj in items) {
        if (![obj isKindOfClass:[CSSearchableItem class]]) {
            CSDispatchIndexCompletion(store->_queue, completionHandler,
                                      CSIndexError(CSIndexErrorCodeInvalidItemError, @"Invalid item in array"));
            return;
        }
        CSSearchableItem *item = (CSSearchableItem *)obj;
        if ([item.uniqueIdentifier length] == 0 || item.attributeSet == nil) {
            CSDispatchIndexCompletion(store->_queue, completionHandler,
                                      CSIndexError(CSIndexErrorCodeInvalidItemError, @"Item missing identifier or attributeSet"));
            return;
        }
    }
    [store->_lock lock];
    for (CSSearchableItem *item in items) {
        if (item.isUpdate && [store->_items objectForKey:item.uniqueIdentifier] == nil) {
            continue;
        }
        CSSearchableItem *copyItem = [item copy];
        if (copyItem != nil) {
            [store->_items setObject:copyItem forKey:copyItem.uniqueIdentifier];
            [copyItem release];
        }
    }
    [store->_lock unlock];
    CSDispatchIndexCompletion(store->_queue, completionHandler, nil);
}

- (void)deleteSearchableItemsWithIdentifiers:(NSArray<NSString *> *)identifiers
                           completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler
{
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    if (![identifiers isKindOfClass:[NSArray class]]) {
        CSDispatchIndexCompletion(store->_queue, completionHandler,
                                  CSIndexError(CSIndexErrorCodeInvalidItemError, @"Identifiers array must not be nil"));
        return;
    }
    for (id obj in identifiers) {
        if (![obj isKindOfClass:[NSString class]] || [(NSString *)obj length] == 0) {
            CSDispatchIndexCompletion(store->_queue, completionHandler,
                                      CSIndexError(CSIndexErrorCodeInvalidItemError, @"Invalid identifier in array"));
            return;
        }
    }
    [store->_lock lock];
    [store->_items removeObjectsForKeys:identifiers];
    [store->_lock unlock];
    CSDispatchIndexCompletion(store->_queue, completionHandler, nil);
}

- (void)deleteSearchableItemsWithDomainIdentifiers:(NSArray<NSString *> *)domainIdentifiers
                                 completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler
{
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    if (![domainIdentifiers isKindOfClass:[NSArray class]]) {
        CSDispatchIndexCompletion(store->_queue, completionHandler,
                                  CSIndexError(CSIndexErrorCodeInvalidItemError, @"Domain identifiers array must not be nil"));
        return;
    }
    NSMutableArray<NSString *> *prefixes = [[NSMutableArray alloc] initWithCapacity:[domainIdentifiers count]];
    for (id obj in domainIdentifiers) {
        if (![obj isKindOfClass:[NSString class]] || [(NSString *)obj length] == 0) {
            [prefixes release];
            CSDispatchIndexCompletion(store->_queue, completionHandler,
                                      CSIndexError(CSIndexErrorCodeInvalidItemError, @"Invalid domain identifier"));
            return;
        }
        [prefixes addObject:[(NSString *)obj stringByAppendingString:@"."]];
    }
    [store->_lock lock];
    NSMutableArray<NSString *> *keysToDelete = [[NSMutableArray alloc] init];
    for (NSString *key in store->_items) {
        CSSearchableItem *item = [store->_items objectForKey:key];
        NSString *itemDomain = item.domainIdentifier;
        if (itemDomain == nil) {
            continue;
        }
        BOOL match = NO;
        NSUInteger i;
        for (i = 0; i < [domainIdentifiers count]; i++) {
            if ([itemDomain isEqualToString:[domainIdentifiers objectAtIndex:i]] ||
                [itemDomain hasPrefix:[prefixes objectAtIndex:i]]) {
                match = YES;
                break;
            }
        }
        if (match) {
            [keysToDelete addObject:key];
        }
    }
    [store->_items removeObjectsForKeys:keysToDelete];
    [keysToDelete release];
    [store->_lock unlock];
    [prefixes release];
    CSDispatchIndexCompletion(store->_queue, completionHandler, nil);
}

- (void)deleteAllSearchableItemsWithCompletionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler
{
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    [store->_lock lock];
    [store->_items removeAllObjects];
    [store->_clientState release];
    store->_clientState = nil;
    [store->_lock unlock];
    CSDispatchIndexCompletion(store->_queue, completionHandler, nil);
}

@end

@implementation CSSearchableIndex (CSOptionalBatching)

- (void)beginIndexBatch
{
}

- (void)endIndexBatchWithExpectedClientState:(nullable NSData *)expectedClientState
                              newClientState:(NSData *)newClientState
                           completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler
{
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    if (![newClientState isKindOfClass:[NSData class]]) {
        CSDispatchIndexCompletion(store->_queue, completionHandler,
                                  CSIndexError(CSIndexErrorCodeInvalidClientStateError, @"Invalid client state"));
        return;
    }
    [store->_lock lock];
    BOOL matches = (expectedClientState == nil && store->_clientState == nil) ||
                   (expectedClientState != nil && [expectedClientState isEqualToData:store->_clientState]);
    if (!matches) {
        [store->_lock unlock];
        CSDispatchIndexCompletion(store->_queue, completionHandler,
                                  CSIndexError(CSIndexErrorCodeMismatchedClientState, @"Mismatched client state"));
        return;
    }
    NSData *copied = [newClientState copy];
    [store->_clientState release];
    store->_clientState = copied;
    [store->_lock unlock];
    CSDispatchIndexCompletion(store->_queue, completionHandler, nil);
}

- (void)endIndexBatchWithClientState:(NSData *)clientState
                   completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler
{
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    if (![clientState isKindOfClass:[NSData class]]) {
        CSDispatchIndexCompletion(store->_queue, completionHandler,
                                  CSIndexError(CSIndexErrorCodeInvalidClientStateError, @"Invalid client state"));
        return;
    }
    [store->_lock lock];
    NSData *copied = [clientState copy];
    [store->_clientState release];
    store->_clientState = copied;
    [store->_lock unlock];
    CSDispatchIndexCompletion(store->_queue, completionHandler, nil);
}

- (void)fetchLastClientStateWithCompletionHandler:(void (^)(NSData * __nullable clientState, NSError * __nullable error))completionHandler
{
    if (completionHandler == NULL) {
        return;
    }
    CSInMemoryIndexStore *store = (CSInMemoryIndexStore *)_store;
    [store->_lock lock];
    NSData *stateCopy = [store->_clientState copy];
    [store->_lock unlock];
    void (^handlerCopy)(NSData *, NSError *) = Block_copy(completionHandler);
    dispatch_async(store->_queue, ^{
        handlerCopy(stateCopy, nil);
    });
    Block_release(handlerCopy);
    [stateCopy release];
}

@end
