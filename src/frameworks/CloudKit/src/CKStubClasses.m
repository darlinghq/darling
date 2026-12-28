/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Placeholders. The superclasses and the NSSecureCoding and NSCopying conformances are those of macOS 26.
// Test: tests/src/cloudkit_private_symbols.m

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
		return nil; \
	}

#define STUB_COPYING \
	- (id)copyWithZone:(NSZone *)zone \
	{ \
		return self; \
	}

__attribute__((visibility("default")))
@interface CKAssetDownloadStagingManager : NSObject
@end
@implementation CKAssetDownloadStagingManager
STUB_FORWARDING
@end

__attribute__((visibility("default")))
@interface CKMergeableRecordValue : NSObject <NSSecureCoding>
@end
@implementation CKMergeableRecordValue
STUB_FORWARDING
STUB_SECURE_CODING
@end

__attribute__((visibility("default")))
@interface CKShareInheritedParticipant : NSObject <NSSecureCoding, NSCopying>
@end
@implementation CKShareInheritedParticipant
STUB_FORWARDING
STUB_SECURE_CODING
STUB_COPYING
@end
