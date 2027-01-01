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
/* Functions and constants that applications bind in UIKit without a public declaration.
 *
 * Arguments and results: found by calling the functions on macOS 26.7.3 (x86-64) with different values.  Where Darling
 * answers differently, or the meaning is inferred from the name, the function says so.
 * Test: tests/src/uikit_private_functions.m */
#import "UIKitPrivate.h"
#import <CoreGraphics/CoreGraphicsPrivate.h>

const CGFloat _UISheetCornerRadius = 8;
const CGFloat _UICollectionListLayoutUnavailable = -1000;

/* By its name, whether the Liquid Glass design is on.  macOS 26 answers YES; Darling does not draw that design. */
BOOL _UISolariumEnabled(void) { return NO; }

/* macOS 26 answers YES.  Darling does not use the configuration and handler of UIMainMenuSystem yet, so an application
 * should not depend on them. */
BOOL _UIEnhancedMainMenuEnabled(void) { return NO; }

/* The answer for an extension is inferred from the name; an application gets NO. */
BOOL _UIApplicationIsExtension(void)
{
	return [[[[NSBundle mainBundle] bundlePath] pathExtension] isEqualToString:@"appex"];
}

/* Full Keyboard Access is not implemented. */
BOOL _UIAccessibilityFullKeyboardAccessEnabled(void) { return NO; }

float UIAnimationDragCoefficient(void) { return 1; }

CGFloat UIInterfaceGetContentDisabledAlpha(void) { return 0.4; }

NSString *UISystemRootDirectory(void) { return @"/"; }

/* macOS answers nil for the web addresses of applications and books too. */
NSURL *UIITunesStoreResolvedURLForHTTPURL(NSURL *url) { return nil; }

/* macOS raises an exception for a string that is not a category; Darling's public function sorts it first. */
NSComparisonResult _UIContentSizeCategoryCompareToContentSizeCategory(UIContentSizeCategory a, UIContentSizeCategory b)
{
	return UIContentSizeCategoryCompareToCategory(a, b);
}

BOOL _UIContentSizeCategoryIsAccessibilityContentSizeCategory(UIContentSizeCategory category)
{
	return UIContentSizeCategoryIsAccessibilityCategory(category);
}

/* The language of an input mode such as "en_US@sw=QWERTY". */
NSString *UIKeyboardInputModeGetBaseLanguage(NSString *mode)
{
	NSCharacterSet *separators = [NSCharacterSet characterSetWithCharactersInString:@"_-@"];
	NSString *language = [[[mode componentsSeparatedByCharactersInSet:separators] firstObject] lowercaseString];
	return [language length] > 0 ? language : nil;
}

/* A target side counts as at least 0.1, so the scale is never 0.  Negative sizes were not measured. */
CGAffineTransform _UIScaleTransformForAspectFitOfSizeInTargetSize(CGSize size, CGSize target)
{
	if (size.width == 0 || size.height == 0)
		return CGAffineTransformIdentity;
	CGFloat scale = MIN(MAX(target.width, 0.1) / size.width, MAX(target.height, 0.1) / size.height);
	return CGAffineTransformMakeScale(scale, scale);
}

CGFloat _UITableViewDefaultSectionCornerRadiusForTraitCollection(UITraitCollection *traits)
{
	switch ([traits userInterfaceIdiom]) {
	case UIUserInterfaceIdiomMac:
		return 12 / 0.77; /* 15.5844 was measured; the formula is inferred. */
	case UIUserInterfaceIdiomCarPlay:
		return 10;
	case UIUserInterfaceIdiomVision:
		return 16;
	default:
		return 26;
	}
}

/* The safe area is read from the view; the result without one is 20. */
CGFloat _UISheetMinimumTopInset(UIView *view)
{
	return view != nil ? [view safeAreaInsets].top + 20 : 20;
}

/* macOS answers nil in a program that does not run an application; a running one was not measured.  Darling always
 * answers nil. */
UIImage *_UICreateScreenUIImage(void) { return nil; }

/* The argument is inferred from the name.  Darling has no keyboard on the screen to hide. */
void UIKeyboardForceOrderOutAutomaticAnimated(BOOL animated) {}

/* The operations are those of CGContextSetCompositeOperation. */
void UIRectFillUsingOperation(CGRect rect, int operation)
{
	CGContextRef context = UIGraphicsGetCurrentContext();
	if (context == NULL)
		return;
	CGContextSaveGState(context);
	CGContextSetCompositeOperation(context, operation);
	CGContextFillRect(context, rect);
	CGContextRestoreGState(context);
}

/* The size that Darling gives a form sheet without a preferred content size (UIPresentationController.m).  macOS
 * answers 50 x 40 for nil and 0 x 0 for a view outside a window; for a view in a window it was not measured. */
CGSize _UISheetFormSize(UIView *view)
{
	CGSize size = CGSizeMake(540, 620);
	if (view != nil) {
		CGSize bounds = [view bounds].size;
		size = CGSizeMake(MIN(size.width, MAX(bounds.width - 40, 0)), MIN(size.height, MAX(bounds.height - 40, 0)));
	}
	return size;
}

/* Inferred from the name.  Assistive technologies are told that the layout changed; they cannot be sent to one item. */
void _UIAXAssignFocusToItem(id item)
{
	UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, item);
}

/* The arguments are not known. */
id _UIShowContextMenuByBuildingFromView(void)
{
	NSLog(@"Stub called: _UIShowContextMenuByBuildingFromView");
	return nil;
}
