/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <PhysicsKit/PhysicsKit.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>

static void unsimulated(void)
{
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSLog(@"PhysicsKit is a placeholder: physics is not simulated");
	});
}

#define PLACEHOLDER_CLASS(name) \
	@implementation name \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		NSMethodSignature *signature = [super methodSignatureForSelector:selector]; \
		return signature ? signature : DarlingStubMethodSignature(selector); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)selector \
	{ \
		NSMethodSignature *signature = [super methodSignatureForSelector:selector]; \
		return signature ? signature : DarlingStubMethodSignature(selector); \
	} \
	- (void)forwardInvocation:(NSInvocation *)invocation \
	{ \
		DarlingStubForwardInvocation(self, invocation); \
		if (DarlingStubIsInitializer([invocation selector])) { \
			id made = [super init]; \
			[invocation setReturnValue:&made]; \
		} \
	} \
	@end

PLACEHOLDER_CLASS(PKPhysicsBody)
PLACEHOLDER_CLASS(PKPhysicsContact)
PLACEHOLDER_CLASS(PKPhysicsFieldCustomBlock)
PLACEHOLDER_CLASS(PKPhysicsFieldDrag)
PLACEHOLDER_CLASS(PKPhysicsFieldElectric)
PLACEHOLDER_CLASS(PKPhysicsFieldLinearGravity)
PLACEHOLDER_CLASS(PKPhysicsFieldMagnetic)
PLACEHOLDER_CLASS(PKPhysicsFieldNoise)
PLACEHOLDER_CLASS(PKPhysicsFieldRadialGravity)
PLACEHOLDER_CLASS(PKPhysicsFieldSpring)
PLACEHOLDER_CLASS(PKPhysicsFieldTurbulence)
PLACEHOLDER_CLASS(PKPhysicsFieldVelocity)
PLACEHOLDER_CLASS(PKPhysicsFieldVortex)
PLACEHOLDER_CLASS(PKPhysicsGrid)
PLACEHOLDER_CLASS(PKPhysicsJoint)
PLACEHOLDER_CLASS(PKPhysicsJointDistance)
PLACEHOLDER_CLASS(PKPhysicsJointPrismatic)
PLACEHOLDER_CLASS(PKPhysicsJointRevolute)
PLACEHOLDER_CLASS(PKPhysicsJointRope)
PLACEHOLDER_CLASS(PKPhysicsJointWeld)
PLACEHOLDER_CLASS(PKPhysicsWorld)
PLACEHOLDER_CLASS(PKRegion)

void *PKArrayFromCGPath(void)
{
	unsimulated();
	return NULL;
}

void *PKCGPathCreateFromArray(void)
{
	unsimulated();
	return NULL;
}

void *PKPathCreateFromCGPathWithOptions(void)
{
	unsimulated();
	return NULL;
}

void *fieldRepresentedObject(void)
{
	unsimulated();
	return NULL;
}

/* GUESS: the float 1. Callers may divide by these, so they are not zero; with nothing simulated the scale has no effect. */
float PKGet_PTM_RATIO(void)
{
	unsimulated();
	return 1.0f;
}

float PKGet_INV_PTM_RATIO(void)
{
	unsimulated();
	return 1.0f;
}

float snoise2(void)
{
	unsimulated();
	return 0.0f;
}

float srdnoise3(void)
{
	unsimulated();
	return 0.0f;
}

void *PKPath::createPath()
{
	unsimulated();
	return NULL;
}

PKCAether::Evaluator::Evaluator(const PKCAether *aether)
{
	unsimulated();
}

/* The layout of a sample is not known, so the samples are left as they are. */
void PKCAether::Evaluator::evalFieldsVec2(PKFieldSampleVec2 *samples, int count) const
{
	unsimulated();
}
