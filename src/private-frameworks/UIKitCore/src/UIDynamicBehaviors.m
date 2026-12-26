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
/* The dynamic behaviours other than fields. */
#import "UIDynamicsPrivate.h"
#include <math.h>

@implementation UIView (UIDynamicItem)
@end

@implementation UIDynamicItemGroup {
	NSArray<id<UIDynamicItem>> *_members;
	CGPoint _center;
	CGRect _bounds;
	CGAffineTransform _transform;
}

- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items
{
	if ((self = [super init])) {
		_members = [items copy];
		CGRect box = CGRectNull;
		for (id<UIDynamicItem> item in _members) {
			CGSize size = [item bounds].size;
			CGPoint center = [item center];
			box = CGRectUnion(box, CGRectMake(center.x - size.width / 2, center.y - size.height / 2,
			                                  size.width, size.height));
		}
		if (CGRectIsNull(box))
			box = CGRectZero;
		_center = CGPointMake(CGRectGetMidX(box), CGRectGetMidY(box));
		_bounds = CGRectMake(0, 0, box.size.width, box.size.height);
		_transform = CGAffineTransformIdentity;
	}
	return self;
}

- (NSArray *)items { return _members; }
- (CGPoint)center { return _center; }
- (CGRect)bounds { return _bounds; }
- (CGAffineTransform)transform { return _transform; }

/* The members move and turn with the group. */
- (void)_apply:(CGAffineTransform)change
{
	for (id<UIDynamicItem> item in _members) {
		[item setCenter:CGPointApplyAffineTransform([item center], change)];
		CGAffineTransform turn = change;
		turn.tx = turn.ty = 0;
		[item setTransform:CGAffineTransformConcat([item transform], turn)];
	}
}

- (void)setCenter:(CGPoint)center
{
	[self _apply:CGAffineTransformMakeTranslation(center.x - _center.x, center.y - _center.y)];
	_center = center;
}

- (void)setTransform:(CGAffineTransform)transform
{
	CGAffineTransform delta = CGAffineTransformConcat(CGAffineTransformInvert(_transform), transform);
	CGAffineTransform change = CGAffineTransformMakeTranslation(-_center.x, -_center.y);
	change = CGAffineTransformConcat(change, delta);
	change = CGAffineTransformConcat(change, CGAffineTransformMakeTranslation(_center.x, _center.y));
	[self _apply:change];
	_transform = transform;
}

@end

@implementation UIDynamicBehavior {
	NSMutableArray<UIDynamicBehavior *> *_children;
	__weak UIDynamicAnimator *_animator;
}

- (instancetype)init
{
	if ((self = [super init]))
		_children = [[NSMutableArray alloc] init];
	return self;
}

- (NSArray *)childBehaviors { return [_children copy]; }
- (UIDynamicAnimator *)dynamicAnimator { return _animator; }
- (void)willMoveToAnimator:(UIDynamicAnimator *)animator {}

- (void)_setAnimator:(UIDynamicAnimator *)animator
{
	[self willMoveToAnimator:animator];
	_animator = animator;
	for (UIDynamicBehavior *child in _children)
		[child _setAnimator:animator];
}

- (void)addChildBehavior:(UIDynamicBehavior *)behavior
{
	if (behavior == nil || [_children containsObject:behavior])
		return;
	[_children addObject:behavior];
	if (_animator != nil)
		[behavior _setAnimator:_animator];
	[self _wake];
}

- (void)removeChildBehavior:(UIDynamicBehavior *)behavior
{
	if (![_children containsObject:behavior])
		return;
	[behavior _setAnimator:nil];
	[_children removeObject:behavior];
	[self _wake];
}

- (void)_wake { [_animator _wake]; }
- (NSArray *)_items { return @[]; }
- (void)_configureBodiesOfAnimator:(UIDynamicAnimator *)animator {}
- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt {}
- (void)_constrainInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt {}

@end

#define ITEM_LIST_METHODS \
	- (NSArray *)items { return [_list copy]; } \
	- (NSArray *)_items { return _list; } \
	- (void)addItem:(id<UIDynamicItem>)item \
	{ \
		if (item != nil && [_list indexOfObjectIdenticalTo:item] == NSNotFound) { \
			[_list addObject:item]; \
			[self _wake]; \
		} \
	} \
	- (void)removeItem:(id<UIDynamicItem>)item \
	{ \
		[_list removeObjectIdenticalTo:item]; \
		[self _wake]; \
	}

@implementation UIGravityBehavior {
	NSMutableArray<id<UIDynamicItem>> *_list;
	CGVector _gravity;
}

- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items
{
	if ((self = [super init])) {
		_list = [items mutableCopy] ?: [[NSMutableArray alloc] init];
		_gravity = UIVectorMake(0, 1);
	}
	return self;
}

- (instancetype)init { return [self initWithItems:@[]]; }

ITEM_LIST_METHODS

- (CGVector)gravityDirection { return _gravity; }
- (void)setGravityDirection:(CGVector)direction { _gravity = direction; [self _wake]; }
- (CGFloat)angle { return atan2(_gravity.dy, _gravity.dx); }
- (CGFloat)magnitude { return hypot(_gravity.dx, _gravity.dy); }
- (void)setAngle:(CGFloat)angle { [self setAngle:angle magnitude:[self magnitude]]; }
- (void)setMagnitude:(CGFloat)magnitude { [self setAngle:[self angle] magnitude:magnitude]; }

- (void)setAngle:(CGFloat)angle magnitude:(CGFloat)magnitude
{
	[self setGravityDirection:UIVectorMake(cos(angle) * magnitude, sin(angle) * magnitude)];
}

- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	for (id<UIDynamicItem> item in _list) {
		_UIDynamicBody *body = [animator _bodyForItem:item];
		/* Gravity is an acceleration: the force grows with the mass. */
		body->force.dx += _gravity.dx * UIDynamicsGravityScale * [body mass];
		body->force.dy += _gravity.dy * UIDynamicsGravityScale * [body mass];
	}
}

@end

@implementation UIPushBehavior {
	NSMutableArray<id<UIDynamicItem>> *_list;
	NSMapTable *_offsets;
	CGVector _push;
}

@synthesize mode = _mode;
@synthesize active = _active;

- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items mode:(UIPushBehaviorMode)mode
{
	if ((self = [super init])) {
		_list = [items mutableCopy] ?: [[NSMutableArray alloc] init];
		_offsets = [NSMapTable strongToStrongObjectsMapTable];
		_mode = mode;
		_active = YES;
	}
	return self;
}

ITEM_LIST_METHODS

- (UIOffset)targetOffsetFromCenterForItem:(id<UIDynamicItem>)item
{
	UIOffset offset = {0, 0};
	[[_offsets objectForKey:item] getValue:&offset];
	return offset;
}

- (void)setTargetOffsetFromCenter:(UIOffset)offset forItem:(id<UIDynamicItem>)item
{
	[_offsets setObject:[NSValue valueWithBytes:&offset objCType:@encode(UIOffset)] forKey:item];
}

- (void)setActive:(BOOL)active { _active = active; if (active) [self _wake]; }
- (CGVector)pushDirection { return _push; }
- (void)setPushDirection:(CGVector)direction { _push = direction; [self _wake]; }
- (CGFloat)angle { return atan2(_push.dy, _push.dx); }
- (CGFloat)magnitude { return hypot(_push.dx, _push.dy); }
- (void)setAngle:(CGFloat)angle { [self setAngle:angle magnitude:[self magnitude]]; }
- (void)setMagnitude:(CGFloat)magnitude { [self setAngle:[self angle] magnitude:magnitude]; }

- (void)setAngle:(CGFloat)angle magnitude:(CGFloat)magnitude
{
	[self setPushDirection:UIVectorMake(cos(angle) * magnitude, sin(angle) * magnitude)];
}

- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	if (!_active)
		return;
	for (id<UIDynamicItem> item in _list) {
		_UIDynamicBody *body = [animator _bodyForItem:item];
		CGVector force = UIVectorMake(_push.dx * UIDynamicsForceScale, _push.dy * UIDynamicsForceScale);
		UIOffset offset = [self targetOffsetFromCenterForItem:item];
		CGFloat torque = offset.horizontal * force.dy - offset.vertical * force.dx;
		if (_mode == UIPushBehaviorModeContinuous) {
			body->force.dx += force.dx;
			body->force.dy += force.dy;
			body->torque += torque;
		} else if (!body->anchored) {
			/* An impulse: the force applied for one second. */
			body->velocity.dx += force.dx / [body mass];
			body->velocity.dy += force.dy / [body mass];
			body->angularVelocity += torque / [body inertia];
		}
	}
	if (_mode == UIPushBehaviorModeInstantaneous)
		_active = NO;
}

@end

@implementation UIDynamicItemBehavior {
	NSMutableArray<id<UIDynamicItem>> *_list;
	NSMapTable *_linear;
	NSMapTable *_angular;
}

@synthesize elasticity = _elasticity;
@synthesize friction = _friction;
@synthesize density = _density;
@synthesize resistance = _resistance;
@synthesize angularResistance = _angularResistance;
@synthesize charge = _charge;
@synthesize anchored = _anchored;
@synthesize allowsRotation = _allowsRotation;

- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items
{
	if ((self = [super init])) {
		_list = [items mutableCopy] ?: [[NSMutableArray alloc] init];
		_linear = [NSMapTable strongToStrongObjectsMapTable];
		_angular = [NSMapTable strongToStrongObjectsMapTable];
		_density = 1;
		_allowsRotation = YES;
	}
	return self;
}

- (instancetype)init { return [self initWithItems:@[]]; }

ITEM_LIST_METHODS

- (void)_configureBodiesOfAnimator:(UIDynamicAnimator *)animator
{
	for (id<UIDynamicItem> item in _list) {
		_UIDynamicBody *body = [animator _bodyForItem:item];
		body->elasticity = _elasticity;
		body->friction = _friction;
		body->density = _density;
		body->resistance = _resistance;
		body->angularResistance = _angularResistance;
		body->charge = _charge;
		body->anchored = _anchored;
		body->allowsRotation = _allowsRotation;
		/* Velocities added before the body existed. */
		NSValue *velocity = [_linear objectForKey:item];
		if (velocity != nil) {
			body->velocity.dx += [velocity pointValue].x;
			body->velocity.dy += [velocity pointValue].y;
			[_linear removeObjectForKey:item];
		}
		NSNumber *spin = [_angular objectForKey:item];
		if (spin != nil) {
			body->angularVelocity += [spin doubleValue];
			[_angular removeObjectForKey:item];
		}
	}
}

- (void)addLinearVelocity:(CGPoint)velocity forItem:(id<UIDynamicItem>)item
{
	_UIDynamicBody *body = [[self dynamicAnimator] _bodyForItem:item];
	if (body != nil) {
		body->velocity.dx += velocity.x;
		body->velocity.dy += velocity.y;
	} else {
		CGPoint sum = [[_linear objectForKey:item] pointValue];
		sum.x += velocity.x;
		sum.y += velocity.y;
		[_linear setObject:[NSValue valueWithPoint:sum] forKey:item];
	}
	[self _wake];
}

- (CGPoint)linearVelocityForItem:(id<UIDynamicItem>)item
{
	_UIDynamicBody *body = [[self dynamicAnimator] _bodyForItem:item];
	return body != nil ? CGPointMake(body->velocity.dx, body->velocity.dy)
	                   : [[_linear objectForKey:item] pointValue];
}

- (void)addAngularVelocity:(CGFloat)velocity forItem:(id<UIDynamicItem>)item
{
	_UIDynamicBody *body = [[self dynamicAnimator] _bodyForItem:item];
	if (body != nil)
		body->angularVelocity += velocity;
	else
		[_angular setObject:@([[_angular objectForKey:item] doubleValue] + velocity) forKey:item];
	[self _wake];
}

- (CGFloat)angularVelocityForItem:(id<UIDynamicItem>)item
{
	_UIDynamicBody *body = [[self dynamicAnimator] _bodyForItem:item];
	return body != nil ? body->angularVelocity : [[_angular objectForKey:item] doubleValue];
}

@end

@implementation UISnapBehavior {
	id<UIDynamicItem> _item;
	CGPoint _point;
	CGFloat _damping;
}

- (instancetype)initWithItem:(id<UIDynamicItem>)item snapToPoint:(CGPoint)point
{
	if ((self = [super init])) {
		_item = item;
		_point = point;
		_damping = 0.5;
	}
	return self;
}

- (CGPoint)snapPoint { return _point; }
- (void)setSnapPoint:(CGPoint)point { _point = point; [self _wake]; }
- (CGFloat)damping { return _damping; }
- (void)setDamping:(CGFloat)damping { _damping = MIN(MAX(damping, 0), 1); [self _wake]; }
- (NSArray *)_items { return _item != nil ? @[_item] : @[]; }

/* A spring of 3 Hz to the point, upright. */
- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	_UIDynamicBody *body = [animator _bodyForItem:_item];
	if (body == nil)
		return;
	CGFloat omega = 2 * M_PI * 3;
	CGFloat ratio = 0.2 + 0.8 * _damping;
	CGFloat mass = [body mass];
	body->force.dx += mass * (omega * omega * (_point.x - body->position.x) - 2 * ratio * omega * body->velocity.dx);
	body->force.dy += mass * (omega * omega * (_point.y - body->position.y) - 2 * ratio * omega * body->velocity.dy);
	body->torque += [body inertia] * (omega * omega * -body->angle - 2 * ratio * omega * body->angularVelocity);
}

@end

const UIFloatRange UIFloatRangeZero = {0, 0};
/* GUESS: the infinite range is bounded by infinities. */
const UIFloatRange UIFloatRangeInfinite = {-INFINITY, INFINITY};

/* The header's function is inline; UIKit exports it as well. */
UIKIT_EXTERN BOOL _UIKitFloatRangeIsEqualToRange(UIFloatRange range, UIFloatRange other)
    __asm__("_UIFloatRangeIsEqualToRange");
BOOL _UIKitFloatRangeIsEqualToRange(UIFloatRange range, UIFloatRange other)
{
	return range.minimum == other.minimum && range.maximum == other.maximum;
}

BOOL UIFloatRangeIsInfinite(UIFloatRange range)
{
	return isinf(range.minimum) && isinf(range.maximum);
}

typedef NS_ENUM(NSInteger, _UIAttachmentKind) {
	_UIAttachmentKindRod,
	_UIAttachmentKindLimit,
	_UIAttachmentKindSliding,
	_UIAttachmentKindFixed,
};

static CGFloat itemAngle(id<UIDynamicItem> item)
{
	CGAffineTransform t = [item transform];
	return atan2(t.b, t.a);
}

@implementation UIAttachmentBehavior {
	_UIAttachmentKind _kind;
	CGVector _axis;
	UIFloatRange _range;
	/* Where the second item (or the first, alone) started, and its turn. */
	CGVector _rest;
	CGFloat _restAngle;
	id<UIDynamicItem> _first;
	id<UIDynamicItem> _second;
	UIOffset _firstOffset;
	UIOffset _secondOffset;
	CGPoint _anchor;
	CGFloat _length;
	CGFloat _damping;
	CGFloat _frequency;
	CGFloat _frictionTorque;
	BOOL _toItem;
}

- (instancetype)initWithItem:(id<UIDynamicItem>)item offsetFromCenter:(UIOffset)offset attachedToAnchor:(CGPoint)point
{
	if ((self = [super init])) {
		_first = item;
		_range = UIFloatRangeInfinite;
		_firstOffset = offset;
		_anchor = point;
		CGPoint center = [item center];
		_length = hypot(center.x + offset.horizontal - point.x, center.y + offset.vertical - point.y);
	}
	return self;
}

- (instancetype)initWithItem:(id<UIDynamicItem>)item attachedToAnchor:(CGPoint)point
{
	return [self initWithItem:item offsetFromCenter:(UIOffset){0, 0} attachedToAnchor:point];
}

- (instancetype)initWithItem:(id<UIDynamicItem>)item1 offsetFromCenter:(UIOffset)offset1
              attachedToItem:(id<UIDynamicItem>)item2 offsetFromCenter:(UIOffset)offset2
{
	if ((self = [super init])) {
		_first = item1;
		_range = UIFloatRangeInfinite;
		_second = item2;
		_firstOffset = offset1;
		_secondOffset = offset2;
		_toItem = YES;
		CGPoint a = [item1 center], b = [item2 center];
		_length = hypot(a.x + offset1.horizontal - b.x - offset2.horizontal,
		                a.y + offset1.vertical - b.y - offset2.vertical);
	}
	return self;
}

- (instancetype)initWithItem:(id<UIDynamicItem>)item attachedToItem:(id<UIDynamicItem>)other
{
	return [self initWithItem:item offsetFromCenter:(UIOffset){0, 0} attachedToItem:other
	         offsetFromCenter:(UIOffset){0, 0}];
}

static CGVector unitVector(CGVector v)
{
	CGFloat length = hypot(v.dx, v.dy);
	return length > 0 ? UIVectorMake(v.dx / length, v.dy / length) : UIVectorMake(1, 0);
}

/* A pin holds the point of each item that lies at the anchor on that point. */
+ (instancetype)pinAttachmentWithItem:(id<UIDynamicItem>)item1 attachedToItem:(id<UIDynamicItem>)item2 attachmentAnchor:(CGPoint)point
{
	CGPoint a = [item1 center], b = [item2 center];
	UIAttachmentBehavior *attachment =
		[[self alloc] initWithItem:item1 offsetFromCenter:(UIOffset){point.x - a.x, point.y - a.y}
		            attachedToItem:item2 offsetFromCenter:(UIOffset){point.x - b.x, point.y - b.y}];
	attachment->_anchor = point;
	attachment->_length = 0;
	return attachment;
}

+ (instancetype)fixedAttachmentWithItem:(id<UIDynamicItem>)item1 attachedToItem:(id<UIDynamicItem>)item2 attachmentAnchor:(CGPoint)point
{
	UIAttachmentBehavior *attachment = [self pinAttachmentWithItem:item1 attachedToItem:item2 attachmentAnchor:point];
	attachment->_kind = _UIAttachmentKindFixed;
	attachment->_restAngle = itemAngle(item2) - itemAngle(item1);
	return attachment;
}

+ (instancetype)limitAttachmentWithItem:(id<UIDynamicItem>)item1 offsetFromCenter:(UIOffset)offset1
                         attachedToItem:(id<UIDynamicItem>)item2 offsetFromCenter:(UIOffset)offset2
{
	UIAttachmentBehavior *attachment = [[self alloc] initWithItem:item1 offsetFromCenter:offset1
	                                               attachedToItem:item2 offsetFromCenter:offset2];
	attachment->_kind = _UIAttachmentKindLimit;
	return attachment;
}

+ (instancetype)slidingAttachmentWithItem:(id<UIDynamicItem>)item1 attachedToItem:(id<UIDynamicItem>)item2
                         attachmentAnchor:(CGPoint)point axisOfTranslation:(CGVector)axis
{
	UIAttachmentBehavior *attachment = [self pinAttachmentWithItem:item1 attachedToItem:item2 attachmentAnchor:point];
	attachment->_kind = _UIAttachmentKindSliding;
	attachment->_axis = unitVector(axis);
	CGPoint a = [item1 center], b = [item2 center];
	attachment->_rest = UIVectorMake(b.x - a.x, b.y - a.y);
	attachment->_restAngle = itemAngle(item2) - itemAngle(item1);
	return attachment;
}

+ (instancetype)slidingAttachmentWithItem:(id<UIDynamicItem>)item attachmentAnchor:(CGPoint)point
                        axisOfTranslation:(CGVector)axis
{
	UIAttachmentBehavior *attachment = [[self alloc] initWithItem:item attachedToAnchor:point];
	attachment->_kind = _UIAttachmentKindSliding;
	attachment->_axis = unitVector(axis);
	CGPoint center = [item center];
	attachment->_rest = UIVectorMake(center.x, center.y);
	attachment->_restAngle = itemAngle(item);
	return attachment;
}

- (UIFloatRange)attachmentRange { return _range; }
- (void)setAttachmentRange:(UIFloatRange)range { _range = range; [self _wake]; }

/* A sliding attachment lets its items move along the axis only, by as much as
 * the range allows, and not turn against each other. */
- (void)_slideInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	_UIDynamicBody *a = [animator _bodyForItem:_first];
	_UIDynamicBody *b = _toItem ? [animator _bodyForItem:_second] : nil;
	CGFloat wa = a->anchored ? 0 : 1 / [a mass];
	CGFloat wb = b == nil || b->anchored ? 0 : 1 / [b mass];
	/* With one item, the anchor side does not move. */
	_UIDynamicBody *moved = b != nil ? b : a;
	CGPoint from = b != nil ? CGPointMake(a->position.x + _rest.dx, a->position.y + _rest.dy)
	                        : CGPointMake(_rest.dx, _rest.dy);
	CGFloat dx = moved->position.x - from.x, dy = moved->position.y - from.y;
	CGFloat along = dx * _axis.dx + dy * _axis.dy;
	CGFloat allowed = MIN(MAX(along, _range.minimum), _range.maximum);
	CGFloat ex = dx - _axis.dx * allowed, ey = dy - _axis.dy * allowed;

	if (b == nil) {
		if (a->anchored)
			return;
		a->position.x -= ex;
		a->position.y -= ey;
		a->velocity.dx -= ex / dt;
		a->velocity.dy -= ey / dt;
		a->angle = _restAngle;
		a->angularVelocity = 0;
		return;
	}
	if (wa + wb == 0)
		return;
	CGFloat pa = wa / (wa + wb), pb = wb / (wa + wb);
	a->position.x += ex * pa;
	a->position.y += ey * pa;
	a->velocity.dx += ex * pa / dt;
	a->velocity.dy += ey * pa / dt;
	b->position.x -= ex * pb;
	b->position.y -= ey * pb;
	b->velocity.dx -= ex * pb / dt;
	b->velocity.dy -= ey * pb / dt;
	[self _lockAngles:a and:b];
}

/* Keeps the second body turned against the first as it was. */
- (void)_lockAngles:(_UIDynamicBody *)a and:(_UIDynamicBody *)b
{
	CGFloat wa = a->anchored || !a->allowsRotation ? 0 : 1 / [a inertia];
	CGFloat wb = b->anchored || !b->allowsRotation ? 0 : 1 / [b inertia];
	if (wa + wb == 0)
		return;
	CGFloat error = b->angle - a->angle - _restAngle;
	a->angle += error * wa / (wa + wb);
	b->angle -= error * wb / (wa + wb);
	CGFloat spin = (a->angularVelocity / MAX(wa, 1e-12) + b->angularVelocity / MAX(wb, 1e-12))
	               / (1 / MAX(wa, 1e-12) + 1 / MAX(wb, 1e-12));
	a->angularVelocity = b->angularVelocity = spin;
}

- (NSArray *)items { return _toItem ? @[_first, _second] : @[_first]; }
- (NSArray *)_items { return [self items]; }
- (UIAttachmentBehaviorType)attachedBehaviorType
{
	return _toItem ? UIAttachmentBehaviorTypeItems : UIAttachmentBehaviorTypeAnchor;
}
- (CGPoint)anchorPoint { return _anchor; }
- (void)setAnchorPoint:(CGPoint)point { _anchor = point; [self _wake]; }
- (CGFloat)length { return _length; }
- (void)setLength:(CGFloat)length { _length = MAX(length, 0); [self _wake]; }
- (CGFloat)damping { return _damping; }
- (void)setDamping:(CGFloat)damping { _damping = damping; }
- (CGFloat)frequency { return _frequency; }
- (void)setFrequency:(CGFloat)frequency { _frequency = frequency; [self _wake]; }
- (CGFloat)frictionTorque { return _frictionTorque; }
- (void)setFrictionTorque:(CGFloat)torque { _frictionTorque = torque; }

static CGVector rotated(UIOffset offset, CGFloat angle)
{
	return UIVectorMake(offset.horizontal * cos(angle) - offset.vertical * sin(angle),
	                    offset.horizontal * sin(angle) + offset.vertical * cos(angle));
}

/* With a frequency the attachment is a damped spring of the rest length. */
- (void)_applyForcesInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	if (_frequency <= 0 || _kind == _UIAttachmentKindSliding || _kind == _UIAttachmentKindFixed)
		return;
	_UIDynamicBody *a = [animator _bodyForItem:_first];
	_UIDynamicBody *b = _toItem ? [animator _bodyForItem:_second] : nil;
	CGVector ra = rotated(_firstOffset, a->angle);
	CGVector rb = b != nil ? rotated(_secondOffset, b->angle) : UIVectorMake(0, 0);
	CGPoint end = b != nil ? CGPointMake(b->position.x + rb.dx, b->position.y + rb.dy) : _anchor;
	CGFloat dx = a->position.x + ra.dx - end.x, dy = a->position.y + ra.dy - end.y;
	CGFloat distance = hypot(dx, dy);
	if (distance < 0.001)
		return;
	/* A rope only pulls. */
	if (_kind == _UIAttachmentKindLimit && distance <= _length)
		return;
	CGFloat nx = dx / distance, ny = dy / distance;
	CGFloat omega = 2 * M_PI * _frequency;
	CGFloat speed = (a->velocity.dx - (b != nil ? b->velocity.dx : 0)) * nx
	                + (a->velocity.dy - (b != nil ? b->velocity.dy : 0)) * ny;
	CGFloat force = -[a mass] * (omega * omega * (distance - _length) + 2 * _damping * omega * speed);
	a->force.dx += force * nx;
	a->force.dy += force * ny;
	a->torque += ra.dx * force * ny - ra.dy * force * nx;
	if (b != nil) {
		b->force.dx -= force * nx;
		b->force.dy -= force * ny;
		b->torque -= rb.dx * force * ny - rb.dy * force * nx;
	}
}

/* Without one it is a rod: the ends are moved back to the rest length. */
- (void)_constrainInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	if (_kind == _UIAttachmentKindSliding) {
		[self _slideInAnimator:animator step:dt];
		return;
	}
	if (_frequency > 0 && _kind != _UIAttachmentKindFixed)
		return;
	_UIDynamicBody *a = [animator _bodyForItem:_first];
	_UIDynamicBody *b = _toItem ? [animator _bodyForItem:_second] : nil;
	if (_kind == _UIAttachmentKindFixed)
		[self _lockAngles:a and:b];
	CGVector ra = rotated(_firstOffset, a->angle);
	CGVector rb = b != nil ? rotated(_secondOffset, b->angle) : UIVectorMake(0, 0);
	CGPoint end = b != nil ? CGPointMake(b->position.x + rb.dx, b->position.y + rb.dy) : _anchor;
	CGFloat dx = a->position.x + ra.dx - end.x, dy = a->position.y + ra.dy - end.y;
	CGFloat distance = hypot(dx, dy);
	if (distance < 0.001 || (_kind == _UIAttachmentKindLimit && distance <= _length))
		return;
	CGFloat nx = dx / distance, ny = dy / distance;
	CGFloat wa = a->anchored ? 0 : 1 / [a mass];
	CGFloat wb = b == nil || b->anchored ? 0 : 1 / [b mass];
	if (wa + wb == 0)
		return;
	CGFloat error = (distance - _length) / (wa + wb);
	CGFloat moveA = -error * wa, moveB = error * wb;
	a->position.x += nx * moveA;
	a->position.y += ny * moveA;
	a->velocity.dx += nx * moveA / dt;
	a->velocity.dy += ny * moveA / dt;
	if (a->allowsRotation && (ra.dx != 0 || ra.dy != 0)) {
		CGFloat turn = (ra.dx * ny - ra.dy * nx) * moveA / MAX(ra.dx * ra.dx + ra.dy * ra.dy, 1);
		a->angle += turn;
		a->angularVelocity += turn / dt;
		a->angularVelocity *= 0.999;
	}
	if (b != nil) {
		b->position.x += nx * moveB;
		b->position.y += ny * moveB;
		b->velocity.dx += nx * moveB / dt;
		b->velocity.dy += ny * moveB / dt;
	}
}

@end

#pragma mark - Collisions

/* One contact, for the delegate's began and ended calls. */
@interface _UIContact : NSObject <NSCopying>
@end

@implementation _UIContact {
@public
	id first;
	id second;
	BOOL boundary;
}
- (id)copyWithZone:(NSZone *)zone { return self; }
- (NSUInteger)hash { return (NSUInteger)first ^ (NSUInteger)[second hash]; }
- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[_UIContact class]])
		return NO;
	_UIContact *other = object;
	return other->first == first && other->boundary == boundary
	       && (boundary ? [other->second isEqual:second] : other->second == second);
}
@end

@interface _UIBoundary : NSObject {
@public
	id<NSCopying> identifier;
	id path;
	NSMutableData *segments;
}
@end

@implementation _UIBoundary
@end

@protocol _UIPathProvider
- (CGPathRef)CGPath;
+ (id)bezierPathWithCGPath:(CGPathRef)path;
@end

typedef struct { CGPoint a, b; } UISegment;

typedef struct {
	NSMutableData *segments;
	CGPoint current, start;
} UIFlattener;

static void addSegment(UIFlattener *f, CGPoint to)
{
	UISegment segment = {f->current, to};
	[f->segments appendBytes:&segment length:sizeof(segment)];
	f->current = to;
}

/* Curves are cut into eight straight pieces. */
static void flatten(void *info, const CGPathElement *element)
{
	UIFlattener *f = info;
	CGPoint *p = element->points;
	CGPoint from = f->current;
	switch (element->type) {
	case kCGPathElementMoveToPoint:
		f->current = f->start = p[0];
		break;
	case kCGPathElementAddLineToPoint:
		addSegment(f, p[0]);
		break;
	case kCGPathElementAddQuadCurveToPoint:
		for (int i = 1; i <= 8; i++) {
			CGFloat t = i / 8.0, u = 1 - t;
			addSegment(f, CGPointMake(u * u * from.x + 2 * u * t * p[0].x + t * t * p[1].x,
			                          u * u * from.y + 2 * u * t * p[0].y + t * t * p[1].y));
		}
		break;
	case kCGPathElementAddCurveToPoint:
		for (int i = 1; i <= 8; i++) {
			CGFloat t = i / 8.0, u = 1 - t;
			addSegment(f, CGPointMake(u * u * u * from.x + 3 * u * u * t * p[0].x + 3 * u * t * t * p[1].x
			                          + t * t * t * p[2].x,
			                          u * u * u * from.y + 3 * u * u * t * p[0].y + 3 * u * t * t * p[1].y
			                          + t * t * t * p[2].y));
		}
		break;
	case kCGPathElementCloseSubpath:
		addSegment(f, f->start);
		break;
	}
}

@implementation UICollisionBehavior {
	NSMutableArray<id<UIDynamicItem>> *_list;
	NSMutableArray<_UIBoundary *> *_boundaries;
	NSMutableSet<_UIContact *> *_contacts;
	NSMutableSet<_UIContact *> *_touching;
	BOOL _usesReference;
	UIEdgeInsets _insets;
}

@synthesize collisionMode = _collisionMode;
@synthesize collisionDelegate = _collisionDelegate;

- (instancetype)initWithItems:(NSArray<id<UIDynamicItem>> *)items
{
	if ((self = [super init])) {
		_list = [items mutableCopy] ?: [[NSMutableArray alloc] init];
		_boundaries = [[NSMutableArray alloc] init];
		_contacts = [[NSMutableSet alloc] init];
		_touching = [[NSMutableSet alloc] init];
		_collisionMode = UICollisionBehaviorModeEverything;
	}
	return self;
}

- (instancetype)init { return [self initWithItems:@[]]; }

ITEM_LIST_METHODS

- (BOOL)translatesReferenceBoundsIntoBoundary { return _usesReference; }
- (void)setTranslatesReferenceBoundsIntoBoundary:(BOOL)translates { _usesReference = translates; [self _wake]; }

- (void)setTranslatesReferenceBoundsIntoBoundaryWithInsets:(UIEdgeInsets)insets
{
	_insets = insets;
	[self setTranslatesReferenceBoundsIntoBoundary:YES];
}

- (void)_addBoundary:(_UIBoundary *)boundary
{
	[self removeBoundaryWithIdentifier:boundary->identifier];
	[_boundaries addObject:boundary];
	[self _wake];
}

- (void)addBoundaryWithIdentifier:(id<NSCopying>)identifier forPath:(UIBezierPath *)path
{
	_UIBoundary *boundary = [[_UIBoundary alloc] init];
	boundary->identifier = [(id)identifier copy];
	boundary->path = path;
	UIFlattener flattener = {[NSMutableData data], CGPointZero, CGPointZero};
	CGPathApply([(id<_UIPathProvider>)path CGPath], &flattener, flatten);
	boundary->segments = flattener.segments;
	[self _addBoundary:boundary];
}

- (void)addBoundaryWithIdentifier:(id<NSCopying>)identifier fromPoint:(CGPoint)p1 toPoint:(CGPoint)p2
{
	_UIBoundary *boundary = [[_UIBoundary alloc] init];
	boundary->identifier = [(id)identifier copy];
	UISegment segment = {p1, p2};
	boundary->segments = [NSMutableData dataWithBytes:&segment length:sizeof(segment)];
	Class pathClass = NSClassFromString(@"UIBezierPath");
	if (pathClass != Nil) {
		CGMutablePathRef line = CGPathCreateMutable();
		CGPathMoveToPoint(line, NULL, p1.x, p1.y);
		CGPathAddLineToPoint(line, NULL, p2.x, p2.y);
		boundary->path = [(Class<_UIPathProvider>)pathClass bezierPathWithCGPath:line];
		CGPathRelease(line);
	}
	[self _addBoundary:boundary];
}

- (UIBezierPath *)boundaryWithIdentifier:(id<NSCopying>)identifier
{
	for (_UIBoundary *boundary in _boundaries)
		if ([(id)boundary->identifier isEqual:identifier])
			return boundary->path;
	return nil;
}

- (void)removeBoundaryWithIdentifier:(id<NSCopying>)identifier
{
	for (_UIBoundary *boundary in [_boundaries copy])
		if ([(id)boundary->identifier isEqual:identifier])
			[_boundaries removeObject:boundary];
	[self _wake];
}

- (NSArray *)boundaryIdentifiers
{
	NSMutableArray *identifiers = [NSMutableArray array];
	for (_UIBoundary *boundary in _boundaries)
		[identifiers addObject:boundary->identifier];
	return identifiers;
}

- (void)removeAllBoundaries
{
	[_boundaries removeAllObjects];
	[self _wake];
}

- (void)_touch:(id)first with:(id)second boundary:(BOOL)boundary at:(CGPoint)point
{
	_UIContact *contact = [[_UIContact alloc] init];
	contact->first = first;
	contact->second = second;
	contact->boundary = boundary;
	[_touching addObject:contact];
	if ([_contacts containsObject:contact])
		return;
	[_contacts addObject:contact];
	id<UICollisionBehaviorDelegate> delegate = _collisionDelegate;
	if (boundary) {
		if ([delegate respondsToSelector:@selector(collisionBehavior:beganContactForItem:withBoundaryIdentifier:atPoint:)])
			[delegate collisionBehavior:self beganContactForItem:first
			     withBoundaryIdentifier:second == [NSNull null] ? nil : second atPoint:point];
	} else if ([delegate respondsToSelector:@selector(collisionBehavior:beganContactForItem:withItem:atPoint:)]) {
		[delegate collisionBehavior:self beganContactForItem:first withItem:second atPoint:point];
	}
}

/* Contacts not seen in this step, and not within a point of touching, are
 * over. */
- (void)_endContacts
{
	id<UICollisionBehaviorDelegate> delegate = _collisionDelegate;
	for (_UIContact *contact in [_contacts copy]) {
		if ([_touching containsObject:contact])
			continue;
		[_contacts removeObject:contact];
		if (contact->boundary) {
			if ([delegate respondsToSelector:@selector(collisionBehavior:endedContactForItem:withBoundaryIdentifier:)])
				[delegate collisionBehavior:self endedContactForItem:contact->first
				     withBoundaryIdentifier:contact->second == [NSNull null] ? nil : contact->second];
		} else if ([delegate respondsToSelector:@selector(collisionBehavior:endedContactForItem:withItem:)]) {
			[delegate collisionBehavior:self endedContactForItem:contact->first withItem:contact->second];
		}
	}
}

/* Pushes the body out along the unit normal and turns the approaching part of
 * its velocity around. */
static void bounce(_UIDynamicBody *body, CGFloat nx, CGFloat ny, CGFloat depth, CGFloat dt)
{
	body->position.x += nx * depth;
	body->position.y += ny * depth;
	CGFloat normal = body->velocity.dx * nx + body->velocity.dy * ny;
	if (normal >= 0)
		return;
	/* Below this speed a contact rests instead of jittering. */
	CGFloat restitution = -normal < 20 ? 0 : body->elasticity;
	CGFloat tx = body->velocity.dx - normal * nx, ty = body->velocity.dy - normal * ny;
	CGFloat keep = 1 - MIN(body->friction * dt * 10, 1);
	body->velocity.dx = tx * keep - restitution * normal * nx;
	body->velocity.dy = ty * keep - restitution * normal * ny;
}

- (void)_collideSegment:(UISegment)segment body:(_UIDynamicBody *)body identifier:(id)identifier step:(CGFloat)dt
{
	CGFloat dx = segment.b.x - segment.a.x, dy = segment.b.y - segment.a.y;
	CGFloat length = hypot(dx, dy);
	if (length == 0)
		return;
	dx /= length;
	dy /= length;
	CGFloat nx = -dy, ny = dx;
	CGSize half = [body halfExtent];
	CGFloat radius = body->ellipse ? hypot(half.width * nx, half.height * ny)
	                               : fabs(nx) * half.width + fabs(ny) * half.height;
	CGFloat distance = (body->position.x - segment.a.x) * nx + (body->position.y - segment.a.y) * ny;
	CGFloat before = (body->previous.x - segment.a.x) * nx + (body->previous.y - segment.a.y) * ny;
	CGFloat along = (body->position.x - segment.a.x) * dx + (body->position.y - segment.a.y) * dy;
	CGFloat side = before >= 0 ? 1 : -1;
	if (along < 0 || along > length || distance * side >= radius + 0.5)
		return;
	if (distance * side < radius && !body->anchored)
		bounce(body, nx * side, ny * side, radius - distance * side, dt);
	[self _touch:body->item with:identifier boundary:YES
	          at:CGPointMake(segment.a.x + dx * along, segment.a.y + dy * along)];
}

- (void)_collideReference:(CGRect)rect body:(_UIDynamicBody *)body step:(CGFloat)dt
{
	CGSize half = [body halfExtent];
	struct { CGFloat nx, ny, gap; CGPoint point; } walls[4] = {
		{1, 0, body->position.x - half.width - CGRectGetMinX(rect), {CGRectGetMinX(rect), body->position.y}},
		{-1, 0, CGRectGetMaxX(rect) - body->position.x - half.width, {CGRectGetMaxX(rect), body->position.y}},
		{0, 1, body->position.y - half.height - CGRectGetMinY(rect), {body->position.x, CGRectGetMinY(rect)}},
		{0, -1, CGRectGetMaxY(rect) - body->position.y - half.height, {body->position.x, CGRectGetMaxY(rect)}},
	};
	for (int i = 0; i < 4; i++) {
		if (walls[i].gap >= 0.5)
			continue;
		if (walls[i].gap < 0 && !body->anchored)
			bounce(body, walls[i].nx, walls[i].ny, -walls[i].gap, dt);
		[self _touch:body->item with:[NSNull null] boundary:YES at:walls[i].point];
	}
}

- (void)_collide:(_UIDynamicBody *)a with:(_UIDynamicBody *)b
{
	CGSize ha = [a halfExtent], hb = [b halfExtent];
	CGFloat dx = b->position.x - a->position.x, dy = b->position.y - a->position.y;
	CGFloat nx, ny, depth;
	if (a->ellipse && b->ellipse) {
		CGFloat distance = hypot(dx, dy);
		depth = (ha.width + ha.height + hb.width + hb.height) / 2 - distance;
		nx = distance > 0 ? dx / distance : 1;
		ny = distance > 0 ? dy / distance : 0;
	} else {
		CGFloat x = ha.width + hb.width - fabs(dx), y = ha.height + hb.height - fabs(dy);
		if (x < y) {
			depth = x;
			nx = dx >= 0 ? 1 : -1;
			ny = 0;
		} else {
			depth = y;
			nx = 0;
			ny = dy >= 0 ? 1 : -1;
		}
	}
	if (depth <= -0.5)
		return;
	CGFloat wa = a->anchored ? 0 : 1 / [a mass], wb = b->anchored ? 0 : 1 / [b mass];
	if (depth > 0 && wa + wb > 0) {
		a->position.x -= nx * depth * wa / (wa + wb);
		a->position.y -= ny * depth * wa / (wa + wb);
		b->position.x += nx * depth * wb / (wa + wb);
		b->position.y += ny * depth * wb / (wa + wb);
		CGFloat closing = (b->velocity.dx - a->velocity.dx) * nx + (b->velocity.dy - a->velocity.dy) * ny;
		if (closing < 0) {
			CGFloat restitution = -closing < 20 ? 0 : MAX(a->elasticity, b->elasticity);
			CGFloat impulse = -(1 + restitution) * closing / (wa + wb);
			a->velocity.dx -= impulse * wa * nx;
			a->velocity.dy -= impulse * wa * ny;
			b->velocity.dx += impulse * wb * nx;
			b->velocity.dy += impulse * wb * ny;
		}
	}
	[self _touch:a->item with:b->item boundary:NO
	          at:CGPointMake(a->position.x + nx * ha.width, a->position.y + ny * ha.height)];
}

- (void)_constrainInAnimator:(UIDynamicAnimator *)animator step:(CGFloat)dt
{
	[_touching removeAllObjects];
	UIView *reference = [animator referenceView];
	NSUInteger count = [_list count];
	for (NSUInteger i = 0; i < count; i++) {
		_UIDynamicBody *body = [animator _bodyForItem:_list[i]];
		if ((_collisionMode & UICollisionBehaviorModeItems) != 0)
			for (NSUInteger j = i + 1; j < count; j++)
				[self _collide:body with:[animator _bodyForItem:_list[j]]];
		if ((_collisionMode & UICollisionBehaviorModeBoundaries) == 0)
			continue;
		if (_usesReference && reference != nil) {
			CGRect rect = [reference bounds];
			rect.origin.x += _insets.left;
			rect.origin.y += _insets.top;
			rect.size.width -= _insets.left + _insets.right;
			rect.size.height -= _insets.top + _insets.bottom;
			[self _collideReference:rect body:body step:dt];
		}
		for (_UIBoundary *boundary in _boundaries) {
			const UISegment *segments = [boundary->segments bytes];
			for (NSUInteger s = 0; s < [boundary->segments length] / sizeof(UISegment); s++)
				[self _collideSegment:segments[s] body:body identifier:boundary->identifier step:dt];
		}
	}
	[self _endContacts];
}

@end
