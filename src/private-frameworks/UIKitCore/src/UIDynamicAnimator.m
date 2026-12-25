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
/* The animator steps the items' bodies on a display link: forces, integration
 * (semi-implicit Euler at 240 Hz), constraints, then the items are moved and
 * the behaviours' actions run.  It pauses when everything is at rest. */
#import "UIDynamicsPrivate.h"
#import <UIKit/UICollectionView.h>
#include <math.h>

static const CGFloat kStep = 1.0 / 240;
static const CGFloat kRestSpeed = 2;
static const NSTimeInterval kRestTime = 0.5;

@implementation _UIDynamicBody

- (CGFloat)mass
{
	return MAX(density * size.width * size.height / 10000, 0.0001);
}

- (CGFloat)inertia
{
	return MAX([self mass] * (size.width * size.width + size.height * size.height) / 12, 0.0001);
}

- (CGSize)halfExtent
{
	CGFloat w = size.width / 2, h = size.height / 2;
	if (ellipse)
		return CGSizeMake(w, h);
	CGFloat c = fabs(cos(angle)), s = fabs(sin(angle));
	return CGSizeMake(w * c + h * s, w * s + h * c);
}

@end

/* The display link retains its target; the animator must not be. */
@interface _UIDynamicTicker : NSObject
@property (nonatomic, weak) UIDynamicAnimator *animator;
@end

@interface UIDynamicAnimator ()
- (void)_tick:(CADisplayLink *)link;
- (void)_updateBodies:(NSArray<UIDynamicBehavior *> *)behaviors;
@end

@implementation _UIDynamicTicker
- (void)tick:(CADisplayLink *)link
{
	UIDynamicAnimator *animator = _animator;
	if (animator == nil)
		[link invalidate];
	else
		[animator _tick:link];
}
@end

@implementation UIDynamicAnimator {
	__weak UIView *_referenceView;
	__weak UICollectionViewLayout *_layout;
	NSMutableArray<UIDynamicBehavior *> *_behaviors;
	NSMapTable<id, _UIDynamicBody *> *_bodies;
	CADisplayLink *_link;
	CFTimeInterval _last;
	CFTimeInterval _remainder;
	NSTimeInterval _elapsed;
	NSTimeInterval _restFor;
	BOOL _running;
}

- (instancetype)init
{
	if ((self = [super init])) {
		_behaviors = [[NSMutableArray alloc] init];
		_bodies = [NSMapTable strongToStrongObjectsMapTable];
	}
	return self;
}

- (instancetype)initWithReferenceView:(UIView *)view
{
	if ((self = [self init]))
		_referenceView = view;
	return self;
}

/* The items of the behaviours are the layout's attributes; the layout is
 * invalidated after each step so that it hands them out again. */
- (instancetype)initWithCollectionViewLayout:(UICollectionViewLayout *)layout
{
	if ((self = [self init]))
		_layout = layout;
	return self;
}

- (UICollectionViewLayoutAttributes *)_layoutAttributesOfCategory:(UICollectionElementCategory)category
                                                             kind:(NSString *)kind
                                                        indexPath:(NSIndexPath *)indexPath
{
	for (UIDynamicBehavior *behavior in [self _allBehaviors]) {
		for (id item in [behavior _items]) {
			if (![item isKindOfClass:[UICollectionViewLayoutAttributes class]])
				continue;
			UICollectionViewLayoutAttributes *attributes = item;
			if ([attributes representedElementCategory] == category
			    && [[attributes indexPath] isEqual:indexPath]
			    && (kind == nil || [[attributes representedElementKind] isEqualToString:kind]))
				return attributes;
		}
	}
	return nil;
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForCellAtIndexPath:(NSIndexPath *)indexPath
{
	return [self _layoutAttributesOfCategory:UICollectionElementCategoryCell kind:nil indexPath:indexPath];
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForSupplementaryViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)indexPath
{
	return [self _layoutAttributesOfCategory:UICollectionElementCategorySupplementaryView kind:kind indexPath:indexPath];
}

- (UICollectionViewLayoutAttributes *)layoutAttributesForDecorationViewOfKind:(NSString *)kind atIndexPath:(NSIndexPath *)indexPath
{
	return [self _layoutAttributesOfCategory:UICollectionElementCategoryDecorationView kind:kind indexPath:indexPath];
}

- (void)dealloc
{
	[_link invalidate];
	for (UIDynamicBehavior *behavior in _behaviors)
		[behavior _setAnimator:nil];
}

- (UIView *)referenceView { return _referenceView; }
- (NSArray *)behaviors { return [_behaviors copy]; }
- (BOOL)isRunning { return _running; }
- (NSTimeInterval)elapsedTime { return _elapsed; }
- (NSTimeInterval)_time { return _elapsed; }

- (void)addBehavior:(UIDynamicBehavior *)behavior
{
	if (behavior == nil || [_behaviors containsObject:behavior])
		return;
	[_behaviors addObject:behavior];
	[behavior _setAnimator:self];
	[self _wake];
}

- (void)removeBehavior:(UIDynamicBehavior *)behavior
{
	if (![_behaviors containsObject:behavior])
		return;
	[behavior _setAnimator:nil];
	[_behaviors removeObject:behavior];
	/* Items no behaviour has are forgotten. */
	[self _updateBodies:[self _allBehaviors]];
	[self _wake];
}

- (void)removeAllBehaviors
{
	for (UIDynamicBehavior *behavior in [_behaviors copy])
		[self removeBehavior:behavior];
}

/* The behaviours and, recursively, their children. */
- (NSArray<UIDynamicBehavior *> *)_allBehaviors
{
	NSMutableArray<UIDynamicBehavior *> *all = [NSMutableArray arrayWithArray:_behaviors];
	for (NSUInteger i = 0; i < [all count]; i++)
		[all addObjectsFromArray:[all[i] childBehaviors]];
	return all;
}

- (_UIDynamicBody *)_bodyForItem:(id<UIDynamicItem>)item
{
	return [_bodies objectForKey:item];
}

static void readState(_UIDynamicBody *body)
{
	id<UIDynamicItem> item = body->item;
	CGAffineTransform t = [item transform];
	body->position = body->previous = [item center];
	body->angle = body->writtenAngle = atan2(t.b, t.a);
	body->size = [item bounds].size;
	body->ellipse = [item respondsToSelector:@selector(collisionBoundsType)]
	                && [item collisionBoundsType] == UIDynamicItemCollisionBoundsTypeEllipse;
}

- (void)updateItemUsingCurrentState:(id<UIDynamicItem>)item
{
	_UIDynamicBody *body = [_bodies objectForKey:item];
	if (body != nil)
		readState(body);
	[self _wake];
}

- (void)_updateBodies:(NSArray<UIDynamicBehavior *> *)behaviors
{
	NSHashTable *used = [NSHashTable hashTableWithOptions:NSPointerFunctionsStrongMemory
	                                                      | NSPointerFunctionsObjectPointerPersonality];
	for (UIDynamicBehavior *behavior in behaviors) {
		for (id<UIDynamicItem> item in [behavior _items]) {
			[used addObject:item];
			if ([_bodies objectForKey:item] == nil) {
				_UIDynamicBody *body = [[_UIDynamicBody alloc] init];
				body->item = item;
				readState(body);
				[_bodies setObject:body forKey:item];
			}
		}
	}
	NSMutableArray *gone = [NSMutableArray array];
	for (id item in _bodies)
		if (![used containsObject:item])
			[gone addObject:item];
	for (id item in gone)
		[_bodies removeObjectForKey:item];
	/* Defaults, then what the item behaviours say. */
	for (_UIDynamicBody *body in [_bodies objectEnumerator]) {
		body->density = 1;
		body->elasticity = body->friction = body->resistance = body->angularResistance = body->charge = 0;
		body->anchored = NO;
		body->allowsRotation = YES;
	}
	for (UIDynamicBehavior *behavior in behaviors)
		[behavior _configureBodiesOfAnimator:self];
	/* The app moves anchored items itself. */
	for (_UIDynamicBody *body in [_bodies objectEnumerator])
		if (body->anchored)
			readState(body);
}

- (void)_wake
{
	_restFor = 0;
	if (_running || [_behaviors count] == 0)
		return;
	_running = YES;
	if ([_delegate respondsToSelector:@selector(dynamicAnimatorWillResume:)])
		[_delegate dynamicAnimatorWillResume:self];
	_UIDynamicTicker *ticker = [[_UIDynamicTicker alloc] init];
	ticker.animator = self;
	_last = 0;
	_remainder = 0;
	_link = [CADisplayLink displayLinkWithTarget:ticker selector:@selector(tick:)];
	[_link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
}

- (void)_pause
{
	[_link invalidate];
	_link = nil;
	_running = NO;
	if ([_delegate respondsToSelector:@selector(dynamicAnimatorDidPause:)])
		[_delegate dynamicAnimatorDidPause:self];
}

- (void)_tick:(CADisplayLink *)link
{
	CFTimeInterval now = CACurrentMediaTime();
	CFTimeInterval passed = _last > 0 ? MIN(now - _last, 0.1) : 1.0 / 60;
	_last = now;
	_remainder += passed;

	NSArray<UIDynamicBehavior *> *behaviors = [self _allBehaviors];
	[self _updateBodies:behaviors];
	NSArray<_UIDynamicBody *> *bodies = [[_bodies objectEnumerator] allObjects];
	while (_remainder >= kStep) {
		_remainder -= kStep;
		_elapsed += kStep;
		for (_UIDynamicBody *body in bodies) {
			body->force = UIVectorMake(0, 0);
			body->torque = 0;
			body->previous = body->position;
		}
		for (UIDynamicBehavior *behavior in behaviors)
			[behavior _applyForcesInAnimator:self step:kStep];
		for (_UIDynamicBody *body in bodies) {
			if (body->anchored) {
				body->velocity = UIVectorMake(0, 0);
				body->angularVelocity = 0;
				continue;
			}
			CGFloat mass = [body mass];
			CGFloat damping = 1 / (1 + body->resistance * kStep);
			body->velocity.dx = (body->velocity.dx + body->force.dx / mass * kStep) * damping;
			body->velocity.dy = (body->velocity.dy + body->force.dy / mass * kStep) * damping;
			body->position.x += body->velocity.dx * kStep;
			body->position.y += body->velocity.dy * kStep;
			if (body->allowsRotation) {
				body->angularVelocity = (body->angularVelocity + body->torque / [body inertia] * kStep)
				                        / (1 + body->angularResistance * kStep);
				body->angle += body->angularVelocity * kStep;
			} else {
				body->angularVelocity = 0;
			}
		}
		for (UIDynamicBehavior *behavior in behaviors)
			[behavior _constrainInAnimator:self step:kStep];
	}

	CGFloat fastest = 0;
	for (_UIDynamicBody *body in bodies) {
		if (body->anchored)
			continue;
		[body->item setCenter:body->position];
		if (body->angle != body->writtenAngle) {
			body->writtenAngle = body->angle;
			[body->item setTransform:CGAffineTransformMakeRotation(body->angle)];
		}
		fastest = MAX(fastest, hypot(body->velocity.dx, body->velocity.dy));
		fastest = MAX(fastest, fabs(body->angularVelocity) * 100);
	}
	for (UIDynamicBehavior *behavior in behaviors)
		if ([behavior action] != nil)
			[behavior action]();
	[_layout invalidateLayout];

	_restFor = fastest < kRestSpeed ? _restFor + passed : 0;
	if (_restFor >= kRestTime)
		[self _pause];
}

- (NSArray<id<UIDynamicItem>> *)itemsInRect:(CGRect)rect
{
	NSMutableArray *items = [NSMutableArray array];
	[self _updateBodies:[self _allBehaviors]];
	for (_UIDynamicBody *body in [_bodies objectEnumerator]) {
		CGSize half = [body halfExtent];
		CGRect box = CGRectMake(body->position.x - half.width, body->position.y - half.height,
		                        half.width * 2, half.height * 2);
		if (CGRectIntersectsRect(box, rect))
			[items addObject:body->item];
	}
	return items;
}

@end
