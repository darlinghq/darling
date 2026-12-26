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
/* The navigation controller's gesture recognizers and bar hiding. */
#import "UIKitBarsPrivate.h"
#import "UIGestureRecognizerPrivate.h"
#import <objc/runtime.h>

@implementation UINavigationController (UIKitAdditions)

- (instancetype)initWithNavigationBarClass:(Class)barClass toolbarClass:(Class)toolbarClass
{
	if ((self = [self _initControllerWithNibName:nil bundle:nil]))
		[self _setBarClass:barClass toolbarClass:toolbarClass];
	return self;
}

- (UIGestureRecognizer *)_recognizer:(const char *)key make:(UIGestureRecognizer *(^)(void))make
{
	UIGestureRecognizer *recognizer = objc_getAssociatedObject(self, key);
	if (recognizer == nil) {
		recognizer = make();
		objc_setAssociatedObject(self, key, recognizer, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[[self view] addGestureRecognizer:recognizer];
	}
	return recognizer;
}

- (void)_popFromGesture:(UIPanGestureRecognizer *)pan
{
	if ([pan state] == UIGestureRecognizerStateEnded
	    && [pan translationInView:[self view]].x > [[self view] bounds].size.width / 3)
		[self popViewControllerAnimated:YES];
}

/* A drag from the left edge goes back. */
- (UIGestureRecognizer *)interactivePopGestureRecognizer
{
	return [self _recognizer:"interactivePop" make:^{
		UIScreenEdgePanGestureRecognizer *pan = [[UIScreenEdgePanGestureRecognizer alloc]
			initWithTarget:self action:@selector(_popFromGesture:)];
		[pan setEdges:UIRectEdgeLeft];
		return (UIGestureRecognizer *)pan;
	}];
}

/* The drag from anywhere in the content is off until an app enables it. */
- (UIGestureRecognizer *)interactiveContentPopGestureRecognizer
{
	return [self _recognizer:"contentPop" make:^{
		UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self
		                                                                       action:@selector(_popFromGesture:)];
		[pan setEnabled:NO];
		return (UIGestureRecognizer *)pan;
	}];
}

- (void)_setBarsHidden:(BOOL)hidden
{
	[self setNavigationBarHidden:hidden animated:YES];
	if ([[self topViewController] toolbarItems] != nil)
		[self setToolbarHidden:hidden animated:YES];
}

- (void)_tapToHide:(UIGestureRecognizer *)tap { [self _setBarsHidden:![self isNavigationBarHidden]]; }

- (void)_swipeToHide:(UIPanGestureRecognizer *)pan
{
	CGFloat y = [pan translationInView:[self view]].y;
	if ([pan state] == UIGestureRecognizerStateEnded && fabs(y) > 20)
		[self _setBarsHidden:y < 0];
}

- (UIGestureRecognizer *)barHideOnTapGestureRecognizer
{
	return [self _recognizer:"tapHide" make:^{
		UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(_tapToHide:)];
		[tap setEnabled:NO];
		return (UIGestureRecognizer *)tap;
	}];
}

- (UIGestureRecognizer *)barHideOnSwipeGestureRecognizer
{
	return [self _recognizer:"swipeHide" make:^{
		UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(_swipeToHide:)];
		[pan setEnabled:NO];
		return (UIGestureRecognizer *)pan;
	}];
}

- (BOOL)hidesBarsOnTap { return [[self barHideOnTapGestureRecognizer] isEnabled]; }
- (void)setHidesBarsOnTap:(BOOL)hides { [[self barHideOnTapGestureRecognizer] setEnabled:hides]; }
- (BOOL)hidesBarsOnSwipe { return [[self barHideOnSwipeGestureRecognizer] isEnabled]; }
- (void)setHidesBarsOnSwipe:(BOOL)hides { [[self barHideOnSwipeGestureRecognizer] setEnabled:hides]; }

/* A Mac has no software keyboard and is never vertically compact, so these
 * two never hide anything. */
- (BOOL)hidesBarsWhenKeyboardAppears { return [objc_getAssociatedObject(self, "keyboardHide") boolValue]; }
- (void)setHidesBarsWhenKeyboardAppears:(BOOL)hides { objc_setAssociatedObject(self, "keyboardHide", @(hides), OBJC_ASSOCIATION_RETAIN_NONATOMIC); }
- (BOOL)hidesBarsWhenVerticallyCompact { return [objc_getAssociatedObject(self, "compactHide") boolValue]; }
- (void)setHidesBarsWhenVerticallyCompact:(BOOL)hides { objc_setAssociatedObject(self, "compactHide", @(hides), OBJC_ASSOCIATION_RETAIN_NONATOMIC); }

@end
