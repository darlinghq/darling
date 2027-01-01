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
	BOOL _clipUnderlapWhileTransitioning;
	UINavigationBar *_navigationBar;
	UIToolbar *_toolbar;
	_UITransition *_transition;
	Class _barClass;
	Class _toolbarClass;
	BOOL _showPending;
	BOOL _showingPending;
	UIViewController *_shownTop; // while a show is pending: whose view is in place
}

@synthesize delegate = _delegate;

- (instancetype)_initControllerWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super _initControllerWithNibName:nibName bundle:bundle]))
		_stack = [[NSMutableArray alloc] init];
	return self;
}

- (instancetype)initWithRootViewController:(UIViewController *)root
{
	if ((self = [self _initControllerWithNibName:nil bundle:nil]))
		[self pushViewController:root animated:NO];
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

/* The size its top controller prefers is the navigation controller's own.
 * QUIRK: on a Mac what is read back includes the height of the navigation bar.
 * Evidence: black-box observation on macOS 27.3, Mac Catalyst, both idioms (tier 2). Test: tests/src/uikit_sheet_size.m */
- (void)preferredContentSizeDidChangeForChildContentContainer:(id<UIContentContainer>)container
{
	[super preferredContentSizeDidChangeForChildContentContainer:container];
	if (container == (id)[self topViewController])
		[self setPreferredContentSize:[container preferredContentSize]];
}

- (CGSize)preferredContentSize
{
	CGSize size = [super preferredContentSize];
	if (size.width <= 0 && size.height <= 0 && [self topViewController] != nil)
		size = [[self topViewController] preferredContentSize];
	if (size.height > 0 && !_navigationBarHidden && !_UIKitIsIOS())
		size.height += [self _navigationBarHeight];
	return size;
}

/* The bars stay inside the view when additionalSafeAreaInsets take more than there is (macOS 26.7.3). */
- (UIEdgeInsets)_barInsets
{
	UIEdgeInsets safe = [[self view] safeAreaInsets];
	safe.top = MAX(safe.top, 0);
	safe.bottom = MAX(safe.bottom, 0);
	return safe;
}

/* Where a controller's view goes: under the bars it extends below, else in
 * what they leave.  The safe area of an extended view counts the bars. */
- (CGRect)_contentFrameFor:(UIViewController *)controller
{
	CGRect frame = [[self view] bounds];
	UIEdgeInsets safe = [self _barInsets];
	UIEdgeInsets covered = UIEdgeInsetsZero;
	if (!_navigationBarHidden) {
		CGFloat height = [self _navigationBarHeight];
		if (_UIKitExtendsUnderBar(controller, UIRectEdgeTop, [[self navigationBar] isTranslucent])) {
			covered.top = height;
		} else {
			frame.origin.y += safe.top + height;
			frame.size.height -= safe.top + height;
		}
	}
	if (_toolbarShown) {
		if (_UIKitExtendsUnderBar(controller, UIRectEdgeBottom, [[self toolbar] isTranslucent]))
			covered.bottom = barHeight;
		else
			frame.size.height -= safe.bottom + barHeight;
	} else if (([controller edgesForExtendedLayout] & UIRectEdgeBottom) == 0) {
		frame.size.height -= safe.bottom;
	}
	frame.size.height = MAX(frame.size.height, 0);
	[controller _setContainerSafeAreaInsets:covered];
	return frame;
}

- (void)_layoutBarsAndContent
{
	if (![self isViewLoaded])
		return;
	CGRect bounds = [[self view] bounds];
	UIEdgeInsets safe = [self _barInsets];
	[[self navigationBar] setFrame:CGRectMake(0, safe.top, bounds.size.width, [self _navigationBarHeight])];
	[[self toolbar] setFrame:CGRectMake(0, bounds.size.height - safe.bottom - barHeight, bounds.size.width, barHeight)];
	if (_transition == nil && [self topViewController] != nil)
		[[[self topViewController] viewIfLoaded] setFrame:[self _contentFrameFor:[self topViewController]]];
	[self _updateScrollEdges];
}

// QUIRK: off screen, a new top controller's view is loaded and put in place by the next
// layout of the navigation controller's view, not by the call that changes the stack.
// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2), probe
// mac-probes/uikit-container-child-load.m. Test: uikit_navigation_overrides.
- (void)_showPendingTop
{
	if (!_showPending || _showingPending)
		return;
	_showingPending = YES;
	[self _showTopFrom:_shownTop animated:NO push:YES];
	_showingPending = NO;
}

/* The top controller takes part in the appearance callbacks from the start. */
- (void)_beginAppearance:(BOOL)appearing animated:(BOOL)animated
{
	if (appearing && [self isViewLoaded])
		[self _showPendingTop];
	[super _beginAppearance:appearing animated:animated];
}

- (void)viewDidLayoutSubviews
{
	[super viewDidLayoutSubviews];
	[self _showPendingTop];
	[self _layoutBarsAndContent];
}

- (void)_updateScrollEdges
{
	UIViewController *top = [self topViewController];
	UIScrollView *upper = [top _barScrollViewForEdge:NSDirectionalRectEdgeTop];
	UIScrollView *lower = [top _barScrollViewForEdge:NSDirectionalRectEdgeBottom];
	[_navigationBar _setAtScrollEdge:upper != nil && _UIKitScrolledToEdge(upper, NO)];
	[_toolbar _setAtScrollEdge:lower != nil && _UIKitScrolledToEdge(lower, YES)];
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
	[[old view] setFrame:[self _contentFrameFor:old]];
	[self _updateBars];
}

/* Swaps the shown view from the old top controller to the new one, with the
 * appearance callbacks when the navigation controller is on screen.  An
 * animated change slides the views, or uses the delegate's animator. */
- (void)_showTopFrom:(UIViewController *)oldTop animated:(BOOL)animated push:(BOOL)push
{
	UIViewController *newTop = [self topViewController];
	if (![self isViewLoaded])
		return;
	BOOL visible = [self _isVisible];
	if (!visible && !_showingPending) {
		if (oldTop != newTop && !_showPending) {
			_showPending = YES;
			_shownTop = oldTop;
		}
		[[self view] setNeedsLayout];
		return;
	}
	if (_showPending) {
		oldTop = _shownTop;
		_showPending = NO;
		_shownTop = nil;
	}
	if (oldTop == newTop)
		return;
	[_transition completeTransition:YES];
	id<UINavigationControllerDelegate> delegate = _delegate;
	if (newTop != nil && [delegate respondsToSelector:@selector(navigationController:willShowViewController:animated:)])
		[delegate navigationController:self willShowViewController:newTop animated:animated];
	if (visible) {
		[oldTop _beginAppearance:NO animated:animated];
		[newTop _beginAppearance:YES animated:animated];
	}
	UIView *oldView = [oldTop viewIfLoaded];
	UIView *newView = [newTop view];
	CGRect content = [self _contentFrameFor:newTop];
	CGRect oldContent = oldView != nil ? [oldView frame] : content;
	[newView setFrame:content];
	[newView setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];

	void (^finish)(void) = ^{
		if ([newView superview] == nil && newView != nil)
			[[self view] insertSubview:newView atIndex:0];
		[oldView removeFromSuperview];
		[oldView setFrame:oldContent];
		if (visible) {
			[oldTop _endAppearance:NO animated:animated];
			[newTop _endAppearance:YES animated:animated];
		}
		[self _updateScrollEdges];
		[[[self tabBarController] viewIfLoaded] setNeedsLayout];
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
	[_transition setView:oldView forKey:UITransitionContextFromViewKey initialFrame:oldContent finalFrame:oldContent];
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
			[oldView setFrame:CGRectOffset(oldContent, width, 0)];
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
	[self _setStack:controllers animated:animated];
}

// QUIRK: pushing and popping do not go through -setViewControllers:animated:, so a
// subclass that overrides it does not see them; -initWithRootViewController: does go
// through -pushViewController:animated:. A push loads the controller's view before the
// stack changes. Not documented. Evidence: black-box observation on macOS 26.7.3
// (tier 2), probe mac-probes/uikit-navigation-overrides.m.
// Test: uikit_navigation_overrides.
- (void)_setStack:(NSArray<UIViewController *> *)controllers animated:(BOOL)animated
{
	UIViewController *oldTop = [self topViewController];
	for (UIViewController *controller in [_stack copy]) {
		if (![controllers containsObject:controller]) {
			[controller willMoveToParentViewController:nil];
			[controller _setContainerSafeAreaInsets:UIEdgeInsetsZero];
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
	if (controller == nil)
		return;
	if ([_stack containsObject:controller])
		[NSException raise:NSInvalidArgumentException
		            format:@"%@ is already on the navigation stack of %@", controller, self];
	[self loadViewIfNeeded];
	[self _setStack:[_stack arrayByAddingObject:controller] animated:animated];
}

- (UIViewController *)popViewControllerAnimated:(BOOL)animated
{
	if ([_stack count] < 2)
		return nil;
	UIViewController *top = [self topViewController];
	[self _setStack:[_stack subarrayWithRange:NSMakeRange(0, [_stack count] - 1)] animated:animated];
	return top;
}

- (NSArray<UIViewController *> *)popToViewController:(UIViewController *)controller animated:(BOOL)animated
{
	return [self _popToViewController:controller animated:animated];
}

- (NSArray<UIViewController *> *)_popToViewController:(UIViewController *)controller animated:(BOOL)animated
{
	NSUInteger index = [_stack indexOfObjectIdenticalTo:controller];
	if (index == NSNotFound)
		return nil;
	NSArray *popped = [_stack subarrayWithRange:NSMakeRange(index + 1, [_stack count] - index - 1)];
	if ([popped count] > 0)
		[self _setStack:[_stack subarrayWithRange:NSMakeRange(0, index + 1)] animated:animated];
	return popped;
}

- (NSArray<UIViewController *> *)popToRootViewControllerAnimated:(BOOL)animated
{
	UIViewController *root = [_stack firstObject];
	return root != nil ? [self _popToViewController:root animated:animated] : nil;
}

- (void)viewDidLoad
{
	[super viewDidLoad];
	if ([[self view] backgroundColor] == nil)
		[[self view] setBackgroundColor:[UIColor systemBackgroundColor]];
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

/* An empty controller has none until something asks for its bar, as on macOS 26.7.3. */
- (UINavigationBar *)_hostingNavigationBar
{
	if (_navigationBarHidden)
		return nil;
	return [_stack count] != 0 ? [self navigationBar] : _navigationBar;
}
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

/* Private transition-clipping flag queried/set by Mac Catalyst navigation controllers;
 * stored for round-trip compatibility, transition clipping itself is not yet modeled. */
- (BOOL)_clipUnderlapWhileTransitioning
{
	return _clipUnderlapWhileTransitioning;
}

- (void)_setClipUnderlapWhileTransitioning:(BOOL)clip
{
	_clipUnderlapWhileTransitioning = clip ? YES : NO;
}

/* For a subclass to call super.  The section is the content one, as observed on
 * macOS 26.7.3 for a controller of its own. */
- (BOOL)navigationBar:(UINavigationBar *)bar shouldPushItem:(UINavigationItem *)item { return YES; }
- (NSInteger)navigationBarNSToolbarSection:(UINavigationBar *)bar { return 3; }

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
