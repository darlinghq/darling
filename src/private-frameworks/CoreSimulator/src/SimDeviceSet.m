/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <CoreSimulator/SimDeviceSet.h>
#import <darling-stub-forwarding.h>
#import "SimHandlerRegistry.h"

@implementation SimDeviceSet

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _notificationHandlers = [[NSMutableDictionary alloc] init];
        _nextNotificationToken = 0;
    }
    return self;
}

- (void)dealloc
{
    [_notificationHandlers release];
    _notificationHandlers = nil;
    [super dealloc];
}

- (NSArray *)devices
{
    return @[];
}

- (NSDictionary *)devicesByUDID
{
    return @{};
}

- (NSArray *)availableDevices
{
    return @[];
}

- (NSArray *)devicePairs
{
    return @[];
}

- (NSDictionary *)devicePairsByUUID
{
    return @{};
}

- (NSString *)setPath
{
    NSString *path = [@"~/Library/Developer/CoreSimulator/Devices" stringByExpandingTildeInPath];
    return [path length] > 0 ? path : @"/Library/Developer/CoreSimulator/Devices";
}

// No simulator devices exist, so registered handlers are retained until unregistered and never invoked.
- (unsigned long long)registerNotificationHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler
{
    return SimRegisterHandlerToken(self, &_notificationHandlers, &_nextNotificationToken, queue, handler);
}

- (BOOL)unregisterNotificationHandler:(unsigned long long)token error:(NSError **)error
{
    return SimUnregisterHandlerToken(self, &_notificationHandlers, token, error);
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
