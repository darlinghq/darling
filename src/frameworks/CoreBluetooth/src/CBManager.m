/*
  This file is part of Darling.

  Copyright (C) 2019 Lubos Dolezel
  Copyright (C) 2026 Darling contributors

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

#import <CoreBluetooth/CBManager.h>
#import "CBInternal.h"

NSString *const CBManagerIsPrivilegedDaemonKey = @"kCBMsgArgIsPrivilegedDaemon";

// Value printed on macOS 26.7.3. Test: tests/src/single_app_constants.m
NSString *const CBManagerNeedsRestrictedStateOperation = @"kCBManagerNeedsRestrictedStateOperation";

#if __LP64__

@implementation CBManager
{
    CBManagerState _state;
}

@synthesize state = _state;

+ (CBManagerAuthorization)authorization
{
    // Darling does not implement macOS' per-bundle Bluetooth privacy prompt.
    // Host access is governed by BlueZ and D-Bus policy, so the manager is
    // always allowed to use the adapter it can reach.
    return CBManagerAuthorizationAllowedAlways;
}

- (CBManagerAuthorization)authorization
{
    return [[self class] authorization];
}

@end

#else // __LP64__

#import <darling-stub-forwarding.h>

#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation CBManager

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

#endif // __LP64__
