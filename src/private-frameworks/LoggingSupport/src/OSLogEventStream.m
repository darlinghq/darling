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

#import <LoggingSupport/OSLogEventStream.h>
#import <LoggingSupport/OSLogEventSource.h>
#import <darling-stub-forwarding.h>

// Darling has no log store, so a stream never delivers an event: the event handler is stored and never called.
// Selector set and encodings from black-box macOS 26.1 probe X95.
@implementation OSLogEventStream {
    OSLogEventSource *_source;
    BOOL _skipNonSignpostFiles;
    void (^_eventHandler)(id);
    void (^_invalidationHandler)(void);
    NSPredicate *_filterPredicate;
    unsigned long long _flags;
}

- (instancetype)initWithSource:(OSLogEventSource *)source {
    return [self initWithSource: source skipNonSignpostFiles: NO];
}

// GUESS: a nil source is kept as a nil source (macOS crashes; X95).
- (instancetype)initWithSource:(OSLogEventSource *)source skipNonSignpostFiles:(BOOL)skip {
    if ((self = [super init])) {
        _source = [source retain];
        _skipNonSignpostFiles = skip;
    }
    return self;
}

- (void)dealloc {
    [_source release];
    [_eventHandler release];
    [_invalidationHandler release];
    [_filterPredicate release];
    [super dealloc];
}

- (OSLogEventSource *)source {
    return _source;
}

- (void)setEventHandler:(void (^)(id))handler {
    void (^copy)(id) = [handler copy];
    [_eventHandler release];
    _eventHandler = copy;
}

- (void)setInvalidationHandler:(void (^)(void))handler {
    void (^copy)(void) = [handler copy];
    [_invalidationHandler release];
    _invalidationHandler = copy;
}

- (void)setFilterPredicate:(NSPredicate *)predicate {
    NSPredicate *copy = [predicate copy];
    [_filterPredicate release];
    _filterPredicate = copy;
}

- (void)setFlags:(unsigned long long)flags {
    _flags = flags;
}

// GUESS: X95 did not observe invalidate's effect; calling the invalidation handler once is assumed.
- (void)invalidate {
    void (^handler)(void) = _invalidationHandler;
    _invalidationHandler = nil;
    if (handler) {
        handler();
        [handler release];
    }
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
