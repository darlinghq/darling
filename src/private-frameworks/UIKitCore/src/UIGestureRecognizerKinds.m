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

/*
 * The concrete gesture recognizers.  Distances and intervals that UIKit does
 * not document (tap slop, the pause between taps, pan and swipe thresholds)
 * are Darling's own choices; the long press values are UIKit's defaults.
 */

#import "UIGestureRecognizerPrivate.h"
#import <QuartzCore/QuartzCore.h>

static const CGFloat kSlop = 10;                    /* points */
static const NSTimeInterval kMultiTapInterval = 0.35;
static const CGFloat kSwipeDistance = 50;
static const NSTimeInterval kSwipeDuration = 0.5;

static CGFloat distance(CGPoint a, CGPoint b)
{
	return hypot(a.x - b.x, a.y - b.y);
}

static BOOL buttonsMatch(UIEventButtonMask required, UIEventButtonMask mask)
{
	return (required & mask) != 0;
}

@implementation UITapGestureRecognizer {
	CGPoint _start;
	NSUInteger _taps;
}

@synthesize numberOfTapsRequired = _numberOfTapsRequired;
@synthesize numberOfTouchesRequired = _numberOfTouchesRequired;
@synthesize buttonMaskRequired = _buttonMaskRequired;

- (instancetype)initWithTarget:(id)target action:(SEL)action
{
	if ((self = [super initWithTarget:target action:action])) {
		_numberOfTapsRequired = 1;
		_numberOfTouchesRequired = 1;
		_buttonMaskRequired = UIEventButtonMaskPrimary;
	}
	return self;
}

- (BOOL)_acceptsButtonMask:(UIEventButtonMask)mask
{
	return buttonsMatch(_buttonMaskRequired, mask);
}

/* A tap needing more taps goes on when one needing fewer recognizes (without
 * a failure requirement, a double tap fires both). */
- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer *)preventing
{
	return ![preventing isKindOfClass:[UITapGestureRecognizer class]]
	       || [(UITapGestureRecognizer *)preventing numberOfTapsRequired] >= _numberOfTapsRequired;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	CGPoint location = [self _windowLocation];
	if (_taps > 0 && distance(location, _start) > kSlop * 2) {
		[self setState:UIGestureRecognizerStateFailed];
		return;
	}
	_start = location;
	[self _cancelTimer];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if (distance([self _windowLocation], _start) > kSlop)
		[self setState:UIGestureRecognizerStateFailed];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if ([self numberOfTouches] != _numberOfTouchesRequired) {
		[self setState:UIGestureRecognizerStateFailed];
		return;
	}
	if (++_taps >= _numberOfTapsRequired) {
		[self setState:UIGestureRecognizerStateEnded];
		return;
	}
	__weak UITapGestureRecognizer *weakSelf = self;
	[self _startTimer:kMultiTapInterval handler:^{
		[weakSelf setState:UIGestureRecognizerStateFailed];
	}];
}

- (void)reset
{
	_taps = 0;
}

@end

@implementation UILongPressGestureRecognizer {
	CGPoint _start;
}

@synthesize numberOfTapsRequired = _numberOfTapsRequired;
@synthesize numberOfTouchesRequired = _numberOfTouchesRequired;
@synthesize minimumPressDuration = _minimumPressDuration;
@synthesize allowableMovement = _allowableMovement;
@synthesize buttonMaskRequired = _buttonMaskRequired;

- (instancetype)initWithTarget:(id)target action:(SEL)action
{
	if ((self = [super initWithTarget:target action:action])) {
		_numberOfTouchesRequired = 1;
		_minimumPressDuration = 0.5;
		_allowableMovement = 10;
		_buttonMaskRequired = UIEventButtonMaskPrimary;
	}
	return self;
}

- (BOOL)_acceptsButtonMask:(UIEventButtonMask)mask
{
	return buttonsMatch(_buttonMaskRequired, mask);
}

/* numberOfTapsRequired (taps before the press) is stored but not required. */
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	_start = [self _windowLocation];
	if ([self numberOfTouches] != _numberOfTouchesRequired)
		return;
	__weak UILongPressGestureRecognizer *weakSelf = self;
	[self _startTimer:_minimumPressDuration handler:^{
		UILongPressGestureRecognizer *me = weakSelf;
		if ([me state] == UIGestureRecognizerStatePossible)
			[me setState:UIGestureRecognizerStateBegan];
	}];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if ([self state] == UIGestureRecognizerStatePossible) {
		if (distance([self _windowLocation], _start) > _allowableMovement)
			[self setState:UIGestureRecognizerStateFailed];
	} else {
		[self setState:UIGestureRecognizerStateChanged];
	}
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self setState:[self state] == UIGestureRecognizerStatePossible ? UIGestureRecognizerStateFailed
	                                                              : UIGestureRecognizerStateEnded];
}

@end

@implementation UIPanGestureRecognizer {
	CGPoint _origin;                /* translation is measured from here */
	CGPoint _last, _velocity;
	NSTimeInterval _lastTime;
}

@synthesize minimumNumberOfTouches = _minimumNumberOfTouches;
@synthesize maximumNumberOfTouches = _maximumNumberOfTouches;
@synthesize allowedScrollTypesMask = _allowedScrollTypesMask;

- (instancetype)initWithTarget:(id)target action:(SEL)action
{
	if ((self = [super initWithTarget:target action:action])) {
		_minimumNumberOfTouches = 1;
		_maximumNumberOfTouches = UINT_MAX;
	}
	return self;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	_origin = _last = [self _windowLocation];
	_velocity = CGPointZero;
	_lastTime = [event timestamp];
}

- (void)_sample:(UIEvent *)event
{
	CGPoint now = [self _windowLocation];
	NSTimeInterval dt = [event timestamp] - _lastTime;
	if (dt > 0)
		_velocity = CGPointMake((now.x - _last.x) / dt, (now.y - _last.y) / dt);
	_last = now;
	_lastTime = [event timestamp];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self _sample:event];
	if ([self state] != UIGestureRecognizerStatePossible) {
		[self setState:UIGestureRecognizerStateChanged];
		return;
	}
	NSUInteger count = [self numberOfTouches];
	if (count >= _minimumNumberOfTouches && count <= _maximumNumberOfTouches
	    && distance(_last, _origin) >= kSlop)
		[self setState:UIGestureRecognizerStateBegan];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	/* The release itself is not a movement; a long rest stops the pan. */
	if ([event timestamp] - _lastTime > 0.1)
		_velocity = CGPointZero;
	[self setState:[self state] == UIGestureRecognizerStatePossible ? UIGestureRecognizerStateFailed
	                                                              : UIGestureRecognizerStateEnded];
}

- (CGPoint)translationInView:(UIView *)view
{
	CGPoint a = _origin, b = _last;
	UIWindow *window = [self _window];
	if (view != nil) {
		a = [view convertPoint:a fromView:window];
		b = [view convertPoint:b fromView:window];
	}
	return CGPointMake(b.x - a.x, b.y - a.y);
}

- (void)setTranslation:(CGPoint)translation inView:(UIView *)view
{
	UIWindow *window = [self _window];
	CGPoint local = view != nil ? [view convertPoint:_last fromView:window] : _last;
	local = CGPointMake(local.x - translation.x, local.y - translation.y);
	_origin = view != nil ? [view convertPoint:local toView:window] : local;
}

- (CGPoint)velocityInView:(UIView *)view
{
	if (view == nil)
		return _velocity;
	CGPoint a = [view convertPoint:CGPointZero fromView:[self _window]];
	CGPoint b = [view convertPoint:_velocity fromView:[self _window]];
	return CGPointMake(b.x - a.x, b.y - a.y);
}

- (void)reset
{
	_origin = _last = _velocity = CGPointZero;
}

@end

@implementation UISwipeGestureRecognizer {
	CGPoint _start;
	NSTimeInterval _startTime;
}

@synthesize numberOfTouchesRequired = _numberOfTouchesRequired;
@synthesize direction = _direction;

- (instancetype)initWithTarget:(id)target action:(SEL)action
{
	if ((self = [super initWithTarget:target action:action])) {
		_numberOfTouchesRequired = 1;
		_direction = UISwipeGestureRecognizerDirectionRight;
	}
	return self;
}

- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	_start = [self _windowLocation];
	_startTime = [event timestamp];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	CGPoint now = [self _windowLocation];
	CGFloat dx = now.x - _start.x, dy = now.y - _start.y;
	if ([event timestamp] - _startTime > kSwipeDuration || [self numberOfTouches] != _numberOfTouchesRequired) {
		[self setState:UIGestureRecognizerStateFailed];
		return;
	}
	if (hypot(dx, dy) < kSwipeDistance)
		return;
	UISwipeGestureRecognizerDirection moved = fabs(dx) >= fabs(dy)
		? (dx > 0 ? UISwipeGestureRecognizerDirectionRight : UISwipeGestureRecognizerDirectionLeft)
		: (dy > 0 ? UISwipeGestureRecognizerDirectionDown : UISwipeGestureRecognizerDirectionUp);
	[self setState:(_direction & moved) ? UIGestureRecognizerStateEnded : UIGestureRecognizerStateFailed];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if ([self state] == UIGestureRecognizerStatePossible)
		[self setState:UIGestureRecognizerStateFailed];
}

@end

/* Pinch and rotation: with one mouse pointer they come from the trackpad's
 * magnify and rotate events, not from touches. */
@implementation UIPinchGestureRecognizer {
	CGFloat _scale, _velocity;
	NSTimeInterval _last;
}

- (instancetype)initWithTarget:(id)target action:(SEL)action
{
	if ((self = [super initWithTarget:target action:action]))
		_scale = 1;
	return self;
}

- (CGFloat)scale { return _scale; }
- (void)setScale:(CGFloat)scale { _scale = scale; }
- (CGFloat)velocity { return _velocity; }

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self setState:UIGestureRecognizerStateFailed];
}

- (void)_transformBy:(CGFloat)delta
{
	NSTimeInterval now = CACurrentMediaTime();
	CGFloat before = _scale;
	_scale *= 1 + delta;
	_velocity = now > _last ? (_scale - before) / (now - _last) : 0;
	_last = now;
}

- (void)reset
{
	_scale = 1;
	_velocity = 0;
}

@end

@implementation UIRotationGestureRecognizer {
	CGFloat _rotation, _velocity;
	NSTimeInterval _last;
}

- (CGFloat)rotation { return _rotation; }
- (void)setRotation:(CGFloat)rotation { _rotation = rotation; }
- (CGFloat)velocity { return _velocity; }

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	[self setState:UIGestureRecognizerStateFailed];
}

/* AppKit's degrees are counterclockwise; UIKit's radians are clockwise. */
- (void)_transformBy:(CGFloat)degrees
{
	NSTimeInterval now = CACurrentMediaTime();
	CGFloat delta = -degrees * M_PI / 180;
	_rotation += delta;
	_velocity = now > _last ? delta / (now - _last) : 0;
	_last = now;
}

- (void)reset
{
	_rotation = 0;
	_velocity = 0;
}

@end

void _UIKitNativeTransform(UIView *hit, BOOL rotation, CGFloat delta, CGPoint location, UITouchPhase phase)
{
	Class kind = rotation ? [UIRotationGestureRecognizer class] : [UIPinchGestureRecognizer class];
	for (UIView *view = hit; view != nil; view = [view superview]) {
		for (UIGestureRecognizer *each in [view gestureRecognizers]) {
			if (![each isKindOfClass:kind] || ![each isEnabled])
				continue;
			[each _setWindowLocation:location window:[hit window]];
			if (phase == UITouchPhaseBegan || [each state] == UIGestureRecognizerStatePossible) {
				[(UIPinchGestureRecognizer *)each _transformBy:delta];
				[each setState:UIGestureRecognizerStateBegan];
			} else if (phase == UITouchPhaseMoved) {
				[(UIPinchGestureRecognizer *)each _transformBy:delta];
				[each setState:UIGestureRecognizerStateChanged];
			}
			if (phase == UITouchPhaseEnded || phase == UITouchPhaseCancelled) {
				[each setState:phase == UITouchPhaseEnded ? UIGestureRecognizerStateEnded
				                                          : UIGestureRecognizerStateCancelled];
				[each setState:UIGestureRecognizerStatePossible];
				[each _finishSequence];
			}
		}
	}
}

#pragma mark - Hover

@implementation UIHoverGestureRecognizer

- (CGFloat)zOffset { return 0; }

/* Hover recognizers take no part in touch sequences. */
- (BOOL)_acceptsButtonMask:(UIEventButtonMask)mask { return NO; }

@end

/* Hover recognizers follow the pointer outside the touch gesture environment:
 * each begins when the pointer enters its view and ends when it leaves. */
void _UIKitHoverMoved(UIWindow *window, UIView *hit, CGPoint location, NSTimeInterval timestamp)
{
	static NSMutableArray<UIGestureRecognizer *> *hovering;
	if (hovering == nil)
		hovering = [[NSMutableArray alloc] init];
	NSMutableArray *under = [NSMutableArray array];
	for (UIView *view = hit; view != nil; view = [view superview])
		for (UIGestureRecognizer *each in [view gestureRecognizers])
			if ([each isKindOfClass:[UIHoverGestureRecognizer class]] && [each isEnabled])
				[under addObject:each];
	for (UIGestureRecognizer *each in [hovering copy]) {
		if ([under containsObject:each])
			continue;
		[hovering removeObjectIdenticalTo:each];
		[each _setWindowLocation:location window:window ?: [each _window]];
		[each setState:UIGestureRecognizerStateEnded];
		[each _finishSequence];
	}
	for (UIGestureRecognizer *each in under) {
		[each _setWindowLocation:location window:window];
		if ([hovering containsObject:each]) {
			[each setState:UIGestureRecognizerStateChanged];
			continue;
		}
		[each setState:UIGestureRecognizerStateBegan];
		if ([each state] == UIGestureRecognizerStateBegan)
			[hovering addObject:each];
		else
			[each _finishSequence];
	}
}
