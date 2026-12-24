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
#import "UIKitBarsPrivate.h"

// Read from a Mac Catalyst process on macOS 27.3.
const CGFloat UINavigationControllerHideShowBarDuration = 0.2;

static const CGFloat barHeight = 44;

@implementation UINavigationController {
	NSArray *_previousStack;
	NSMutableArray<UIViewController *> *_stack;
	BOOL _navigationBarHidden;
	BOOL _toolbarShown;
	UINavigationBar *_navigationBar;
	UIToolbar *_toolbar;
	_UITransition *_transition;
	Class _barClass;
	Class _toolbarClass;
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

- (UINavigationBar *)navigationBar
{
	if (_navigationBar == nil) {
		_navigationBar = [[_barClass ?: [UINavigationBar class] alloc] initWithFrame:CGRectZero];
		[_navigationBar setDelegate:self];
		[_navigationBar setHidden:_navigationBarHidden];
	}
	return _navigationBar;
}

- (UIToolbar *)toolbar
{
	if (_toolbar == nil) {
		_toolbar = [[_toolbarClass ?: [UIToolbar class] alloc] initWithFrame:CGRectZero];
		[_toolbar setHidden:!_toolbarShown];
	}
	return _toolbar;
}

- (void)_setBarClass:(Class)barClass toolbarClass:(Class)toolbarClass
{
	_barClass = barClass;
	_toolbarClass = toolbarClass;
}

/* Large titles, prompts and search bars make the bar taller. */
- (CGFloat)_navigationBarHeight
{
	return MAX([[self navigationBar] _contentHeight], barHeight);
}

/* The top controller's view fills what the bars leave. */
- (CGRect)_contentFrame
{
	CGRect frame = [[self view] bounds];
	if (!_navigationBarHidden) {
		CGFloat height = [self _navigationBarHeight];
		frame.origin.y += height;
		frame.size.height -= height;
	}
	if (_toolbarShown)
		frame.size.height -= barHeight;
	frame.size.height = MAX(frame.size.height, 0);
	return frame;
}

- (void)_layoutBarsAndContent
{
	if (![self isViewLoaded])
		return;
	CGRect bounds = [[self view] bounds];
	[[self navigationBar] setFrame:CGRectMake(0, 0, bounds.size.width, [self _navigationBarHeight])];
	[[self toolbar] setFrame:CGRectMake(0, bounds.size.height - barHeight, bounds.size.width, barHeight)];
	if (_transition == nil)
		[[[self topViewController] viewIfLoaded] setFrame:[self _contentFrame]];
}

- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	[self _layoutBarsAndContent];
}

- (void)_updateBars
{
	NSMutableArray *items = [NSMutableArray array];
	for (UIViewController *controller in _stack)
		[items addObject:[controller navigationItem]];
	[[self navigationBar] setItems:items animated:NO];
	[[self toolbar] setItems:[[self topViewController] toolbarItems]];
}

- (_UITransition *)_containerTransition
{
	return _transition;
}

/* A cancelled interactive transition puts the old stack back. */
- (void)_cancelShowing:(UIViewController *)shown from:(UIViewController *)old stack:(NSArray *)stack
                  view:(UIView *)view animated:(BOOL)animated
{
	[view removeFromSuperview];
	[shown _beginAppearance:NO animated:animated];
	[shown _endAppearance:NO animated:animated];
	[old _beginAppearance:YES animated:animated];
	[old _endAppearance:YES animated:animated];
	for (UIViewController *controller in [_stack copy]) {
		if (![stack containsObject:controller]) {
			[controller willMoveToParentViewController:nil];
			[controller removeFromParentViewController];
		}
	}
	_stack = [stack mutableCopy];
	for (UIViewController *controller in stack) {
		if ([controller parentViewController] != self) {
			[self addChildViewController:controller];
			[controller didMoveToParentViewController:self];
		}
	}
	if ([[old view] superview] == nil)
		[[self view] insertSubview:[old view] atIndex:0];
	[[old view] setFrame:[self _contentFrame]];
	[self _updateBars];
}

/* Swaps the shown view from the old top controller to the new one, with the
 * appearance callbacks when the navigation controller is on screen.  An
 * animated change slides the views, or uses the delegate's animator. */
- (void)_showTopFrom:(UIViewController *)oldTop animated:(BOOL)animated push:(BOOL)push
{
	UIViewController *newTop = [self topViewController];
	if (oldTop == newTop || ![self isViewLoaded])
		return;
	[_transition completeTransition:YES];
	BOOL visible = [self _isVisible];
	id<UINavigationControllerDelegate> delegate = _delegate;
	if (newTop != nil && [delegate respondsToSelector:@selector(navigationController:willShowViewController:animated:)])
		[delegate navigationController:self willShowViewController:newTop animated:animated];
	if (visible) {
		[oldTop _beginAppearance:NO animated:animated];
		[newTop _beginAppearance:YES animated:animated];
	}
	UIView *oldView = [oldTop viewIfLoaded];
	UIView *newView = [newTop view];
	CGRect content = [self _contentFrame];
	[newView setFrame:content];
	[newView setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];

	void (^finish)(void) = ^{
		if ([newView superview] == nil && newView != nil)
			[[self view] insertSubview:newView atIndex:0];
		[oldView removeFromSuperview];
		[oldView setFrame:content];
		if (visible) {
			[oldTop _endAppearance:NO animated:animated];
			[newTop _endAppearance:YES animated:animated];
		}
		if (newTop != nil && [delegate respondsToSelector:@selector(navigationController:didShowViewController:animated:)])
			[delegate navigationController:self didShowViewController:newTop animated:animated];
	};

	if (!animated || !visible || oldView == nil || newView == nil) {
		[oldView removeFromSuperview];
		if (newView != nil)
			[[self view] insertSubview:newView atIndex:0];
		finish();
		return;
	}

	_transition = [[_UITransition alloc] initWithContainer:[self view] from:oldTop to:newTop
	                                                 style:UIModalPresentationNone animated:YES];
	[_transition setView:oldView forKey:UITransitionContextFromViewKey initialFrame:content finalFrame:content];
	[_transition setView:newView forKey:UITransitionContextToViewKey initialFrame:content finalFrame:content];
	id<UIViewControllerAnimatedTransitioning> animator = nil;
	if ([delegate respondsToSelector:@selector(navigationController:animationControllerForOperation:fromViewController:toViewController:)])
		animator = [delegate navigationController:self
		          animationControllerForOperation:push ? UINavigationControllerOperationPush : UINavigationControllerOperationPop
		                       fromViewController:oldTop toViewController:newTop];
	CGFloat width = content.size.width;
	if (animator == nil) {
		if (push)
			[[self view] insertSubview:newView aboveSubview:oldView];
		else
			[[self view] insertSubview:newView belowSubview:oldView];
		[[self view] bringSubviewToFront:[self navigationBar]];
		[[self view] bringSubviewToFront:[self toolbar]];
		if (push)
			[newView setFrame:CGRectOffset(content, width, 0)];
	}
	_UITransition *transition = _transition;
	if (animator != nil
	    && [delegate respondsToSelector:@selector(navigationController:interactionControllerForAnimationController:)])
		[transition setInteractor:[delegate navigationController:self
		             interactionControllerForAnimationController:animator]];
	NSArray *previous = _previousStack;
	[transition runWithAnimator:animator duration:0.3 animations:animator != nil ? nil : ^{
		if (push)
			[newView setFrame:content];
		else
			[oldView setFrame:CGRectOffset(content, width, 0)];
	} completion:^(BOOL completed) {
		if (self->_transition == transition)
			self->_transition = nil;
		if (!completed && previous != nil && [transition transitionWasCancelled])
			[self _cancelShowing:newTop from:oldTop stack:previous view:newView animated:animated];
		else
			finish();
		[transition finishCoordinating];
	}];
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
	_previousStack = old;
	_stack = [controllers mutableCopy];
	for (UIViewController *controller in controllers)
		if (![old containsObject:controller])
			[self addChildViewController:controller];
	if ([self isViewLoaded])
		[self _updateBars];
	[self _showTopFrom:oldTop animated:animated push:![old containsObject:[controllers lastObject]]];
	if (oldTop != nil && ![controllers containsObject:oldTop])
		[oldTop removeFromParentViewController];
	for (UIViewController *controller in controllers)
		if (![old containsObject:controller])
			[controller didMoveToParentViewController:self];
	/* A new root view controller with a title names the navigation controller. */
	UIViewController *root = [controllers firstObject];
	if (root != [old firstObject] && [root title] != nil)
		[self setTitle:[root title]];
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
	[[self view] addSubview:[self navigationBar]];
	[[self view] addSubview:[self toolbar]];
	[self _updateBars];
	[self _layoutBarsAndContent];
	if ([self topViewController] != nil)
		[self _showTopFrom:nil animated:NO push:YES];
}

- (BOOL)navigationBar:(UINavigationBar *)bar shouldPopItem:(UINavigationItem *)item
{
	if (item == [[self topViewController] navigationItem])
		[self popViewControllerAnimated:YES];
	return NO;
}

- (BOOL)isNavigationBarHidden { return _navigationBarHidden; }
- (void)setNavigationBarHidden:(BOOL)hidden
{
	_navigationBarHidden = hidden;
	[_navigationBar setHidden:hidden];
	[self _layoutBarsAndContent];
}

- (void)setNavigationBarHidden:(BOOL)hidden animated:(BOOL)animated { [self setNavigationBarHidden:hidden]; }

- (BOOL)isToolbarHidden { return !_toolbarShown; }

- (void)setToolbarHidden:(BOOL)hidden
{
	_toolbarShown = !hidden;
	[_toolbar setHidden:hidden];
	[self _layoutBarsAndContent];
}

- (void)setToolbarHidden:(BOOL)hidden animated:(BOOL)animated { [self setToolbarHidden:hidden]; }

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
