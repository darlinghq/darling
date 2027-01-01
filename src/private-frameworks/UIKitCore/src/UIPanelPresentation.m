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
#import "UIKitPanelPrivate.h"

@implementation _UIPanelPresentationController

- (instancetype)_initWithPanelController:(UIViewController<_UIPanelController> *)controller
{
	return [super initWithPresentedViewController:controller presentingViewController:nil];
}

- (BOOL)shouldRemovePresentersView { return NO; }

- (void)_presentAnimated:(BOOL)animated source:(UIViewController *)source completion:(void (^)(void))completion
{
	UIViewController<_UIPanelController> *presented = (id)[self presentedViewController];
	[presented _setPresenting:NO];
	[presented _beginAppearance:YES animated:animated];
	[presented _endAppearance:YES animated:animated];
	if (completion != nil)
		completion();
	/* The completion handler may have dismissed it again. */
	if ([presented presentingViewController] != nil)
		[presented _runPanel];
}

- (void)_dismissAnimated:(BOOL)animated completion:(void (^)(void))completion
{
	UIViewController<_UIPanelController> *presented = (id)[self presentedViewController];
	[presented _setDismissing:YES];
	if ([presented respondsToSelector:@selector(_cancelPanel)])
		[presented _cancelPanel];
	[presented _beginAppearance:NO animated:animated];
	[presented _endAppearance:NO animated:animated];
	[presented _setDismissing:NO];
	[presented _didEndPresentation];
	if (completion != nil)
		completion();
}

@end

void _UIKitDismissPanelController(UIViewController *controller, void (^then)(void))
{
	UIViewController *presenting = [controller presentingViewController];
	if (presenting != nil)
		[presenting dismissViewControllerAnimated:NO completion:then];
	else if (then != nil)
		then();
}

CGRect _UIKitAnchorRect(UIView *view, CGRect rect, UIBarButtonItem *item)
{
	if (item != nil) {
		view = [item _view];
		rect = CGRectNull;
	}
	if ([view window] == nil)
		return CGRectNull;
	if (CGRectIsNull(rect) || CGRectIsEmpty(rect))
		rect = [view bounds];
	return [view convertRect:rect toView:nil];
}
