/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

#import <PushKit/PushKit.h>
#import <darling-stub-forwarding.h>

// There is no push service connection, so a registry never gets credentials: the delegate is never told about a
// token and pushTokenForType: answers nil, as it does before a token has been received.

PKPushType const PKPushTypeVoIP = @"PKPushTypeVoIP";
PKPushType const PKPushTypeComplication = @"PKPushTypeComplication";
PKPushType const PKPushTypeFileProvider = @"PKPushTypeFileProvider";

/* Clean-room additions (Rung 4 G-batch2-consts exact values + Rung 5).
   Public vs private header placement is UNKNOWN; typedef annotations are GUESS. */
__attribute__((visibility("default")))
PKPushType const PKPushTypeUserNotifications = @"PKPushTypeUserNotifications";

__attribute__((visibility("default")))
NSString *const PKNonMacTokenName = @"TokenName";

__attribute__((visibility("default")))
NSNotificationName const PKPushIncomingCallReportedNotification = @"PKPushIncomingCallReportedNotification";

@implementation PKPushCredentials
@end

@implementation PKPushPayload
@end

@implementation PKPushRegistry {
	dispatch_queue_t _queue;
}

- (instancetype)initWithQueue:(dispatch_queue_t)queue
{
	if (!(self = [super init]))
		return nil;
	_queue = queue ?: dispatch_get_main_queue();
	return self;
}

- (NSData *)pushTokenForType:(PKPushType)type
{
	return nil;
}

@end

/* Clean-room forwarding stubs (Rung 4 G-batch2-consts: superclass NSObject;
   observed macOS instanceSize values are 48, 48, and 16 respectively; ivar
   layouts, properties, protocols, and selectors are UNKNOWN). */
@implementation PKPublicChannel

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation PKUserNotificationsRemoteNotificationServiceConnection

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation PKVoIPPushMetadata

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end
