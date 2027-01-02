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
/* UIAlertView and UIActionSheet, the deprecated forms of UIAlertController:
 * each keeps its buttons and builds a controller when shown. */
#import "UIKitPrivate.h"
#import <objc/runtime.h>

static const void *ownerKey = &ownerKey;

/* The topmost controller presented over the window's root. */
static UIViewController *topController(UIWindow *window)
{
	if (window == nil) {
		for (UIWindow *each in [[UIApplication sharedApplication] windows])
			if ([each isKeyWindow])
				window = each;
		window = window ?: [[[UIApplication sharedApplication] windows] firstObject];
	}
	UIViewController *controller = [window rootViewController];
	while ([controller presentedViewController] != nil)
		controller = [controller presentedViewController];
	return controller;
}

/* The buttons of a legacy alert and the controller showing them. */
@interface _UIKitLegacyButtons : NSObject {
@public
	NSMutableArray<NSString *> *_titles;
	NSInteger _cancel;
	NSInteger _destructive;
	UIAlertController *_controller;
}
@end

@implementation _UIKitLegacyButtons

- (instancetype)init
{
	if ((self = [super init])) {
		_titles = [[NSMutableArray alloc] init];
		_cancel = -1;
		_destructive = -1;
	}
	return self;
}

- (NSInteger)add:(NSString *)title
{
	[_titles addObject:[title copy] ?: @""];
	return (NSInteger)[_titles count] - 1;
}

- (NSString *)titleAt:(NSInteger)index
{
	return index >= 0 && index < (NSInteger)[_titles count] ? _titles[(NSUInteger)index] : nil;
}

- (NSInteger)firstOther
{
	for (NSInteger i = 0; i < (NSInteger)[_titles count]; i++)
		if (i != _cancel && i != _destructive)
			return i;
	return -1;
}

/* One action per button; choosing it reports the button's index. */
- (void)addActionsTo:(UIAlertController *)controller handler:(void (^)(NSInteger))handler
{
	for (NSInteger i = 0; i < (NSInteger)[_titles count]; i++) {
		UIAlertActionStyle style = i == _cancel ? UIAlertActionStyleCancel
		                           : i == _destructive ? UIAlertActionStyleDestructive : UIAlertActionStyleDefault;
		[controller addAction:[UIAlertAction actionWithTitle:_titles[(NSUInteger)i] style:style
		                                             handler:^(UIAlertAction *action) { handler(i); }]];
	}
}

@end

#define LEGACY_BUTTONS \
	- (NSInteger)addButtonWithTitle:(NSString *)title { return [_buttons add:title]; } \
	- (NSString *)buttonTitleAtIndex:(NSInteger)index { return [_buttons titleAt:index]; } \
	- (NSInteger)numberOfButtons { return (NSInteger)[_buttons->_titles count]; } \
	- (NSInteger)cancelButtonIndex { return _buttons->_cancel; } \
	- (void)setCancelButtonIndex:(NSInteger)index { _buttons->_cancel = index; } \
	- (NSInteger)firstOtherButtonIndex { return [_buttons firstOther]; } \
	- (BOOL)isVisible { return _buttons->_controller != nil; }

@implementation UIAlertView {
	_UIKitLegacyButtons *_buttons;
	__weak id _delegate;
	NSString *_title;
	NSString *_message;
	UIAlertViewStyle _style;
	NSMutableArray<UITextField *> *_fields;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		_buttons = [[_UIKitLegacyButtons alloc] init];
	return self;
}

- (instancetype)initWithTitle:(NSString *)title message:(NSString *)message delegate:(id)delegate
            cancelButtonTitle:(NSString *)cancel otherButtonTitles:(NSString *)other, ...
{
	if ((self = [self initWithFrame:CGRectZero])) {
		_title = [title copy];
		_message = [message copy];
		_delegate = delegate;
		if (cancel != nil)
			_buttons->_cancel = [_buttons add:cancel];
		va_list more;
		va_start(more, other);
		for (NSString *each = other; each != nil; each = va_arg(more, NSString *))
			[_buttons add:each];
		va_end(more);
	}
	return self;
}

LEGACY_BUTTONS

- (id)delegate { return _delegate; }
- (void)setDelegate:(id)delegate { _delegate = delegate; }
- (NSString *)title { return _title ?: @""; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (NSString *)message { return _message; }
- (void)setMessage:(NSString *)message { _message = [message copy]; }
- (UIAlertViewStyle)alertViewStyle { return _style; }

/* The fields exist from the moment the style is set, so that an app can
 * configure them before showing the alert. */
- (void)setAlertViewStyle:(UIAlertViewStyle)style
{
	_style = style;
	_fields = [[NSMutableArray alloc] init];
	NSUInteger count = style == UIAlertViewStyleDefault ? 0 : style == UIAlertViewStyleLoginAndPasswordInput ? 2 : 1;
	for (NSUInteger i = 0; i < count; i++) {
		UITextField *field = [[UITextField alloc] initWithFrame:CGRectZero];
		[field setSecureTextEntry:style == UIAlertViewStyleSecureTextInput || i == 1];
		[_fields addObject:field];
	}
}

- (UITextField *)textFieldAtIndex:(NSInteger)index
{
	return _fields[(NSUInteger)index];
}

- (void)show
{
	if (_buttons->_controller != nil)
		return;
	UIViewController *presenter = topController(nil);
	if (presenter == nil) {
		NSLog(@"UIAlertView cannot be shown: there is no window with a root view controller");
		return;
	}
	UIAlertController *controller = [UIAlertController alertControllerWithTitle:_title message:_message
	                                                             preferredStyle:UIAlertControllerStyleAlert];
	[controller _setTextFields:_fields];
	[_buttons addActionsTo:controller handler:^(NSInteger index) { [self _clicked:index]; }];
	NSInteger first = [_buttons firstOther];
	if (first >= 0 && [_delegate respondsToSelector:@selector(alertViewShouldEnableFirstOtherButton:)]) {
		NSArray<UIAlertAction *> *actions = [controller actions];
		[actions[(NSUInteger)first] setEnabled:[_delegate alertViewShouldEnableFirstOtherButton:self]];
	}
	_buttons->_controller = controller;
	/* The alert lives as long as its controller. */
	objc_setAssociatedObject(controller, ownerKey, self, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if ([_delegate respondsToSelector:@selector(willPresentAlertView:)])
		[_delegate willPresentAlertView:self];
	[presenter presentViewController:controller animated:YES completion:^{
		if ([_delegate respondsToSelector:@selector(didPresentAlertView:)])
			[_delegate didPresentAlertView:self];
	}];
}

/* The controller has already begun dismissing itself. */
- (void)_clicked:(NSInteger)index
{
	_buttons->_controller = nil;
	id delegate = _delegate;
	if ([delegate respondsToSelector:@selector(alertView:clickedButtonAtIndex:)])
		[delegate alertView:self clickedButtonAtIndex:index];
	if ([delegate respondsToSelector:@selector(alertView:willDismissWithButtonIndex:)])
		[delegate alertView:self willDismissWithButtonIndex:index];
	if ([delegate respondsToSelector:@selector(alertView:didDismissWithButtonIndex:)])
		[delegate alertView:self didDismissWithButtonIndex:index];
}

- (void)dismissWithClickedButtonIndex:(NSInteger)index animated:(BOOL)animated
{
	UIAlertController *controller = _buttons->_controller;
	if (controller == nil)
		return;
	_buttons->_controller = nil;
	if ([_delegate respondsToSelector:@selector(alertView:willDismissWithButtonIndex:)])
		[_delegate alertView:self willDismissWithButtonIndex:index];
	[[controller presentingViewController] dismissViewControllerAnimated:animated completion:^{
		if ([_delegate respondsToSelector:@selector(alertView:didDismissWithButtonIndex:)])
			[_delegate alertView:self didDismissWithButtonIndex:index];
	}];
}

@end

@implementation UIActionSheet {
	_UIKitLegacyButtons *_buttons;
	__weak id<UIActionSheetDelegate> _delegate;
	NSString *_title;
	UIActionSheetStyle _style;
}

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		_buttons = [[_UIKitLegacyButtons alloc] init];
	return self;
}

/* The destructive button comes first and the cancel button last. */
- (instancetype)initWithTitle:(NSString *)title delegate:(id<UIActionSheetDelegate>)delegate
            cancelButtonTitle:(NSString *)cancel destructiveButtonTitle:(NSString *)destructive
            otherButtonTitles:(NSString *)other, ...
{
	if ((self = [self initWithFrame:CGRectZero])) {
		_title = [title copy];
		_delegate = delegate;
		if (destructive != nil)
			_buttons->_destructive = [_buttons add:destructive];
		va_list more;
		va_start(more, other);
		for (NSString *each = other; each != nil; each = va_arg(more, NSString *))
			[_buttons add:each];
		va_end(more);
		if (cancel != nil)
			_buttons->_cancel = [_buttons add:cancel];
	}
	return self;
}

LEGACY_BUTTONS

- (id<UIActionSheetDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIActionSheetDelegate>)delegate { _delegate = delegate; }
- (NSString *)title { return _title ?: @""; }
- (void)setTitle:(NSString *)title { _title = [title copy]; }
- (UIActionSheetStyle)actionSheetStyle { return _style; }
- (void)setActionSheetStyle:(UIActionSheetStyle)style { _style = style; }
- (NSInteger)destructiveButtonIndex { return _buttons->_destructive; }
- (void)setDestructiveButtonIndex:(NSInteger)index { _buttons->_destructive = index; }

- (void)_showFrom:(UIViewController *)presenter animated:(BOOL)animated
{
	if (_buttons->_controller != nil)
		return;
	if (presenter == nil) {
		NSLog(@"UIActionSheet cannot be shown: there is no window with a root view controller");
		return;
	}
	UIAlertController *controller = [UIAlertController alertControllerWithTitle:_title message:nil
	                                                             preferredStyle:UIAlertControllerStyleActionSheet];
	[_buttons addActionsTo:controller handler:^(NSInteger index) { [self _clicked:index]; }];
	_buttons->_controller = controller;
	objc_setAssociatedObject(controller, ownerKey, self, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	if ([_delegate respondsToSelector:@selector(willPresentActionSheet:)])
		[_delegate willPresentActionSheet:self];
	[presenter presentViewController:controller animated:animated completion:^{
		if ([_delegate respondsToSelector:@selector(didPresentActionSheet:)])
			[_delegate didPresentActionSheet:self];
	}];
}

/* The sheet is shown at the bottom of the window of the given source. */
- (void)showInView:(UIView *)view { [self _showFrom:topController([view window]) animated:YES]; }
- (void)showFromToolbar:(UIToolbar *)toolbar { [self showInView:(UIView *)toolbar]; }
- (void)showFromTabBar:(UITabBar *)tabBar { [self showInView:(UIView *)tabBar]; }
- (void)showFromBarButtonItem:(UIBarButtonItem *)item animated:(BOOL)animated { [self _showFrom:topController(nil) animated:animated]; }
- (void)showFromRect:(CGRect)rect inView:(UIView *)view animated:(BOOL)animated { [self _showFrom:topController([view window]) animated:animated]; }

- (void)_clicked:(NSInteger)index
{
	_buttons->_controller = nil;
	id<UIActionSheetDelegate> delegate = _delegate;
	if ([delegate respondsToSelector:@selector(actionSheet:clickedButtonAtIndex:)])
		[delegate actionSheet:self clickedButtonAtIndex:index];
	if ([delegate respondsToSelector:@selector(actionSheet:willDismissWithButtonIndex:)])
		[delegate actionSheet:self willDismissWithButtonIndex:index];
	if ([delegate respondsToSelector:@selector(actionSheet:didDismissWithButtonIndex:)])
		[delegate actionSheet:self didDismissWithButtonIndex:index];
}

- (void)dismissWithClickedButtonIndex:(NSInteger)index animated:(BOOL)animated
{
	UIAlertController *controller = _buttons->_controller;
	if (controller == nil)
		return;
	_buttons->_controller = nil;
	if ([_delegate respondsToSelector:@selector(actionSheet:willDismissWithButtonIndex:)])
		[_delegate actionSheet:self willDismissWithButtonIndex:index];
	[[controller presentingViewController] dismissViewControllerAnimated:animated completion:^{
		if ([_delegate respondsToSelector:@selector(actionSheet:didDismissWithButtonIndex:)])
			[_delegate actionSheet:self didDismissWithButtonIndex:index];
	}];
}

@end
