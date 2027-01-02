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
#import <UIKit/UITextInput.h>
#import "UIGestureRecognizerPrivate.h"
#import "UIInputPrivate.h"
#import <objc/runtime.h>

/* The content size of a scene's native window when its first window has no
 * size of its own.  UIKit documents no default; this is Darling's choice. */
static const CGSize defaultSceneSize = { 1024, 768 };

/* Darling's own, not Apple's: says per touch whether a view follows it. Asked when a drag starts, before the touch's
 * phase and location are updated; the view may not have seen the touch yet and then decides from the touch itself.
 * Only Mac Catalyst programs are asked: in an iOS program an override of touchesMoved:withEvent: always keeps the drag. */
@interface UIView (DarlingWindowDrag)
- (BOOL)_darlingFollowsTouch:(UITouch *)touch;
@end

@implementation UIWindowScene {
	NSMutableArray<UIWindow *> *_windows;
	UIMHHostWindow *_host;
	__weak UIWindow *_keyWindow;
	UITouch *_activeTouch;
	BOOL _touchMayDragWindow;
	NSHashTable<UIScrollView *> *_scrolledUnderToolbar;
	BOOL _secondaryTouch;
}

- (instancetype)initWithSession:(UISceneSession *)session connectionOptions:(UISceneConnectionOptions *)connectionOptions
{
	if ((self = [super initWithSession:session connectionOptions:connectionOptions]))
		_windows = [[NSMutableArray alloc] init];
	return self;
}

- (void)dealloc
{
	[_host setClient:nil];
	[_host close];
}

- (UIScreen *)screen
{
	NSArray<UIScreen *> *screens = [UIScreen screens];
	NSUInteger index = _host != nil ? [_host displayIndex] : 0;
	return index < [screens count] ? screens[index] : [UIScreen mainScreen];
}

- (NSArray<UIWindow *> *)windows
{
	return [_windows copy];
}

- (UIWindow *)keyWindow
{
	return _keyWindow;
}

- (UIMHHostWindow *)_hostWindow
{
	return _host;
}

- (void)setTitle:(NSString *)title
{
	[super setTitle:title];
	[_host setTitle:[self title]];
}

- (void)_addWindow:(UIWindow *)window
{
	if ([_windows indexOfObjectIdenticalTo:window] == NSNotFound)
		[_windows addObject:window];
	if (![window isHidden])
		[self _windowDidChangeVisibility:window];
}

- (void)_removeWindow:(UIWindow *)window
{
	[[window layer] removeFromSuperlayer];
	[_windows removeObjectIdenticalTo:window];
	if (_keyWindow == window)
		_keyWindow = nil;
}

/* The native window is created when the scene first shows a window. */
- (UIMHHostWindow *)_ensureHost:(UIWindow *)firstWindow
{
	if (_host == nil) {
		CGSize size = [firstWindow bounds].size;
		if (size.width <= 0 || size.height <= 0)
			size = defaultSceneSize;
		_host = [[UIMHHostWindow alloc] initWithContentSize:size client:self];
		NSString *title = [super title];
		if ([title length] > 0)
			[_host setTitle:title];
		[self _hostWasCreated];
	}
	return _host;
}

/* Visible windows are sublayers of the native window's root layer, ordered
 * by window level, and fill the scene. */
- (void)_windowDidChangeVisibility:(UIWindow *)window
{
	if ([window isHidden]) {
		[[window layer] removeFromSuperlayer];
		if (_keyWindow == window)
			_keyWindow = nil;
		return;
	}
	UIMHHostWindow *host = [self _ensureHost:window];
	CALayer *root = [host rootLayer];
	[[window layer] removeFromSuperlayer];
	/* Below the lowest shown window of a higher level, else on top. */
	UIWindow *above = nil;
	for (UIWindow *other in _windows) {
		if (other == window || [other isHidden] || [[other layer] superlayer] != root
		    || [other windowLevel] <= [window windowLevel])
			continue;
		if (above == nil || [other windowLevel] < [above windowLevel])
			above = other;
	}
	if (above != nil)
		[root insertSublayer:[window layer] below:[above layer]];
	else
		[root addSublayer:[window layer]];
	[window _setHostTopInset:[host topInset]];
	[window _hostDidResize:[host contentSize]];
	if (![host isVisible])
		[host orderFront];
}

- (void)_makeKeyWindow:(UIWindow *)window
{
	UIWindow *old = _keyWindow;
	if (old == window)
		return;
	_keyWindow = window;
	if (old != nil)
		[old resignKeyWindow];
	[window becomeKeyWindow];
	[[self _ensureHost:window] makeKeyAndOrderFront];
}

/* The topmost visible window. */
- (UIWindow *)_frontWindow
{
	UIWindow *front = nil;
	for (UIWindow *window in _windows)
		if (![window isHidden] && (front == nil || [window windowLevel] >= [front windowLevel]))
			front = window;
	return front;
}

#pragma mark - UIMHHostWindowClient

- (void)hostWindow:(UIMHHostWindow *)window didResizeTo:(CGSize)size
{
	for (UIWindow *each in [_windows copy])
		if (![each isHidden])
			[each _hostDidResize:size];
}

- (void)_scrollView:(UIScrollView *)scrollView isScrolledUnderToolbar:(BOOL)scrolled
{
	if (scrolled && _scrolledUnderToolbar == nil)
		_scrolledUnderToolbar = [NSHashTable weakObjectsHashTable];
	if (scrolled)
		[_scrolledUnderToolbar addObject:scrollView];
	else
		[_scrolledUnderToolbar removeObject:scrollView];
	[_host setContentIsScrolledUnderToolbar:[[_scrolledUnderToolbar allObjects] count] > 0];
}

- (void)hostWindow:(UIMHHostWindow *)window didChangeTopInset:(CGFloat)inset
{
	for (UIWindow *each in [_windows copy]) {
		if ([each isHidden])
			continue;
		[each _setHostTopInset:inset];
		[each layoutIfNeeded];
	}
}

- (void)hostWindowDidBecomeKey:(UIMHHostWindow *)window
{
	UIWindow *key = _keyWindow ?: [self _frontWindow];
	if (key != nil && ![key isKeyWindow])
		[self _makeKeyWindow:key];
}

- (void)hostWindowDidResignKey:(UIMHHostWindow *)window
{
}

/* How far the pointer goes with the button held before the window follows it. A choice of Darling's. */
static const CGFloat windowDragDistance = 4;

/* Whether a class of the program itself, not of UIKit, follows a touch that moves. */
static BOOL followsMovingTouch(UIView *view)
{
	const char *framework = class_getImageName([UIView class]);
	for (Class each = object_getClass(view); each != Nil; each = class_getSuperclass(each)) {
		if (class_getImageName(each) == framework)
			return NO;
		unsigned count = 0;
		Method *methods = class_copyMethodList(each, &count);
		BOOL moved = NO, answers = NO;
		for (unsigned i = 0; i < count; i++) {
			moved |= method_getName(methods[i]) == @selector(touchesMoved:withEvent:);
			answers |= !_UIKitIsIOS() && method_getName(methods[i]) == @selector(_darlingFollowsTouch:);
		}
		free(methods);
		if (answers) /* It is asked later, for its own override and those above it. */
			return NO;
		if (moved)
			return YES;
	}
	return NO;
}

/* Whether nothing at this place of the content uses a drag: no control, no view that takes text or follows the touch, and
 * no gesture but a tap or the scrolling of a scroll view. */
static BOOL leavesDragToWindow(UIView *view)
{
	for (; view != nil; view = [view superview]) {
		if ([view isKindOfClass:[UIControl class]] || [view conformsToProtocol:@protocol(UITextInput)]
		    || followsMovingTouch(view))
			return NO;
		for (UIGestureRecognizer *recognizer in [view gestureRecognizers]) {
			if (![recognizer isEnabled] || [recognizer isKindOfClass:[UITapGestureRecognizer class]])
				continue;
			if ([view isKindOfClass:[UIScrollView class]] && recognizer == [(UIScrollView *)view panGestureRecognizer])
				continue;
			return NO;
		}
	}
	return YES;
}

/* Whether a view that answers for itself wants this touch. */
static BOOL claimsTouch(UITouch *touch)
{
	if (_UIKitIsIOS())
		return NO;
	for (UIView *view = [touch view]; view != nil; view = [view superview])
		if ([view respondsToSelector:@selector(_darlingFollowsTouch:)] && [view _darlingFollowsTouch:touch])
			return YES;
	return NO;
}

/* Moves the window when a press under the toolbar or title bar becomes a drag that the content has no use for. */
- (BOOL)_dragsWindowWith:(UIMHPointerEvent *)pointer host:(UIMHHostWindow *)host
{
	if (!_touchMayDragWindow || _activeTouch == nil || [pointer phase] != UIMHPointerPhaseDragged)
		return NO;
	CGPoint start = [_activeTouch _startLocation], now = [pointer location];
	if (hypot(now.x - start.x, now.y - start.y) < windowDragDistance)
		return NO;
	_touchMayDragWindow = NO;
	if (claimsTouch(_activeTouch))
		return NO;
	UITouch *touch = _activeTouch;
	_activeTouch = nil;
	[touch _updatePhase:UITouchPhaseCancelled location:now timestamp:[pointer timestamp]];
	UIEvent *event = [[UIEvent alloc] _initWithType:UIEventTypeTouches timestamp:[pointer timestamp]
	                                  modifierFlags:(UIKeyModifierFlags)[pointer modifierFlags] buttonMask:0];
	[event _setTouches:[NSSet setWithObject:touch]];
	[[UIApplication sharedApplication] sendEvent:event];
	[host performWindowDrag];
	return YES;
}

- (void)hostWindow:(UIMHHostWindow *)host pointerEvent:(UIMHPointerEvent *)pointer
{
	if ([self _dragsWindowWith:pointer host:host])
		return;
	if ([pointer phase] == UIMHPointerPhaseMoved) {
		UIWindow *window = [self _frontWindow];
		CGPoint location = [pointer location];
		_UIKitHoverMoved(window, [window hitTest:[window convertPoint:location fromView:nil] withEvent:nil],
		                 location, [pointer timestamp]);
		return;
	}
	if ([pointer buttonNumber] > 1)
		return;
	/* A secondary click (or Control-click) opens a context menu where one is
	 * offered; else the secondary button reaches only the recognizers that
	 * ask for it. */
	UIView *pressed = nil;
	if ([pointer phase] == UIMHPointerPhaseDown) {
		pressed = _UIKitViewForPress([self _frontWindow], [pointer location]);
		_secondaryTouch = [pointer buttonNumber] == 1;
		if (_secondaryTouch || ([pointer modifierFlags] & UIMHModifierControl)) {
			if (pressed != nil && _UIKitPresentContextMenu(pressed, host, [pointer location])) {
				_activeTouch = nil;
				return;
			}
		}
	}
	UITouchPhase phase;
	switch ([pointer phase]) {
	case UIMHPointerPhaseDown: {
		UIWindow *window = [self _frontWindow];
		if (window == nil)
			return;
		CGPoint location = [pointer location];
		UIView *view = pressed;
		_activeTouch = [[UITouch alloc] _initWithWindow:window view:view location:location
		                                      timestamp:[pointer timestamp]
		                                       tapCount:(NSUInteger)MAX([pointer clickCount], 1)];
		_touchMayDragWindow = !_secondaryTouch && location.y < [host topInset] && leavesDragToWindow(view);
		phase = UITouchPhaseBegan;
		break;
	}
	case UIMHPointerPhaseDragged:
		phase = UITouchPhaseMoved;
		break;
	case UIMHPointerPhaseUp:
		phase = UITouchPhaseEnded;
		break;
	default:
		phase = UITouchPhaseCancelled;
		break;
	}
	UITouch *touch = _activeTouch;
	if (touch == nil)
		return;
	if (phase != UITouchPhaseBegan)
		[touch _updatePhase:phase location:[pointer location] timestamp:[pointer timestamp]];
	UIEvent *event = [[UIEvent alloc] _initWithType:UIEventTypeTouches timestamp:[pointer timestamp]
	                                  modifierFlags:(UIKeyModifierFlags)[pointer modifierFlags]
	                                     buttonMask:_secondaryTouch ? UIEventButtonMaskSecondary
	                                              : phase == UITouchPhaseEnded ? 0 : UIEventButtonMaskPrimary];
	[event _setTouches:[NSSet setWithObject:touch]];
	if (phase == UITouchPhaseEnded || phase == UITouchPhaseCancelled)
		_activeTouch = nil;
	[[UIApplication sharedApplication] sendEvent:event];
}

/* The arrow keys have press types of their own; UIKit documents no type for
 * other keyboard keys, which are identified by the press's key. */
static UIPressType pressTypeForUsage(UIKeyboardHIDUsage usage)
{
	switch (usage) {
	case UIKeyboardHIDUsageKeyboardUpArrow: return UIPressTypeUpArrow;
	case UIKeyboardHIDUsageKeyboardDownArrow: return UIPressTypeDownArrow;
	case UIKeyboardHIDUsageKeyboardLeftArrow: return UIPressTypeLeftArrow;
	case UIKeyboardHIDUsageKeyboardRightArrow: return UIPressTypeRightArrow;
	default: return (UIPressType)-1;
	}
}

- (BOOL)hostWindow:(UIMHHostWindow *)host performKeyCommand:(UIMHKeyEvent *)keyEvent
{
	UIWindow *window = _keyWindow ?: [self _frontWindow];
	if (window == nil)
		return NO;
	UIResponder *responder = _UIKitCurrentFirstResponder();
	if (responder == nil || ([responder isKindOfClass:[UIView class]] && [(UIView *)responder window] != window))
		responder = window;
	return _UIKitPerformKeyCommand(window, responder, keyEvent);
}

- (void)hostWindow:(UIMHHostWindow *)host keyEvent:(UIMHKeyEvent *)keyEvent
{
	UIWindow *window = _keyWindow ?: [self _frontWindow];
	if (window == nil)
		return;
	UIResponder *responder = _UIKitCurrentFirstResponder();
	if (responder == nil || ([responder isKindOfClass:[UIView class]] && [(UIView *)responder window] != window))
		responder = window;
	/* A key command takes the key press. A repeat runs only a repeatable key command; it makes no press. */
	if ([keyEvent down] && _UIKitPerformKeyCommand(window, responder, keyEvent))
		return;
	if ([keyEvent isRepeat])
		return;
	UIKeyboardHIDUsage usage = _UIKitHIDUsageForMacKeyCode([keyEvent keyCode]);
	UIKeyModifierFlags flags = (UIKeyModifierFlags)[keyEvent modifierFlags];
	UIKey *key = [[UIKey alloc] _initWithCharacters:[keyEvent characters]
	                    charactersIgnoringModifiers:[keyEvent charactersIgnoringModifiers]
	                                  modifierFlags:flags keyCode:usage];
	UIPress *press = [[UIPress alloc] _initWithKey:key type:pressTypeForUsage(usage)
	                                         phase:[keyEvent down] ? UIPressPhaseBegan : UIPressPhaseEnded
	                                        window:window responder:responder timestamp:[keyEvent timestamp]];
	UIPressesEvent *event = [[UIPressesEvent alloc] _initWithType:UIEventTypePresses timestamp:[keyEvent timestamp]
	                                                modifierFlags:flags buttonMask:0];
	[event _setPresses:[NSSet setWithObject:press]];
	[[UIApplication sharedApplication] sendEvent:event];
	/* Text input takes the paging keys itself. */
	if ([keyEvent down] && (flags & ~UIKeyModifierNumericPad) == 0 && ![responder conformsToProtocol:@protocol(UIKeyInput)])
		_UIKitScrollContentByKey(window, usage);
}

- (BOOL)hostWindowAcceptsTextInput:(UIMHHostWindow *)window
{
	return [_UIKitCurrentFirstResponder() conformsToProtocol:@protocol(UIKeyInput)];
}

- (CGRect)hostWindowCaretRect:(UIMHHostWindow *)window
{
	UIResponder *responder = _UIKitCurrentFirstResponder();
	if (![responder conformsToProtocol:@protocol(UITextInput)])
		return CGRectZero;
	id<UITextInput> input = (id<UITextInput>)responder;
	UITextRange *selected = [input selectedTextRange];
	UIView *view = [responder isKindOfClass:[UIView class]] ? (UIView *)responder : nil;
	if (selected == nil || view == nil)
		return CGRectZero;
	return [view convertRect:[input caretRectForPosition:[selected start]] toView:nil];
}

- (void)hostWindow:(UIMHHostWindow *)window insertText:(NSString *)text
{
	[(id<UIKeyInput>)_UIKitCurrentFirstResponder() insertText:text];
}

- (void)hostWindow:(UIMHHostWindow *)window setMarkedText:(NSString *)text selectedRange:(NSRange)selectedRange
{
	UIResponder *responder = _UIKitCurrentFirstResponder();
	if ([responder conformsToProtocol:@protocol(UITextInput)])
		[(id<UITextInput>)responder setMarkedText:text selectedRange:selectedRange];
}

- (void)hostWindowUnmarkText:(UIMHHostWindow *)window
{
	UIResponder *responder = _UIKitCurrentFirstResponder();
	if ([responder conformsToProtocol:@protocol(UITextInput)])
		[(id<UITextInput>)responder unmarkText];
}

/* Darling's text views take every command; other UIKeyInput responders get
 * the ones that UIKeyInput can express. */
- (void)hostWindow:(UIMHHostWindow *)window performTextCommand:(NSString *)command
{
	UIResponder *responder = _UIKitCurrentFirstResponder();
	/* Tab leaves a single-line text input. */
	if (([command isEqualToString:@"insertTab:"] && _UIKitFocusTab(NO))
	    || ([command isEqualToString:@"insertBacktab:"] && _UIKitFocusTab(YES)))
		return;
	if ([responder respondsToSelector:@selector(_performTextCommand:)]) {
		[(id)responder _performTextCommand:command];
		return;
	}
	if (![responder conformsToProtocol:@protocol(UIKeyInput)])
		return;
	id<UIKeyInput> input = (id<UIKeyInput>)responder;
	if ([command isEqualToString:@"deleteBackward:"])
		[input deleteBackward];
	else if ([command isEqualToString:@"insertNewline:"])
		[input insertText:@"\n"];
	else if ([command isEqualToString:@"insertTab:"])
		[input insertText:@"\t"];
}

- (void)hostWindow:(UIMHHostWindow *)host pointerExitedAt:(CGPoint)location
{
	_UIKitHoverMoved(nil, nil, location, 0);
}

- (void)hostWindow:(UIMHHostWindow *)host transformBy:(CGFloat)delta rotation:(BOOL)rotation
                at:(CGPoint)location phase:(UIMHPointerPhase)phase
{
	UIWindow *window = [self _frontWindow];
	UIView *view = [window hitTest:[window convertPoint:location fromView:nil] withEvent:nil];
	if (view == nil)
		return;
	_UIKitNativeTransform(view, rotation, delta, location,
	                      phase == UIMHPointerPhaseDown ? UITouchPhaseBegan
	                      : phase == UIMHPointerPhaseDragged ? UITouchPhaseMoved
	                      : phase == UIMHPointerPhaseUp ? UITouchPhaseEnded : UITouchPhaseCancelled);
}

- (void)hostWindow:(UIMHHostWindow *)window modifierFlagsChanged:(UIMHModifierFlags)flags
{
}

- (void)hostWindow:(UIMHHostWindow *)host scrollEvent:(UIMHScrollEvent *)scroll
{
	UIWindow *window = [self _frontWindow];
	if (window == nil)
		return;
	UIView *view = [window hitTest:[window convertPoint:[scroll location] fromView:nil] withEvent:nil];
	_UIKitDispatchScroll(view, scroll);
}

- (BOOL)hostWindowShouldClose:(UIMHHostWindow *)window
{
	return YES;
}

/* Closing the native window ends the scene: its windows are hidden and the
 * scene goes to the background. */
- (void)hostWindowWillClose:(UIMHHostWindow *)window
{
	for (UIWindow *each in [_windows copy])
		[each setHidden:YES];
	[self _setActivationState:UISceneActivationStateBackground];
}

@end
