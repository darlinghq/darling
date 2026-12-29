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

#import "WKRHandleTable.h"

@interface WKRHandleEntry : NSObject {
@public
    id object;
    uint32_t references;
}
@end

@implementation WKRHandleEntry
@end

@implementation WKRHandleTable {
    NSMapTable *_handles;                                   // object (by pointer) -> NSNumber
    NSMutableDictionary<NSNumber *, WKRHandleEntry *> *_entries;
    NSMapTable<NSNumber *, id> *_clientObjects;             // weak values
    uint32_t _lastHandle;
}

- (instancetype)init
{
    if ((self = [super init])) {
        _handles = [NSMapTable mapTableWithKeyOptions:NSPointerFunctionsStrongMemory | NSPointerFunctionsObjectPointerPersonality
                                         valueOptions:NSPointerFunctionsStrongMemory];
        _entries = [NSMutableDictionary new];
        _clientObjects = [NSMapTable strongToWeakObjectsMapTable];
    }
    return self;
}

- (uint32_t)handleByRetainingObject:(id)object
{
    NSNumber *key = [_handles objectForKey:object];
    WKRHandleEntry *entry = key ? _entries[key] : nil;
    if (entry == nil) {
        if (++_lastHandle == 0) {
            _lastHandle = 1;
        }
        key = @(_lastHandle);
        entry = [WKRHandleEntry new];
        entry->object = object;
        _entries[key] = entry;
        [_handles setObject:key forKey:object];
    }
    entry->references++;
    return key.unsignedIntValue;
}

- (id)objectForHandle:(uint32_t)handle
{
    WKRHandleEntry *entry = _entries[@(handle)];
    return entry ? entry->object : nil;
}

- (void)releaseHandle:(uint32_t)handle references:(uint32_t)references
{
    WKRHandleEntry *entry = _entries[@(handle)];
    if (entry == nil) {
        return;
    }
    if (references < entry->references) {
        entry->references -= references;
        return;
    }
    [_handles removeObjectForKey:entry->object];
    [_entries removeObjectForKey:@(handle)];
}

- (id)clientObjectForHandle:(uint32_t)handle
{
    return [_clientObjects objectForKey:@(handle)];
}

- (void)setClientObject:(id)object forHandle:(uint32_t)handle
{
    [_clientObjects setObject:object forKey:@(handle)];
}

@end
