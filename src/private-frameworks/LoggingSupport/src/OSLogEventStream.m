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
    void (^_eventHandler)(id);
    void (^_invalidationHandler)(unsigned long long, id);
    BOOL _activated;
}

- (instancetype)initWithSource:(OSLogEventSource *)source {
    return [self initWithSource: source skipNonSignpostFiles: NO];
}

// GUESS: a nil source is kept as a nil source (macOS crashes; X95).
- (instancetype)initWithSource:(OSLogEventSource *)source skipNonSignpostFiles:(BOOL)skip {
    if ((self = [super init])) {
        _source = [source retain];
    }
    return self;
}

- (void)dealloc {
    [_source release];
    [_eventHandler release];
    [_invalidationHandler release];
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

- (void)setInvalidationHandler:(void (^)(unsigned long long, id))handler {
    void (^copy)(unsigned long long, id) = [handler copy];
    @synchronized (self) {
        [_invalidationHandler release];
        _invalidationHandler = copy;
    }
}

// GUESS: no events are ever delivered, so the predicate (and the skip flag of init) has no effect and is dropped.
- (void)setFilterPredicate:(NSPredicate *)predicate {
}

// Calls the invalidation handler at most once over the stream's life; invalidate after it is a no-op.
- (void)fireInvalidationWithReason:(unsigned long long)reason {
    void (^handler)(unsigned long long, id) = nil;
    @synchronized (self) {
        handler = _invalidationHandler;
        _invalidationHandler = nil;
    }
    if (handler) {
        handler(reason, nil);
        [handler release];
    }
}

// GUESS: X95 did not observe invalidate's effect; calling the invalidation handler once is assumed (reason 0).
- (void)invalidate {
    [self fireInvalidationWithReason: 0];
}

// Darling has no log store, so activation delivers no events and the stream invalidates itself at once,
// asynchronously, as X97 saw on macOS (reason 5). GUESS: reason 5 for every activation form and nil as the
// second argument (X97 did not look either up). GUESS: the handler runs on a global queue at default QoS (X97 did
// not record the thread), and re-arming setInvalidationHandler: after invalidation fires again on a later invalidate
// (not observed). A second activation does not fire the handler again.
- (void)activateStream {
    @synchronized (self) {
        if (_activated) return;
        _activated = YES;
    }
    [self retain];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{
        [self fireInvalidationWithReason: 5];
        [self release];
    });
}

- (void)activateStreamFromDate:(NSDate *)date {
    [self activateStream];
}

- (void)activateStreamFromDate:(NSDate *)date toDate:(NSDate *)toDate {
    [self activateStream];
}

- (void)activateStreamFromLastBoot {
    [self activateStream];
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
