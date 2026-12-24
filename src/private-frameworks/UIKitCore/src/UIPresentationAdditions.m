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
/* The rest of the presentation controllers, the deprecated popover controller
 * and the split view controller's sizing API. */
#import "UIKitPrivate.h"
#import <objc/runtime.h>
#include <float.h>

/* Neither value is documented. */
const CGFloat UISheetPresentationControllerDetentInactive = CGFLOAT_MAX;
const CGFloat UISheetPresentationControllerAutomaticDimension = -FLT_MAX;

#define ASSOCIATED_OBJECT(getter, setter, type, policy) \
	- (type)getter { return objc_getAssociatedObject(self, sel_getName(@selector(getter))); } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, sel_getName(@selector(getter)), value, policy); }
#define ASSOCIATED_SCALAR(getter, setter, type, message, fallback) \
	- (type)getter { NSNumber *n = objc_getAssociatedObject(self, sel_getName(@selector(getter))); return n != nil ? (type)[n message] : (fallback); } \
	- (void)setter:(type)value { objc_setAssociatedObject(self, sel_getName(@selector(getter)), @(value), OBJC_ASSOCIATION_RETAIN_NONATOMIC); }

@implementation UIView (UIPopoverSourceItem)
@end
@implementation UIBarButtonItem (UIPopoverSourceItem)
@end

@implementation UIPopoverBackgroundView {
	CGFloat _arrowOffset;
	UIPopoverArrowDirection _arrowDirection;
}
+ (CGFloat)arrowBase { return 0; }
+ (CGFloat)arrowHeight { return 0; }
+ (UIEdgeInsets)contentViewInsets { return UIEdgeInsetsZero; }
+ (BOOL)wantsDefaultContentAppearance { return YES; }
- (CGFloat)arrowOffset { return _arrowOffset; }
- (void)setArrowOffset:(CGFloat)offset { _arrowOffset = offset; [self setNeedsLayout]; }
- (UIPopoverArrowDirection)arrowDirection { return _arrowDirection; }
- (void)setArrowDirection:(UIPopoverArrowDirection)direction { _arrowDirection = direction; [self setNeedsLayout]; }
@end

@implementation UIPopoverPresentationController (UIKitAdditions)

- (id<UIPopoverPresentationControllerSourceItem>)sourceItem
{
	return (id)[self barButtonItem] ?: (id)[self sourceView];
}

- (void)setSourceItem:(id<UIPopoverPresentationControllerSourceItem>)item
{
	BOOL bar = [item isKindOfClass:[UIBarButtonItem class]];
	[self setBarButtonItem:bar ? (UIBarButtonItem *)item : nil];
	[self setSourceView:bar ? nil : (UIView *)item];
}

- (UIEdgeInsets)popoverLayoutMargins
{
	NSValue *value = objc_getAssociatedObject(self, sel_getName(@selector(popoverLayoutMargins)));
	UIEdgeInsets margins = UIEdgeInsetsZero;
	[value getValue:&margins];
	return margins;
}

- (void)setPopoverLayoutMargins:(UIEdgeInsets)margins
{
	objc_setAssociatedObject(self, sel_getName(@selector(popoverLayoutMargins)),
	                         [NSValue valueWithBytes:&margins objCType:@encode(UIEdgeInsets)], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

ASSOCIATED_OBJECT(popoverBackgroundViewClass, setPopoverBackgroundViewClass, Class, OBJC_ASSOCIATION_RETAIN_NONATOMIC)

/* A Mac window is never compact, so this sheet is only configured, not used. */
- (UISheetPresentationController *)adaptiveSheetPresentationController
{
	UISheetPresentationController *sheet = objc_getAssociatedObject(self, sel_getName(@selector(adaptiveSheetPresentationController)));
	if (sheet == nil) {
		sheet = [[UISheetPresentationController alloc] initWithPresentedViewController:[self presentedViewController]
		                                                     presentingViewController:[self presentingViewController]];
		objc_setAssociatedObject(self, sel_getName(@selector(adaptiveSheetPresentationController)), sheet,
		                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return sheet;
}

@end

@implementation UIPopoverController {
	UIViewController *_content;
	__weak id<UIPopoverControllerDelegate> _delegate;
	NSArray *_passthroughViews;
	UIColor *_backgroundColor;
	UIEdgeInsets _margins;
	Class _backgroundViewClass;
	CGSize _size;
	UIPopoverArrowDirection _arrow;
}

- (instancetype)initWithContentViewController:(UIViewController *)controller
{
	if ((self = [super init])) {
		_content = controller;
		_arrow = UIPopoverArrowDirectionUnknown;
	}
	return self;
}

- (id<UIPopoverControllerDelegate>)delegate { return _delegate; }
- (void)setDelegate:(id<UIPopoverControllerDelegate>)delegate { _delegate = delegate; }
- (UIViewController *)contentViewController { return _content; }
- (void)setContentViewController:(UIViewController *)controller { [self setContentViewController:controller animated:NO]; }

/* The content of a visible popover is not exchanged in place. */
- (void)setContentViewController:(UIViewController *)controller animated:(BOOL)animated
{
	if ([self isPopoverVisible])
		[self dismissPopoverAnimated:NO];
	_content = controller;
}

- (CGSize)popoverContentSize { return _size.width > 0 ? _size : [_content preferredContentSize]; }
- (void)setPopoverContentSize:(CGSize)size { [self setPopoverContentSize:size animated:NO]; }
- (void)setPopoverContentSize:(CGSize)size animated:(BOOL)animated
{
	_size = size;
	[_content setPreferredContentSize:size];
}

- (BOOL)isPopoverVisible { return [_content presentingViewController] != nil; }
- (UIPopoverArrowDirection)popoverArrowDirection { return _arrow; }
- (NSArray *)passthroughViews { return _passthroughViews; }
- (void)setPassthroughViews:(NSArray *)views { _passthroughViews = [views copy]; }
- (UIColor *)backgroundColor { return _backgroundColor; }
- (void)setBackgroundColor:(UIColor *)color { _backgroundColor = [color copy]; }
- (UIEdgeInsets)popoverLayoutMargins { return _margins; }
- (void)setPopoverLayoutMargins:(UIEdgeInsets)margins { _margins = margins; }
- (Class)popoverBackgroundViewClass { return _backgroundViewClass; }
- (void)setPopoverBackgroundViewClass:(Class)cls { _backgroundViewClass = cls; }

- (void)_presentIn:(UIWindow *)window configure:(void (^)(UIPopoverPresentationController *))configure animated:(BOOL)animated
{
	UIViewController *presenter = [window rootViewController];
	while ([presenter presentedViewController] != nil)
		presenter = [presenter presentedViewController];
	if (presenter == nil || [self isPopoverVisible])
		return;
	[_content setModalPresentationStyle:UIModalPresentationPopover];
	UIPopoverPresentationController *popover = [_content popoverPresentationController];
	[popover setDelegate:self];
	[popover setPassthroughViews:_passthroughViews];
	configure(popover);
	[presenter presentViewController:_content animated:animated completion:^{
		self->_arrow = [popover arrowDirection];
	}];
}

- (void)presentPopoverFromRect:(CGRect)rect inView:(UIView *)view
      permittedArrowDirections:(UIPopoverArrowDirection)directions animated:(BOOL)animated
{
	[self _presentIn:[view window] configure:^(UIPopoverPresentationController *popover) {
		[popover setSourceView:view];
		[popover setSourceRect:rect];
		[popover setPermittedArrowDirections:directions];
	} animated:animated];
}

- (void)presentPopoverFromBarButtonItem:(UIBarButtonItem *)item
               permittedArrowDirections:(UIPopoverArrowDirection)directions animated:(BOOL)animated
{
	UIView *view = [item _view];
	[self _presentIn:[view window] configure:^(UIPopoverPresentationController *popover) {
		[popover setBarButtonItem:item];
		[popover setPermittedArrowDirections:directions];
	} animated:animated];
}

- (void)dismissPopoverAnimated:(BOOL)animated
{
	[[_content presentingViewController] dismissViewControllerAnimated:animated completion:nil];
}

- (BOOL)popoverPresentationControllerShouldDismissPopover:(UIPopoverPresentationController *)popover
{
	return ![_delegate respondsToSelector:@selector(popoverControllerShouldDismissPopover:)]
	       || [_delegate popoverControllerShouldDismissPopover:self];
}

- (BOOL)presentationControllerShouldDismiss:(UIPresentationController *)controller
{
	return [self popoverPresentationControllerShouldDismissPopover:(UIPopoverPresentationController *)controller];
}

- (void)presentationControllerDidDismiss:(UIPresentationController *)controller
{
	if ([_delegate respondsToSelector:@selector(popoverControllerDidDismissPopover:)])
		[_delegate popoverControllerDidDismissPopover:self];
}

@end

@implementation UIPresentationController (UIKitAdditions)

/* A Mac window is never compact; only a delegate asks for another style. */
- (UIModalPresentationStyle)adaptivePresentationStyle
{
	id<UIAdaptivePresentationControllerDelegate> delegate = [self delegate];
	if ([delegate respondsToSelector:@selector(adaptivePresentationStyleForPresentationController:)])
		return [delegate adaptivePresentationStyleForPresentationController:self];
	return UIModalPresentationNone;
}

- (UIModalPresentationStyle)adaptivePresentationStyleForTraitCollection:(UITraitCollection *)traits
{
	return [self adaptivePresentationStyle];
}

ASSOCIATED_OBJECT(overrideTraitCollection, setOverrideTraitCollection, UITraitCollection *, OBJC_ASSOCIATION_COPY_NONATOMIC)

@end

@implementation UISheetPresentationController (UIKitAdditions)
ASSOCIATED_SCALAR(prefersPageSizing, setPrefersPageSizing, BOOL, boolValue, YES)
@end

@implementation UITraitSplitViewControllerLayoutEnvironment
@end

@implementation UISplitViewController (UIKitAdditions)

- (BOOL)isShowingColumn:(UISplitViewControllerColumn)column
{
	UIViewController *controller = [self viewControllerForColumn:column];
	return [controller viewIfLoaded] != nil && ![[controller viewIfLoaded] isHidden];
}

/* Columns are always tiled. */
- (UISplitViewControllerSplitBehavior)splitBehavior { return UISplitViewControllerSplitBehaviorTile; }

- (void)_toggleDisplayMode
{
	[self setPreferredDisplayMode:[self displayMode] == UISplitViewControllerDisplayModeSecondaryOnly
	                              ? UISplitViewControllerDisplayModeAutomatic
	                              : UISplitViewControllerDisplayModeSecondaryOnly];
}

- (UIBarButtonItem *)displayModeButtonItem
{
	UIBarButtonItem *item = objc_getAssociatedObject(self, sel_getName(@selector(displayModeButtonItem)));
	if (item == nil) {
		item = [[UIBarButtonItem alloc] initWithImage:[UIImage systemImageNamed:@"sidebar.left"]
		                                        style:UIBarButtonItemStylePlain
		                                       target:self action:@selector(_toggleDisplayMode)];
		[item setTitle:@"Sidebar"];
		objc_setAssociatedObject(self, sel_getName(@selector(displayModeButtonItem)), item,
		                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return item;
}

ASSOCIATED_SCALAR(displayModeButtonVisibility, setDisplayModeButtonVisibility,
                  UISplitViewControllerDisplayModeButtonVisibility, integerValue,
                  UISplitViewControllerDisplayModeButtonVisibilityAutomatic)
ASSOCIATED_SCALAR(primaryBackgroundStyle, setPrimaryBackgroundStyle, UISplitViewControllerBackgroundStyle,
                  integerValue, UISplitViewControllerBackgroundStyleNone)

#define SPLIT_DIMENSION(getter, setter) \
	- (CGFloat)getter { NSNumber *n = objc_getAssociatedObject(self, sel_getName(@selector(getter))); \
	                    return n != nil ? [n doubleValue] : UISplitViewControllerAutomaticDimension; } \
	- (void)setter:(CGFloat)value { objc_setAssociatedObject(self, sel_getName(@selector(getter)), @(value), \
	                    OBJC_ASSOCIATION_RETAIN_NONATOMIC); if ([self isViewLoaded]) [[self view] setNeedsLayout]; }

SPLIT_DIMENSION(preferredSupplementaryColumnWidthFraction, setPreferredSupplementaryColumnWidthFraction)
SPLIT_DIMENSION(minimumSupplementaryColumnWidth, setMinimumSupplementaryColumnWidth)
SPLIT_DIMENSION(maximumSupplementaryColumnWidth, setMaximumSupplementaryColumnWidth)
SPLIT_DIMENSION(preferredSecondaryColumnWidthFraction, setPreferredSecondaryColumnWidthFraction)
SPLIT_DIMENSION(preferredSecondaryColumnWidth, setPreferredSecondaryColumnWidth)
SPLIT_DIMENSION(minimumSecondaryColumnWidth, setMinimumSecondaryColumnWidth)
SPLIT_DIMENSION(preferredInspectorColumnWidthFraction, setPreferredInspectorColumnWidthFraction)
SPLIT_DIMENSION(preferredInspectorColumnWidth, setPreferredInspectorColumnWidth)
SPLIT_DIMENSION(minimumInspectorColumnWidth, setMinimumInspectorColumnWidth)
SPLIT_DIMENSION(maximumInspectorColumnWidth, setMaximumInspectorColumnWidth)

- (CGFloat)supplementaryColumnWidth
{
	UIView *view = [[self viewControllerForColumn:UISplitViewControllerColumnSupplementary] viewIfLoaded];
	return view != nil && ![view isHidden] ? [view frame].size.width : 0;
}

@end

@implementation UIViewController (UIKitSplitCollapse)
/* The split view controller never collapses, so there is nothing to merge. */
- (void)collapseSecondaryViewController:(UIViewController *)secondary forSplitViewController:(UISplitViewController *)split {}
- (UIViewController *)separateSecondaryViewControllerForSplitViewController:(UISplitViewController *)split { return nil; }
@end

@implementation UIPageViewController (UIKitAdditions)
/* Pages have no swipe or tap gestures yet. */
- (NSArray *)gestureRecognizers { return @[]; }
@end
