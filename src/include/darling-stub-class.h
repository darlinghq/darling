// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_STUB_CLASS_H
#define DARLING_STUB_CLASS_H

#import <darling-stub-forwarding.h>

/*
 DARLING_STUB_CLASS(name) defines a stub class with the superclass NSObject. The class and its objects answer every
 message that NSObject does not have with nil, NO or 0, and log it.
 DARLING_STUB_CLASS_OF(name, parent) does the same with a superclass that is not a stub.
 DARLING_STUB_CLASS_INIT(name, parent) is DARLING_STUB_CLASS_OF, and an unknown initializer returns the object.
 DARLING_STUB_SUBCLASS(name, parent) defines a subclass of a stub class, which forwards with the methods of its superclass.
*/
#define DARLING_STUB_CLASS(name) DARLING_STUB_CLASS_OF(name, NSObject)

#define DARLING_STUB_CLASS_OF(name, parent) \
	__attribute__((visibility("default"))) \
	@interface name : parent \
	@end \
	@implementation name \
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
	} \
	@end

#define DARLING_STUB_CLASS_INIT(name, parent) \
	__attribute__((visibility("default"))) \
	@interface name : parent \
	@end \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
		if (DarlingStubIsInitializer([invocation selector])) { \
			id made = [super init]; \
			[invocation setReturnValue: &made]; \
		} \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		return [super methodSignatureForSelector:selector] ?: DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	@end

#define DARLING_STUB_SUBCLASS(name, parent) \
	__attribute__((visibility("default"))) \
	@interface name : parent \
	@end \
	@implementation name \
	@end

#endif
