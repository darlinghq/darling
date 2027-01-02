/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
/* Internal interfaces of UIKit Dynamics: the animator owns one body per item
 * and the behaviours act on the bodies each step. */
#ifndef UIKITCORE_UIDYNAMICSPRIVATE_H
#define UIKITCORE_UIDYNAMICSPRIVATE_H

#import "UIKitPrivate.h"

NS_ASSUME_NONNULL_BEGIN

/* Points per second squared of a force of 1.0 N on a body of mass 1.0 (a
 * 100 by 100 point item of density 1), as documented for UIPushBehavior. */
#define UIDynamicsForceScale 100.0
/* The documented acceleration of gravity magnitude 1.0, in points per second
 * squared. */
#define UIDynamicsGravityScale 1000.0

static inline CGVector UIVectorMake(CGFloat dx, CGFloat dy)
{
	CGVector vector = {dx, dy};
	return vector;
}

@interface _UIDynamicBody : NSObject {
@public
	id<UIDynamicItem> item;
	CGPoint position, previous;
	CGVector velocity, force;
	CGFloat angle, angularVelocity, torque, writtenAngle;
	CGSize size;
	BOOL ellipse, anchored, allowsRotation;
	CGFloat elasticity, friction, density, resistance, angularResistance, charge;
}
- (CGFloat)mass;
- (CGFloat)inertia;
/* Half the size of the box around the rotated item. */
- (CGSize)halfExtent;
@end

@interface UIDynamicBehavior (UIKitCorePrivate)
- (void)_setAnimator:(nullable UIDynamicAnimator *)animator;
- (NSArray<id<UIDynamicItem>> *)_items;
/* Properties of the bodies, forces, and constraints after integration. */
- (void)_configureBodiesOfAnimator:(UIDynamicAnimator *)animator;
- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt;
- (void)_constrainInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt;
- (void)_wake;
@end

@interface UIDynamicAnimator (UIKitCorePrivate)
- (nullable _UIDynamicBody *)_bodyForItem:(id<UIDynamicItem>)item;
- (void)_wake;
- (NSTimeInterval)_time;
@end

NS_ASSUME_NONNULL_END

#endif
