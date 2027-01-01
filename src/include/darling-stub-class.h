// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_STUB_CLASS_H
#define DARLING_STUB_CLASS_H

#import <darling-stub-forwarding.h>

/*
 DARLING_STUB_CLASS(name) defines a stub class with the superclass NSObject. The class and its objects answer every
 message that NSObject does not have with nil, NO or 0, and log it.
 DARLING_STUB_CLASS_OF(name, parent) does the same with a superclass that is not a stub.
 DARLING_STUB_FORWARDING_METHODS is the body of those two, for a class whose interface is declared elsewhere.
 DARLING_STUB_SUBCLASS(name, parent) defines a subclass of a stub class, which forwards with the methods of its superclass.
*/
#define DARLING_STUB_CLASS(name) DARLING_STUB_CLASS_OF(name, NSObject)

#define DARLING_STUB_CLASS_OF(name, parent) \
	__attribute__((visibility("default"))) \
	@interface name : parent \
	@end \
	@implementation name \
	DARLING_STUB_FORWARDING_METHODS \
	@end

#define DARLING_STUB_FORWARDING_METHODS \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	}

#define DARLING_STUB_SUBCLASS(name, parent) \
	__attribute__((visibility("default"))) \
	@interface name : parent \
	@end \
	@implementation name \
	@end

#endif
