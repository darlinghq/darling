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

// Read from a Mac Catalyst process on macOS 27.3.
const CGFloat UINavigationControllerHideShowBarDuration = 0.2;

@implementation UINavigationController {
	NSMutableArray<UIViewController *> *_stack;
	BOOL _navigationBarHidden;
}

@synthesize delegate = _delegate;

- (instancetype)initWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super initWithNibName:nibName bundle:bundle]))
		_stack = [[NSMutableArray alloc] init];
	return self;
}

- (instancetype)initWithRootViewController:(UIViewController *)root
{
	if ((self = [self initWithNibName:nil bundle:nil]))
		[self setViewControllers:@[root] animated:NO];
	return self;
}

- (UIViewController *)topViewController
{
	return [_stack lastObject];
}

- (UIViewController *)visibleViewController
{
	UIViewController *top = [self topViewController];
	return [top presentedViewController] ?: top;
}

- (NSArray<UIViewController *> *)viewControllers
{
	return [_stack copy];
}

- (void)setViewControllers:(NSArray<UIViewController *> *)controllers
{
	[self setViewControllers:controllers animated:NO];
}

- (BOOL)_isVisible
{
	return [[self viewIfLoaded] window] != nil && ![[[self viewIfLoaded] window] isHidden];
}

/* Swaps the shown view from the old top controller to the new one, with the
 * appearance callbacks when the navigation controller is on screen. */
- (void)_showTopFrom:(UIViewController *)oldTop animated:(BOOL)animated
{
	UIViewController *newTop = [self topViewController];
	if (oldTop == newTop || ![self isViewLoaded])
		return;
	BOOL visible = [self _isVisible];
	id<UINavigationControllerDelegate> delegate = _delegate;
	if (newTop != nil && [delegate respondsToSelector:@selector(navigationController:willShowViewController:animated:)])
		[delegate navigationController:self willShowViewController:newTop animated:animated];
	if (visible) {
		[oldTop _beginAppearance:NO animated:animated];
		[newTop _beginAppearance:YES animated:animated];
	}
	[[oldTop viewIfLoaded] removeFromSuperview];
	if (newTop != nil) {
		UIView *view = [newTop view];
		[view setFrame:[[self view] bounds]];
		[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
		[[self view] addSubview:view];
	}
	if (visible) {
		[oldTop _endAppearance:NO animated:animated];
		[newTop _endAppearance:YES animated:animated];
	}
	if (newTop != nil && [delegate respondsToSelector:@selector(navigationController:didShowViewController:animated:)])
		[delegate navigationController:self didShowViewController:newTop animated:animated];
}

- (void)setViewControllers:(NSArray<UIViewController *> *)controllers animated:(BOOL)animated
{
	UIViewController *oldTop = [self topViewController];
	for (UIViewController *controller in [_stack copy]) {
		if (![controllers containsObject:controller]) {
			[controller willMoveToParentViewController:nil];
			if (controller != oldTop)
				[controller removeFromParentViewController];
		}
	}
	NSArray *old = [_stack copy];
	_stack = [controllers mutableCopy];
	for (UIViewController *controller in controllers)
		if (![old containsObject:controller])
			[self addChildViewController:controller];
	[self _showTopFrom:oldTop animated:animated];
	if (oldTop != nil && ![controllers containsObject:oldTop])
		[oldTop removeFromParentViewController];
	for (UIViewController *controller in controllers)
		if (![old containsObject:controller])
			[controller didMoveToParentViewController:self];
}

- (void)pushViewController:(UIViewController *)controller animated:(BOOL)animated
{
	if (controller == nil || [_stack containsObject:controller])
		return;
	[self setViewControllers:[_stack arrayByAddingObject:controller] animated:animated];
}

- (UIViewController *)popViewControllerAnimated:(BOOL)animated
{
	if ([_stack count] < 2)
		return nil;
	UIViewController *top = [self topViewController];
	[self setViewControllers:[_stack subarrayWithRange:NSMakeRange(0, [_stack count] - 1)] animated:animated];
	return top;
}

- (NSArray<UIViewController *> *)popToViewController:(UIViewController *)controller animated:(BOOL)animated
{
	NSUInteger index = [_stack indexOfObjectIdenticalTo:controller];
	if (index == NSNotFound)
		return nil;
	NSArray *popped = [_stack subarrayWithRange:NSMakeRange(index + 1, [_stack count] - index - 1)];
	if ([popped count] > 0)
		[self setViewControllers:[_stack subarrayWithRange:NSMakeRange(0, index + 1)] animated:animated];
	return popped;
}

- (NSArray<UIViewController *> *)popToRootViewControllerAnimated:(BOOL)animated
{
	UIViewController *root = [_stack firstObject];
	return root != nil ? [self popToViewController:root animated:animated] : nil;
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	UIViewController *top = [self topViewController];
	if (top != nil)
		[self _showTopFrom:nil animated:NO];
}

- (BOOL)isNavigationBarHidden { return _navigationBarHidden; }
- (void)setNavigationBarHidden:(BOOL)hidden { _navigationBarHidden = hidden; }
- (void)setNavigationBarHidden:(BOOL)hidden animated:(BOOL)animated { _navigationBarHidden = hidden; }

@end

@implementation UIViewController (UINavigationControllerItem)

- (UINavigationController *)navigationController
{
	for (UIViewController *controller = [self parentViewController]; controller != nil;
	     controller = [controller parentViewController])
		if ([controller isKindOfClass:[UINavigationController class]])
			return (UINavigationController *)controller;
	return nil;
}

@end
