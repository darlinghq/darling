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
#import "UIKitPrivate.h"
#include <math.h>

@implementation UICubicTimingParameters {
	UIViewAnimationCurve _curve;
	CGPoint _point1;
	CGPoint _point2;
	BOOL _custom;
}

- (instancetype)init
{
	return [self initWithAnimationCurve:UIViewAnimationCurveEaseInOut];
}

/* The control points are those of the Core Animation curve of the same name. */
- (instancetype)initWithAnimationCurve:(UIViewAnimationCurve)curve
{
	if ((self = [super init])) {
		static const CGPoint points[4][2] = {
			{{0.42, 0}, {0.58, 1}},
			{{0.42, 0}, {1, 1}},
			{{0, 0}, {0.58, 1}},
			{{0, 0}, {1, 1}},
		};
		NSInteger index = curve >= 0 && curve <= UIViewAnimationCurveLinear ? curve : 0;
		_curve = curve;
		_point1 = points[index][0];
		_point2 = points[index][1];
	}
	return self;
}

- (instancetype)initWithControlPoint1:(CGPoint)point1 controlPoint2:(CGPoint)point2
{
	if ((self = [super init])) {
		_point1 = point1;
		_point2 = point2;
		_custom = YES;
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self init];
}

- (void)encodeWithCoder:(NSCoder *)coder {}
- (id)copyWithZone:(NSZone *)zone { return self; }
- (UIViewAnimationCurve)animationCurve { return _curve; }
- (CGPoint)controlPoint1 { return _point1; }
- (CGPoint)controlPoint2 { return _point2; }
- (UITimingCurveType)timingCurveType { return _custom ? UITimingCurveTypeCubic : UITimingCurveTypeBuiltin; }
- (UICubicTimingParameters *)cubicTimingParameters { return self; }
- (UISpringTimingParameters *)springTimingParameters { return nil; }

- (CAMediaTimingFunction *)_timingFunction
{
	return [CAMediaTimingFunction functionWithControlPoints:(float)_point1.x :(float)_point1.y
	                                                       :(float)_point2.x :(float)_point2.y];
}

@end

@implementation UISpringTimingParameters {
	CGFloat _ratio;
	CGFloat _mass;
	CGFloat _stiffness;
	CGFloat _damping;
	CGVector _velocity;
	BOOL _physical;
}

- (instancetype)init
{
	return [self initWithDampingRatio:1];
}

- (instancetype)initWithDampingRatio:(CGFloat)ratio
{
	return [self initWithDampingRatio:ratio initialVelocity:(CGVector){0, 0}];
}

- (instancetype)initWithDampingRatio:(CGFloat)ratio initialVelocity:(CGVector)velocity
{
	if ((self = [super init])) {
		_ratio = ratio;
		_velocity = velocity;
	}
	return self;
}

- (instancetype)initWithMass:(CGFloat)mass stiffness:(CGFloat)stiffness damping:(CGFloat)damping
             initialVelocity:(CGVector)velocity
{
	if ((self = [super init])) {
		_mass = mass;
		_stiffness = stiffness;
		_damping = damping;
		_velocity = velocity;
		_physical = YES;
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self init];
}

- (void)encodeWithCoder:(NSCoder *)coder {}
- (id)copyWithZone:(NSZone *)zone { return self; }
- (CGVector)initialVelocity { return _velocity; }
- (UITimingCurveType)timingCurveType { return UITimingCurveTypeSpring; }
- (UICubicTimingParameters *)cubicTimingParameters { return nil; }
- (UISpringTimingParameters *)springTimingParameters { return self; }

/* A damping ratio and a duration do not determine a spring: this picks the one
 * of unit mass whose envelope has decayed to a thousandth at the duration's
 * end.  UIKit documents no formula. */
- (void)_configureSpring:(CASpringAnimation *)spring duration:(NSTimeInterval)duration
{
	CGFloat mass = _mass, stiffness = _stiffness, damping = _damping;
	if (!_physical) {
		CGFloat ratio = MIN(MAX(_ratio, 0.05), 1);
		CGFloat frequency = log(1000) / (ratio * MAX(duration, 0.001));
		mass = 1;
		stiffness = frequency * frequency;
		damping = 2 * ratio * frequency;
	}
	[spring setMass:mass];
	[spring setStiffness:stiffness];
	[spring setDamping:damping];
	[spring setInitialVelocity:_velocity.dx];
}

@end

@implementation UIViewPropertyAnimator {
	NSTimeInterval _duration;
	NSTimeInterval _delay;
	id<UITimingCurveProvider> _parameters;
	NSMutableArray *_animations;
	NSMutableArray *_delayFactors;
	NSMutableArray *_completions;
	UIViewAnimatingState _state;
	BOOL _running;
	BOOL _reversed;
	CGFloat _fraction;
	NSUInteger _generation;
	BOOL _userInteractionDisabled;
	BOOL _manualHitTesting;
	BOOL _notInterruptible;
	BOOL _scrubsCurved;
	BOOL _pausesOnCompletion;
}

- (instancetype)init
{
	return [self initWithDuration:0 timingParameters:[[UICubicTimingParameters alloc] init]];
}

- (instancetype)initWithDuration:(NSTimeInterval)duration timingParameters:(id<UITimingCurveProvider>)parameters
{
	if ((self = [super init])) {
		_duration = duration;
		_parameters = parameters;
		_animations = [[NSMutableArray alloc] init];
		_delayFactors = [[NSMutableArray alloc] init];
		_completions = [[NSMutableArray alloc] init];
	}
	return self;
}

- (instancetype)initWithDuration:(NSTimeInterval)duration curve:(UIViewAnimationCurve)curve
                      animations:(void (^)(void))animations
{
	if ((self = [self initWithDuration:duration
	                  timingParameters:[[UICubicTimingParameters alloc] initWithAnimationCurve:curve]]) && animations != nil)
		[self addAnimations:animations];
	return self;
}

- (instancetype)initWithDuration:(NSTimeInterval)duration controlPoint1:(CGPoint)point1
                   controlPoint2:(CGPoint)point2 animations:(void (^)(void))animations
{
	if ((self = [self initWithDuration:duration
	                  timingParameters:[[UICubicTimingParameters alloc] initWithControlPoint1:point1
	                                                                            controlPoint2:point2]])
	    && animations != nil)
		[self addAnimations:animations];
	return self;
}

- (instancetype)initWithDuration:(NSTimeInterval)duration dampingRatio:(CGFloat)ratio
                      animations:(void (^)(void))animations
{
	if ((self = [self initWithDuration:duration
	                  timingParameters:[[UISpringTimingParameters alloc] initWithDampingRatio:ratio]])
	    && animations != nil)
		[self addAnimations:animations];
	return self;
}

+ (instancetype)runningPropertyAnimatorWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay
                                            options:(UIViewAnimationOptions)options
                                         animations:(void (^)(void))animations
                                         completion:(void (^)(UIViewAnimatingPosition))completion
{
	UIViewPropertyAnimator *animator =
		[[self alloc] initWithDuration:duration
		                         curve:(UIViewAnimationCurve)((options >> 16) & 3)
		                    animations:animations];
	if (completion != nil)
		[animator addCompletion:completion];
	[animator startAnimationAfterDelay:delay];
	return animator;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIViewPropertyAnimator *copy = [[[self class] alloc] initWithDuration:_duration timingParameters:_parameters];
	[copy->_animations addObjectsFromArray:_animations];
	[copy->_delayFactors addObjectsFromArray:_delayFactors];
	return copy;
}

- (id<UITimingCurveProvider>)timingParameters { return _parameters; }
- (NSTimeInterval)duration { return _duration; }
- (NSTimeInterval)delay { return _delay; }
- (UIViewAnimatingState)state { return _state; }
- (BOOL)isRunning { return _running; }
- (BOOL)isReversed { return _reversed; }
- (void)setReversed:(BOOL)reversed { _reversed = reversed; }
- (CGFloat)fractionComplete { return _fraction; }
- (void)setFractionComplete:(CGFloat)fraction { _fraction = MIN(MAX(fraction, 0), 1); }
- (BOOL)isUserInteractionEnabled { return !_userInteractionDisabled; }
- (void)setUserInteractionEnabled:(BOOL)enabled { _userInteractionDisabled = !enabled; }
- (BOOL)isManualHitTestingEnabled { return _manualHitTesting; }
- (void)setManualHitTestingEnabled:(BOOL)enabled { _manualHitTesting = enabled; }
- (BOOL)isInterruptible { return !_notInterruptible; }
- (void)setInterruptible:(BOOL)interruptible { _notInterruptible = !interruptible; }
- (BOOL)scrubsLinearly { return !_scrubsCurved; }
- (void)setScrubsLinearly:(BOOL)linearly { _scrubsCurved = !linearly; }
- (BOOL)pausesOnCompletion { return _pausesOnCompletion; }
- (void)setPausesOnCompletion:(BOOL)pauses { _pausesOnCompletion = pauses; }

- (void)addAnimations:(void (^)(void))animation delayFactor:(CGFloat)delayFactor
{
	[_animations addObject:[animation copy]];
	[_delayFactors addObject:@(MIN(MAX(delayFactor, 0), 1))];
}

- (void)addAnimations:(void (^)(void))animation
{
	[self addAnimations:animation delayFactor:0];
}

- (void)addCompletion:(void (^)(UIViewAnimatingPosition))completion
{
	[_completions addObject:[completion copy]];
}

- (void)_completeAt:(UIViewAnimatingPosition)position
{
	_state = UIViewAnimatingStateInactive;
	_running = NO;
	_fraction = position == UIViewAnimatingPositionStart ? 0 : 1;
	NSArray *completions = [_completions copy];
	[_completions removeAllObjects];
	[_animations removeAllObjects];
	[_delayFactors removeAllObjects];
	for (void (^completion)(UIViewAnimatingPosition) in completions)
		completion(position);
}

/* One view animation runs all the blocks, so that there is one completion.  A
 * block with a delay factor runs as its own, nested animation that ends at the
 * same time. */
- (void)_runWithDelay:(NSTimeInterval)delay duration:(NSTimeInterval)duration
{
	CAMediaTimingFunction *timing = [[_parameters cubicTimingParameters] _timingFunction];
	UISpringTimingParameters *spring = [_parameters springTimingParameters];
	NSArray *animations = [_animations copy];
	NSArray *factors = [_delayFactors copy];
	NSUInteger generation = ++_generation;
	_state = UIViewAnimatingStateActive;
	_running = YES;
	_UIViewRunAnimations(duration, delay, timing, spring, ^{
		for (NSUInteger i = 0; i < [animations count]; i++) {
			CGFloat factor = [factors[i] doubleValue];
			if (factor > 0)
				_UIViewRunAnimations(duration * (1 - factor), delay + duration * factor, timing, spring,
				                     animations[i], nil);
			else
				((void (^)(void))animations[i])();
		}
	}, ^(BOOL finished) {
		if (self->_generation != generation)
			return;
		if (self->_pausesOnCompletion) {
			self->_running = NO;
			self->_fraction = 1;
		} else {
			[self _completeAt:UIViewAnimatingPositionEnd];
		}
	});
}

- (void)startAnimation
{
	[self startAnimationAfterDelay:0];
}

- (void)startAnimationAfterDelay:(NSTimeInterval)delay
{
	if (_state == UIViewAnimatingStateStopped || _running)
		return;
	_delay = delay;
	[self _runWithDelay:delay duration:_duration];
}

- (void)pauseAnimation
{
	if (_state == UIViewAnimatingStateStopped)
		return;
	if (_state == UIViewAnimatingStateInactive)
		[self _runWithDelay:0 duration:0];
	_generation++;
	_state = UIViewAnimatingStateActive;
	_running = NO;
}

- (void)stopAnimation:(BOOL)withoutFinishing
{
	if (_state != UIViewAnimatingStateActive)
		return;
	_generation++;
	_running = NO;
	if (withoutFinishing) {
		_state = UIViewAnimatingStateInactive;
		[_completions removeAllObjects];
		[_animations removeAllObjects];
		[_delayFactors removeAllObjects];
	} else {
		_state = UIViewAnimatingStateStopped;
	}
}

- (void)finishAnimationAtPosition:(UIViewAnimatingPosition)position
{
	if (_state == UIViewAnimatingStateStopped)
		[self _completeAt:position];
}

- (void)continueAnimationWithTimingParameters:(id<UITimingCurveProvider>)parameters durationFactor:(CGFloat)factor
{
	if (_state != UIViewAnimatingStateActive || _running)
		return;
	if (parameters != nil)
		_parameters = parameters;
	[self _runWithDelay:0 duration:_duration * (factor > 0 ? factor : 1 - _fraction)];
}

@end
