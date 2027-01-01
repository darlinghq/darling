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
#import "UINibLoadingPrivate.h"
#import "UIKitPrivate.h"

@implementation UIViewController {
	UIView *_view;
	NSString *_nibName;
	NSBundle *_nibBundle;
	NSString *_title;
	CGSize _preferredContentSize;
	__weak UIViewController *_parentViewController;
	NSMutableArray<UIViewController *> *_childViewControllers;
	BOOL _movingToParent;
	BOOL _movingFromParent;
}

- (instancetype)init
{
	return [self initWithNibName:nil bundle:nil];
}

- (instancetype)initWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	return [self _initControllerWithNibName:nibName bundle:bundle];
}

- (instancetype)_initControllerWithNibName:(NSString *)nibName bundle:(NSBundle *)bundle
{
	if ((self = [super init])) {
		_nibName = [nibName copy];
		_nibBundle = bundle;
		_childViewControllers = [[NSMutableArray alloc] init];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init])) {
		_childViewControllers = [[NSMutableArray alloc] init];
		_nibName = [UIViewControllerNibNameFromCoder(coder) copy];
		_nibBundle = UIViewControllerNibBundleFromCoder(coder);
		UIViewControllerDecodeNibValues(self, coder);
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	UIViewControllerEncodeNibValues(self, coder);
}

- (NSString *)nibName { return _nibName; }
- (NSBundle *)nibBundle { return _nibBundle; }

#pragma mark - View

- (UIView *)view
{
	[self loadViewIfNeeded];
	return _view;
}

/* Setting nil releases the view; the next access loads it again. */
- (void)setView:(UIView *)view
{
	if (_view == view)
		return;
	if ([_view _viewController] == self)
		[_view _setViewController:nil];
	_view = view;
	[view _setViewController:self];
}

- (UIView *)viewIfLoaded
{
	return _view;
}

- (BOOL)isViewLoaded
{
	return _view != nil;
}

- (void)loadViewIfNeeded
{
	if (_view != nil)
		return;
	[self loadView];
	if (_view == nil)
		[self setView:[[UIView alloc] initWithFrame:[[UIScreen mainScreen] bounds]]];
	[self viewDidLoad];
}

/* The view comes from the controller's nib (its storyboard's view nib, the
 * nib named by nibName, or the nib named after its class); without one it
 * is an empty view the size of the main screen. */
/* These controllers make their view themselves. */
static BOOL makesOwnView(UIViewController *controller)
{
	// QUIRK: they never look for an interface file, neither one named at creation nor one
	// with the name of their class. Not documented. Evidence: black-box observation on
	// macOS 26.7.3 (tier 2), probe mac-probes/uikit-container-controllers-nib.m.
	// Test: uikit_tab_bar_controller_load.
	return [controller isKindOfClass:[UITabBarController class]] || [controller isKindOfClass:[UINavigationController class]]
	    || [controller isKindOfClass:[UISplitViewController class]] || [controller isKindOfClass:[UIPageViewController class]];
}

- (void)loadView
{
	if (!makesOwnView(self) && [self _loadViewFromNib])
		return;
	[self setView:[[UIView alloc] initWithFrame:[[UIScreen mainScreen] bounds]]];
}

- (void)viewDidLoad {}
- (void)viewWillAppear:(BOOL)animated {}
- (void)viewDidAppear:(BOOL)animated {}
- (void)viewWillDisappear:(BOOL)animated {}
- (void)viewDidDisappear:(BOOL)animated {}
- (void)viewWillLayoutSubviews {}
- (void)viewDidLayoutSubviews {}

/* Appearance goes to the controller and then to each child whose view is in
 * the controller's view. */
- (void)_beginAppearance:(BOOL)appearing animated:(BOOL)animated
{
	if (appearing)
		[self viewWillAppear:animated];
	else
		[self viewWillDisappear:animated];
	if (![self shouldAutomaticallyForwardAppearanceMethods])
		return;
	for (UIViewController *child in [_childViewControllers copy])
		if ([[child viewIfLoaded] isDescendantOfView:_view])
			[child _beginAppearance:appearing animated:animated];
}

- (void)_endAppearance:(BOOL)appearing animated:(BOOL)animated
{
	if (appearing) {
		/* The view is in its window and laid out by now. */
		[self viewIsAppearing:animated];
		[self viewDidAppear:animated];
	} else {
		[self viewDidDisappear:animated];
	}
	if (![self shouldAutomaticallyForwardAppearanceMethods])
		return;
	for (UIViewController *child in [_childViewControllers copy])
		if ([[child viewIfLoaded] isDescendantOfView:_view])
			[child _endAppearance:appearing animated:animated];
}

/* QUIRK: a controller whose view isn't in a window can't become the first responder; unlike a view, it doesn't get the
 * focus later either.  Not documented.  Evidence: black-box observation in a Mac Catalyst process on macOS 27.3 (tier 2);
 * not observed on iOS, where the call is carried out.  Test: tests/src/uikit_first_responder_window.m */
- (BOOL)becomeFirstResponder
{
	if (!_UIKitIsIOS() && [[self viewIfLoaded] window] == nil)
		return NO;
	return [super becomeFirstResponder];
}

/* The next responder is the superview of the controller's view, or the
 * parent controller when the view is not in a hierarchy. */
- (UIResponder *)nextResponder
{
	UIView *superview = [_view superview];
	if (superview != nil)
		return superview;
	return _parentViewController;
}

#pragma mark - Properties

- (NSString *)title { return _title; }
- (void)setTitle:(NSString *)title
{
	_title = [title copy];
	[self _titleChanged];
}
- (CGSize)preferredContentSize { return _preferredContentSize; }
- (void)setPreferredContentSize:(CGSize)size
{
	if (CGSizeEqualToSize(size, _preferredContentSize))
		return;
	_preferredContentSize = size;
	[_parentViewController preferredContentSizeDidChangeForChildContentContainer:self];
}

#pragma mark - Containment

- (UIViewController *)parentViewController
{
	return _parentViewController;
}

- (void)_setParentViewController:(UIViewController *)parent
{
	_parentViewController = parent;
}

- (NSArray<UIViewController *> *)childViewControllers
{
	return [_childViewControllers copy];
}

/* Adding a child calls its willMoveToParentViewController:; the container
 * calls didMoveToParentViewController: when its transition is done. */
- (void)addChildViewController:(UIViewController *)child
{
	if (child == nil || child == self)
		return;
	if (child->_parentViewController == self)
		return;
	[child removeFromParentViewController];
	child->_movingToParent = YES;
	[child willMoveToParentViewController:self];
	[_childViewControllers addObject:child];
	child->_parentViewController = self;
}

/* Removing a child calls its didMoveToParentViewController: with nil; the
 * container calls willMoveToParentViewController:nil before. */
- (void)removeFromParentViewController
{
	UIViewController *parent = _parentViewController;
	if (parent == nil)
		return;
	_movingFromParent = YES;
	[parent->_childViewControllers removeObjectIdenticalTo:self];
	_parentViewController = nil;
	[self didMoveToParentViewController:nil];
}

- (void)willMoveToParentViewController:(UIViewController *)parent {}

- (void)didMoveToParentViewController:(UIViewController *)parent
{
	_movingToParent = NO;
	_movingFromParent = NO;
}

- (BOOL)isMovingFromParentViewController
{
	return _movingFromParent;
}

- (BOOL)isMovingToParentViewController
{
	return _movingToParent;
}

@end
