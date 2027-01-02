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

#import <AVFoundation/AVAssetInternal.h>
#import "AVPlaybackEngine.h"
#import <darling-stub-forwarding.h>

@implementation AVAssetInternal

- (instancetype)init
{
    if ((self = [super init])) {
        pthread_mutex_init(&loadLock, NULL);
        pthread_cond_init(&loadCond, NULL);
    }
    return self;
}

- (void)dealloc
{
    if (loadCancelToken) {
        AVPECancelTokenCancel(loadCancelToken);
        AVPECancelTokenRelease(loadCancelToken);
    }
    [URL release];
    [options release];
    [tracks release];
    [userDataItems release];
    [loadError release];
    [loadHandlers release];
    pthread_cond_destroy(&loadCond);
    pthread_mutex_destroy(&loadLock);
    [super dealloc];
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
