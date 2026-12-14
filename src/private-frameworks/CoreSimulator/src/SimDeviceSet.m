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

@implementation SimDeviceSet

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

// No simulator devices or disk images exist, so the handler is never called: "nothing to report" is a valid state.
// GUESS: the real return type is not in any public source. The stub already answered 0 and Xcode started with it,
// so 0 (no token, nothing to unregister) is kept; pointer-width, so it is also safe if the caller expects an object.
- (unsigned long long)registerNotificationHandlerOnQueue:(dispatch_queue_t)queue handler:(id)handler
{
    return 0;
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
