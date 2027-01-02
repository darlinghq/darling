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

#import "AVPlaybackPrivate.h"
#import <AVFoundation/AVQueuePlayer.h>
#import <AVFoundation/AVQueuePlayerInternal.h>
#import <darling-stub-forwarding.h>

@implementation AVQueuePlayer

+ (instancetype)queuePlayerWithItems:(NSArray<AVPlayerItem *> *)items
{
    return [[[self alloc] initWithItems:items] autorelease];
}

- (instancetype)init
{
    return [self initWithItems:[NSArray array]];
}

- (instancetype)initWithPlayerItem:(AVPlayerItem *)item
{
    return [self initWithItems:item ? [NSArray arrayWithObject:item] : [NSArray array]];
}

- (instancetype)initWithItems:(NSArray<AVPlayerItem *> *)items
{
    NSMutableArray *queue = [[NSMutableArray alloc] init];
    for (AVPlayerItem *item in items) {
        if (item && ![queue containsObject:item])
            [queue addObject:item];
    }
    AVPlayerItem *first = [queue count] > 0 ? [queue objectAtIndex:0] : nil;
    if ((self = [super initWithPlayerItem:first])) {
        _queuePlayer = [[AVQueuePlayerInternal alloc] init];
        _queuePlayer->items = queue;
        [self setActionAtItemEnd:AVPlayerActionAtItemEndAdvance];
    } else {
        [queue release];
    }
    return self;
}

- (void)dealloc
{
    [_queuePlayer release];
    [super dealloc];
}

- (NSArray<AVPlayerItem *> *)items
{
    @synchronized (_queuePlayer) {
        return [[_queuePlayer->items copy] autorelease];
    }
}

// Another item of the queue becomes the current one: a playing player goes on playing with it.
- (void)_continueWithItem:(AVPlayerItem *)next
{
    float rate = [self rate];
    [super replaceCurrentItemWithPlayerItem:next];
    if (next && rate != 0.0f)
        [self setRate:rate];
}

- (void)replaceCurrentItemWithPlayerItem:(AVPlayerItem *)item
{
    AVPlayerItem *head = nil;
    @synchronized (_queuePlayer) {
        AVPlayerItem *currentHead = [_queuePlayer->items count] > 0 ? [_queuePlayer->items objectAtIndex:0] : nil;
        if (item == currentHead && item == [self currentItem])
            return;
        [item retain];
        if ([_queuePlayer->items count] > 0)
            [_queuePlayer->items removeObjectAtIndex:0];
        if (item) {
            [_queuePlayer->items removeObject:item];
            [_queuePlayer->items insertObject:item atIndex:0];
        }
        [item release];
        if ([_queuePlayer->items count] > 0)
            head = [[[_queuePlayer->items objectAtIndex:0] retain] autorelease];
    }
    [super replaceCurrentItemWithPlayerItem:head];
}

- (void)advanceToNextItem
{
    AVPlayerItem *next = nil;
    @synchronized (_queuePlayer) {
        if ([_queuePlayer->items count] == 0)
            return;
        [_queuePlayer->items removeObjectAtIndex:0];
        if ([_queuePlayer->items count] > 0)
            next = [[[_queuePlayer->items objectAtIndex:0] retain] autorelease];
    }
    [self _continueWithItem:next];
}

- (BOOL)canInsertItem:(AVPlayerItem *)item afterItem:(AVPlayerItem *)afterItem
{
    if (!item)
        return NO;
    @synchronized (_queuePlayer) {
        return ![_queuePlayer->items containsObject:item];
    }
}

- (void)insertItem:(AVPlayerItem *)item afterItem:(AVPlayerItem *)afterItem
{
    if (!item)
        return;
    BOOL becameHead = NO;
    @synchronized (_queuePlayer) {
        if ([_queuePlayer->items containsObject:item])
            return;
        becameHead = ([_queuePlayer->items count] == 0);
        if (afterItem) {
            NSUInteger idx = [_queuePlayer->items indexOfObject:afterItem];
            if (idx != NSNotFound)
                [_queuePlayer->items insertObject:item atIndex:idx + 1];
            else
                [_queuePlayer->items addObject:item];
        } else {
            [_queuePlayer->items addObject:item];
        }
        if (becameHead)
            [[item retain] autorelease];
    }
    if (becameHead)
        [super replaceCurrentItemWithPlayerItem:item];
}

- (void)removeItem:(AVPlayerItem *)item
{
    if (!item)
        return;
    BOOL removedHead = NO;
    AVPlayerItem *next = nil;
    @synchronized (_queuePlayer) {
        NSUInteger idx = [_queuePlayer->items indexOfObject:item];
        if (idx == NSNotFound)
            return;
        [_queuePlayer->items removeObjectAtIndex:idx];
        if (idx == 0) {
            removedHead = YES;
            if ([_queuePlayer->items count] > 0)
                next = [[[_queuePlayer->items objectAtIndex:0] retain] autorelease];
        }
    }
    if (removedHead)
        [self _continueWithItem:next];
}

- (void)removeAllItems
{
    BOOL hadItems = NO;
    @synchronized (_queuePlayer) {
        hadItems = ([_queuePlayer->items count] > 0);
        [_queuePlayer->items removeAllObjects];
    }
    if (hadItems)
        [super replaceCurrentItemWithPlayerItem:nil];
}

- (void)_didPlayToEndWithRate:(float)rate
{
    if ([self actionAtItemEnd] != AVPlayerActionAtItemEndAdvance)
        return;
    [self advanceToNextItem];
    if ([self currentItem] && rate > 0.0f)
        [self setRate:rate];
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
