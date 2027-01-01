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
#import "UIGestureRecognizerPrivate.h"
#import "UIKitNibCoding.h"
#import "UIKitLayoutPrivate.h"
#import "UIKitBarsPrivate.h"

// The values were read from a Mac Catalyst process on macOS 27.3; the documentation gives only
// their order (normal below status bar below alert).
const UIWindowLevel UIWindowLevelNormal = 0;
const UIWindowLevel UIWindowLevelStatusBar = 1000;
const UIWindowLevel UIWindowLevelAlert = 2000;

NSNotificationName const UIWindowDidBecomeVisibleNotification = @"UIWindowDidBecomeVisibleNotification";
NSNotificationName const UIWindowDidBecomeHiddenNotification = @"UIWindowDidBecomeHiddenNotification";
NSNotificationName const UIWindowDidBecomeKeyNotification = @"UIWindowDidBecomeKeyNotification";
NSNotificationName const UIWindowDidResignKeyNotification = @"UIWindowDidResignKeyNotification";

@implementation UIWindow {
	__weak UIWindowScene *_windowScene;
	UIScreen *_screen;
	UIWindowLevel _windowLevel;
	UIViewController *_rootViewController;
	BOOL _keyWindow;
	CGFloat _hostTopInset;
}

/* A window starts hidden.  A window made without a scene joins the scene
 * UIKit created for an application that declares no scene manifest. */
- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame])) {
		[super setHidden:YES];
		UIWindowScene *scene = [[UIApplication sharedApplication] _defaultWindowScene];
		if (scene != nil)
			[self setWindowScene:scene];
	}
	return self;
}

- (instancetype)initWithWindowScene:(UIWindowScene *)windowScene
{
	CGRect frame = [[windowScene screen] bounds];
	UIMHHostWindow *host = [windowScene _hostWindow];
	if (host != nil) {
		CGSize size = [host contentSize];
		frame = CGRectMake(0, 0, size.width, size.height);
	}
	if ((self = [super initWithFrame:frame])) {
		[super setHidden:YES];
		[self setWindowScene:windowScene];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[super setHidden:YES];
	if (self != nil)
		UINibDecodeWindow(self, coder);
	return self;
}

- (UIWindowScene *)windowScene
{
	return _windowScene;
}

- (void)setWindowScene:(UIWindowScene *)scene
{
	UIWindowScene *old = _windowScene;
	if (old == scene)
		return;
	[old _removeWindow:self];
	_windowScene = scene;
	[scene _addWindow:self];
}

- (UIScreen *)screen
{
	UIWindowScene *scene = _windowScene;
	return _screen ?: (scene != nil ? [scene screen] : [UIScreen mainScreen]);
}

- (void)setScreen:(UIScreen *)screen
{
	_screen = screen;
}

- (UIWindowLevel)windowLevel { return _windowLevel; }

- (void)setWindowLevel:(UIWindowLevel)level
{
	_windowLevel = level;
	if (![self isHidden])
		[_windowScene _windowDidChangeVisibility:self];
}

/* The next responder of a window is its scene, else the application. */
- (UIResponder *)nextResponder
{
	UIWindowScene *scene = _windowScene;
	return scene != nil ? (UIResponder *)scene : (UIResponder *)[UIApplication sharedApplication];
}

- (UIWindow *)window
{
	return self;
}

- (void)setHidden:(BOOL)hidden
{
	if (hidden == [self isHidden])
		return;
	UIViewController *root = _rootViewController;
	if (root != nil)
		[root _beginAppearance:!hidden animated:NO];
	[super setHidden:hidden];
	[_windowScene _windowDidChangeVisibility:self];
	if (root != nil)
		[root _endAppearance:!hidden animated:NO];
	if (!hidden)
		[self _grantAwaitedFocus];
	[[NSNotificationCenter defaultCenter]
		postNotificationName:hidden ? UIWindowDidBecomeHiddenNotification : UIWindowDidBecomeVisibleNotification
		              object:self];
}

/* What the native window shows over the content, a toolbar for one, is outside the safe area. */
- (UIEdgeInsets)safeAreaInsets
{
	return UIEdgeInsetsMake(MAX(_hostTopInset - MAX([self frame].origin.y, 0), 0), 0, 0, 0);
}

/* The height that macOS has for the title bar over the content of a window without a toolbar.  In Darling the window
 * manager draws the title bar outside the content, which has no safe area there then.  A program that takes the title bar
 * back with a negative additionalSafeAreaInsets.top would get a negative one, and its content cut off; it is given what
 * macOS gives it instead.  The heights are those of AppKit's toolbar geometry, measured on macOS 26.7.3 with programs
 * built with the SDKs of macOS 15 and 26. */
- (CGFloat)_outsideTitlebarHeight
{
	UIMHHostWindow *host = [_windowScene _hostWindow];
	if (host == nil || _hostTopInset > 0 || [host isFullScreen])
		return 0;
	return _UIKitBarsHaveGlass() ? 32 : 28;
}

- (void)_setHostTopInset:(CGFloat)inset
{
	if (inset == _hostTopInset)
		return;
	_UIKitChangeSafeArea(self, ^{ _hostTopInset = inset; });
}

- (void)_hostDidResize:(CGSize)size
{
	if (!CGSizeEqualToSize(size, [self frame].size)) {
		/* Sizes change at once, so the coordinator is not an animated one. */
		_UITransition *transition = [[_UITransition alloc] initWithContainer:self from:nil to:nil
		                                                               style:UIModalPresentationNone animated:NO];
		[_rootViewController viewWillTransitionToSize:size withTransitionCoordinator:transition];
		[self setFrame:CGRectMake(0, 0, size.width, size.height)];
		[self layoutIfNeeded];
		[transition finishCoordinating];
		return;
	}
	[self layoutIfNeeded];
}

- (UIViewController *)rootViewController
{
	return _rootViewController;
}

/* Private root sheet presentation controller; window-level root sheets are not
 * modeled, so return nil. */
- (UISheetPresentationController *)_rootSheetPresentationController
{
	return nil;
}

/* The root view controller's view fills the window and resizes with it. */
- (void)setRootViewController:(UIViewController *)controller
{
	UIViewController *old = _rootViewController;
	if (old == controller)
		return;
	BOOL visible = ![self isHidden];
	if (old != nil) {
		if (visible)
			[old _beginAppearance:NO animated:NO];
		[[old viewIfLoaded] removeFromSuperview];
		if (visible)
			[old _endAppearance:NO animated:NO];
	}
	_rootViewController = controller;
	if (controller == nil)
		return;
	UIView *view = [controller view];
	if (visible)
		[controller _beginAppearance:YES animated:NO];
	[view setFrame:[self bounds]];
	[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[self addSubview:view];
	if (visible)
		[controller _endAppearance:YES animated:NO];
}

- (BOOL)isKeyWindow
{
	return _keyWindow;
}

- (BOOL)canBecomeKeyWindow
{
	return YES;
}

- (void)becomeKeyWindow
{
	_keyWindow = YES;
	[[NSNotificationCenter defaultCenter] postNotificationName:UIWindowDidBecomeKeyNotification object:self];
}

- (void)resignKeyWindow
{
	_keyWindow = NO;
	[[NSNotificationCenter defaultCenter] postNotificationName:UIWindowDidResignKeyNotification object:self];
}

- (void)makeKeyWindow
{
	if (![self canBecomeKeyWindow])
		return;
	[_windowScene _makeKeyWindow:self];
}

- (void)makeKeyAndVisible
{
	[self setHidden:NO];
	[self makeKeyWindow];
}

/* Touches go to the view each touch began in; presses to their responder. */
- (void)sendEvent:(UIEvent *)event
{
	if ([event type] == UIEventTypeTouches) {
		/* The gesture environment sends the touches on to the views. */
		_UIKitGestureSendTouchEvent(self, event);
	} else if ([event type] == UIEventTypePresses) {
		UIPressesEvent *pressesEvent = (UIPressesEvent *)event;
		for (UIPress *press in [pressesEvent allPresses]) {
			UIResponder *responder = [press responder] ?: self;
			NSSet *presses = [NSSet setWithObject:press];
			switch ([press phase]) {
			case UIPressPhaseBegan: [responder pressesBegan:presses withEvent:pressesEvent]; break;
			case UIPressPhaseChanged: [responder pressesChanged:presses withEvent:pressesEvent]; break;
			case UIPressPhaseEnded: [responder pressesEnded:presses withEvent:pressesEvent]; break;
			case UIPressPhaseCancelled: [responder pressesCancelled:presses withEvent:pressesEvent]; break;
			default: break;
			}
		}
	}
}

- (CGPoint)convertPoint:(CGPoint)point toWindow:(UIWindow *)window
{
	return window == nil || window == self ? point : [window convertPoint:point fromView:self];
}

- (CGPoint)convertPoint:(CGPoint)point fromWindow:(UIWindow *)window
{
	return window == nil || window == self ? point : [self convertPoint:point fromView:window];
}

@end
