/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Placeholders. The superclasses and the NSSecureCoding and NSCopying conformances are those of macOS 26.
// Test: tests/src/contacts_private_symbols.m

#define STUB_FORWARDING \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocation(self, anInvocation); \
	}

// Nothing is encoded, so decoding fails.
#define STUB_SECURE_CODING \
	+ (BOOL)supportsSecureCoding \
	{ \
		return YES; \
	} \
	- (void)encodeWithCoder:(NSCoder *)coder \
	{ \
	} \
	- (instancetype)initWithCoder:(NSCoder *)coder \
	{ \
		[self release]; \
		return nil; \
	}

#define STUB_COPYING \
	- (id)copyWithZone:(NSZone *)zone \
	{ \
		return [self retain]; \
	}

__attribute__((visibility("default")))
@interface CNContactStoreConfiguration : NSObject
@end
@implementation CNContactStoreConfiguration
STUB_FORWARDING
@end

__attribute__((visibility("default")))
@interface CNCoreRecentsChangeNotifier : NSObject
@end
@implementation CNCoreRecentsChangeNotifier
STUB_FORWARDING
@end

__attribute__((visibility("default")))
@interface CNUserSetupPictureData : NSObject <NSSecureCoding, NSCopying>
@end
@implementation CNUserSetupPictureData
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end
