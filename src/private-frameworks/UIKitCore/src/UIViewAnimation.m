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
 * Only what Darling's Core Animation animates implicitly is covered: position,
 * bounds and opacity (so center, frame, bounds and alpha).  Core Animation has
 * no presentation layer yet, so an animation that replaces a running one starts
 * from that one's end value.
 */
#import "UIKitPrivate.h"
#import <objc/message.h>
#import <objc/runtime.h>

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

static NSMutableArray<_UIViewAnimationGroup *> *animationStack(void)
{
	static NSMutableArray *stack;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ stack = [[NSMutableArray alloc] init]; });
	return stack;
}

static BOOL animationsDisabled;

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
	return group != nil && !group->_disabled && !animationsDisabled && group->_duration > 0
	       && window != nil && ![window isHidden];
}

static BOOL isAnimatableKey(NSString *key)
{
	return [key isEqualToString:@"position"] || [key isEqualToString:@"bounds"]
	       || [key isEqualToString:@"opacity"];
}

id<CAAction> _UIViewAnimationAction(UIView *view, CALayer *layer, NSString *key)
{
	_UIViewAnimationGroup *group = currentGroup();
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
	[animation setFromValue:[layer valueForKey:key]];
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
	return animation;
}

/* Core Animation asks for no new action while the key is already animated, so
 * an earlier block's animation is removed first; its group sees it stop
 * unfinished. */
void _UIViewWillSetAnimatableProperty(UIView *view, NSString *key)
{
	_UIViewAnimationGroup *group = currentGroup();
	if (group == nil)
		return;
	CAAnimation *running = [[view layer] animationForKey:key];
	id delegate = [running delegate];
	if ([delegate isKindOfClass:[_UIViewAnimationGroup class]] && delegate != group)
		[[view layer] removeAnimationForKey:key];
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

void _UIViewRunAnimations(NSTimeInterval duration, NSTimeInterval delay, CAMediaTimingFunction *timing,
                          UISpringTimingParameters *spring, void (^animations)(void),
                          void (^completion)(BOOL))
{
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

@implementation UIView (UIViewAnimationWithBlocks)

+ (void)animateWithDuration:(NSTimeInterval)duration delay:(NSTimeInterval)delay options:(UIViewAnimationOptions)options
                 animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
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

/* Core Animation's transition effects are not drawn: the change applies at
 * once and the completion handler runs after the duration. */
+ (void)transitionWithView:(UIView *)view duration:(NSTimeInterval)duration options:(UIViewAnimationOptions)options
                animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	if (animations != nil)
		[self performWithoutAnimation:animations];
	if (completion != nil)
		dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(MAX(duration, 0) * NSEC_PER_SEC)),
		               dispatch_get_main_queue(), ^{ completion(YES); });
}

+ (void)transitionFromView:(UIView *)fromView toView:(UIView *)toView duration:(NSTimeInterval)duration
                   options:(UIViewAnimationOptions)options completion:(void (^)(BOOL))completion
{
	[self transitionWithView:[fromView superview] ?: toView duration:duration options:options animations:^{
		UIView *superview = [fromView superview];
		if (superview != nil && toView != nil) {
			[superview insertSubview:toView aboveSubview:fromView];
			[fromView removeFromSuperview];
		}
	} completion:completion];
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

+ (BOOL)areAnimationsEnabled { return !animationsDisabled; }
+ (void)setAnimationsEnabled:(BOOL)enabled { animationsDisabled = !enabled; }

+ (NSTimeInterval)inheritedAnimationDuration
{
	_UIViewAnimationGroup *group = currentGroup();
	return group != nil && !group->_disabled ? group->_duration : 0;
}

@end

@implementation UIView (UIViewAnimation)

static id legacyDelegate;
static SEL legacyDidStop;

/* Without a duration the block animates with the 0.2 s of the older API. */
+ (void)beginAnimations:(NSString *)animationID context:(void *)context
{
	_UIViewAnimationGroup *group = pushGroup(0.2, 0, 0);
	legacyDelegate = nil;
	legacyDidStop = NULL;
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
