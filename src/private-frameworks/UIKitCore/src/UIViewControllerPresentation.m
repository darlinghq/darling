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
/* Modal presentation: the part of UIViewController that relates a presenting
 * controller to the one it presents. */
#import "UIKitPrivate.h"
#include <crt_externs.h>
#include <mach-o/loader.h>
/* As in UIBars.m. */
extern uint32_t dyld_get_sdk_version(const struct mach_header *header);
#import <objc/runtime.h>

@interface _UIViewControllerPresentation : NSObject {
@public
	UIViewController *_presented;
	__weak UIViewController *_presenting;
	UIPresentationController *_controller;
	__weak id<UIViewControllerTransitioningDelegate> _transitioningDelegate;
	UIModalPresentationStyle _style;
	UIModalTransitionStyle _transitionStyle;
	BOOL _modal;
	BOOL _definesContext;
	BOOL _providesTransitionStyle;
	BOOL _beingPresented;
	BOOL _beingDismissed;
}
@end

/* What the automatic style, the documented default, stands for: a form sheet, as read from a Mac Catalyst process on macOS
 * 27.3.  Before iOS 18 it was a page sheet on iOS
 * (https://developer.apple.com/documentation/uikit/uimodalpresentationstyle/automatic).
 * GUESS: the SDK that the program was built with decides. */
static UIModalPresentationStyle defaultStyle(void)
{
	if (_UIKitIsIOS() && dyld_get_sdk_version((const struct mach_header *)_NSGetMachExecuteHeader()) < 0x120000)
		return UIModalPresentationPageSheet;
	return UIModalPresentationFormSheet;
}

@implementation _UIViewControllerPresentation
- (instancetype)init
{
	if ((self = [super init]))
		_style = defaultStyle();
	return self;
}
@end

static const void *presentationKey = &presentationKey;

static _UIViewControllerPresentation *state(UIViewController *controller)
{
	_UIViewControllerPresentation *info = objc_getAssociatedObject(controller, presentationKey);
	if (info == nil) {
		info = [[_UIViewControllerPresentation alloc] init];
		/* The documentation names the navigation controller as one that starts with YES. The tab bar controller is the only
		 * other one (black-box observation on macOS 27.3, Mac Catalyst). Test: tests/src/uikit_presentation_context.m */
		info->_definesContext = [controller isKindOfClass:[UINavigationController class]]
		                        || [controller isKindOfClass:[UITabBarController class]];
		objc_setAssociatedObject(controller, presentationKey, info, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return info;
}

@implementation UIViewController (UIPresentation)

- (UIViewController *)presentedViewController
{
	for (UIViewController *controller = self; controller != nil; controller = [controller parentViewController])
		if (state(controller)->_presented != nil)
			return state(controller)->_presented;
	return nil;
}

- (UIViewController *)presentingViewController
{
	for (UIViewController *controller = self; controller != nil; controller = [controller parentViewController])
		if (state(controller)->_presenting != nil)
			return state(controller)->_presenting;
	return nil;
}

- (UIModalPresentationStyle)modalPresentationStyle { return state(self)->_style; }
- (void)setModalPresentationStyle:(UIModalPresentationStyle)style { state(self)->_style = style; }
- (UIModalTransitionStyle)modalTransitionStyle { return state(self)->_transitionStyle; }
- (void)setModalTransitionStyle:(UIModalTransitionStyle)style { state(self)->_transitionStyle = style; }
- (BOOL)isModalInPresentation { return state(self)->_modal; }
- (void)setModalInPresentation:(BOOL)modal { state(self)->_modal = modal; }
- (BOOL)definesPresentationContext { return state(self)->_definesContext; }
- (void)setDefinesPresentationContext:(BOOL)defines { state(self)->_definesContext = defines; }
- (BOOL)providesPresentationContextTransitionStyle { return state(self)->_providesTransitionStyle; }
- (void)setProvidesPresentationContextTransitionStyle:(BOOL)provides { state(self)->_providesTransitionStyle = provides; }
- (id<UIViewControllerTransitioningDelegate>)transitioningDelegate { return state(self)->_transitioningDelegate; }
- (void)setTransitioningDelegate:(id<UIViewControllerTransitioningDelegate>)delegate { state(self)->_transitioningDelegate = delegate; }
- (BOOL)isBeingPresented { return state(self)->_beingPresented; }
- (BOOL)isBeingDismissed { return state(self)->_beingDismissed; }
- (BOOL)_isDismissing { return state(self)->_beingDismissed; }
- (void)_setDismissing:(BOOL)dismissing { state(self)->_beingDismissed = dismissing; }
- (void)_setPresenting:(BOOL)presenting { state(self)->_beingPresented = presenting; }
- (UIPresentationController *)_builtInPresentationController { return nil; }

- (_UITransition *)_containerTransition { return nil; }

- (id<UIViewControllerTransitionCoordinator>)transitionCoordinator
{
	for (UIViewController *controller = self; controller != nil; controller = [controller parentViewController]) {
		_UIViewControllerPresentation *info = state(controller);
		_UITransition *transition = [controller _containerTransition] ?: [info->_controller _transition];
		if (transition == nil && info->_presented != nil)
			transition = [state(info->_presented)->_controller _transition];
		if (transition != nil)
			return transition;
	}
	return nil;
}

/* Created on first access, so that an app can configure it (popover source,
 * sheet detents) before presenting. */
- (UIPresentationController *)presentationController
{
	_UIViewControllerPresentation *info = state(self);
	if (info->_controller != nil)
		return info->_controller;
	UIPresentationController *controller = [self _builtInPresentationController];
	id<UIViewControllerTransitioningDelegate> delegate = info->_transitioningDelegate;
	if (controller == nil && info->_style == UIModalPresentationCustom
	    && [delegate respondsToSelector:@selector(presentationControllerForPresentedViewController:presentingViewController:sourceViewController:)])
		controller = [delegate presentationControllerForPresentedViewController:self presentingViewController:nil
		                                                   sourceViewController:self];
	if (controller == nil) {
		Class cls = [UIPresentationController class];
		if (info->_style == UIModalPresentationPopover)
			cls = [UIPopoverPresentationController class];
		else if (info->_style == UIModalPresentationAutomatic || info->_style == UIModalPresentationPageSheet
		         || info->_style == UIModalPresentationFormSheet)
			cls = [UISheetPresentationController class];
		controller = [[cls alloc] initWithPresentedViewController:self presentingViewController:nil];
	}
	info->_controller = controller;
	return controller;
}

- (UIPopoverPresentationController *)popoverPresentationController
{
	if (state(self)->_style != UIModalPresentationPopover)
		return nil;
	UIPresentationController *controller = [self presentationController];
	return [controller isKindOfClass:[UIPopoverPresentationController class]]
	       ? (UIPopoverPresentationController *)controller : nil;
}

- (UISheetPresentationController *)sheetPresentationController
{
	UIModalPresentationStyle style = state(self)->_style;
	if (style != UIModalPresentationAutomatic && style != UIModalPresentationPageSheet
	    && style != UIModalPresentationFormSheet)
		return nil;
	UIPresentationController *controller = [self presentationController];
	return [controller isKindOfClass:[UISheetPresentationController class]]
	       ? (UISheetPresentationController *)controller : nil;
}

/* The root of the receiver's containment, or for the current-context styles
 * the nearest ancestor that defines a context. */
- (UIViewController *)_presentationContextForStyle:(UIModalPresentationStyle)style
{
	BOOL current = style == UIModalPresentationCurrentContext || style == UIModalPresentationOverCurrentContext;
	UIViewController *controller = self;
	while (!(current && [controller definesPresentationContext]) && [controller parentViewController] != nil)
		controller = [controller parentViewController];
	return controller;
}

- (void)presentViewController:(UIViewController *)presented animated:(BOOL)animated completion:(void (^)(void))completion
{
	if (presented == nil)
		[NSException raise:NSInvalidArgumentException format:@"presentViewController: the view controller must not be nil"];
	_UIViewControllerPresentation *info = state(presented);
	UIViewController *context = [self _presentationContextForStyle:info->_style];
	if (state(context)->_presented != nil) {
		NSLog(@"Attempt to present %@ on %@ which is already presenting %@", presented, context,
		      state(context)->_presented);
		return;
	}
	if (presented == context || info->_presenting != nil)
		[NSException raise:NSInvalidArgumentException
		            format:@"Application tried to present a view controller that is already presented: %@", presented];
	if ([[context view] window] == nil) {
		NSLog(@"Attempt to present %@ on %@ whose view is not in the window hierarchy", presented, context);
		return;
	}
	UIPresentationController *controller = [presented presentationController];
	[controller _setPresentingViewController:context];
	info->_presenting = context;
	info->_beingPresented = YES;
	state(context)->_presented = presented;
	[presented loadViewIfNeeded];
	[controller _presentAnimated:animated source:self completion:completion];
}

- (void)_presentationContextDidLayOut
{
	/* Every controller comes here at each layout; most never present anything. */
	_UIViewControllerPresentation *info = objc_getAssociatedObject(self, presentationKey);
	if (info != nil && info->_presented != nil)
		[state(info->_presented)->_controller _presentingViewDidLayOut];
}

- (void)_didEndPresentation
{
	_UIViewControllerPresentation *info = state(self);
	UIViewController *presenting = info->_presenting;
	info->_presenting = nil;
	info->_controller = nil;
	if (presenting != nil && state(presenting)->_presented == self)
		state(presenting)->_presented = nil;
}

/* Dismisses everything the receiver presented; a receiver that presented
 * nothing asks its presenter.  Only the topmost view is animated. */
- (void)dismissViewControllerAnimated:(BOOL)animated completion:(void (^)(void))completion
{
	UIViewController *first = [self presentedViewController];
	if (first == nil) {
		[[self presentingViewController] dismissViewControllerAnimated:animated completion:completion];
		return;
	}
	NSMutableArray<UIViewController *> *chain = [NSMutableArray arrayWithObject:first];
	while (state([chain lastObject])->_presented != nil)
		[chain addObject:state([chain lastObject])->_presented];
	UIViewController *top = [chain lastObject];
	if (state(top)->_beingDismissed)
		return;
	if ([chain count] == 1) {
		[state(top)->_controller _dismissAnimated:animated completion:completion];
		return;
	}
	[state(top)->_controller _dismissAnimated:animated completion:^{
		[[[chain objectAtIndex:0] presentingViewController] dismissViewControllerAnimated:NO completion:completion];
	}];
}

@end
