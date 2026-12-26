/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <JetPack/JetPack.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "JetPack.m must be compiled with MRC (-fno-objc-arc)"
#endif

/*
 * Clean-room Objective-C forwarding stubs for JetPack.framework (Rung 6).
 * Direct superclasses follow Rung 4 probe G-batch6-consts 05l; probed LP64
 * instanceSize values (24/32/40/48) are NOT mimicked because 0 ivars are
 * exported (Rung 5). Unknown selectors route through <darling-stub-forwarding.h>
 * while preserved NSObject selectors (hash, isEqual:, etc.) take precedence.
 *
 * Forwarding caveats (<darling-stub-forwarding.h>):
 * - Every forwarded call logs "Stub called: %@ in %@" via NSLog.
 * - Synthesized signatures type all arguments as objects (capped at 60) and
 *   write a zero/NULL return value; unsafe for floating-point, struct returns,
 *   or out-parameters.
 */

#define JP_FWD_CLASS(Cls) \
	JETPACK_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		DarlingStubForwardInvocation(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		DarlingStubForwardInvocation(self, inv); \
	} \
	@end

JP_FWD_CLASS(JPStream)
JP_FWD_CLASS(JPFileEntry)
JP_FWD_CLASS(JPReader)
JP_FWD_CLASS(JPSignatureVerifier)

/* Subclasses of JPStream inherit both + and - forwarding hooks. */
JETPACK_EXPORT @implementation JPCallbackStream
@end

JETPACK_EXPORT @implementation JPDataStream
@end

JETPACK_EXPORT @implementation JPFileStream
@end
