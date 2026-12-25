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

@interface ICREnvironment : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ICREnvironment)
@interface ICRFinalizedIcon : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ICRFinalizedIcon)
@interface ICRGlobalConfiguration : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ICRGlobalConfiguration)
@interface ICRIconLayer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ICRIconLayer)
@interface ICRRenderingMode : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ICRRenderingMode)
@interface ICRTexturePool : NSObject {
}
@end
STUBGEN_CLASS_IMPL(ICRTexturePool)
@interface _TtC13IconRendering29ICRSimulatedGlassChicletLayer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(_TtC13IconRendering29ICRSimulatedGlassChicletLayer)
