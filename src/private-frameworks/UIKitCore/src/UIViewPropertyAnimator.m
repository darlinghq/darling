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

/* The spring of a duration and a bounce, as Apple presented it for iOS 17
 * (WWDC 2023, "Animate with springs"): unit mass, a natural period of the
 * duration and a damping fraction of 1 - bounce. */
- (instancetype)initWithDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce
                 initialVelocity:(CGVector)velocity
{
	CGFloat frequency = 2 * M_PI / MAX(duration, 0.001);
	CGFloat fraction = bounce >= 0 ? 1 - MIN(bounce, 1) : 1 / (1 + MAX(bounce, -0.99));
	return [self initWithMass:1 stiffness:frequency * frequency damping:2 * fraction * frequency
	          initialVelocity:velocity];
}

- (instancetype)initWithDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce
{
	return [self initWithDuration:duration bounce:bounce initialVelocity:(CGVector){0, 0}];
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

/* Darling's animator owns the animations it shows: the animation blocks are run
 * once with their changes recorded, and the Core Animation animations are built
 * from the recorded values.  Pausing and scrubbing add them at speed 0 with the
 * time offset of the fraction; a timer completes a running one. */
@implementation UIViewPropertyAnimator {
	NSTimeInterval _duration;
	/* The time the whole fraction takes; continuing can change it. */
	NSTimeInterval _length;
	NSTimeInterval _delay;
	id<UITimingCurveProvider> _parameters;
	NSMutableArray *_animations;
	NSMutableArray *_delayFactors;
	NSMutableArray *_completions;
	NSMutableArray<_UIAnimationTrack *> *_tracks;
	NSUInteger _recorded;
	UIViewAnimatingState _state;
	BOOL _running;
	BOOL _reversed;
	CGFloat _fraction;
	CFTimeInterval _started;
	NSTimeInterval _wait;
	NSUInteger _generation;
	BOOL _userInteractionDisabled;
	BOOL _manualHitTesting;
	BOOL _notInterruptible;
	BOOL _scrubsCurved;
	BOOL _pausesOnCompletion;
	BOOL _flushUpdates;
}

- (instancetype)init
{
	return [self initWithDuration:0 timingParameters:[[UICubicTimingParameters alloc] init]];
}

- (instancetype)initWithDuration:(NSTimeInterval)duration timingParameters:(id<UITimingCurveProvider>)parameters
{
	if ((self = [super init])) {
		_duration = duration;
		_length = duration;
		_parameters = parameters;
		_animations = [[NSMutableArray alloc] init];
		_delayFactors = [[NSMutableArray alloc] init];
		_completions = [[NSMutableArray alloc] init];
		_tracks = [[NSMutableArray alloc] init];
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
- (BOOL)isUserInteractionEnabled { return !_userInteractionDisabled; }
- (void)setUserInteractionEnabled:(BOOL)enabled { _userInteractionDisabled = !enabled; }
- (BOOL)isManualHitTestingEnabled { return _manualHitTesting; }
- (void)setManualHitTestingEnabled:(BOOL)enabled { _manualHitTesting = enabled; }
- (BOOL)isInterruptible { return !_notInterruptible; }
- (void)setInterruptible:(BOOL)interruptible { _notInterruptible = !interruptible; }
- (BOOL)scrubsLinearly { return !_scrubsCurved; }
- (void)setScrubsLinearly:(BOOL)linearly { _scrubsCurved = !linearly; }
- (BOOL)flushUpdates { return _flushUpdates; }
- (void)setFlushUpdates:(BOOL)flush { _flushUpdates = flush; }
- (BOOL)pausesOnCompletion { return _pausesOnCompletion; }
- (void)setPausesOnCompletion:(BOOL)pauses { _pausesOnCompletion = pauses; }

- (CGFloat)fractionComplete
{
	if (!_running || _length <= 0)
		return _fraction;
	CFTimeInterval elapsed = MAX(CACurrentMediaTime() - _started - _wait, 0) / _length;
	return MIN(MAX(_fraction + (_reversed ? -elapsed : elapsed), 0), 1);
}

- (void)setFractionComplete:(CGFloat)fraction
{
	if (_state == UIViewAnimatingStateStopped)
		return;
	if (_state == UIViewAnimatingStateInactive)
		[self pauseAnimation];
	_fraction = MIN(MAX(fraction, 0), 1);
	if (_running)
		[self _schedule];
	[self _attach];
}

- (void)setReversed:(BOOL)reversed
{
	if (reversed == _reversed)
		return;
	_fraction = [self fractionComplete];
	_reversed = reversed;
	if (_running) {
		_wait = 0;
		[self _schedule];
		[self _attach];
	}
}

- (void)addAnimations:(void (^)(void))animation delayFactor:(CGFloat)delayFactor
{
	if (_state == UIViewAnimatingStateStopped)
		return;
	[_animations addObject:[animation copy]];
	[_delayFactors addObject:@(MIN(MAX(delayFactor, 0), 1))];
	if (_state == UIViewAnimatingStateActive) {
		[self _record];
		[self _attach];
	}
}

- (void)addAnimations:(void (^)(void))animation
{
	[self addAnimations:animation delayFactor:0];
}

- (void)addCompletion:(void (^)(UIViewAnimatingPosition))completion
{
	[_completions addObject:[completion copy]];
}

/* Runs the blocks not yet run; a property changed again keeps its first value. */
- (void)_record
{
	for (; _recorded < [_animations count]; _recorded++) {
		CGFloat factor = [_delayFactors[_recorded] doubleValue];
		NSMutableArray<_UIAnimationTrack *> *tracks = [NSMutableArray array];
		void (^animations)(void) = _animations[_recorded];
		if (_flushUpdates) {
			/* Layout pending from before is applied without animation, and
			 * what the block invalidates is laid out as part of it. */
			NSArray<UIWindow *> *windows = [[UIApplication sharedApplication] windows];
			[windows makeObjectsPerformSelector:@selector(layoutIfNeeded)];
			void (^block)(void) = animations;
			animations = ^{
				block();
				[windows makeObjectsPerformSelector:@selector(layoutIfNeeded)];
			};
		}
		_UIViewRecordAnimations(tracks, animations);
		for (_UIAnimationTrack *track in tracks) {
			_UIAnimationTrack *existing = nil;
			for (_UIAnimationTrack *old in _tracks)
				if (old.layer == track.layer && [old.key isEqualToString:track.key])
					existing = old;
			if (existing != nil) {
				existing.toValue = track.toValue;
			} else {
				track.delayFactor = factor;
				[_tracks addObject:track];
			}
		}
	}
}

/* Shows the animations at the current fraction, running or paused. */
- (void)_attach
{
	for (_UIAnimationTrack *track in _tracks) {
		if (track.toValue == nil && track.fromValue == nil)
			continue;
		CGFloat factor = _length > 0 ? track.delayFactor : 0;
		NSTimeInterval length = _length * (1 - factor);
		if (length <= 0)
			length = 0.0001;

		CABasicAnimation *animation;
		UISpringTimingParameters *spring = [_parameters springTimingParameters];
		if (spring != nil) {
			CASpringAnimation *springAnimation = [CASpringAnimation animationWithKeyPath:track.key];
			[spring _configureSpring:springAnimation duration:length];
			animation = springAnimation;
		} else {
			animation = [CABasicAnimation animationWithKeyPath:track.key];
			CAMediaTimingFunction *timing = [[_parameters cubicTimingParameters] _timingFunction];
			if (!_running && !_scrubsCurved)
				timing = [CAMediaTimingFunction functionWithName:kCAMediaTimingFunctionLinear];
			else if (_reversed) {
				float c1[2], c2[2];
				[timing getControlPointAtIndex:1 values:c1];
				[timing getControlPointAtIndex:2 values:c2];
				timing = [CAMediaTimingFunction functionWithControlPoints:1 - c2[0] :1 - c2[1]
				                                                         :1 - c1[0] :1 - c1[1]];
			}
			[animation setTimingFunction:timing];
		}
		/* A reversed animation goes from the end value back; its time runs
		 * from the end of the forward one. */
		[animation setFromValue:_reversed ? track.toValue : track.fromValue];
		[animation setToValue:_reversed ? track.fromValue : track.toValue];
		[animation setDuration:length];
		CGFloat offset = _reversed ? (1 - _fraction) * _length : (_fraction - factor) * _length;
		if (!_running)
			offset = MIN(MAX(offset, 0), length);
		[animation setTimeOffset:offset];
		[animation setSpeed:_running ? 1 : 0];
		if (_running && _wait > 0)
			[animation setBeginTime:CACurrentMediaTime() + _wait];
		[animation setFillMode:kCAFillModeBoth];
		[animation setRemovedOnCompletion:NO];
		[track.layer removeAnimationForKey:track.key];
		[track.layer addAnimation:animation forKey:track.key];
	}
}

- (void)_schedule
{
	NSUInteger generation = ++_generation;
	_started = CACurrentMediaTime();
	NSTimeInterval remaining = _wait + _length * (_reversed ? _fraction : 1 - _fraction);
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(remaining, 0) * NSEC_PER_SEC)),
	               dispatch_get_main_queue(), ^{
		if (self->_generation != generation || !self->_running)
			return;
		UIViewAnimatingPosition position = self->_reversed ? UIViewAnimatingPositionStart
		                                                   : UIViewAnimatingPositionEnd;
		if (self->_pausesOnCompletion) {
			self->_running = NO;
			self->_fraction = self->_reversed ? 0 : 1;
			[self _attach];
		} else {
			[self _completeAt:position];
		}
	});
}

static void setModelValue(_UIAnimationTrack *track, id value)
{
	if ([track.key isEqualToString:@"backgroundColor"]) {
		if ([track.view layer] == track.layer)
			[track.view setBackgroundColor:value != nil ? [UIColor colorWithCGColor:(__bridge CGColorRef)value] : nil];
		else
			[track.layer setBackgroundColor:(__bridge CGColorRef)value];
	} else if ([track.key isEqualToString:@"borderColor"]) {
		[track.layer setBorderColor:(__bridge CGColorRef)value];
	} else if (value != nil) {
		[track.layer setValue:value forKey:track.key];
	}
}

/* Leaves the views at the position and takes the animations off. */
- (void)_applyPosition:(UIViewAnimatingPosition)position
{
	NSMutableArray *values = [NSMutableArray array];
	for (_UIAnimationTrack *track in _tracks) {
		id value = position == UIViewAnimatingPositionStart ? track.fromValue
		           : position == UIViewAnimatingPositionEnd ? track.toValue
		           : [[track.layer presentationLayer] valueForKey:track.key];
		[values addObject:value ?: [NSNull null]];
	}
	[UIView performWithoutAnimation:^{
		for (NSUInteger i = 0; i < [self->_tracks count]; i++) {
			_UIAnimationTrack *track = self->_tracks[i];
			[track.layer removeAnimationForKey:track.key];
			setModelValue(track, values[i] == [NSNull null] ? nil : values[i]);
		}
	}];
}

- (void)_reset
{
	[_animations removeAllObjects];
	[_delayFactors removeAllObjects];
	[_tracks removeAllObjects];
	_recorded = 0;
	_length = _duration;
	_reversed = NO;
	_wait = 0;
}

- (void)_completeAt:(UIViewAnimatingPosition)position
{
	_generation++;
	_running = NO;
	[self _applyPosition:position];
	_state = UIViewAnimatingStateInactive;
	_fraction = position == UIViewAnimatingPositionStart ? 0 : 1;
	NSArray *completions = [_completions copy];
	[_completions removeAllObjects];
	[self _reset];
	for (void (^completion)(UIViewAnimatingPosition) in completions)
		completion(position);
}

- (void)startAnimation
{
	[self startAnimationAfterDelay:0];
}

- (void)startAnimationAfterDelay:(NSTimeInterval)delay
{
	if (_state == UIViewAnimatingStateStopped || _running)
		return;
	if (_state == UIViewAnimatingStateInactive)
		_fraction = 0;
	_delay = delay;
	_wait = MAX(delay, 0);
	_state = UIViewAnimatingStateActive;
	[self _record];
	_running = YES;
	[self _schedule];
	[self _attach];
}

- (void)pauseAnimation
{
	if (_state == UIViewAnimatingStateStopped)
		return;
	if (_state == UIViewAnimatingStateInactive) {
		_fraction = 0;
		_state = UIViewAnimatingStateActive;
		[self _record];
	}
	_fraction = [self fractionComplete];
	_running = NO;
	_generation++;
	[self _attach];
}

- (void)stopAnimation:(BOOL)withoutFinishing
{
	if (_state != UIViewAnimatingStateActive)
		return;
	[self pauseAnimation];
	[self _applyPosition:UIViewAnimatingPositionCurrent];
	if (withoutFinishing) {
		_state = UIViewAnimatingStateInactive;
		[_completions removeAllObjects];
		[self _reset];
	} else {
		/* The tracks stay: finishAnimationAtPosition: sets their start or
		 * end values. */
		_state = UIViewAnimatingStateStopped;
	}
}

- (void)finishAnimationAtPosition:(UIViewAnimatingPosition)position
{
	if (_state == UIViewAnimatingStateStopped)
		[self _completeAt:position];
}

/* The animation goes on from where it is for durationFactor times the duration
 * (the remaining time when 0). */
- (void)continueAnimationWithTimingParameters:(id<UITimingCurveProvider>)parameters durationFactor:(CGFloat)factor
{
	if (_state != UIViewAnimatingStateActive || _running)
		return;
	if (parameters != nil)
		_parameters = parameters;
	CGFloat remaining = _reversed ? _fraction : 1 - _fraction;
	if (factor > 0 && remaining > 0) {
		_length = _duration * factor / remaining;
	}
	_wait = 0;
	_running = YES;
	[self _schedule];
	[self _attach];
}

@end
