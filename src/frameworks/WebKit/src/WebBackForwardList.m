/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <WebKit/WebBackForwardList.h>
#import <WebKit/WebHistoryItem.h>
#import <WebKit/WebView.h>
#import "WebViewInternal.h"
#import "WKStubForwarding.h"

// The list is the runner's: this mirrors the items it reported, and going to an item asks the web
// view to go there. -addItem: is only local.
@interface WebBackForwardListPrivate : NSObject {
@public
    WebView *webView;          // not retained
    NSMutableArray *items;
    NSInteger current;         // index in items, or -1
    int capacity;
}
@end

@implementation WebBackForwardListPrivate
- (instancetype)init {
    self = [super init];
    if (self != nil) {
        items = [[NSMutableArray alloc] init];
        current = -1;
        capacity = 100;
    }
    return self;
}

- (void)dealloc {
    [items release];
    [super dealloc];
}
@end

@implementation WebBackForwardList

- (instancetype)init {
    self = [super init];
    if (self != nil) {
        _private = [[WebBackForwardListPrivate alloc] init];
    }
    return self;
}

- (void)dealloc {
    [_private release];
    [super dealloc];
}

- (void)_setWebView:(WebView *)webView { _private->webView = webView; }

- (void)_setItems:(NSArray *)items currentIndex:(NSInteger)current {
    [_private->items setArray:items];
    _private->current = (current >= 0 && current < (NSInteger)[items count]) ? current : -1;
}

// The offset of item from the current one; 0 if it is not in the list.
- (NSInteger)_offsetOfItem:(WebHistoryItem *)item {
    NSUInteger index = [_private->items indexOfObjectIdenticalTo:item];
    if (index == NSNotFound || _private->current < 0) {
        return 0;
    }
    return (NSInteger)index - _private->current;
}

- (WebHistoryItem *)itemAtIndex:(int)index {
    NSInteger position = _private->current + index;
    if (_private->current < 0 || position < 0 || position >= (NSInteger)[_private->items count]) {
        return nil;
    }
    return [_private->items objectAtIndex:(NSUInteger)position];
}

- (WebHistoryItem *)currentItem { return [self itemAtIndex:0]; }
- (WebHistoryItem *)backItem { return [self itemAtIndex:-1]; }
- (WebHistoryItem *)forwardItem { return [self itemAtIndex:1]; }

- (int)backListCount {
    return _private->current < 0 ? 0 : (int)_private->current;
}

- (int)forwardListCount {
    return _private->current < 0 ? 0 : (int)((NSInteger)[_private->items count] - 1 - _private->current);
}

- (NSArray *)backListWithLimit:(int)limit {
    NSInteger count = [self backListCount];
    if (limit < 0) {
        limit = 0;
    }
    if (count > limit) {
        count = limit;
    }
    return count > 0 ? [_private->items subarrayWithRange:NSMakeRange((NSUInteger)(_private->current - count), (NSUInteger)count)]
                     : [NSArray array];
}

- (NSArray *)forwardListWithLimit:(int)limit {
    NSInteger count = [self forwardListCount];
    if (limit < 0) {
        limit = 0;
    }
    if (count > limit) {
        count = limit;
    }
    return count > 0 ? [_private->items subarrayWithRange:NSMakeRange((NSUInteger)(_private->current + 1), (NSUInteger)count)]
                     : [NSArray array];
}

- (BOOL)containsItem:(WebHistoryItem *)item {
    return [_private->items indexOfObjectIdenticalTo:item] != NSNotFound;
}

- (void)addItem:(WebHistoryItem *)item {
    if (item == nil) {
        return;
    }
    // drops what was forward of the current item
    while ((NSInteger)[_private->items count] > _private->current + 1) {
        [_private->items removeLastObject];
    }
    [_private->items addObject:item];
    _private->current++;
}

- (void)goBack { [_private->webView goBack]; }
- (void)goForward { [_private->webView goForward]; }
- (void)goToItem:(WebHistoryItem *)item { [_private->webView goToBackForwardItem:item]; }

- (int)capacity { return _private->capacity; }
- (void)setCapacity:(int)capacity { _private->capacity = capacity; }

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end
