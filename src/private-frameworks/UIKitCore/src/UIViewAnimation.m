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
 * View animations on Core Animation.  A block method opens an animation
 * context; while it is open, the view answers its layer's requests for actions
 * with a CABasicAnimation from the value the layer has now to whatever it is
 * changed to.  The animations of one block share a group, which is their
 * delegate and runs the completion handler once all of them have stopped.
 *
 * Core Animation animates position, bounds, opacity, the transform, colours,
 * the corner radius and the border.  An animation that replaces a running one
 * starts from the value the presentation layer shows.
 *
 * Keyframe animations and property animators do not add animations while their
 * blocks run: they record what the blocks change (the value before and after)
 * and build the animations themselves.
 */
#import "UIKitPrivate.h"
#import <objc/message.h>
#import <objc/runtime.h>
#include <math.h>

@interface _UIViewAnimationGroup : NSObject <CAAnimationDelegate>
@end

@implementation _UIViewAnimationGroup {
@public
	NSTimeInterval _duration;
	NSTimeInterval _delay;
	UIViewAnimationOptions _options;
	CAMediaTimingFunction *_timing;
	UISpringTimingParameters *_spring;
	BOOL _disabled;
	NSUInteger _pending;
	BOOL _sealed;
	BOOL _interrupted;
	float _repeatCount;
	void (^_completion)(BOOL);
}

/* The completion handler always runs after the current event, also when there
 * was nothing to animate. */
- (void)_finishIfDone
{
	if (!_sealed || _pending != 0 || _completion == nil)
		return;
	void (^completion)(BOOL) = _completion;
	_completion = nil;
	BOOL finished = !_interrupted;
	dispatch_async(dispatch_get_main_queue(), ^{ completion(finished); });
}

- (void)animationDidStop:(CAAnimation *)animation finished:(BOOL)finished
{
	if (!finished)
		_interrupted = YES;
	if (_pending > 0)
		_pending--;
	[self _finishIfDone];
}

@end

@implementation _UIAnimationTrack
@end

/* While not nil, property changes are recorded here instead of animated. */
static NSMutableArray<_UIAnimationTrack *> *recorder;

/* While not nil, block animations are collected rather than run (interactive
 * transitions). */
static NSMutableArray *capturedBlocks;
static NSMutableArray *capturedCompletions;

static char fromValueKey;

static NSMutableArray<_UIViewAnimationGroup *> *animationStack(void)
{
	static NSMutableArray *stack;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ stack = [[NSMutableArray alloc] init]; });
	return stack;
}

static BOOL animationsDisabled;
static NSUInteger animationDisableCount;

static _UIViewAnimationGroup *currentGroup(void)
{
	if (![NSThread isMainThread])
		return nil;
	return [animationStack() lastObject];
}

static CAMediaTimingFunction *timingForOptions(UIViewAnimationOptions options)
{
	NSString *name;
	switch (options & (3 << 16)) {
	case UIViewAnimationOptionCurveEaseIn: name = kCAMediaTimingFunctionEaseIn; break;
	case UIViewAnimationOptionCurveEaseOut: name = kCAMediaTimingFunctionEaseOut; break;
	case UIViewAnimationOptionCurveLinear: name = kCAMediaTimingFunctionLinear; break;
	default: name = kCAMediaTimingFunctionEaseInEaseOut; break;
	}
	return [CAMediaTimingFunction functionWithName:name];
}

/* A view that is not in a shown window has nothing to animate: the change
 * applies at once. */
static BOOL animates(UIView *view, _UIViewAnimationGroup *group)
{
	UIWindow *window = [view window];
	return group != nil && !group->_disabled && !animationsDisabled && animationDisableCount == 0
	       && group->_duration > 0 && window != nil && ![window isHidden];
}

static BOOL isAnimatableKey(NSString *key)
{
	static NSSet *keys;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		keys = [[NSSet alloc] initWithObjects:@"position", @"bounds", @"opacity", @"transform",
		                      @"backgroundColor", @"cornerRadius", @"borderWidth", @"borderColor",
		                      @"zPosition", @"anchorPoint", @"sublayerTransform", nil];
	});
	return [keys containsObject:key];
}

static void record(UIView *view, CALayer *layer, NSString *key)
{
	for (_UIAnimationTrack *track in recorder)
		if (track.layer == layer && [track.key isEqualToString:key])
			return;
	_UIAnimationTrack *track = [[_UIAnimationTrack alloc] init];
	track.view = view;
	track.layer = layer;
	track.key = key;
	track.fromValue = objc_getAssociatedObject(layer, &fromValueKey) ?: [layer valueForKey:key];
	objc_setAssociatedObject(layer, &fromValueKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[recorder addObject:track];
}

void _UIViewRecordAnimations(NSMutableArray<_UIAnimationTrack *> *tracks, void (^animations)(void))
{
	NSMutableArray *outer = recorder;
	recorder = [[NSMutableArray alloc] init];
	@try {
		animations();
		for (_UIAnimationTrack *track in recorder) {
			track.toValue = [track.layer valueForKey:track.key];
			[tracks addObject:track];
		}
	} @finally {
		recorder = outer;
	}
}

void _UIViewCaptureAnimations(void (^block)(void), NSMutableArray *blocks, NSMutableArray *completions)
{
	NSMutableArray *outerBlocks = capturedBlocks, *outerCompletions = capturedCompletions;
	capturedBlocks = blocks;
	capturedCompletions = completions;
	@try {
		block();
	} @finally {
		capturedBlocks = outerBlocks;
		capturedCompletions = outerCompletions;
	}
}

id<CAAction> _UIViewAnimationAction(UIView *view, CALayer *layer, NSString *key)
{
	_UIViewAnimationGroup *group = currentGroup();
	if (recorder != nil && isAnimatableKey(key)) {
		record(view, layer, key);
		return (id<CAAction>)[NSNull null];
	}
	if (!animates(view, group) || !isAnimatableKey(key))
		return (id<CAAction>)[NSNull null];

	CABasicAnimation *animation;
	if (group->_spring != nil) {
		CASpringAnimation *spring = [CASpringAnimation animationWithKeyPath:key];
		[group->_spring _configureSpring:spring duration:group->_duration];
		animation = spring;
	} else {
		animation = [CABasicAnimation animationWithKeyPath:key];
		[animation setTimingFunction:group->_timing];
	}
	[animation setFromValue:objc_getAssociatedObject(layer, &fromValueKey) ?: [layer valueForKey:key]];
	objc_setAssociatedObject(layer, &fromValueKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[animation setDuration:group->_duration];
	if (group->_delay > 0) {
		[animation setBeginTime:CACurrentMediaTime() + group->_delay];
		[animation setFillMode:kCAFillModeBackwards];
	}
	if (group->_options & UIViewAnimationOptionAutoreverse)
		[animation setAutoreverses:YES];
	if (group->_options & UIViewAnimationOptionRepeat)
		[animation setRepeatCount:HUGE_VALF];
	else if (group->_repeatCount > 0)
		[animation setRepeatCount:group->_repeatCount];
	[animation setDelegate:group];
	group->_pending++;
	return animation;
}

/* Core Animation asks for no new action while the key is already animated, so
 * an earlier block's animation is removed first; its group sees it stop
 * unfinished.  The new one starts from what is shown now. */
void _UIViewWillSetAnimatableProperty(UIView *view, NSString *key)
{
	_UIViewAnimationGroup *group = currentGroup();
	CALayer *layer = [view layer];
	objc_setAssociatedObject(layer, &fromValueKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if (group == nil && recorder == nil)
		return;
	CAAnimation *running = [layer animationForKey:key];
	if (running == nil || (recorder == nil && [running delegate] == group))
		return;
	id shown = [[layer presentationLayer] valueForKey:key];
	objc_setAssociatedObject(layer, &fromValueKey, shown, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	[layer removeAnimationForKey:key];
}

static _UIViewAnimationGroup *pushGroup(NSTimeInterval duration, NSTimeInterval delay, UIViewAnimationOptions options)
{
	_UIViewAnimationGroup *group = [[_UIViewAnimationGroup alloc] init];
	group->_duration = duration;
	group->_delay = delay;
	group->_options = options;
	group->_timing = timingForOptions(options);
	[animationStack() addObject:group];
	return group;
}

static void popGroup(_UIViewAnimationGroup *group)
{
	[animationStack() removeLastObject];
	group->_sealed = YES;
	[group _finishIfDone];
}

static BOOL captureBlock(void (^animations)(void), void (^completion)(BOOL))
{
	if (capturedBlocks == nil)
		return NO;
	if (animations != nil)
		[capturedBlocks addObject:[animations copy]];
	if (completion != nil)
		[capturedCompletions addObject:[completion copy]];
	return YES;
}

void _UIViewRunAnimations(NSTimeInterval duration, NSTimeInterval delay, CAMediaTimingFunction *timing,
                          UISpringTimingParameters *spring, void (^animations)(void),
                          void (^completion)(BOOL))
{
	if (captureBlock(animations, completion))
		return;
	_UIViewAnimationGroup *group = pushGroup(duration, delay, 0);
	if (timing != nil)
		group->_timing = timing;
	group->_spring = spring;
	group->_completion = [completion copy];
	@try {
		if (animations != nil)
			animations();
	} @finally {
		popGroup(group);
	}
}

static void addKeyframeAnimations(_UIViewAnimationGroup *group, NSArray *frames,
                                  UIViewKeyframeAnimationOptions options);

/* An explicit animation that the group waits for. */
static void addToGroup(UIView *view, _UIViewAnimationGroup *group, NSString *keyPath, id from, id to)
{
	CABasicAnimation *animation = [CABasicAnimation animationWithKeyPath:keyPath];
	[animation setFromValue:from];
	[animation setToValue:to];
	[animation setDuration:group->_duration];
	[animation setTimingFunction:group->_timing];
	[animation setDelegate:group];
	group->_pending++;
	[[view layer] addAnimation:animation forKey:keyPath];
}

static void addTransition(UIView *view, _UIViewAnimationGroup *group, UIViewAnimationOptions options)
{
	CGSize size = [view bounds].size;
	switch (options & (7 << 20)) {
	case UIViewAnimationOptionTransitionCrossDissolve:
		addToGroup(view, group, @"opacity", @0, nil);
		break;
	case UIViewAnimationOptionTransitionFlipFromLeft:
		addToGroup(view, group, @"transform.rotation.y", @(-M_PI_2), nil);
		break;
	case UIViewAnimationOptionTransitionFlipFromRight:
		addToGroup(view, group, @"transform.rotation.y", @(M_PI_2), nil);
		break;
	case UIViewAnimationOptionTransitionFlipFromTop:
		addToGroup(view, group, @"transform.rotation.x", @(M_PI_2), nil);
		break;
	case UIViewAnimationOptionTransitionFlipFromBottom:
		addToGroup(view, group, @"transform.rotation.x", @(-M_PI_2), nil);
		break;
	case UIViewAnimationOptionTransitionCurlUp:
		addToGroup(view, group, @"transform.translation.y", @(size.height), nil);
		break;
	case UIViewAnimationOptionTransitionCurlDown:
		addToGroup(view, group, @"transform.translation.y", @(-size.height), nil);
		break;
	}
}

@implementation UIView (UIViewAnimationWithBlocks)

+ (void)animateWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay options:(UIViewAnimationOptions)options
                 animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	if (captureBlock(animations, completion))
		return;
	_UIViewAnimationGroup *group = pushGroup(duration, delay, options);
	group->_completion = [completion copy];
	@try {
		if (animations != nil)
			animations();
	} @finally {
		popGroup(group);
	}
}

+ (void)animateWithDuration:(NSTimeInterval)duration animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	[self animateWithDuration:duration delay:0 options:0 animations:animations completion:completion];
}

+ (void)animateWithDuration:(NSTimeInterval)duration animations:(void (^)(void))animations
{
	[self animateWithDuration:duration delay:0 options:0 animations:animations completion:nil];
}

+ (void)animateWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay
     usingSpringWithDamping:(CGFloat)dampingRatio initialSpringVelocity:(CGFloat)velocity
                    options:(UIViewAnimationOptions)options animations:(void (^)(void))animations
                 completion:(void (^)(BOOL))completion
{
	_UIViewRunAnimations(duration, delay, nil,
	                     [[UISpringTimingParameters alloc] initWithDampingRatio:dampingRatio
	                                                            initialVelocity:(CGVector){velocity, 0}],
	                     animations, completion);
}

/* Core Animation in Darling draws no CATransition, so the transitions are
 * imitated with animations of the changed view: a cross dissolve fades the new
 * content in (the old content is not kept), a flip turns it in about the axis
 * and a curl slides it in from the edge. */
+ (void)transitionWithView:(UIView *)view duration:(NSTimeInterval)duration options:(UIViewAnimationOptions)options
                animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	if (animations != nil)
		[self performWithoutAnimation:animations];
	_UIViewAnimationGroup *group = pushGroup(duration, 0, options);
	group->_completion = [completion copy];
	if (animates(view, group))
		addTransition(view, group, options);
	popGroup(group);
}

+ (void)transitionFromView:(UIView *)fromView toView:(UIView *)toView duration:(NSTimeInterval)duration
                   options:(UIViewAnimationOptions)options completion:(void (^)(BOOL))completion
{
	UIView *superview = [fromView superview];
	BOOL showHide = (options & UIViewAnimationOptionShowHideTransitionViews) != 0;
	void (^swap)(void) = ^{
		if (showHide) {
			[fromView setHidden:YES];
			[toView setHidden:NO];
		} else if (superview != nil && toView != nil) {
			[superview insertSubview:toView aboveSubview:fromView];
			[fromView removeFromSuperview];
		}
	};
	if ((options & (7 << 20)) != UIViewAnimationOptionTransitionCrossDissolve) {
		[self transitionWithView:superview ?: toView duration:duration options:options
		              animations:swap completion:completion];
		return;
	}
	/* Both views are there during a cross dissolve. */
	[self performWithoutAnimation:^{
		if (showHide) {
			[toView setHidden:NO];
		} else if (superview != nil && toView != nil) {
			[superview insertSubview:toView aboveSubview:fromView];
		}
		[toView setAlpha:0];
	}];
	CGFloat alpha = [fromView alpha];
	[self animateWithDuration:duration delay:0 options:options animations:^{
		[toView setAlpha:1];
		[fromView setAlpha:0];
	} completion:^(BOOL finished) {
		[fromView setAlpha:alpha];
		swap();
		if (completion != nil)
			completion(finished);
	}];
}

+ (void)performSystemAnimation:(UISystemAnimation)animation onViews:(NSArray<__kindof UIView *> *)views
                       options:(UIViewAnimationOptions)options animations:(void (^)(void))parallelAnimations
                    completion:(void (^)(BOOL))completion
{
	[self animateWithDuration:0.25 delay:0 options:options animations:^{
		if (animation == UISystemAnimationDelete) {
			for (UIView *view in views) {
				[view setAlpha:0];
				[view setTransform:CGAffineTransformScale([view transform], 0.01, 0.01)];
			}
		}
		if (parallelAnimations != nil)
			parallelAnimations();
	} completion:^(BOOL finished) {
		if (animation == UISystemAnimationDelete)
			for (UIView *view in views)
				[view removeFromSuperview];
		if (completion != nil)
			completion(finished);
	}];
}

/* The spring of a duration and a bounce, as Apple presented it for iOS 17
 * (WWDC 2023, "Animate with springs"). */
+ (void)animateWithSpringDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce
            initialSpringVelocity:(CGFloat)velocity delay:(NSTimeInterval)delay
                          options:(UIViewAnimationOptions)options animations:(void (^)(void))animations
                       completion:(void (^)(BOOL))completion
{
	_UIViewRunAnimations(duration, delay, nil,
	                     [[UISpringTimingParameters alloc] initWithDuration:duration bounce:bounce
	                                                        initialVelocity:(CGVector){velocity, 0}],
	                     animations, completion);
}

+ (void)animateWithSpringDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce
                       animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	[self animateWithSpringDuration:duration bounce:bounce initialSpringVelocity:0 delay:0 options:0
	                     animations:animations completion:completion];
}

+ (void)darlingAnimateWithSpringDuration:(NSTimeInterval)duration bounce:(CGFloat)bounce
                   initialSpringVelocity:(CGFloat)velocity delay:(NSTimeInterval)delay
                                 options:(UIViewAnimationOptions)options
                              animations:(void (NS_NOESCAPE ^)(void))animations
                              completion:(void (^)(BOOL))completion
{
	/* An interactive transition keeps the blocks to scrub them later. This one runs now, without animation. */
	if (captureBlock(nil, completion)) {
		animations();
		return;
	}
	[self animateWithSpringDuration:duration bounce:bounce initialSpringVelocity:velocity delay:delay options:options
	                     animations:animations completion:completion];
}

+ (void)modifyAnimationsWithRepeatCount:(CGFloat)count autoreverses:(BOOL)autoreverses
                             animations:(void (NS_NOESCAPE ^)(void))animations
{
	_UIViewAnimationGroup *outer = currentGroup();
	if (outer == nil) {
		animations();
		return;
	}
	float oldCount = outer->_repeatCount;
	UIViewAnimationOptions oldOptions = outer->_options;
	outer->_repeatCount = (float)count;
	if (autoreverses)
		outer->_options |= UIViewAnimationOptionAutoreverse;
	@try {
		animations();
	} @finally {
		outer->_repeatCount = oldCount;
		outer->_options = oldOptions;
	}
}

+ (void)performWithoutAnimation:(void (NS_NOESCAPE ^)(void))actions
{
	if (actions == nil)
		return;
	_UIViewAnimationGroup *group = pushGroup(0, 0, 0);
	group->_disabled = YES;
	@try {
		actions();
	} @finally {
		popGroup(group);
	}
}

+ (BOOL)areAnimationsEnabled { return !animationsDisabled && animationDisableCount == 0; }
+ (void)setAnimationsEnabled:(BOOL)enabled
{
	animationsDisabled = !enabled;
	/* The documented setter has the last word: after YES, animations are enabled. */
	if (enabled)
		animationDisableCount = 0;
}

/* Private nestable animation disable/enable pair.  GUESS: reference-counted
 * separately from setAnimationsEnabled: with underflow clamped at 0 (not yet
 * measured on macOS). */
+ (void)disableAnimation { animationDisableCount++; }
+ (void)enableAnimation
{
	if (animationDisableCount > 0)
		animationDisableCount--;
}

+ (NSTimeInterval)inheritedAnimationDuration
{
	_UIViewAnimationGroup *group = currentGroup();
	return group != nil && !group->_disabled ? group->_duration : 0;
}

@end

@implementation UIView (UIViewAnimation)

static id legacyDelegate;
static SEL legacyDidStop;
static SEL legacyWillStart;
static UIView * __weak legacyTransitionView;
static UIViewAnimationTransition legacyTransition;

/* Without a duration the block animates with the 0.2 s of the older API. */
+ (void)beginAnimations:(NSString *)animationID context:(void *)context
{
	_UIViewAnimationGroup *group = pushGroup(0.2, 0, 0);
	legacyDelegate = nil;
	legacyDidStop = NULL;
	legacyWillStart = NULL;
	legacyTransitionView = nil;
	objc_setAssociatedObject(group, @selector(beginAnimations:context:),
	                         @[animationID ?: [NSNull null], [NSValue valueWithPointer:context]],
	                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

+ (void)commitAnimations
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group == nil)
		return;
	id delegate = legacyDelegate;
	SEL selector = legacyDidStop;
	NSArray *info = objc_getAssociatedObject(group, @selector(beginAnimations:context:));
	UIView *transitionView = legacyTransitionView;
	if (transitionView != nil && legacyTransition != UIViewAnimationTransitionNone && animates(transitionView, group))
		/* The transitions have the values of the block API's options. */
		addTransition(transitionView, group, (UIViewAnimationOptions)legacyTransition << 20);
	if (delegate != nil && legacyWillStart != NULL && info != nil && [delegate respondsToSelector:legacyWillStart]) {
		void (*send)(id, SEL, NSString *, void *) = (void *)objc_msgSend;
		send(delegate, legacyWillStart, info[0] == [NSNull null] ? nil : info[0], [info[1] pointerValue]);
	}
	if (delegate != nil && selector != NULL && info != nil) {
		id name = info[0] == [NSNull null] ? nil : info[0];
		void *context = [info[1] pointerValue];
		group->_completion = [^(BOOL finished) {
			void (*send)(id, SEL, NSString *, NSNumber *, void *) = (void *)objc_msgSend;
			if ([delegate respondsToSelector:selector])
				send(delegate, selector, name, @(finished), context);
		} copy];
	}
	legacyDelegate = nil;
	legacyDidStop = NULL;
	legacyWillStart = NULL;
	legacyTransitionView = nil;
	popGroup(group);
}

+ (void)setAnimationDelegate:(id)delegate { legacyDelegate = delegate; }
+ (void)setAnimationDidStopSelector:(SEL)selector { legacyDidStop = selector; }

+ (void)setAnimationDuration:(NSTimeInterval)duration
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group != nil)
		group->_duration = duration;
}

+ (void)setAnimationWillStartSelector:(SEL)selector { legacyWillStart = selector; }

+ (void)setAnimationStartDate:(NSDate *)date
{
	[self setAnimationDelay:MAX(0, [date timeIntervalSinceNow])];
}

+ (void)setAnimationRepeatCount:(float)count
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group != nil)
		group->_repeatCount = count;
}

+ (void)setAnimationRepeatAutoreverses:(BOOL)autoreverses
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group != nil)
		group->_options = autoreverses ? group->_options | UIViewAnimationOptionAutoreverse
		                               : group->_options & ~UIViewAnimationOptionAutoreverse;
}

+ (void)setAnimationBeginsFromCurrentState:(BOOL)fromCurrentState
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group != nil)
		group->_options = fromCurrentState ? group->_options | UIViewAnimationOptionBeginFromCurrentState
		                                   : group->_options & ~UIViewAnimationOptionBeginFromCurrentState;
}

+ (void)setAnimationTransition:(UIViewAnimationTransition)transition forView:(UIView *)view cache:(BOOL)cache
{
	legacyTransition = transition;
	legacyTransitionView = view;
}

+ (void)setAnimationDelay:(NSTimeInterval)delay
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group != nil)
		group->_delay = delay;
}

+ (void)setAnimationCurve:(UIViewAnimationCurve)curve
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group != nil)
		group->_timing = timingForOptions((UIViewAnimationOptions)curve << 16);
}

@end

#pragma mark - Keyframes

/* The keyframes of one property of one layer: the times within the whole
 * animation and the values there. */
@interface _UIKeyframe : NSObject
@property (nonatomic) double start;
@property (nonatomic) double length;
@property (nonatomic, strong) NSArray<_UIAnimationTrack *> *tracks;
@end

@implementation _UIKeyframe
@end

static NSMutableArray<_UIKeyframe *> *keyframes;

@implementation UIView (UIViewKeyframeAnimations)

+ (void)addKeyframeWithRelativeStartTime:(double)start relativeDuration:(double)length
                              animations:(void (^)(void))animations
{
	if (keyframes == nil) {
		animations();
		return;
	}
	_UIKeyframe *keyframe = [[_UIKeyframe alloc] init];
	keyframe.start = MIN(MAX(start, 0), 1);
	keyframe.length = MIN(MAX(length, 0), 1 - keyframe.start);
	NSMutableArray *tracks = [NSMutableArray array];
	_UIViewRecordAnimations(tracks, animations);
	keyframe.tracks = tracks;
	[keyframes addObject:keyframe];
}

+ (void)animateKeyframesWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay
                             options:(UIViewKeyframeAnimationOptions)options
                          animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	/* The autoreverse and repeat options have the values of the view
	 * animation ones; the curve bits too. */
	_UIViewAnimationGroup *group = pushGroup(duration, delay, (UIViewAnimationOptions)options);
	group->_completion = [completion copy];
	NSMutableArray *outer = keyframes;
	keyframes = [[NSMutableArray alloc] init];
	@try {
		if (animations != nil)
			animations();
		[keyframes sortWithOptions:NSSortStable usingComparator:^NSComparisonResult(_UIKeyframe *a, _UIKeyframe *b) {
			return a.start < b.start ? NSOrderedAscending : a.start > b.start ? NSOrderedDescending : NSOrderedSame;
		}];
		addKeyframeAnimations(group, keyframes, options);
	} @finally {
		keyframes = outer;
		popGroup(group);
	}
}

@end

static void addKeyframeAnimations(_UIViewAnimationGroup *group, NSArray *frames,
                                  UIViewKeyframeAnimationOptions options)
{
	NSMutableArray<_UIAnimationTrack *> *firsts = [NSMutableArray array];
	NSMutableArray<NSMutableArray *> *times = [NSMutableArray array];
	NSMutableArray<NSMutableArray *> *values = [NSMutableArray array];
	for (_UIKeyframe *frame in (NSArray<_UIKeyframe *> *)frames) {
		for (_UIAnimationTrack *track in frame.tracks) {
			if (track.toValue == nil || track.fromValue == nil)
				continue;
			NSUInteger index = [firsts indexOfObjectPassingTest:^BOOL(_UIAnimationTrack *first, NSUInteger i, BOOL *stop) {
				return first.layer == track.layer && [first.key isEqualToString:track.key];
			}];
			if (index == NSNotFound) {
				index = [firsts count];
				[firsts addObject:track];
				[times addObject:[NSMutableArray arrayWithObject:@0]];
				[values addObject:[NSMutableArray arrayWithObject:track.fromValue]];
			}
			double last = [[times[index] lastObject] doubleValue];
			if (frame.start > last) {
				[times[index] addObject:@(frame.start)];
				[values[index] addObject:[values[index] lastObject]];
				last = frame.start;
			}
			[times[index] addObject:@(MAX(frame.start + frame.length, last))];
			[values[index] addObject:track.toValue];
		}
	}
	for (NSUInteger i = 0; i < [firsts count]; i++) {
		_UIAnimationTrack *first = firsts[i];
		if (!animates(first.view, group))
			continue;
		if ([[times[i] lastObject] doubleValue] < 1) {
			[times[i] addObject:@1];
			[values[i] addObject:[values[i] lastObject]];
		}
		CAKeyframeAnimation *animation = [CAKeyframeAnimation animationWithKeyPath:first.key];
		[animation setValues:values[i]];
		[animation setKeyTimes:times[i]];
		/* Core Animation in Darling has no cubic modes. */
		if (options & UIViewKeyframeAnimationOptionCalculationModeDiscrete)
			[animation setCalculationMode:kCAAnimationDiscrete];
		else if (options & (UIViewKeyframeAnimationOptionCalculationModePaced))
			[animation setCalculationMode:kCAAnimationPaced];
		[animation setTimingFunction:group->_timing];
		[animation setDuration:group->_duration];
		if (group->_delay > 0) {
			[animation setBeginTime:CACurrentMediaTime() + group->_delay];
			[animation setFillMode:kCAFillModeBackwards];
		}
		if (group->_options & UIViewAnimationOptionAutoreverse)
			[animation setAutoreverses:YES];
		if (group->_options & UIViewAnimationOptionRepeat)
			[animation setRepeatCount:HUGE_VALF];
		[animation setDelegate:group];
		group->_pending++;
		[first.layer removeAnimationForKey:first.key];
		[first.layer addAnimation:animation forKey:first.key];
	}
}
