/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef PHYSICSKIT_H
#define PHYSICSKIT_H

#define PHYSICSKIT_EXPORT __attribute__((visibility("default")))

#ifdef __OBJC__
#import <Foundation/Foundation.h>

/* GUESS: the superclass. */
#define PHYSICSKIT_CLASS(name) \
	PHYSICSKIT_EXPORT \
	@interface name : NSObject \
	@end

PHYSICSKIT_CLASS(PKPhysicsBody)
PHYSICSKIT_CLASS(PKPhysicsContact)
PHYSICSKIT_CLASS(PKPhysicsFieldCustomBlock)
PHYSICSKIT_CLASS(PKPhysicsFieldDrag)
PHYSICSKIT_CLASS(PKPhysicsFieldElectric)
PHYSICSKIT_CLASS(PKPhysicsFieldLinearGravity)
PHYSICSKIT_CLASS(PKPhysicsFieldMagnetic)
PHYSICSKIT_CLASS(PKPhysicsFieldNoise)
PHYSICSKIT_CLASS(PKPhysicsFieldRadialGravity)
PHYSICSKIT_CLASS(PKPhysicsFieldSpring)
PHYSICSKIT_CLASS(PKPhysicsFieldTurbulence)
PHYSICSKIT_CLASS(PKPhysicsFieldVelocity)
PHYSICSKIT_CLASS(PKPhysicsFieldVortex)
PHYSICSKIT_CLASS(PKPhysicsGrid)
PHYSICSKIT_CLASS(PKPhysicsJoint)
PHYSICSKIT_CLASS(PKPhysicsJointDistance)
PHYSICSKIT_CLASS(PKPhysicsJointPrismatic)
PHYSICSKIT_CLASS(PKPhysicsJointRevolute)
PHYSICSKIT_CLASS(PKPhysicsJointRope)
PHYSICSKIT_CLASS(PKPhysicsJointWeld)
PHYSICSKIT_CLASS(PKPhysicsWorld)
PHYSICSKIT_CLASS(PKRegion)

#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The parameters of these functions are not known; a caller's arguments are ignored. GUESS: the result types,
   and that fieldRepresentedObject is a function. */
PHYSICSKIT_EXPORT void *PKArrayFromCGPath(void);
PHYSICSKIT_EXPORT void *PKCGPathCreateFromArray(void);
PHYSICSKIT_EXPORT void *PKPathCreateFromCGPathWithOptions(void);
PHYSICSKIT_EXPORT void *fieldRepresentedObject(void);
PHYSICSKIT_EXPORT float PKGet_PTM_RATIO(void);
PHYSICSKIT_EXPORT float PKGet_INV_PTM_RATIO(void);
/* These are the names of publicly known simplex noise functions. No noise is computed. */
PHYSICSKIT_EXPORT float snoise2(void);
PHYSICSKIT_EXPORT float srdnoise3(void);

#ifdef __cplusplus
}

/* The parameter types come from the mangled names. GUESS: the result types. */
struct PKFieldSampleVec2;

class PKPath {
public:
	PHYSICSKIT_EXPORT void *createPath();
};

class PKCAether {
public:
	class Evaluator {
	public:
		PHYSICSKIT_EXPORT Evaluator(const PKCAether *aether);
		PHYSICSKIT_EXPORT void evalFieldsVec2(PKFieldSampleVec2 *samples, int count) const;
	};
};
#endif

#endif
