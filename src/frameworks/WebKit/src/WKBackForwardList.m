/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import "WKBackForwardListInternal.h"
#import <objc/runtime.h>

static char itemsKey, positionKey;

@implementation WKBackForwardList

- (instancetype)init {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &itemsKey, [NSMutableArray array], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (NSUInteger)_position {
    return [objc_getAssociatedObject(self, &positionKey) unsignedIntegerValue];
}

- (void)_setPosition:(NSUInteger)position {
    objc_setAssociatedObject(self, &positionKey, [NSNumber numberWithUnsignedInteger:position],
        OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

- (WKBackForwardListItem *)itemAtIndex:(NSInteger)index {
    NSArray *items = objc_getAssociatedObject(self, &itemsKey);
    NSUInteger position = [self _position];
    if (index < -(NSInteger)position || index >= (NSInteger)(items.count - position)) {
        return nil;
    }
    return [items objectAtIndex:(NSInteger)position + index];
}

- (WKBackForwardListItem *)currentItem { return [self itemAtIndex:0]; }
- (WKBackForwardListItem *)backItem { return [self itemAtIndex:-1]; }
- (WKBackForwardListItem *)forwardItem { return [self itemAtIndex:1]; }

- (NSArray<WKBackForwardListItem *> *)backList {
    NSArray *items = objc_getAssociatedObject(self, &itemsKey);
    return [items subarrayWithRange:NSMakeRange(0, [self _position])];
}

- (NSArray<WKBackForwardListItem *> *)forwardList {
    NSArray *items = objc_getAssociatedObject(self, &itemsKey);
    NSUInteger position = [self _position];
    return items.count ? [items subarrayWithRange:NSMakeRange(position + 1, items.count - position - 1)] : [NSArray array];
}

- (void)_addItem:(WKBackForwardListItem *)item {
    NSMutableArray *items = objc_getAssociatedObject(self, &itemsKey);
    if (items.count) {
        NSUInteger position = [self _position];
        [items removeObjectsInRange:NSMakeRange(position + 1, items.count - position - 1)];
    }
    [items addObject:item];
    [self _setPosition:items.count - 1];
}

- (BOOL)_containsItem:(WKBackForwardListItem *)item {
    NSArray *items = objc_getAssociatedObject(self, &itemsKey);
    return [items indexOfObjectIdenticalTo:item] != NSNotFound;
}

- (void)_makeCurrentItem:(WKBackForwardListItem *)item {
    NSArray *items = objc_getAssociatedObject(self, &itemsKey);
    NSUInteger position = [items indexOfObjectIdenticalTo:item];
    if (position != NSNotFound) {
        [self _setPosition:position];
    }
}

@end
