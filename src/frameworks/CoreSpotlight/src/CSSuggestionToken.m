/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Private stub class whose superclass and protocol conformances were observed
// via ObjC runtime on macOS 26 (arm64e).
// Test: tests/src/corespotlight-extra-symbols.m
__attribute__((visibility("default")))
@interface _CSSuggestionToken : NSObject <NSSecureCoding, NSCopying>
@end

@implementation _CSSuggestionToken

+ (BOOL)supportsSecureCoding
{
	return YES;
}

// Stub no-op; decoding fails safely in initWithCoder:.
- (void)encodeWithCoder:(NSCoder *)coder
{
	(void)coder;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	(void)coder;
	[self release];
	return nil;
}

- (id)copyWithZone:(NSZone *)zone
{
	(void)zone;
	return [self retain];
}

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
