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

@interface RBAnimation : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBAnimation)
@interface RBAnimationSequencer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBAnimationSequencer)
@interface RBAnimationSequencerEffects : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBAnimationSequencerEffects)
@interface RBDevice : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDevice)
@interface RBDisplayList : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDisplayList)
@interface RBDisplayListInterpolator : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDisplayListInterpolator)
@interface RBDisplayListPredicate : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDisplayListPredicate)
@interface RBDisplayListTransform : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDisplayListTransform)
@interface RBDrawable : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDrawable)
@interface RBDrawableItem : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBDrawableItem)
@interface RBEncoderSet : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBEncoderSet)
@interface RBFill : NSObject {
	id _data;
	id _heap;
}
@end
STUBGEN_CLASS_IMPL(RBFill)
@interface RBLayer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBLayer)
@interface RBLayerGroup : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBLayerGroup)
@interface RBMetalRenderState : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBMetalRenderState)
@interface RBNullDevice : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBNullDevice)
@interface RBShader : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBShader)
@interface RBShaderLibrary : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBShaderLibrary)
@interface RBShape : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBShape)
@interface RBStrokeAccumulator : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBStrokeAccumulator)
@interface RBSurface : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBSurface)
@interface RBSymbolAnimator : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBSymbolAnimator)
@interface RBSymbolLayer : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBSymbolLayer)
@interface RBTransition : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBTransition)
@interface RBTransitionEffect : NSObject {
}
@end
STUBGEN_CLASS_IMPL(RBTransitionEffect)
