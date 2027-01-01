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
/* Field behaviours and their regions.  Strengths are scaled like gravity: a
 * field of strength 1.0 accelerates at about 1000 points per second squared
 * where the falloff does not reduce it (Darling's choice; UIKit documents no
 * units). */
#import "UIDynamicsPrivate.h"
#include <math.h>

typedef NS_ENUM(NSInteger, UIRegionKind) {
	UIRegionInfinite,
	UIRegionCircle,
	UIRegionBox,
	UIRegionInverse,
	UIRegionUnion,
	UIRegionDifference,
	UIRegionIntersection,
};

@implementation UIRegion {
	UIRegionKind _kind;
	CGFloat _radius;
	CGSize _size;
	UIRegion *_first;
	UIRegion *_second;
}

+ (UIRegion *)infiniteRegion
{
	return [[UIRegion alloc] init];
}

- (instancetype)_initKind:(UIRegionKind)kind first:(UIRegion *)first second:(UIRegion *)second
{
	if ((self = [super init])) {
		_kind = kind;
		_first = first;
		_second = second;
	}
	return self;
}

- (instancetype)initWithRadius:(CGFloat)radius
{
	if ((self = [self _initKind:UIRegionCircle first:nil second:nil]))
		_radius = radius;
	return self;
}

- (instancetype)initWithSize:(CGSize)size
{
	if ((self = [self _initKind:UIRegionBox first:nil second:nil]))
		_size = size;
	return self;
}

- (id)copyWithZone:(NSZone *)zone { return self; }

- (instancetype)inverseRegion
{
	return [[UIRegion alloc] _initKind:UIRegionInverse first:self second:nil];
}

- (instancetype)regionByUnionWithRegion:(UIRegion *)region
{
	return [[UIRegion alloc] _initKind:UIRegionUnion first:self second:region];
}

- (instancetype)regionByDifferenceFromRegion:(UIRegion *)region
{
	return [[UIRegion alloc] _initKind:UIRegionDifference first:self second:region];
}

- (instancetype)regionByIntersectionWithRegion:(UIRegion *)region
{
	return [[UIRegion alloc] _initKind:UIRegionIntersection first:self second:region];
}

/* The point is relative to the region's centre. */
- (BOOL)containsPoint:(CGPoint)point
{
	switch (_kind) {
	case UIRegionInfinite: return YES;
	case UIRegionCircle: return hypot(point.x, point.y) <= _radius;
	case UIRegionBox: return fabs(point.x) <= _size.width / 2 && fabs(point.y) <= _size.height / 2;
	case UIRegionInverse: return ![_first containsPoint:point];
	case UIRegionUnion: return [_first containsPoint:point] || [_second containsPoint:point];
	case UIRegionDifference: return [_first containsPoint:point] && ![_second containsPoint:point];
	case UIRegionIntersection: return [_first containsPoint:point] && [_second containsPoint:point];
	}
	return NO;
}

@end

typedef NS_ENUM(NSInteger, UIFieldKind) {
	UIFieldDrag,
	UIFieldVortex,
	UIFieldRadial,
	UIFieldLinear,
	UIFieldVelocity,
	UIFieldNoise,
	UIFieldTurbulence,
	UIFieldSpring,
	UIFieldElectric,
	UIFieldMagnetic,
	UIFieldCustom,
};

typedef CGVector (^UIFieldBlock)(UIFieldBehavior *, CGPoint, CGVector, CGFloat, CGFloat, NSTimeInterval);

@implementation UIFieldBehavior {
	UIFieldKind _kind;
	NSMutableArray<id<UIDynamicItem>> *_list;
	UIFieldBlock _block;
}

@synthesize position = _position;
@synthesize region = _region;
@synthesize strength = _strength;
@synthesize falloff = _falloff;
@synthesize minimumRadius = _minimumRadius;
@synthesize direction = _direction;
@synthesize smoothness = _smoothness;
@synthesize animationSpeed = _animationSpeed;

- (instancetype)_initKind:(UIFieldKind)kind
{
	if ((self = [super init])) {
		_kind = kind;
		_list = [[NSMutableArray alloc] init];
		_region = [UIRegion infiniteRegion];
		_strength = 1;
		_minimumRadius = 1;
	}
	return self;
}

+ (instancetype)dragField { return [[self alloc] _initKind:UIFieldDrag]; }
+ (instancetype)vortexField { return [[self alloc] _initKind:UIFieldVortex]; }
+ (instancetype)springField { return [[self alloc] _initKind:UIFieldSpring]; }
+ (instancetype)electricField { return [[self alloc] _initKind:UIFieldElectric]; }
+ (instancetype)magneticField { return [[self alloc] _initKind:UIFieldMagnetic]; }

+ (instancetype)radialGravityFieldWithPosition:(CGPoint)position
{
	UIFieldBehavior *field = [[self alloc] _initKind:UIFieldRadial];
	field.position = position;
	return field;
}

+ (instancetype)linearGravityFieldWithVector:(CGVector)direction
{
	UIFieldBehavior *field = [[self alloc] _initKind:UIFieldLinear];
	field.direction = direction;
	return field;
}

+ (instancetype)velocityFieldWithVector:(CGVector)direction
{
	UIFieldBehavior *field = [[self alloc] _initKind:UIFieldVelocity];
	field.direction = direction;
	return field;
}

+ (instancetype)noiseFieldWithSmoothness:(CGFloat)smoothness animationSpeed:(CGFloat)speed
{
	UIFieldBehavior *field = [[self alloc] _initKind:UIFieldNoise];
	field.smoothness = smoothness;
	field.animationSpeed = speed;
	return field;
}

+ (instancetype)turbulenceFieldWithSmoothness:(CGFloat)smoothness animationSpeed:(CGFloat)speed
{
	UIFieldBehavior *field = [[self alloc] _initKind:UIFieldTurbulence];
	field.smoothness = smoothness;
	field.animationSpeed = speed;
	return field;
}

+ (instancetype)fieldWithEvaluationBlock:(UIFieldBlock)block
{
	UIFieldBehavior *field = [[self alloc] _initKind:UIFieldCustom];
	field->_block = [block copy];
	return field;
}

- (NSArray *)items { return [_list copy]; }
- (NSArray *)_items { return _list; }

- (void)addItem:(id<UIDynamicItem>)item
{
	if (item != nil && [_list indexOfObjectIdenticalTo:item] == NSNotFound) {
		[_list addObject:item];
		[self _wake];
	}
}

- (void)removeItem:(id<UIDynamicItem>)item
{
	[_list removeObjectIdenticalTo:item];
	[self _wake];
}

- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	for (id<UIDynamicItem> item in _list) {
		_UIDynamicBody *body = [animator _bodyForItem:item];
		CGPoint relative = CGPointMake(body->position.x - _position.x, body->position.y - _position.y);
		if (![_region containsPoint:relative])
			continue;
		CGFloat mass = [body mass];
		CGFloat radius = hypot(relative.x, relative.y);
		CGFloat clamped = MAX(radius, MAX(_minimumRadius, 1));
		CGFloat ux = radius > 0 ? relative.x / radius : 0, uy = radius > 0 ? relative.y / radius : 0;
		/* Falloff is relative to a distance of 100 points. */
		CGFloat fade = _falloff != 0 ? pow(clamped / 100, -_falloff) : 1;
		CGFloat scale = _strength * UIDynamicsGravityScale * fade;
		CGFloat ax = 0, ay = 0;
		switch (_kind) {
		case UIFieldDrag:
			ax = -_strength * body->velocity.dx;
			ay = -_strength * body->velocity.dy;
			break;
		case UIFieldVortex:
			ax = -uy * scale;
			ay = ux * scale;
			break;
		case UIFieldRadial:
			ax = -ux * scale;
			ay = -uy * scale;
			break;
		case UIFieldLinear:
			ax = _direction.dx * scale;
			ay = _direction.dy * scale;
			break;
		case UIFieldVelocity:
			ax = (_direction.dx * _strength * UIDynamicsForceScale - body->velocity.dx) * 10;
			ay = (_direction.dy * _strength * UIDynamicsForceScale - body->velocity.dy) * 10;
			break;
		case UIFieldNoise:
		case UIFieldTurbulence: {
			CGFloat size = 30 + 200 * _smoothness;
			CGFloat time = [animator _time] * _animationSpeed;
			ax = sin(body->position.y / size + time * 1.7) * cos(body->position.x / size * 0.7 - time) * scale;
			ay = cos(body->position.x / size + time * 1.3) * sin(body->position.y / size * 0.9 + time) * scale;
			if (_kind == UIFieldTurbulence) {
				/* Turbulence grows with the item's speed. */
				CGFloat speed = hypot(body->velocity.dx, body->velocity.dy) / 100;
				ax *= speed;
				ay *= speed;
			}
			break;
		}
		case UIFieldSpring:
			ax = -_strength * relative.x * fade;
			ay = -_strength * relative.y * fade;
			break;
		case UIFieldElectric:
			ax = ux * scale * body->charge;
			ay = uy * scale * body->charge;
			break;
		case UIFieldMagnetic:
			ax = _strength * body->charge * body->velocity.dy * fade;
			ay = -_strength * body->charge * body->velocity.dx * fade;
			break;
		case UIFieldCustom: {
			CGVector force = _block(self, body->position, body->velocity, mass, body->charge, dt);
			ax = force.dx * UIDynamicsForceScale / mass;
			ay = force.dy * UIDynamicsForceScale / mass;
			break;
		}
		}
		body->force.dx += ax * mass;
		body->force.dy += ay * mass;
	}
}

@end
