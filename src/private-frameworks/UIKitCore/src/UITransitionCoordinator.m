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
/* One modal or navigation transition: it is both the coordinator apps animate
 * alongside and the context an app's animator drives. */
#import "UIKitPrivate.h"

UITransitionContextViewControllerKey const UITransitionContextFromViewControllerKey = @"UITransitionContextFromViewController";
UITransitionContextViewControllerKey const UITransitionContextToViewControllerKey = @"UITransitionContextToViewController";
UITransitionContextViewKey const UITransitionContextFromViewKey = @"UITransitionContextFromView";
UITransitionContextViewKey const UITransitionContextToViewKey = @"UITransitionContextToView";

static NSValue *boxRect(CGRect rect)
{
	return [NSValue valueWithBytes:&rect objCType:@encode(CGRect)];
}

@implementation _UITransition {
	UIView *_container;
	UIViewController *_from;
	UIViewController *_to;
	UIModalPresentationStyle _style;
	BOOL _animated;
	BOOL _cancelled;
	NSTimeInterval _duration;
	NSMutableDictionary<NSString *, UIView *> *_views;
	NSMutableDictionary<NSString *, NSValue *> *_initialFrames;
	NSMutableDictionary<NSString *, NSValue *> *_finalFrames;
	NSMutableArray *_alongside;
	NSMutableArray *_completions;
	BOOL _started;
	id<UIViewControllerAnimatedTransitioning> _animator;
	void (^_completion)(BOOL);
	id<UIViewControllerInteractiveTransitioning> _interactor;
	NSMutableArray *_interactionHandlers;
	BOOL _interactive;
	BOOL _initiallyInteractive;
	CGFloat _percentComplete;
}

- (void)setInteractor:(id<UIViewControllerInteractiveTransitioning>)interactor
{
	_interactor = interactor;
	if (interactor == nil)
		return;
	_interactive = YES;
	if ([interactor respondsToSelector:@selector(wantsInteractiveStart)] && ![interactor wantsInteractiveStart])
		_interactive = NO;
	_initiallyInteractive = _interactive;
}

/* The animator that a percent-driven transition scrubs: the app's own, else
 * one made of the animation blocks its animateTransition: runs. */
- (id<UIViewImplicitlyAnimating>)_interactiveAnimator
{
	if ([_animator respondsToSelector:@selector(interruptibleAnimatorForTransition:)])
		return [_animator interruptibleAnimatorForTransition:self];
	NSMutableArray *blocks = [NSMutableArray array];
	NSMutableArray *completions = [NSMutableArray array];
	id<UIViewControllerAnimatedTransitioning> transitioning = _animator;
	_UIViewCaptureAnimations(^{ [transitioning animateTransition:self]; }, blocks, completions);
	UIViewPropertyAnimator *animator =
		[[UIViewPropertyAnimator alloc] initWithDuration:_duration curve:UIViewAnimationCurveLinear animations:nil];
	for (void (^block)(void) in blocks)
		[animator addAnimations:block];
	for (void (^completion)(BOOL) in completions)
		[animator addCompletion:^(UIViewAnimatingPosition position) { completion(YES); }];
	return animator;
}

- (void)_endInteraction
{
	if (!_interactive)
		return;
	_interactive = NO;
	NSArray *handlers = [_interactionHandlers copy];
	for (void (^handler)(id) in handlers)
		handler(self);
}

- (instancetype)initWithContainer:(UIView *)container from:(UIViewController *)from to:(UIViewController *)to
                            style:(UIModalPresentationStyle)style animated:(BOOL)animated
{
	if ((self = [super init])) {
		_container = container;
		_from = from;
		_to = to;
		_style = style;
		_animated = animated;
		_views = [[NSMutableDictionary alloc] init];
		_initialFrames = [[NSMutableDictionary alloc] init];
		_finalFrames = [[NSMutableDictionary alloc] init];
		_alongside = [[NSMutableArray alloc] init];
		_completions = [[NSMutableArray alloc] init];
	}
	return self;
}

- (void)setView:(UIView *)view forKey:(UITransitionContextViewKey)key initialFrame:(CGRect)initial
     finalFrame:(CGRect)final
{
	if (view != nil)
		_views[key] = view;
	_initialFrames[key] = boxRect(initial);
	_finalFrames[key] = boxRect(final);
}

- (void)_runAlongside
{
	NSArray *blocks = [_alongside copy];
	[_alongside removeAllObjects];
	for (void (^block)(id) in blocks)
		block(self);
}

- (void)runWithAnimator:(id<UIViewControllerAnimatedTransitioning>)animator duration:(NSTimeInterval)duration
             animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	_animator = animator;
	_completion = [completion copy];
	if (animator != nil) {
		_duration = [animator transitionDuration:self];
		_started = YES;
		if (_animated && [_alongside count] > 0)
			[UIView animateWithDuration:_duration animations:^{ [self _runAlongside]; }];
		else
			[self _runAlongside];
		if (_interactor != nil)
			[_interactor startInteractiveTransition:self];
		else
			[animator animateTransition:self];
		return;
	}
	_duration = _animated ? duration : 0;
	_started = YES;
	void (^all)(void) = ^{
		if (animations != nil)
			animations();
		[self _runAlongside];
	};
	if (_duration > 0) {
		[UIView animateWithDuration:_duration animations:all completion:^(BOOL finished) {
			[self completeTransition:YES];
		}];
	} else {
		[UIView performWithoutAnimation:all];
		dispatch_async(dispatch_get_main_queue(), ^{ [self completeTransition:YES]; });
	}
}

- (void)completeTransition:(BOOL)didComplete
{
	void (^completion)(BOOL) = _completion;
	if (completion == nil)
		return;
	_completion = nil;
	completion(didComplete && !_cancelled);
	if ([_animator respondsToSelector:@selector(animationEnded:)])
		[_animator animationEnded:didComplete && !_cancelled];
	_animator = nil;
}

- (void)finishCoordinating
{
	NSArray *blocks = [_completions copy];
	[_completions removeAllObjects];
	for (void (^block)(id) in blocks)
		block(self);
}

- (BOOL)animateAlongsideTransition:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))animation
                        completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))completion
{
	if (completion != nil)
		[_completions addObject:[completion copy]];
	if (animation != nil) {
		if (_started)
			animation(self);
		else
			[_alongside addObject:[animation copy]];
	}
	return YES;
}

- (BOOL)animateAlongsideTransitionInView:(UIView *)view
                               animation:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))animation
                              completion:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))completion
{
	return [self animateAlongsideTransition:animation completion:completion];
}

- (void)notifyWhenInteractionChangesUsingBlock:(void (^)(id<UIViewControllerTransitionCoordinatorContext>))handler
{
	if (_interactionHandlers == nil)
		_interactionHandlers = [[NSMutableArray alloc] init];
	[_interactionHandlers addObject:[handler copy]];
}

- (UIView *)containerView { return _container; }
- (BOOL)isAnimated { return _animated; }
- (BOOL)isInteractive { return _interactive; }
- (BOOL)initiallyInteractive { return _initiallyInteractive; }
- (BOOL)isInterruptible { return [_animator respondsToSelector:@selector(interruptibleAnimatorForTransition:)]; }
- (BOOL)isCancelled { return _cancelled; }
- (BOOL)transitionWasCancelled { return _cancelled; }
- (UIModalPresentationStyle)presentationStyle { return _style; }
- (NSTimeInterval)transitionDuration { return _duration; }
- (CGFloat)percentComplete { return _percentComplete; }
- (CGFloat)completionVelocity { return 1; }
- (UIViewAnimationCurve)completionCurve { return UIViewAnimationCurveEaseInOut; }
- (CGAffineTransform)targetTransform { return CGAffineTransformIdentity; }
- (void)updateInteractiveTransition:(CGFloat)percentComplete { _percentComplete = percentComplete; }
- (void)finishInteractiveTransition { [self _endInteraction]; }
- (void)cancelInteractiveTransition
{
	_cancelled = YES;
	[self _endInteraction];
}
- (void)pauseInteractiveTransition { _interactive = YES; }

- (UIViewController *)viewControllerForKey:(UITransitionContextViewControllerKey)key
{
	if ([key isEqualToString:UITransitionContextFromViewControllerKey])
		return _from;
	if ([key isEqualToString:UITransitionContextToViewControllerKey])
		return _to;
	return nil;
}

- (UIView *)viewForKey:(UITransitionContextViewKey)key
{
	return _views[key];
}

- (CGRect)_frameFor:(UIViewController *)controller in:(NSDictionary<NSString *, NSValue *> *)frames
{
	NSString *key = controller == _from ? UITransitionContextFromViewKey
	                : controller == _to ? UITransitionContextToViewKey : nil;
	NSValue *value = key != nil ? frames[key] : nil;
	CGRect rect = CGRectZero;
	[value getValue:&rect];
	return rect;
}

- (CGRect)initialFrameForViewController:(UIViewController *)controller
{
	return [self _frameFor:controller in:_initialFrames];
}

- (CGRect)finalFrameForViewController:(UIViewController *)controller
{
	return [self _frameFor:controller in:_finalFrames];
}

@end

@implementation UIPercentDrivenInteractiveTransition {
	id<UIViewControllerContextTransitioning> _context;
	id<UIViewImplicitlyAnimating> _animator;
	CGFloat _percent;
}

@synthesize completionSpeed = _completionSpeed;
@synthesize completionCurve = _completionCurve;
@synthesize wantsInteractiveStart = _wantsInteractiveStart;
@synthesize timingCurve = _timingCurve;

- (instancetype)init
{
	if ((self = [super init])) {
		_completionSpeed = 1;
		_wantsInteractiveStart = YES;
	}
	return self;
}

/* The animations are built paused and then scrubbed with the percentage. */
- (void)startInteractiveTransition:(id<UIViewControllerContextTransitioning>)context
{
	_context = context;
	_UITransition *transition = (_UITransition *)context;
	if (![transition isKindOfClass:[_UITransition class]])
		return;
	_animator = [transition _interactiveAnimator];
	if (!_wantsInteractiveStart) {
		[_animator startAnimation];
		return;
	}
	[_animator pauseAnimation];
	[_animator setFractionComplete:_percent];
}

- (CGFloat)duration
{
	id animator = _animator;
	return [animator respondsToSelector:@selector(duration)] ? [(UIViewPropertyAnimator *)animator duration] : 0;
}

- (CGFloat)percentComplete { return _percent; }

- (void)pauseInteractiveTransition
{
	[_animator pauseAnimation];
	_percent = [_animator fractionComplete];
	[_context pauseInteractiveTransition];
}

- (void)updateInteractiveTransition:(CGFloat)percent
{
	_percent = MIN(MAX(percent, 0), 1);
	[_animator setFractionComplete:_percent];
	[_context updateInteractiveTransition:_percent];
}

- (void)_continueReversed:(BOOL)reversed
{
	[_animator setReversed:reversed];
	CGFloat speed = _completionSpeed > 0 ? _completionSpeed : 1;
	CGFloat remaining = reversed ? _percent : 1 - _percent;
	if ([_animator respondsToSelector:@selector(continueAnimationWithTimingParameters:durationFactor:)])
		[_animator continueAnimationWithTimingParameters:_timingCurve durationFactor:remaining / speed];
	else
		[_animator startAnimation];
}

- (void)cancelInteractiveTransition
{
	[_context cancelInteractiveTransition];
	[self _continueReversed:YES];
}

- (void)finishInteractiveTransition
{
	[_context finishInteractiveTransition];
	[self _continueReversed:NO];
}

@end
