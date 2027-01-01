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
/* The parts of UIViewController around containment, appearance, preferences,
 * editing and the legacy API.  A Mac window has no status bar, home indicator
 * or rotation, so those preferences are kept at their documented defaults and
 * the "needs update" calls have nothing to redraw. */
#import "UIKitPrivate.h"
#import "UIKitCoreAppearancePrivate.h"
#import "UIKitBarsPrivate.h"
#import <objc/runtime.h>

NSExceptionName const UIViewControllerHierarchyInconsistencyException = @"UIViewControllerHierarchyInconsistency";
NSNotificationName const UIViewControllerShowDetailTargetDidChangeNotification =
	@"UIViewControllerShowDetailTargetDidChangeNotification";

@interface _UIViewControllerExtras : NSObject {
@public
	BOOL _editing;
	UIBarButtonItem *_editButton;
	BOOL _transitioning;
	BOOL _appearing;
	BOOL _appearanceAnimated;
	BOOL _capturesStatusBar;
	BOOL _noExtendedLayout;
	NSUInteger _edges;
	BOOL _includesOpaqueBars;
	BOOL _noScrollViewInsets;
	BOOL _fullScreenLayout;
	BOOL _ignoresMinimumMargins;
	BOOL _noModalActions;
	BOOL _noFocusRestore;
	NSString *_trackingName;
	NSMutableDictionary<NSNumber *, NSValue *> *_contentScrollViews;
	id _unavailableConfiguration;
	UIView *_unavailableView;
	BOOL _needsUnavailableUpdate;
	BOOL _needsPropertyUpdate;
	UITraitCollection *_overrideFromParent;
}
@end

@implementation _UIViewControllerExtras
- (instancetype)init
{
	if ((self = [super init]))
		_edges = UIRectEdgeAll;
	return self;
}
@end

static const void *extrasKey = &extrasKey;

static _UIViewControllerExtras *extras(UIViewController *controller)
{
	_UIViewControllerExtras *info = objc_getAssociatedObject(controller, extrasKey);
	if (info == nil) {
		info = [[_UIViewControllerExtras alloc] init];
		objc_setAssociatedObject(controller, extrasKey, info, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return info;
}

#pragma mark - Legacy data classes

@interface _UIViewControllerPreviewingContext : NSObject <UIViewControllerPreviewing>
@property (nonatomic, weak) id delegate;
@property (nonatomic, weak) UIView *sourceView;
@property (nonatomic) CGRect sourceRect;
@end

@implementation _UIViewControllerPreviewingContext
/* No force touch: nothing ever starts a preview. */
- (UIGestureRecognizer *)previewingGestureRecognizerForFailureRelationship { return nil; }
@end

@implementation UIPreviewAction {
	NSString *_title;
	void (^_handler)(UIPreviewAction *, UIViewController *);
}

+ (instancetype)actionWithTitle:(NSString *)title style:(UIPreviewActionStyle)style
                        handler:(void (^)(UIPreviewAction *, UIViewController *))handler
{
	UIPreviewAction *action = [[self alloc] init];
	action->_title = [title copy];
	action->_handler = [handler copy];
	return action;
}

- (NSString *)title { return _title; }
- (void (^)(UIPreviewAction *, UIViewController *))handler { return _handler; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

@implementation UIPreviewActionGroup {
	NSString *_title;
	NSArray *_actions;
}

+ (instancetype)actionGroupWithTitle:(NSString *)title style:(UIPreviewActionStyle)style actions:(NSArray *)actions
{
	UIPreviewActionGroup *group = [[self alloc] init];
	group->_title = [title copy];
	group->_actions = [actions copy];
	return group;
}

- (NSString *)title { return _title; }
- (id)copyWithZone:(NSZone *)zone { return self; }

@end

#pragma mark - Appearance

@implementation UIViewController (UIKitAppearanceForwarding)

- (void)viewIsAppearing:(BOOL)animated {}
- (BOOL)shouldAutomaticallyForwardAppearanceMethods { return YES; }
- (BOOL)shouldAutomaticallyForwardRotationMethods { return YES; }
- (BOOL)automaticallyForwardAppearanceAndRotationMethodsToChildViewControllers { return YES; }

/* For containers that turned automatic forwarding off, or that move a child's
 * view themselves. */
- (void)beginAppearanceTransition:(BOOL)appearing animated:(BOOL)animated
{
	_UIViewControllerExtras *info = extras(self);
	if (info->_transitioning && info->_appearing == appearing)
		return;
	info->_transitioning = YES;
	info->_appearing = appearing;
	info->_appearanceAnimated = animated;
	[self _beginAppearance:appearing animated:animated];
}

- (void)endAppearanceTransition
{
	_UIViewControllerExtras *info = extras(self);
	if (!info->_transitioning)
		return;
	info->_transitioning = NO;
	[self _endAppearance:info->_appearing animated:info->_appearanceAnimated];
}

- (void)transitionFromViewController:(UIViewController *)from toViewController:(UIViewController *)to
                            duration:(NSTimeInterval)duration options:(NSUInteger)options
                          animations:(void (^)(void))animations completion:(void (^)(BOOL))completion
{
	if ([from parentViewController] != self || [to parentViewController] != self)
		[NSException raise:UIViewControllerHierarchyInconsistencyException
		            format:@"%@ and %@ must both be children of %@", from, to, self];
	UIView *old = [from view];
	UIView *new = [to view];
	UIView *container = [old superview] ?: [self view];
	BOOL animated = duration > 0;
	[new setFrame:[old frame]];
	[from beginAppearanceTransition:NO animated:animated];
	[to beginAppearanceTransition:YES animated:animated];
	[container insertSubview:new aboveSubview:old];
	void (^finish)(BOOL) = ^(BOOL finished) {
		[old removeFromSuperview];
		[from endAppearanceTransition];
		[to endAppearanceTransition];
		if (completion != nil)
			completion(finished);
	};
	if (animated) {
		[UIView animateWithDuration:duration delay:0 options:options
		                 animations:animations ?: ^{} completion:finish];
	} else {
		if (animations != nil)
			animations();
		finish(YES);
	}
}

- (void)viewLayoutMarginsDidChange {}
- (void)viewSafeAreaInsetsDidChange {}
/* Views are never unloaded, so these are not sent. */
- (void)viewWillUnload {}
- (void)viewDidUnload {}
- (void)didReceiveMemoryWarning {}

- (void)setNeedsUpdateProperties
{
	_UIViewControllerExtras *info = extras(self);
	if (info->_needsPropertyUpdate)
		return;
	info->_needsPropertyUpdate = YES;
	dispatch_async(dispatch_get_main_queue(), ^{ [self updatePropertiesIfNeeded]; });
}

- (void)updatePropertiesIfNeeded
{
	_UIViewControllerExtras *info = extras(self);
	if (!info->_needsPropertyUpdate)
		return;
	info->_needsPropertyUpdate = NO;
	[self updateProperties];
}

- (void)updateProperties {}

@end

#pragma mark - Preferences

@implementation UIViewController (UIKitAppearancePreferences)

- (void)setNeedsStatusBarAppearanceUpdate {}
- (UIStatusBarStyle)preferredStatusBarStyle { return UIStatusBarStyleDefault; }
- (BOOL)prefersStatusBarHidden { return NO; }
- (UIStatusBarAnimation)preferredStatusBarUpdateAnimation { return UIStatusBarAnimationFade; }
- (UIViewController *)childViewControllerForStatusBarStyle { return nil; }
- (UIViewController *)childViewControllerForStatusBarHidden { return nil; }
- (BOOL)modalPresentationCapturesStatusBarAppearance { return extras(self)->_capturesStatusBar; }
- (void)setModalPresentationCapturesStatusBarAppearance:(BOOL)captures { extras(self)->_capturesStatusBar = captures; }

- (BOOL)prefersHomeIndicatorAutoHidden { return NO; }
- (UIViewController *)childViewControllerForHomeIndicatorAutoHidden { return nil; }
- (void)setNeedsUpdateOfHomeIndicatorAutoHidden {}
- (BOOL)prefersPointerLocked { return NO; }
- (UIViewController *)childViewControllerForPointerLock { return nil; }
- (void)setNeedsUpdateOfPrefersPointerLocked {}
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures { return UIRectEdgeNone; }
- (UIViewController *)childViewControllerForScreenEdgesDeferringSystemGestures { return nil; }
- (void)setNeedsUpdateOfScreenEdgesDeferringSystemGestures {}
- (BOOL)prefersInterfaceOrientationLocked { return NO; }
- (UIViewController *)childViewControllerForInterfaceOrientationLock { return nil; }
- (void)setNeedsUpdateOfPrefersInterfaceOrientationLocked {}

/* The Mac Catalyst idiom is the pad's: every orientation is supported. */
- (BOOL)shouldAutorotate { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskAll; }
- (UIInterfaceOrientation)preferredInterfaceOrientationForPresentation { return UIInterfaceOrientationPortrait; }
- (void)setNeedsUpdateOfSupportedInterfaceOrientations {}
+ (void)attemptRotationToDeviceOrientation {}
- (BOOL)shouldAutorotateToInterfaceOrientation:(UIInterfaceOrientation)orientation
{
	return orientation == UIInterfaceOrientationPortrait;
}
- (UIView *)rotatingHeaderView { return nil; }
- (UIView *)rotatingFooterView { return nil; }
- (void)willRotateToInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration {}
- (void)didRotateFromInterfaceOrientation:(UIInterfaceOrientation)orientation {}
- (void)willAnimateRotationToInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration {}
- (void)willAnimateFirstHalfOfRotationToInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration {}
- (void)didAnimateFirstHalfOfRotationToInterfaceOrientation:(UIInterfaceOrientation)orientation {}
- (void)willAnimateSecondHalfOfRotationFromInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration {}

- (UIRectEdge)edgesForExtendedLayout { return extras(self)->_edges; }
- (void)setEdgesForExtendedLayout:(UIRectEdge)edges { extras(self)->_edges = edges; }
- (BOOL)extendedLayoutIncludesOpaqueBars { return extras(self)->_includesOpaqueBars; }
- (void)setExtendedLayoutIncludesOpaqueBars:(BOOL)includes { extras(self)->_includesOpaqueBars = includes; }
- (BOOL)automaticallyAdjustsScrollViewInsets { return !extras(self)->_noScrollViewInsets; }
- (void)setAutomaticallyAdjustsScrollViewInsets:(BOOL)adjusts { extras(self)->_noScrollViewInsets = !adjusts; }
- (BOOL)wantsFullScreenLayout { return extras(self)->_fullScreenLayout; }
- (void)setWantsFullScreenLayout:(BOOL)wants { extras(self)->_fullScreenLayout = wants; }
- (BOOL)viewRespectsSystemMinimumLayoutMargins { return !extras(self)->_ignoresMinimumMargins; }
- (void)setViewRespectsSystemMinimumLayoutMargins:(BOOL)respects { extras(self)->_ignoresMinimumMargins = !respects; }
/* 16 in a narrow view and 20 in a wide one. GUESS: the limit; macOS 27.3 has 16 at a width of 380 and 20 at 500. */
- (NSDirectionalEdgeInsets)systemMinimumLayoutMargins
{
	CGFloat margin = [self isViewLoaded] && [[self view] bounds].size.width < 414 ? 16 : 20;
	return (NSDirectionalEdgeInsets){0, margin, 0, margin};
}
/* A form sheet keeps the keyboard up by default. */
- (BOOL)disablesAutomaticKeyboardDismissal { return [self modalPresentationStyle] == UIModalPresentationFormSheet; }
- (BOOL)performsActionsWhilePresentingModally { return !extras(self)->_noModalActions; }
- (void)setPerformsActionsWhilePresentingModally:(BOOL)performs { extras(self)->_noModalActions = !performs; }
- (BOOL)restoresFocusAfterTransition { return !extras(self)->_noFocusRestore; }
- (void)setRestoresFocusAfterTransition:(BOOL)restores { extras(self)->_noFocusRestore = !restores; }
- (NSString *)interactionActivityTrackingBaseName { return extras(self)->_trackingName; }
- (void)setInteractionActivityTrackingBaseName:(NSString *)name { extras(self)->_trackingName = [name copy]; }
- (NSExtensionContext *)extensionContext { return nil; }

- (UIPresentationController *)activePresentationController
{
	for (UIViewController *controller = self; controller != nil; controller = [controller parentViewController])
		if ([controller presentingViewController] != nil)
			return [controller presentationController];
	return nil;
}

- (void)setContentScrollView:(UIScrollView *)scrollView forEdge:(NSDirectionalRectEdge)edge
{
	_UIViewControllerExtras *info = extras(self);
	if (info->_contentScrollViews == nil)
		info->_contentScrollViews = [[NSMutableDictionary alloc] init];
	/* Weak: the controller does not keep the scroll view alive. One entry per edge, so that
	 * setting several edges at once answers for each of them. */
	for (NSUInteger bit = NSDirectionalRectEdgeTop; bit <= NSDirectionalRectEdgeTrailing; bit <<= 1)
		if (edge & bit)
			[info->_contentScrollViews setValue:scrollView != nil ? [NSValue valueWithNonretainedObject:scrollView] : nil
			                             forKey:(id)@(bit)];
}

- (UIScrollView *)contentScrollViewForEdge:(NSDirectionalRectEdge)edge
{
	return [extras(self)->_contentScrollViews[@(edge)] nonretainedObjectValue];
}

/* GUESS: private precursor to setContentScrollView:forEdge:, observed at
 * runtime; bitmask fan-out to setContentScrollView:forEdge: is unmeasured on
 * macOS (test: tests/src/uikit_controllers_observable_scrollview.m). */
- (void)_setObservableScrollView:(UIScrollView *)scrollView forEdges:(UIRectEdge)edges
{
	static const struct { UIRectEdge rect; NSDirectionalRectEdge dir; } map[] = {
		{ UIRectEdgeTop, NSDirectionalRectEdgeTop },
		{ UIRectEdgeLeft, NSDirectionalRectEdgeLeading },
		{ UIRectEdgeBottom, NSDirectionalRectEdgeBottom },
		{ UIRectEdgeRight, NSDirectionalRectEdgeTrailing },
	};
	for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
		if (edges & map[i].rect)
			[self setContentScrollView:scrollView forEdge:map[i].dir];
	}
}

- (UIScrollView *)_barScrollViewForEdge:(NSDirectionalRectEdge)edge
{
	UIScrollView *chosen = [self contentScrollViewForEdge:edge];
	if (chosen != nil)
		return chosen;
	for (UIView *view = [self viewIfLoaded]; view != nil; view = [[view subviews] firstObject])
		if ([view isKindOfClass:[UIScrollView class]])
			return (UIScrollView *)view;
	return nil;
}

@end

#pragma mark - Editing

@implementation UIViewController (UIKitEditing)

- (BOOL)isEditing { return extras(self)->_editing; }
- (void)setEditing:(BOOL)editing { [self setEditing:editing animated:NO]; }

- (void)setEditing:(BOOL)editing animated:(BOOL)animated
{
	_UIViewControllerExtras *info = extras(self);
	info->_editing = editing;
	[info->_editButton setTitle:editing ? @"Done" : @"Edit"];
	[info->_editButton setStyle:editing ? UIBarButtonItemStyleDone : UIBarButtonItemStylePlain];
}

- (void)_toggleEditing
{
	[self setEditing:![self isEditing] animated:YES];
}

- (UIBarButtonItem *)editButtonItem
{
	_UIViewControllerExtras *info = extras(self);
	if (info->_editButton == nil) {
		info->_editButton = [[UIBarButtonItem alloc] initWithTitle:@"Edit" style:UIBarButtonItemStylePlain
		                                                    target:self action:@selector(_toggleEditing)];
		if (info->_editing)
			[self setEditing:YES animated:NO];
	}
	return info->_editButton;
}

@end

#pragma mark - Show targets

@implementation UIViewController (UIKitShowTargets)

/* A controller performs an action when its class implements it and
 * UIViewController's own implementation is not the one used. */
- (BOOL)_overridesAction:(SEL)action sender:(id)sender
{
	if (![self respondsToSelector:action])
		return NO;
	Method base = class_getInstanceMethod([UIViewController class], action);
	if (base != NULL && class_getMethodImplementation([self class], action) == method_getImplementation(base))
		return NO;
	return [self canPerformAction:action withSender:sender];
}

/* The receiver, else the nearest ancestor or presenter that overrides. */
- (UIViewController *)targetViewControllerForAction:(SEL)action sender:(id)sender
{
	UIViewController *controller = self;
	while (controller != nil) {
		if ([controller _overridesAction:action sender:sender])
			return controller;
		controller = [controller parentViewController] ?: [controller presentingViewController];
	}
	return nil;
}

@end

@implementation UINavigationController (UIKitShow)
- (void)showViewController:(UIViewController *)controller sender:(id)sender
{
	[self pushViewController:controller animated:YES];
}
@end

@implementation UISplitViewController (UIKitShow)
- (void)showDetailViewController:(UIViewController *)controller sender:(id)sender
{
	[self setViewController:controller forColumn:UISplitViewControllerColumnSecondary];
}
@end

#pragma mark - Content unavailable

@implementation UIViewController (UIKitContentUnavailable)

- (id)contentUnavailableConfiguration { return extras(self)->_unavailableConfiguration; }
- (UIContentUnavailableConfigurationState *)contentUnavailableConfigurationState
{
	return [[UIContentUnavailableConfigurationState alloc] initWithTraitCollection:[self traitCollection]];
}

- (void)setContentUnavailableConfiguration:(id)configuration
{
	_UIViewControllerExtras *info = extras(self);
	info->_unavailableConfiguration = [configuration copy];
	[info->_unavailableView removeFromSuperview];
	info->_unavailableView = nil;
	if (![configuration respondsToSelector:@selector(makeContentView)])
		return;
	UIView *view = [configuration performSelector:@selector(makeContentView)];
	[view setFrame:[[self view] bounds]];
	[view setAutoresizingMask:UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight];
	[[self view] addSubview:view];
	info->_unavailableView = view;
}

- (void)setNeedsUpdateContentUnavailableConfiguration
{
	_UIViewControllerExtras *info = extras(self);
	if (info->_needsUnavailableUpdate)
		return;
	info->_needsUnavailableUpdate = YES;
	dispatch_async(dispatch_get_main_queue(), ^{
		info->_needsUnavailableUpdate = NO;
		[self updateContentUnavailableConfigurationUsingState:[self contentUnavailableConfigurationState]];
	});
}

- (void)updateContentUnavailableConfigurationUsingState:(UIContentUnavailableConfigurationState *)state {}

@end

#pragma mark - Content container

@implementation UIViewController (UIContentContainer)

- (void)preferredContentSizeDidChangeForChildContentContainer:(id<UIContentContainer>)container {}
- (void)systemLayoutFittingSizeDidChangeForChildContentContainer:(id<UIContentContainer>)container {}

- (CGSize)sizeForChildContentContainer:(id<UIContentContainer>)container withParentContainerSize:(CGSize)parentSize
{
	return parentSize;
}

- (void)viewWillTransitionToSize:(CGSize)size withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator
{
	for (UIViewController *child in [self childViewControllers])
		[child viewWillTransitionToSize:[self sizeForChildContentContainer:child withParentContainerSize:size]
		      withTransitionCoordinator:coordinator];
}

- (void)willTransitionToTraitCollection:(UITraitCollection *)collection
              withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator
{
	for (UIViewController *child in [self childViewControllers])
		[child willTransitionToTraitCollection:collection withTransitionCoordinator:coordinator];
}

@end

#pragma mark - Traits and legacy API

@implementation UIViewController (UIKitTraitAndLegacy)

- (void)setOverrideTraitCollection:(UITraitCollection *)collection forChildViewController:(UIViewController *)child
{
	if (child == nil)
		return;
	extras(child)->_overrideFromParent = collection;
	[[child viewIfLoaded] _traitsMayHaveChanged];
}

- (UITraitCollection *)overrideTraitCollectionForChildViewController:(UIViewController *)child
{
	return child != nil ? extras(child)->_overrideFromParent : nil;
}

- (UITraitCollection *)_parentOverrideTraits
{
	_UIViewControllerExtras *info = objc_getAssociatedObject(self, extrasKey);
	return info != nil ? info->_overrideFromParent : nil;
}

- (void)updateTraitsIfNeeded
{
	[[self viewIfLoaded] _traitsMayHaveChanged];
}

- (id<UIViewControllerPreviewing>)registerForPreviewingWithDelegate:(id<UIViewControllerPreviewingDelegate>)delegate
                                                          sourceView:(UIView *)sourceView
{
	_UIViewControllerPreviewingContext *context = [[_UIViewControllerPreviewingContext alloc] init];
	context.delegate = delegate;
	context.sourceView = sourceView;
	context.sourceRect = [sourceView bounds];
	return context;
}

- (void)unregisterForPreviewingWithContext:(id<UIViewControllerPreviewing>)previewing {}
- (NSArray *)previewActionItems { return @[]; }

- (void)presentModalViewController:(UIViewController *)controller animated:(BOOL)animated
{
	[self presentViewController:controller animated:animated completion:nil];
}

- (void)dismissModalViewControllerAnimated:(BOOL)animated
{
	[self dismissViewControllerAnimated:animated completion:nil];
}

- (UIViewController *)modalViewController { return [self presentedViewController]; }
- (BOOL)isModalInPopover { return [self isModalInPresentation]; }
- (void)setModalInPopover:(BOOL)modal { [self setModalInPresentation:modal]; }
- (CGSize)contentSizeForViewInPopover { return [self preferredContentSize]; }
- (void)setContentSizeForViewInPopover:(CGSize)size { [self setPreferredContentSize:size]; }

@end
