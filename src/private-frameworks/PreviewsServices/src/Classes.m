// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <darling-stub-forwarding.h>

// Answers every message it does not implement with a zero result and reports it to libdarlingstubs.
#define STUBGEN_CLASS_IMPL(name) \
	@implementation name \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector \
	{ \
		return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)anInvocation \
	{ \
		DarlingStubForwardInvocationLogged(self, anInvocation); \
	} \
	@end

@interface UVPropertyList : NSObject {
}
@end
STUBGEN_CLASS_IMPL(UVPropertyList)
@interface UVRawXPCCoder : NSObject {
}
@end
STUBGEN_CLASS_IMPL(UVRawXPCCoder)
@interface UVRawXPCDecoder : NSObject {
}
@end
STUBGEN_CLASS_IMPL(UVRawXPCDecoder)
@interface _TtCC16PreviewsServices25PreviewsServiceConnection8Listener : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_TtCC16PreviewsServices25PreviewsServiceConnection8Listener)
