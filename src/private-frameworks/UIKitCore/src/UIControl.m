#import <UIKit/UIControl.h>
#import <Foundation/NSArray.h>
#import <Foundation/NSException.h>
#import <Foundation/NSNull.h>
#import "UIKitPrivate.h"
#import <objc/message.h>
#import "UIKitNibCoding.h"

// One registered target/action pair and the events it responds to.  The target is
// not retained (rung 3: addTarget page, "The control does not retain the object in
// the target parameter"); it is weak, and _chain marks the nil target that stands
// for a responder-chain search, so a target that has gone away is skipped, not
// confused with the chain.
@interface DarlingUIControlAction : NSObject {
@public
	__weak id target;
	BOOL chain;
	SEL action;
	UIControlEvents events;
}
@end

@implementation DarlingUIControlAction
@end

// A registration whose weak target has been released can never be delivered, so
// it must not merge a later registration or keep reporting its events.
static void DarlingUIControlPruneDead(NSMutableArray *actions)
{
	for (NSInteger i = (NSInteger)[actions count] - 1; i >= 0; i--) {
		DarlingUIControlAction *entry = [actions objectAtIndex:i];
		if (!entry->chain && entry->target == nil)
			[actions removeObjectAtIndex:i];
	}
}

@implementation UIControl

- (instancetype)initWithFrame:(CGRect)frame
{
	self = [super initWithFrame:frame];
	if (self != nil)
		_uiActions = [[NSMutableArray alloc] init];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [super initWithCoder:coder];
	if (self != nil)
		_uiActions = [[NSMutableArray alloc] init];
	if (self != nil)
		UINibDecodeControl(self, coder);
	return self;
}

// Rung 3 (state page): bitmask of UIControlState; enabled NO adds Disabled, and
// likewise Selected and Highlighted for the other two properties.  Enabled
// defaults to YES, selected and highlighted to NO (isenabled, isselected,
// ishighlighted pages), so the ivar for enabled is stored inverted.
- (UIControlState)state
{
	UIControlState state = UIControlStateNormal;
	if (_uiHighlighted) state |= UIControlStateHighlighted;
	if (_uiDisabled) state |= UIControlStateDisabled;
	if (_uiSelected) state |= UIControlStateSelected;
	return state;
}

- (BOOL)isEnabled { return !_uiDisabled; }
- (void)setEnabled:(BOOL)enabled { _uiDisabled = !enabled; }
- (BOOL)isSelected { return _uiSelected; }
- (void)setSelected:(BOOL)selected { _uiSelected = selected; }
- (BOOL)isHighlighted { return _uiHighlighted; }
- (void)setHighlighted:(BOOL)highlighted { _uiHighlighted = highlighted; }

- (void)addTarget:(id)target action:(SEL)action forControlEvents:(UIControlEvents)controlEvents
{
	// A NULL action registers nothing and does not raise (observed on macOS 26.7.3 under Mac Catalyst).
	if (action == NULL)
		return;
	// Rung 6: registering zero events has nothing to deliver, so no record is made
	// (the page only says that 0 does not stop delivery to an existing registration).
	if (controlEvents == 0)
		return;
	DarlingUIControlPruneDead(_uiActions);
	// Rung 3: calling again with the same target and action is safe; the events accumulate.
	// A nil target is the responder chain and only merges with another chain entry.
	for (DarlingUIControlAction *entry in _uiActions) {
		if (entry->chain == (target == nil) && entry->target == target && entry->action == action) {
			entry->events |= controlEvents;
			return;
		}
	}
	DarlingUIControlAction *entry = [[DarlingUIControlAction alloc] init];
	entry->target = target;
	entry->chain = (target == nil);
	entry->action = action;
	entry->events = controlEvents;
	[_uiActions addObject:entry];
}

// Rung 3 (removetarget page): the action argument is not considered; a nil target
// matches every target.  A registration left with no events is dropped.
- (void)removeTarget:(id)target action:(SEL)action forControlEvents:(UIControlEvents)controlEvents
{
	NSMutableArray *kept = [[NSMutableArray alloc] init];
	for (DarlingUIControlAction *entry in _uiActions) {
		if (target == nil || entry->target == target)
			entry->events &= ~controlEvents;
		if (entry->events != 0)
			[kept addObject:entry];
	}
	_uiActions = kept;
}

- (NSSet *)allTargets
{
	DarlingUIControlPruneDead(_uiActions);
	NSMutableSet *targets = [[NSMutableSet alloc] init];
	for (DarlingUIControlAction *entry in _uiActions) {
		id target = entry->target;
		if (entry->chain)
			[targets addObject:[NSNull null]];
		else if (target != nil)
			[targets addObject:target];
	}
	return targets;
}

- (NSArray<NSString *> *)actionsForTarget:(id)target forControlEvent:(UIControlEvents)controlEvent
{
	DarlingUIControlPruneDead(_uiActions);
	NSMutableArray *names = [[NSMutableArray alloc] init];
	for (DarlingUIControlAction *entry in _uiActions) {
		BOOL matches = target == nil ? entry->chain : entry->target == target;
		if (matches && (entry->events & controlEvent) != 0)
			[names addObject:NSStringFromSelector(entry->action)];
	}
	return names.count != 0 ? names : nil;
}

- (UIControlEvents)allControlEvents
{
	DarlingUIControlPruneDead(_uiActions);
	UIControlEvents all = 0;
	for (DarlingUIControlAction *entry in _uiActions)
		all |= entry->events;
	return all;
}

// Rung 3 (sendactions page): iterates the registered targets and actions and calls
// the action of each one associated with an event in controlEvents.  Rung 3
// (sendaction(_:to:for:) page): a nil target means the responder chain is searched,
// and a nil event is allowed for programmatic calls.  Rung 6: the control is the
// sender; the chain is searched from the control because the pages say nothing about
// the starting point; the iteration is over a snapshot so actions may change
// registrations.
- (void)sendActionsForControlEvents:(UIControlEvents)controlEvents
{
	[self _sendActionsForControlEvents:controlEvents withEvent:nil];
}

- (void)_sendActionsForControlEvents:(UIControlEvents)controlEvents withEvent:(UIEvent *)event
{
	for (DarlingUIControlAction *entry in [_uiActions copy]) {
		if ((entry->events & controlEvents) == 0)
			continue;
		id target = entry->target;
		if (!entry->chain && target == nil)
			continue;
		[self sendAction:entry->action to:entry->chain ? nil : target forEvent:event];
	}
}

/* Actions go through the application, which searches the responder chain for
 * a nil target. */
- (void)sendAction:(SEL)action to:(id)target forEvent:(UIEvent *)event
{
	[[UIApplication sharedApplication] sendAction:action to:target from:self forEvent:event];
}

#pragma mark - Tracking

- (BOOL)isTracking
{
	return _uiTracking;
}

- (BOOL)isTouchInside
{
	return _uiTouchInside;
}

- (BOOL)beginTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	return YES;
}

- (BOOL)continueTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
	return YES;
}

- (void)endTrackingWithTouch:(UITouch *)touch withEvent:(UIEvent *)event
{
}

- (void)cancelTrackingWithEvent:(UIEvent *)event
{
}

/* A touch that begins in an enabled control highlights it and sends Touch
 * Down; moving sends the drag events and follows the inside state with the
 * highlight; lifting sends Touch Up Inside or Outside. */
- (void)touchesBegan:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UITouch *touch = [touches anyObject];
	if (![self isEnabled])
		return;
	_uiTouchInside = YES;
	_uiTracking = [self beginTrackingWithTouch:touch withEvent:event];
	[self setHighlighted:YES];
	UIControlEvents events = UIControlEventTouchDown;
	if ([touch tapCount] > 1)
		events |= UIControlEventTouchDownRepeat;
	[self _sendActionsForControlEvents:events withEvent:event];
}

- (void)touchesMoved:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UITouch *touch = [touches anyObject];
	if (![self isEnabled])
		return;
	BOOL wasInside = _uiTouchInside;
	_uiTouchInside = [self pointInside:[touch locationInView:self] withEvent:event];
	[self setHighlighted:_uiTouchInside];
	if (_uiTracking)
		_uiTracking = [self continueTrackingWithTouch:touch withEvent:event];
	UIControlEvents events = _uiTouchInside ? UIControlEventTouchDragInside : UIControlEventTouchDragOutside;
	if (wasInside != _uiTouchInside)
		events |= _uiTouchInside ? UIControlEventTouchDragEnter : UIControlEventTouchDragExit;
	[self _sendActionsForControlEvents:events withEvent:event];
}

- (void)touchesEnded:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	UITouch *touch = [touches anyObject];
	if (![self isEnabled])
		return;
	_uiTouchInside = [self pointInside:[touch locationInView:self] withEvent:event];
	[self setHighlighted:NO];
	if (_uiTracking)
		[self endTrackingWithTouch:touch withEvent:event];
	_uiTracking = NO;
	UIControlEvents events = _uiTouchInside ? UIControlEventTouchUpInside : UIControlEventTouchUpOutside;
	[self _sendActionsForControlEvents:events withEvent:event];
	_uiTouchInside = NO;
}

- (void)touchesCancelled:(NSSet<UITouch *> *)touches withEvent:(UIEvent *)event
{
	if (![self isEnabled])
		return;
	[self setHighlighted:NO];
	if (_uiTracking)
		[self cancelTrackingWithEvent:event];
	_uiTracking = NO;
	_uiTouchInside = NO;
	[self _sendActionsForControlEvents:UIControlEventTouchCancel withEvent:event];
}

@end

@implementation UIControl (UIKitHandlers)

/* The names of the actions registered for this target and event, or nil. */
- (NSArray<NSString *> *)actionsForTarget:(id)target forControlEvent:(UIControlEvents)controlEvent
{
	DarlingUIControlPruneDead(_uiActions);
	NSMutableArray *actions = [NSMutableArray array];
	for (DarlingUIControlAction *entry in _uiActions) {
		if (entry->target == target && (entry->events & controlEvent) != 0)
			[actions addObject:NSStringFromSelector(entry->action)];
	}
	return actions.count ? actions : nil;
}

- (void)enumerateEventHandlers:(void (NS_NOESCAPE ^)(id, id, SEL, UIControlEvents, BOOL *))iterator
{
	DarlingUIControlPruneDead(_uiActions);
	BOOL stop = NO;
	for (DarlingUIControlAction *entry in [_uiActions copy]) {
		iterator(nil, entry->target, entry->action, entry->events, &stop);
		if (stop)
			return;
	}
}

@end
