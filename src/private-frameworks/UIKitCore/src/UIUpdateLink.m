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
#import <objc/message.h>

/* The phases in the order an update runs them. */
enum { PhaseAfterScheduled, PhaseBeforeEvents, PhaseAfterEvents, PhaseBeforeDisplayLink, PhaseAfterDisplayLink,
	PhaseBeforeCommit, PhaseAfterCommit, PhaseBeforeLowEvents, PhaseAfterLowEvents, PhaseBeforeLowCommit,
	PhaseAfterLowCommit, PhaseAfterComplete, PhaseCount };

@interface UIUpdateActionPhase () {
@public
	NSUInteger _order;
}
@end

@implementation UIUpdateActionPhase

+ (instancetype)_phase:(NSUInteger)order
{
	static UIUpdateActionPhase *phases[PhaseCount];
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		for (NSUInteger i = 0; i < PhaseCount; i++) {
			phases[i] = class_createInstance([UIUpdateActionPhase class], 0);
			phases[i]->_order = i;
		}
	});
	return phases[order];
}

+ (UIUpdateActionPhase *)afterUpdateScheduled { return [self _phase:PhaseAfterScheduled]; }
+ (UIUpdateActionPhase *)beforeEventDispatch { return [self _phase:PhaseBeforeEvents]; }
+ (UIUpdateActionPhase *)afterEventDispatch { return [self _phase:PhaseAfterEvents]; }
+ (UIUpdateActionPhase *)beforeCADisplayLinkDispatch { return [self _phase:PhaseBeforeDisplayLink]; }
+ (UIUpdateActionPhase *)afterCADisplayLinkDispatch { return [self _phase:PhaseAfterDisplayLink]; }
+ (UIUpdateActionPhase *)beforeCATransactionCommit { return [self _phase:PhaseBeforeCommit]; }
+ (UIUpdateActionPhase *)afterCATransactionCommit { return [self _phase:PhaseAfterCommit]; }
+ (UIUpdateActionPhase *)beforeLowLatencyEventDispatch { return [self _phase:PhaseBeforeLowEvents]; }
+ (UIUpdateActionPhase *)afterLowLatencyEventDispatch { return [self _phase:PhaseAfterLowEvents]; }
+ (UIUpdateActionPhase *)beforeLowLatencyCATransactionCommit { return [self _phase:PhaseBeforeLowCommit]; }
+ (UIUpdateActionPhase *)afterLowLatencyCATransactionCommit { return [self _phase:PhaseAfterLowCommit]; }
+ (UIUpdateActionPhase *)afterUpdateComplete { return [self _phase:PhaseAfterComplete]; }

@end

@interface UIUpdateInfo () {
@public
	NSTimeInterval _model, _deadline;
}
@end

/* The update being run, on the main thread. */
static UIUpdateInfo *currentInfo;

@implementation UIUpdateInfo
+ (instancetype)currentUpdateInfoForWindowScene:(UIWindowScene *)scene { return currentInfo; }
+ (instancetype)currentUpdateInfoForView:(UIView *)view { return currentInfo; }
- (NSTimeInterval)modelTime { return _model; }
- (NSTimeInterval)completionDeadlineTime { return _deadline; }
- (NSTimeInterval)estimatedPresentationTime { return _deadline; }
- (BOOL)isImmediatePresentationExpected { return NO; }
- (BOOL)isLowLatencyEventDispatchConfirmed { return NO; }
- (BOOL)isPerformingLowLatencyPhases { return NO; }
@end

@interface _UIUpdateAction : NSObject {
@public
	NSUInteger order;
	void (^handler)(UIUpdateLink *, UIUpdateInfo *);
	__weak id target;
	SEL selector;
}
@end
@implementation _UIUpdateAction
@end

/* CADisplayLink retains its target: this keeps the link from retaining itself. */
@interface _UIUpdateTicker : NSObject {
@public
	__weak UIUpdateLink *link;
	CADisplayLink *displayLink;
}
- (void)tick:(CADisplayLink *)sender;
@end

@interface UIUpdateLink () {
	__weak UIView *_view;
	__weak UIWindowScene *_scene;
	BOOL _forView;
	BOOL _enabled;
	BOOL _continuous;
	BOOL _lowLatency;
	BOOL _immediate;
	CAFrameRateRange _range;
	NSMutableArray<_UIUpdateAction *> *_actions;
	_UIUpdateTicker *_ticker;
	UIUpdateInfo *_info;
}
- (void)_update:(CADisplayLink *)sender;
@end

@implementation _UIUpdateTicker
- (void)tick:(CADisplayLink *)sender
{
	UIUpdateLink *strong = link;
	if (strong == nil)
		[sender invalidate];
	else
		[strong _update:sender];
}
@end

@implementation UIUpdateLink

- (instancetype)_initWithView:(UIView *)view scene:(UIWindowScene *)scene
{
	if ((self = [super init])) {
		_view = view;
		_scene = scene;
		_forView = view != nil;
		_actions = [NSMutableArray array];
		_ticker = [[_UIUpdateTicker alloc] init];
		_ticker->link = self;
		_ticker->displayLink = [CADisplayLink displayLinkWithTarget:_ticker selector:@selector(tick:)];
		[_ticker->displayLink setPaused:YES];
		[_ticker->displayLink addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
		self.enabled = YES;
	}
	return self;
}

- (void)dealloc
{
	[_ticker->displayLink invalidate];
}

+ (UIUpdateLink *)updateLinkForWindowScene:(UIWindowScene *)windowScene
{
	return [[self alloc] _initWithView:nil scene:windowScene];
}

+ (UIUpdateLink *)updateLinkForView:(UIView *)view { return [[self alloc] _initWithView:view scene:nil]; }

- (void)addActionToPhase:(UIUpdateActionPhase *)phase handler:(void (^)(UIUpdateLink *, UIUpdateInfo *))handler
{
	_UIUpdateAction *action = [[_UIUpdateAction alloc] init];
	action->order = phase->_order;
	action->handler = [handler copy];
	[_actions addObject:action];
}

- (void)addActionToPhase:(UIUpdateActionPhase *)phase target:(id)target selector:(SEL)selector
{
	_UIUpdateAction *action = [[_UIUpdateAction alloc] init];
	action->order = phase->_order;
	action->target = target;
	action->selector = selector;
	[_actions addObject:action];
}

- (BOOL)isEnabled { return _enabled; }

- (void)setEnabled:(BOOL)enabled
{
	_enabled = enabled;
	[_ticker->displayLink setPaused:!enabled];
}

- (BOOL)requiresContinuousUpdates { return _continuous; }
- (void)setRequiresContinuousUpdates:(BOOL)value { _continuous = value; }
- (BOOL)wantsLowLatencyEventDispatch { return _lowLatency; }
- (void)setWantsLowLatencyEventDispatch:(BOOL)value { _lowLatency = value; }
- (BOOL)wantsImmediatePresentation { return _immediate; }
- (void)setWantsImmediatePresentation:(BOOL)value { _immediate = value; }
- (CAFrameRateRange)preferredFrameRateRange { return _range; }
- (void)setPreferredFrameRateRange:(CAFrameRateRange)range
{
	_range = range;
	[_ticker->displayLink setPreferredFramesPerSecond:(NSInteger)range.preferred];
}

- (UIUpdateInfo *)currentUpdateInfo { return _info; }

- (void)_update:(CADisplayLink *)sender
{
	if (_forView && [_view window] == nil)
		return;
	UIUpdateInfo *info = class_createInstance([UIUpdateInfo class], 0);
	info->_model = [sender timestamp];
	info->_deadline = [sender targetTimestamp];
	_info = currentInfo = info;
	for (NSUInteger phase = 0; phase < PhaseCount; phase++)
		for (_UIUpdateAction *action in [_actions copy]) {
			if (action->order != phase || !_enabled)
				continue;
			id target = action->target;
			if (action->handler != nil)
				action->handler(self, info);
			else if (target != nil)
				((void (*)(id, SEL, id, id))objc_msgSend)(target, action->selector, self, info);
		}
	_info = currentInfo = nil;
}

@end

@implementation UIUpdateLink (Convenience)

/* The default phase is the one before the display links of the update. */
- (void)addActionWithHandler:(void (^)(UIUpdateLink *, UIUpdateInfo *))handler
{
	[self addActionToPhase:[UIUpdateActionPhase beforeCADisplayLinkDispatch] handler:handler];
}

- (void)addActionWithTarget:(id)target selector:(SEL)selector
{
	[self addActionToPhase:[UIUpdateActionPhase beforeCADisplayLinkDispatch] target:target selector:selector];
}

+ (UIUpdateLink *)updateLinkForWindowScene:(UIWindowScene *)scene actionHandler:(void (^)(UIUpdateLink *, UIUpdateInfo *))handler
{
	UIUpdateLink *link = [self updateLinkForWindowScene:scene];
	[link addActionWithHandler:handler];
	return link;
}

+ (UIUpdateLink *)updateLinkForWindowScene:(UIWindowScene *)scene actionTarget:(id)target selector:(SEL)selector
{
	UIUpdateLink *link = [self updateLinkForWindowScene:scene];
	[link addActionWithTarget:target selector:selector];
	return link;
}

+ (UIUpdateLink *)updateLinkForView:(UIView *)view actionHandler:(void (^)(UIUpdateLink *, UIUpdateInfo *))handler
{
	UIUpdateLink *link = [self updateLinkForView:view];
	[link addActionWithHandler:handler];
	return link;
}

+ (UIUpdateLink *)updateLinkForView:(UIView *)view actionTarget:(id)target selector:(SEL)selector
{
	UIUpdateLink *link = [self updateLinkForView:view];
	[link addActionWithTarget:target selector:selector];
	return link;
}

@end
