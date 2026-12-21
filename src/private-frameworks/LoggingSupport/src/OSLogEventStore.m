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

#import <LoggingSupport/OSLogEventStore.h>
#import <LoggingSupport/OSLogEventLocalStore.h>
#import <LoggingSupport/OSLogEventSource.h>
#import <darling-stub-forwarding.h>

@implementation OSLogEventStore

+ (instancetype)localStore {
    return [[[OSLogEventLocalStore alloc] init] autorelease];
}

- (void)dealloc {
    [_upgradeConfirmationHandler release];
    [super dealloc];
}

// The local store never asks for an upgrade, so the handler is kept and never invoked.
- (void)setUpgradeConfirmationHandler:(BOOL (^)(void))handler {
    BOOL (^copied)(void) = [handler copy];
    [_upgradeConfirmationHandler release];
    _upgradeConfirmationHandler = copied;
}

// There is nothing to open for the local store: report success synchronously on the calling thread.
// X96 measured this from both the main thread and a global-queue thread.
- (void)prepareWithCompletionHandler:(void (^)(OSLogEventSource *source, NSError *error))handler {
    OSLogEventSource *source = [[[OSLogEventSource alloc] init] autorelease];
    if (handler != nil) {
        handler(source, nil);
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
