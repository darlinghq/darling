/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AnnotationKit/AnnotationKit.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "AnnotationKit must be compiled with MRC (-fno-objc-arc)"
#endif

// Answers every selector the class does not implement with a logged zero result.
#define AK_FORWARDS_UNKNOWN_SELECTORS \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		return [super methodSignatureForSelector:s] ?: DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		return [super methodSignatureForSelector:s] ?: DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation { DarlingStubForwardInvocation(self, invocation); }
