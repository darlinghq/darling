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

// Classes that App Store links. There is no store service here, so they hold nothing. Superclasses and protocols are
// those of macOS 26.7.3, except that classes from StoreFoundation are missing: the superclass of CKServiceInterface, and
// the class of CKStoreClient's shared object. An archived CKStoreClient also decodes to nil on macOS.
// Test: tests/src/app_store_speech_location_classes.m
#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>

// Unknown messages are logged and answered with nil.
#define ANSWER_UNKNOWN_MESSAGES \
- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
\
- (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
    DarlingStubForwardInvocation(self, anInvocation); \
} \
\
+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
{ \
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector); \
} \
\
+ (void)forwardInvocation:(NSInvocation *)anInvocation \
{ \
    DarlingStubForwardInvocation(self, anInvocation); \
}

@interface CKAccountStore : NSObject
@end

@implementation CKAccountStore

ANSWER_UNKNOWN_MESSAGES

// A new object each time, as on macOS
+ (instancetype)sharedAccountStore
{
    return [[self new] autorelease];
}

@end

@interface CKAuthenticationContext : NSObject <NSCopying>
@end

@implementation CKAuthenticationContext

ANSWER_UNKNOWN_MESSAGES

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone: zone] init];
}

@end

@interface CKDialogContext : NSObject <NSCopying>
@end

@implementation CKDialogContext

ANSWER_UNKNOWN_MESSAGES

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone: zone] init];
}

@end

@interface CKServiceInterface : NSObject
@end

@implementation CKServiceInterface

ANSWER_UNKNOWN_MESSAGES

@end

@interface CKDialogController : CKServiceInterface
@end

@implementation CKDialogController

+ (instancetype)sharedDialogController
{
    static id shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ shared = [self new]; });
    return shared;
}

@end

@interface CKStoreAccountSettingsContext : NSObject
@end

@implementation CKStoreAccountSettingsContext

ANSWER_UNKNOWN_MESSAGES

@end

@interface CKStoreClient : NSObject <NSCopying, NSSecureCoding>
@end

@implementation CKStoreClient

ANSWER_UNKNOWN_MESSAGES

+ (instancetype)sharedInstance
{
    static id shared;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ shared = [self new]; });
    return shared;
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self init];
}

@end

@interface CKStoreRequest : NSObject <NSCopying, NSSecureCoding>
@end

@implementation CKStoreRequest

ANSWER_UNKNOWN_MESSAGES

- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone: zone] init];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self init];
}

@end
