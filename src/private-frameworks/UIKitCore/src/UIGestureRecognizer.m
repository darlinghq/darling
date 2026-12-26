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
 * UIGestureRecognizer and the gesture environment that drives it: collecting
 * the recognizers of a touch, failure requirements, exclusion between
 * recognizers, delayed and cancelled delivery to views, and reset.  The
 * behaviour follows Apple's "Handling UIKit gestures" documentation and the
 * UIGestureRecognizer reference.
 */

#import "UIGestureRecognizerPrivate.h"
#import <objc/message.h>
#import <objc/runtime.h>
#import "UIKitNibCoding.h"

static const void *const kRecognizersKey = &kRecognizersKey;
static const void *const kTouchStateKey = &kTouchStateKey;

/* Recognizers taking part in the current gesture sequence. */
static NSMutableArray<UIGestureRecognizer *> *sActive;
/* Touches whose delivery to their view is not settled yet. */
static NSMutableArray<UITouch *> *sTouches;
static BOOL sSettling;

/* What is still owed to the view of a touch. */
@interface _UIKitTouchState : NSObject {
@public
	NSMutableArray<UIGestureRecognizer *> *recognizers;
	UIEvent *event;
	BOOL beganSent, cancelledSent, endedSent, over, secondary, movedDue;
}
@end
@implementation _UIKitTouchState
@end

@interface _UIKitGestureTarget : NSObject {
@public
	__weak id target;
	SEL action;
}
@end
@implementation _UIKitGestureTarget
@end

static void settle(void);

static _UIKitTouchState *stateOf(UITouch *touch)
{
	return objc_getAssociatedObject(touch, kTouchStateKey);
}

static BOOL isTerminal(UIGestureRecognizerState state)
{
	return state == UIGestureRecognizerStateEnded || state == UIGestureRecognizerStateCancelled
	       || state == UIGestureRecognizerStateFailed;
}

static BOOL hasRecognized(UIGestureRecognizerState state)
{
	return state == UIGestureRecognizerStateBegan || state == UIGestureRecognizerStateChanged
	       || state == UIGestureRecognizerStateEnded;
}

@implementation UIGestureRecognizer {
@public
	UIGestureRecognizerState _state;
	UIGestureRecognizerState _pending;     /* a transition waiting on failures; Possible when none */
	NSMutableArray<_UIKitGestureTarget *> *_targets;
	NSHashTable<UIGestureRecognizer *> *_requiresFailureOf;
	NSMutableArray<UITouch *> *_tracked;
	NSTimer *_timer;
	__weak UIView *_view;
	__weak UIWindow *_window;
	CGPoint _windowLocation;
	BOOL _disabled;
	UIKeyModifierFlags _modifierFlags;
	UIEventButtonMask _buttonMask;
}

@synthesize delegate = _delegate;
@synthesize cancelsTouchesInView = _cancelsTouchesInView;
@synthesize delaysTouchesBegan = _delaysTouchesBegan;
@synthesize delaysTouchesEnded = _delaysTouchesEnded;
@synthesize allowedTouchTypes = _allowedTouchTypes;
@synthesize allowedPressTypes = _allowedPressTypes;
@synthesize requiresExclusiveTouchType = _requiresExclusiveTouchType;
@synthesize modifierFlags = _modifierFlags;
@synthesize buttonMask = _buttonMask;
@synthesize name = _name;

/* The defaults were read from a Mac Catalyst process on macOS 27.3. */
- (instancetype)initWithTarget:(id)target action:(SEL)action
{
	if ((self = [super init])) {
		_targets = [[NSMutableArray alloc] init];
		_tracked = [[NSMutableArray alloc] init];
		_requiresFailureOf = [NSHashTable weakObjectsHashTable];
		_cancelsTouchesInView = YES;
		_delaysTouchesEnded = YES;
		_requiresExclusiveTouchType = YES;
		_allowedTouchTypes = @[ @(UITouchTypeDirect), @(UITouchTypeIndirect), @(UITouchTypePencil),
		                        @(UITouchTypeIndirectPointer) ];
		_allowedPressTypes = @[];
		if (target != nil && action != NULL)
			[self addTarget:target action:action];
	}
	return self;
}

- (instancetype)init
{
	return [self initWithTarget:nil action:NULL];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (self != nil)
		UINibDecodeGestureRecognizer(self, coder);
	return [self initWithTarget:nil action:NULL];
}

- (void)addTarget:(id)target action:(SEL)action
{
	if (target == nil || action == NULL)
		return;
	for (_UIKitGestureTarget *entry in _targets)
		if (entry->target == target && entry->action == action)
			return;
	_UIKitGestureTarget *entry = [[_UIKitGestureTarget alloc] init];
	entry->target = target;
	entry->action = action;
	[_targets addObject:entry];
}

/* A nil target or a NULL action matches every target or action. */
- (void)removeTarget:(id)target action:(SEL)action
{
	for (NSInteger i = (NSInteger)[_targets count] - 1; i >= 0; i--) {
		_UIKitGestureTarget *entry = _targets[i];
		if ((target == nil || entry->target == target) && (action == NULL || entry->action == action))
			[_targets removeObjectAtIndex:i];
	}
}

- (void)_sendActions
{
	for (_UIKitGestureTarget *entry in [_targets copy]) {
		id target = entry->target;
		if (target != nil)
			((void (*)(id, SEL, id))objc_msgSend)(target, entry->action, self);
	}
}

- (BOOL)isEnabled { return !_disabled; }

/* Disabling a recognizer in the middle of a gesture cancels it. */
- (void)setEnabled:(BOOL)enabled
{
	_disabled = !enabled;
	if (enabled)
		return;
	_pending = UIGestureRecognizerStatePossible;
	if (_state == UIGestureRecognizerStateBegan || _state == UIGestureRecognizerStateChanged)
		[self setState:UIGestureRecognizerStateCancelled];
	else if (_state == UIGestureRecognizerStatePossible && [sActive containsObject:self])
		[self setState:UIGestureRecognizerStateFailed];
	settle();
}

- (UIView *)view { return _view; }
- (UIView *)_view { return _view; }
- (void)_setView:(UIView *)view { _view = view; }
- (NSMutableArray<UITouch *> *)_touches { return _tracked; }
- (CGPoint)_windowLocation { return _windowLocation; }
- (UIWindow *)_window { return _window; }

- (void)_setWindowLocation:(CGPoint)location window:(UIWindow *)window
{
	_windowLocation = location;
	_window = window;
}

- (BOOL)_acceptsButtonMask:(UIEventButtonMask)mask
{
	return (mask & UIEventButtonMaskSecondary) == 0;
}

- (void)_startTimer:(NSTimeInterval)interval handler:(void (^)(void))handler
{
	[_timer invalidate];
	_timer = [NSTimer timerWithTimeInterval:interval repeats:NO block:^(NSTimer *timer) {
		handler();
		settle();
	}];
	[[NSRunLoop mainRunLoop] addTimer:_timer forMode:NSRunLoopCommonModes];
}

- (void)_cancelTimer
{
	[_timer invalidate];
	_timer = nil;
}

#pragma mark - State

- (UIGestureRecognizerState)state { return _state; }

- (BOOL)_requiresFailureOf:(UIGestureRecognizer *)other
{
	if ([_requiresFailureOf containsObject:other])
		return YES;
	if ([self shouldRequireFailureOfGestureRecognizer:other]
	    || [other shouldBeRequiredToFailByGestureRecognizer:self])
		return YES;
	id<UIGestureRecognizerDelegate> mine = _delegate, theirs = [other delegate];
	if ([mine respondsToSelector:@selector(gestureRecognizer:shouldRequireFailureOfGestureRecognizer:)]
	    && [mine gestureRecognizer:self shouldRequireFailureOfGestureRecognizer:other])
		return YES;
	return [theirs respondsToSelector:@selector(gestureRecognizer:shouldBeRequiredToFailByGestureRecognizer:)]
	       && [theirs gestureRecognizer:other shouldBeRequiredToFailByGestureRecognizer:self];
}

- (BOOL)_simultaneousWith:(UIGestureRecognizer *)other
{
	SEL sel = @selector(gestureRecognizer:shouldRecognizeSimultaneouslyWithGestureRecognizer:);
	id<UIGestureRecognizerDelegate> mine = _delegate, theirs = [other delegate];
	if ([mine respondsToSelector:sel] && [mine gestureRecognizer:self shouldRecognizeSimultaneouslyWithGestureRecognizer:other])
		return YES;
	return [theirs respondsToSelector:sel]
	       && [theirs gestureRecognizer:other shouldRecognizeSimultaneouslyWithGestureRecognizer:self];
}

/* Whether this recognizer, having recognized, keeps the other from doing so. */
- (BOOL)_excludes:(UIGestureRecognizer *)other
{
	return ![self _simultaneousWith:other] && [self canPreventGestureRecognizer:other]
	       && [other canBePreventedByGestureRecognizer:self];
}

- (void)setState:(UIGestureRecognizerState)state
{
	switch (_state) {
	case UIGestureRecognizerStatePossible:
		if (state == UIGestureRecognizerStatePossible)
			return;
		if (state == UIGestureRecognizerStateFailed || state == UIGestureRecognizerStateCancelled) {
			_state = UIGestureRecognizerStateFailed;
			_pending = UIGestureRecognizerStatePossible;
			[self _cancelTimer];
			return;
		}
		[self _recognize:state];
		return;
	case UIGestureRecognizerStateBegan:
	case UIGestureRecognizerStateChanged:
		if (state != UIGestureRecognizerStateChanged && state != UIGestureRecognizerStateEnded
		    && state != UIGestureRecognizerStateCancelled)
			return;
		_state = state;
		[self _sendActions];
		return;
	default:
		/* Only -reset leaves a terminal state. */
		return;
	}
}

/* The transition out of Possible into Began or Recognized. */
- (void)_recognize:(UIGestureRecognizerState)state
{
	if (state != UIGestureRecognizerStateBegan && state != UIGestureRecognizerStateEnded)
		return;
	for (UIGestureRecognizer *other in [sActive copy]) {
		if (other == self || ![self _requiresFailureOf:other])
			continue;
		if (other->_state == UIGestureRecognizerStatePossible) {
			_pending = state;
			return;
		}
		if (hasRecognized(other->_state)) {
			[self setState:UIGestureRecognizerStateFailed];
			return;
		}
	}
	_pending = UIGestureRecognizerStatePossible;
	for (UIGestureRecognizer *other in sActive) {
		if (other != self && hasRecognized(other->_state) && [other _excludes:self]) {
			[self setState:UIGestureRecognizerStateFailed];
			return;
		}
	}
	id<UIGestureRecognizerDelegate> delegate = _delegate;
	UIView *view = _view;
	if (([delegate respondsToSelector:@selector(gestureRecognizerShouldBegin:)]
	     && ![delegate gestureRecognizerShouldBegin:self])
	    || (view != nil && ![view gestureRecognizerShouldBegin:self])) {
		[self setState:UIGestureRecognizerStateFailed];
		return;
	}
	_state = state;
	[self _cancelTimer];
	for (UIGestureRecognizer *other in [sActive copy])
		if (other != self && other->_state == UIGestureRecognizerStatePossible && [self _excludes:other])
			[other setState:UIGestureRecognizerStateFailed];
	[self _sendActions];
}

- (void)reset
{
}

- (void)_finishSequence
{
	[self _cancelTimer];
	_state = _pending = UIGestureRecognizerStatePossible;
	[self reset];
	[_tracked removeAllObjects];
}

#pragma mark - Subclass points

- (void)ignoreTouch:(UITouch *)touch forEvent:(UIEvent *)event
{
	[_tracked removeObjectIdenticalTo:touch];
	_UIKitTouchState *state = stateOf(touch);
	[state->recognizers removeObjectIdenticalTo:self];
}

- (void)ignorePress:(UIPress *)button forEvent:(UIPressesEvent *)event {}
- (BOOL)canPreventGestureRecognizer:(UIGestureRecognizer *)prevented { return YES; }
- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer *)preventing { return YES; }
- (BOOL)shouldRequireFailureOfGestureRecognizer:(UIGestureRecognizer *)other { return NO; }
- (BOOL)shouldBeRequiredToFailByGestureRecognizer:(UIGestureRecognizer *)other { return NO; }
- (BOOL)shouldReceiveEvent:(UIEvent *)event { return YES; }
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}
- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event {}

- (void)requireGestureRecognizerToFail:(UIGestureRecognizer *)other
{
	if (other != nil && other != self)
		[_requiresFailureOf addObject:other];
}

#pragma mark - Location

/* The centroid of the touches, or the last reported location. */
- (CGPoint)locationInView:(UIView *)view
{
	CGPoint point = _windowLocation;
	UIWindow *window = _window;
	NSUInteger count = [_tracked count];
	if (count > 0) {
		window = [_tracked[0] window];
		point = CGPointZero;
		for (UITouch *touch in _tracked) {
			CGPoint each = [touch locationInView:nil];
			point.x += each.x / count;
			point.y += each.y / count;
		}
	}
	return view != nil ? [view convertPoint:point fromView:window] : point;
}

- (NSUInteger)numberOfTouches
{
	return [_tracked count];
}

- (CGPoint)locationOfTouch:(NSUInteger)index inView:(UIView *)view
{
	return index < [_tracked count] ? [_tracked[index] locationInView:view] : CGPointZero;
}

@end

#pragma mark - UIView

@implementation UIView (UIViewGestureRecognizers)

- (NSArray *)gestureRecognizers
{
	return [objc_getAssociatedObject(self, kRecognizersKey) copy];
}

- (void)setGestureRecognizers:(NSArray *)recognizers
{
	for (UIGestureRecognizer *each in [self gestureRecognizers])
		[self removeGestureRecognizer:each];
	for (UIGestureRecognizer *each in recognizers)
		[self addGestureRecognizer:each];
}

- (void)addGestureRecognizer:(UIGestureRecognizer *)recognizer
{
	if (recognizer == nil || [recognizer view] == self)
		return;
	[[recognizer view] removeGestureRecognizer:recognizer];
	NSMutableArray *list = objc_getAssociatedObject(self, kRecognizersKey);
	if (list == nil) {
		list = [NSMutableArray array];
		objc_setAssociatedObject(self, kRecognizersKey, list, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	[list addObject:recognizer];
	[recognizer _setView:self];
}

- (void)removeGestureRecognizer:(UIGestureRecognizer *)recognizer
{
	NSMutableArray *list = objc_getAssociatedObject(self, kRecognizersKey);
	if (![list containsObject:recognizer])
		return;
	UIGestureRecognizer *retained = recognizer;
	if ([retained state] == UIGestureRecognizerStateBegan || [retained state] == UIGestureRecognizerStateChanged)
		[retained setState:UIGestureRecognizerStateCancelled];
	[retained _finishSequence];
	[retained _setView:nil];
	[sActive removeObjectIdenticalTo:retained];
	[list removeObjectIdenticalTo:retained];
}

- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)recognizer
{
	return YES;
}

@end

#pragma mark - Gesture environment

/* "Default control actions prevent overlapping gesture recognizer behavior":
 * a one-finger single tap on one of these controls goes to the control, not to
 * a tap recognizer of an ancestor (Apple's Event Handling Guide). */
static BOOL controlKeepsTap(UIView *hitView, UIGestureRecognizer *recognizer)
{
	if (![recognizer isKindOfClass:[UITapGestureRecognizer class]])
		return NO;
	UITapGestureRecognizer *tap = (UITapGestureRecognizer *)recognizer;
	if ([tap numberOfTapsRequired] != 1 || [tap numberOfTouchesRequired] != 1 || [recognizer view] == hitView)
		return NO;
	for (NSString *name in @[ @"UIButton", @"UISwitch", @"UIStepper", @"UISegmentedControl", @"UIPageControl" ]) {
		Class cls = NSClassFromString(name);
		if (cls != Nil && [hitView isKindOfClass:cls])
			return [hitView isDescendantOfView:[recognizer view]];
	}
	return NO;
}

static NSMutableArray<UIGestureRecognizer *> *collect(UITouch *touch, UIEvent *event, BOOL secondary)
{
	NSMutableArray *result = [NSMutableArray array];
	UIEventButtonMask mask = secondary ? UIEventButtonMaskSecondary : UIEventButtonMaskPrimary;
	for (UIView *view = [touch view]; view != nil; view = [view superview]) {
		for (UIGestureRecognizer *each in [view gestureRecognizers]) {
			if (![each isEnabled] || isTerminal([each state]) || ![each _acceptsButtonMask:mask]
			    || controlKeepsTap([touch view], each)
			    || ![[each allowedTouchTypes] containsObject:@([touch type])])
				continue;
			id<UIGestureRecognizerDelegate> delegate = [each delegate];
			if (![each shouldReceiveEvent:event])
				continue;
			if ([delegate respondsToSelector:@selector(gestureRecognizer:shouldReceiveEvent:)]
			    && ![delegate gestureRecognizer:each shouldReceiveEvent:event])
				continue;
			if ([delegate respondsToSelector:@selector(gestureRecognizer:shouldReceiveTouch:)]
			    && ![delegate gestureRecognizer:each shouldReceiveTouch:touch])
				continue;
			[result addObject:each];
		}
	}
	return result;
}

/* Sends what is due to the touch's view.  Returns YES when nothing further
 * will be owed. */
static BOOL deliverToView(UITouch *touch, _UIKitTouchState *state)
{
	UIView *view = [touch view];
	if (view == nil || state->secondary)
		return state->over;
	BOOL cancel = NO, delayBegan = NO, delayEnded = NO;
	for (UIGestureRecognizer *each in state->recognizers) {
		UIGestureRecognizerState s = [each state];
		if (hasRecognized(s) && [each cancelsTouchesInView])
			cancel = YES;
		if (s == UIGestureRecognizerStatePossible) {
			delayBegan |= [each delaysTouchesBegan];
			delayEnded |= [each delaysTouchesEnded];
		}
	}
	NSSet *touches = [NSSet setWithObject:touch];
	UIEvent *event = state->event;
	if (cancel) {
		/* A view that has not heard of the touch yet never does. */
		BOOL tell = state->beganSent && !state->cancelledSent && !state->endedSent;
		state->beganSent = state->cancelledSent = YES;
		if (tell) {
			UITouchPhase phase = [touch phase];
			[touch _setPhase:UITouchPhaseCancelled];
			[view touchesCancelled:touches withEvent:event];
			[touch _setPhase:phase];
		}
		return state->over;
	}
	if (state->cancelledSent || state->endedSent)
		return state->over;
	if (!state->beganSent) {
		if (delayBegan)
			return NO;
		state->beganSent = YES;
		UITouchPhase phase = [touch phase];
		[touch _setPhase:UITouchPhaseBegan];
		[view touchesBegan:touches withEvent:event];
		[touch _setPhase:phase];
	}
	switch ([touch phase]) {
	case UITouchPhaseMoved:
		if (state->movedDue) {
			state->movedDue = NO;
			[view touchesMoved:touches withEvent:event];
		}
		return NO;
	case UITouchPhaseEnded:
		if (delayEnded)
			return NO;
		state->endedSent = YES;
		[view touchesEnded:touches withEvent:event];
		return YES;
	case UITouchPhaseCancelled:
		state->cancelledSent = YES;
		[view touchesCancelled:touches withEvent:event];
		return YES;
	default:
		return NO;
	}
}

/* After any change: lets waiting recognizers proceed, settles the views and
 * resets finished recognizers. */
static void settle(void)
{
	if (sSettling)
		return;
	sSettling = YES;
	BOOL changed = YES;
	while (changed) {
		changed = NO;
		for (UIGestureRecognizer *each in [sActive copy]) {
			if (each->_state != UIGestureRecognizerStatePossible)
				continue;
			if (each->_pending != UIGestureRecognizerStatePossible) {
				[each _recognize:each->_pending];
				changed |= each->_state != UIGestureRecognizerStatePossible;
			}
		}
	}
	for (UITouch *touch in [sTouches copy])
		if (deliverToView(touch, stateOf(touch)))
			[sTouches removeObjectIdenticalTo:touch];
	/* A sequence ends for a recognizer once it is in a terminal state and
	 * none of its touches is still down. */
	for (UIGestureRecognizer *each in [sActive copy]) {
		if (!isTerminal(each->_state))
			continue;
		BOOL live = NO;
		for (UITouch *touch in each->_tracked)
			live |= [touch phase] != UITouchPhaseEnded && [touch phase] != UITouchPhaseCancelled;
		BOOL waitedOn = NO;
		for (UIGestureRecognizer *other in sActive)
			waitedOn |= other->_state == UIGestureRecognizerStatePossible && [other _requiresFailureOf:each];
		if (!live && !waitedOn) {
			[sActive removeObjectIdenticalTo:each];
			[each _finishSequence];
		}
	}
	sSettling = NO;
}

void _UIKitGestureSendTouchEvent(UIWindow *window, UIEvent *event)
{
	if (sActive == nil) {
		sActive = [[NSMutableArray alloc] init];
		sTouches = [[NSMutableArray alloc] init];
	}
	BOOL secondary = ([event buttonMask] & UIEventButtonMaskSecondary) != 0;
	NSArray<UITouch *> *touches = [[event touchesForWindow:window] allObjects];
	for (UITouch *touch in touches) {
		_UIKitTouchState *state = stateOf(touch);
		UITouchPhase phase = [touch phase];
		if (phase == UITouchPhaseBegan) {
			state = [[_UIKitTouchState alloc] init];
			state->secondary = secondary;
			state->recognizers = collect(touch, event, secondary);
			objc_setAssociatedObject(touch, kTouchStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
			[sTouches addObject:touch];
			for (UIGestureRecognizer *each in state->recognizers) {
				if (![sActive containsObject:each])
					[sActive addObject:each];
				for (UITouch *old in [each->_tracked copy])
					if (old == touch || [old phase] == UITouchPhaseEnded || [old phase] == UITouchPhaseCancelled)
						[each->_tracked removeObjectIdenticalTo:old];
				[each->_tracked addObject:touch];
			}
		}
		if (state == nil)
			continue;
		state->event = event;
		state->movedDue = phase == UITouchPhaseMoved;
		state->over = phase == UITouchPhaseEnded || phase == UITouchPhaseCancelled;
		NSSet *set = [NSSet setWithObject:touch];
		for (UIGestureRecognizer *each in [state->recognizers copy]) {
			if (isTerminal(each->_state))
				continue;
			[each _setWindowLocation:[touch locationInView:nil] window:window];
			each->_modifierFlags = [event modifierFlags];
			each->_buttonMask = [event buttonMask];
			switch (phase) {
			case UITouchPhaseBegan: [each touchesBegan:set withEvent:event]; break;
			case UITouchPhaseMoved: [each touchesMoved:set withEvent:event]; break;
			case UITouchPhaseEnded: [each touchesEnded:set withEvent:event]; break;
			case UITouchPhaseCancelled: [each touchesCancelled:set withEvent:event]; break;
			default: break;
			}
			if (phase == UITouchPhaseCancelled && !isTerminal(each->_state))
				[each setState:each->_state == UIGestureRecognizerStatePossible
				                   ? UIGestureRecognizerStateFailed : UIGestureRecognizerStateCancelled];
		}
	}
	settle();
}
