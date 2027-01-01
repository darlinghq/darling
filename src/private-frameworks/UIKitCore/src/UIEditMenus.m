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
 * UIMenuController and UIEditMenuInteraction: the edit menu as a native
 * contextual menu, with actions sent along the responder chain.
 */

#import "UIInputPrivate.h"

// The names were read from a Mac Catalyst process on macOS 27.3.
NSNotificationName const UIMenuControllerWillShowMenuNotification = @"UIMenuControllerWillShowMenuNotification";
NSNotificationName const UIMenuControllerDidShowMenuNotification = @"UIMenuControllerDidShowMenuNotification";
NSNotificationName const UIMenuControllerWillHideMenuNotification = @"UIMenuControllerWillHideMenuNotification";
NSNotificationName const UIMenuControllerDidHideMenuNotification = @"UIMenuControllerDidHideMenuNotification";
NSNotificationName const UIMenuControllerMenuFrameDidChangeNotification =
	@"UIMenuControllerMenuFrameDidChangeNotification";

/* The standard editing commands the responder can perform. */
static NSArray<UIMenuElement *> *editingCommands(UIResponder *responder)
{
	NSMutableArray *commands = [NSMutableArray array];
	NSArray *names = @[ @[ @"Cut", @"cut:" ], @[ @"Copy", @"copy:" ], @[ @"Paste", @"paste:" ],
	                    @[ @"Delete", @"delete:" ], @[ @"Select All", @"selectAll:" ] ];
	for (NSArray *entry in names) {
		SEL action = NSSelectorFromString(entry[1]);
		if ([responder targetForAction:action withSender:nil] != nil)
			[commands addObject:[UICommand commandWithTitle:entry[0] image:nil action:action propertyList:nil]];
	}
	return commands;
}

static void popUp(NSArray<UIMenuElement *> *elements, UIView *view, CGPoint point)
{
	UIWindow *window = [view window];
	UIMHHostWindow *host = [[window windowScene] _hostWindow];
	if (host == nil || [elements count] == 0)
		return;
	UIResponder *responder = _UIKitCurrentFirstResponder() ?: view;
	[host popUpMenuItems:_UIKitMenuItems(elements, responder) atLocation:[view convertPoint:point toView:nil]];
}

@implementation UIMenuItem {
	NSString *_title;
	SEL _action;
}

- (instancetype)initWithTitle:(NSString *)title action:(SEL)action
{
	if ((self = [super init])) {
		_title = [title copy];
		_action = action;
	}
	return self;
}

- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (SEL)action { return _action; }
- (void)setAction:(SEL)action { _action = action; }

@end

@implementation UIMenuController {
	NSArray<UIMenuItem *> *_menuItems;
	__weak UIView *_target;
	CGRect _rect;
	BOOL _visible;
}

+ (UIMenuController *)sharedMenuController
{
	static UIMenuController *controller;
	if (controller == nil)
		controller = [[UIMenuController alloc] init];
	return controller;
}

- (NSArray<UIMenuItem *> *)menuItems { return _menuItems; }
- (void)setMenuItems:(NSArray<UIMenuItem *> *)items { _menuItems = [items copy]; }
- (BOOL)isMenuVisible { return _visible; }
- (CGRect)menuFrame { return _visible ? _rect : CGRectZero; }

- (void)setTargetRect:(CGRect)rect inView:(UIView *)view
{
	_target = view;
	_rect = rect;
}

/* The menu tracks the pointer until it closes, so showing returns after the
 * menu has been hidden again. */
- (void)showMenuFromView:(UIView *)view rect:(CGRect)rect
{
	[self setTargetRect:rect inView:view];
	UIResponder *responder = _UIKitCurrentFirstResponder() ?: view;
	NSMutableArray<UIMenuElement *> *elements = [editingCommands(responder) mutableCopy];
	for (UIMenuItem *item in _menuItems)
		if ([responder targetForAction:[item action] withSender:self] != nil)
			[elements addObject:[UICommand commandWithTitle:[item title] image:nil action:[item action]
			                                   propertyList:nil]];
	if ([elements count] == 0)
		return;
	NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
	[center postNotificationName:UIMenuControllerWillShowMenuNotification object:self];
	_visible = YES;
	[center postNotificationName:UIMenuControllerDidShowMenuNotification object:self];
	popUp(elements, view, CGPointMake(CGRectGetMinX(rect), CGRectGetMaxY(rect)));
	[center postNotificationName:UIMenuControllerWillHideMenuNotification object:self];
	_visible = NO;
	[center postNotificationName:UIMenuControllerDidHideMenuNotification object:self];
}

- (void)setMenuVisible:(BOOL)visible animated:(BOOL)animated
{
	UIView *target = _target;
	if (visible && target != nil)
		[self showMenuFromView:target rect:_rect];
}

- (void)hideMenu {}
- (void)hideMenuFromView:(UIView *)view {}
- (void)update {}

@end

@implementation UIEditMenuConfiguration {
	id<NSCopying> _identifier;
	CGPoint _sourcePoint;
}

+ (instancetype)configurationWithIdentifier:(id<NSCopying>)identifier sourcePoint:(CGPoint)point
{
	UIEditMenuConfiguration *configuration = [[self alloc] init];
	configuration->_identifier = [identifier copyWithZone:NULL] ?: [NSUUID UUID];
	configuration->_sourcePoint = point;
	return configuration;
}

- (id<NSCopying>)identifier { return _identifier; }
- (CGPoint)sourcePoint { return _sourcePoint; }

@end

@implementation UIEditMenuInteraction {
	__weak UIView *_view;
	__weak id<UIEditMenuInteractionDelegate> _delegate;
	CGPoint _sourcePoint;
}

- (instancetype)initWithDelegate:(id<UIEditMenuInteractionDelegate>)delegate
{
	if ((self = [super init]))
		_delegate = delegate;
	return self;
}

- (UIView *)view { return _view; }
- (void)willMoveToView:(UIView *)view {}
- (void)didMoveToView:(UIView *)view { _view = view; }

- (void)presentEditMenuWithConfiguration:(UIEditMenuConfiguration *)configuration
{
	UIView *view = _view;
	if (view == nil)
		return;
	_sourcePoint = [configuration sourcePoint];
	NSArray *suggested = editingCommands(_UIKitCurrentFirstResponder() ?: view);
	id<UIEditMenuInteractionDelegate> delegate = _delegate;
	UIMenu *menu = nil;
	if ([delegate respondsToSelector:@selector(editMenuInteraction:menuForConfiguration:suggestedActions:)])
		menu = [delegate editMenuInteraction:self menuForConfiguration:configuration suggestedActions:suggested];
	popUp(menu != nil ? [menu children] : suggested, view, [configuration sourcePoint]);
}

- (void)dismissMenu {}
- (void)reloadVisibleMenu {}
/* The native menu stays where it opened. */
- (void)updateVisibleMenuPositionAnimated:(BOOL)animated {}
- (id<UIEditMenuInteractionDelegate>)delegate { return _delegate; }

- (CGPoint)locationInView:(UIView *)view
{
	return [_view convertPoint:_sourcePoint toView:view];
}

@end
