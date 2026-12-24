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
#ifndef UIKIT_UIPRESENTATIONADDITIONS_H
#define UIKIT_UIPRESENTATIONADDITIONS_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIPresentationController.h>
#import <UIKit/UIContainerControllers.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UIBars.h>
#import <UIKit/UITraitCollection.h>

NS_ASSUME_NONNULL_BEGIN

@class UIColor, UIPopoverController, UIGestureRecognizer;

/* What a popover can be anchored to. */
@protocol UIPopoverPresentationControllerSourceItem <NSObject>
- (CGRect)frameInView:(UIView *)referenceView;
@end

@interface UIView (UIPopoverSourceItem) <UIPopoverPresentationControllerSourceItem>
@end
@interface UIBarButtonItem (UIPopoverSourceItem) <UIPopoverPresentationControllerSourceItem>
@end

@protocol UIPopoverBackgroundViewMethods <NSObject>
+ (CGFloat)arrowBase;
+ (CGFloat)arrowHeight;
+ (UIEdgeInsets)contentViewInsets;
@end

/* Subclassed by applications; Darling draws no arrow. */
@interface UIPopoverBackgroundView : UIView <UIPopoverBackgroundViewMethods>
@property (nonatomic) CGFloat arrowOffset;
@property (nonatomic) UIPopoverArrowDirection arrowDirection;
@property (class, nonatomic, readonly) BOOL wantsDefaultContentAppearance;
@end

@interface UIPopoverPresentationController (UIKitAdditions)
@property (nullable, nonatomic, strong) id<UIPopoverPresentationControllerSourceItem> sourceItem;
@property (nonatomic) UIEdgeInsets popoverLayoutMargins;
@property (nullable, nonatomic, strong) Class popoverBackgroundViewClass;
@property (nonatomic, readonly) UISheetPresentationController *adaptiveSheetPresentationController;
@end

@protocol UIPopoverControllerDelegate <NSObject>
@optional
- (BOOL)popoverControllerShouldDismissPopover:(UIPopoverController *)popoverController;
- (void)popoverControllerDidDismissPopover:(UIPopoverController *)popoverController;
@end

/* Deprecated by UIPopoverPresentationController, on which it is implemented. */
@interface UIPopoverController : NSObject <UIPopoverPresentationControllerDelegate>
- (instancetype)initWithContentViewController:(UIViewController *)viewController;
@property (nullable, nonatomic, weak) id<UIPopoverControllerDelegate> delegate;
@property (nonatomic, strong) UIViewController *contentViewController;
- (void)setContentViewController:(UIViewController *)viewController animated:(BOOL)animated;
@property (nonatomic) CGSize popoverContentSize;
- (void)setPopoverContentSize:(CGSize)size animated:(BOOL)animated;
@property (nonatomic, readonly, getter=isPopoverVisible) BOOL popoverVisible;
@property (nonatomic, readonly) UIPopoverArrowDirection popoverArrowDirection;
@property (nullable, nonatomic, copy) NSArray<UIView *> *passthroughViews;
@property (nullable, nonatomic, copy) UIColor *backgroundColor;
@property (nonatomic) UIEdgeInsets popoverLayoutMargins;
@property (nullable, nonatomic, strong) Class popoverBackgroundViewClass;
- (void)presentPopoverFromRect:(CGRect)rect inView:(UIView *)view
      permittedArrowDirections:(UIPopoverArrowDirection)arrowDirections animated:(BOOL)animated;
- (void)presentPopoverFromBarButtonItem:(UIBarButtonItem *)item
               permittedArrowDirections:(UIPopoverArrowDirection)arrowDirections animated:(BOOL)animated;
- (void)dismissPopoverAnimated:(BOOL)animated;
@end

@interface UIPresentationController (UIKitAdditions)
- (UIModalPresentationStyle)adaptivePresentationStyle;
- (UIModalPresentationStyle)adaptivePresentationStyleForTraitCollection:(UITraitCollection *)traitCollection;
@property (nullable, nonatomic, copy) UITraitCollection *overrideTraitCollection;
@end

UIKIT_EXTERN const CGFloat UISheetPresentationControllerDetentInactive;
UIKIT_EXTERN const CGFloat UISheetPresentationControllerAutomaticDimension;

@protocol UISheetPresentationControllerDetentResolutionContext <NSObject>
@property (nonatomic, readonly) UITraitCollection *containerTraitCollection;
@property (nonatomic, readonly) CGFloat maximumDetentValue;
@end

@interface UISheetPresentationControllerDetent (UIKitAdditions)
- (CGFloat)resolvedValueInContext:(id<UISheetPresentationControllerDetentResolutionContext>)context;
@end

@interface UISheetPresentationController (UIKitAdditions)
@property (nonatomic) BOOL prefersPageSizing;
@end

typedef NS_ENUM(NSInteger, UISplitViewControllerBackgroundStyle) {
	UISplitViewControllerBackgroundStyleNone,
	UISplitViewControllerBackgroundStyleSidebar,
};

typedef NS_ENUM(NSInteger, UISplitViewControllerDisplayModeButtonVisibility) {
	UISplitViewControllerDisplayModeButtonVisibilityAutomatic,
	UISplitViewControllerDisplayModeButtonVisibilityNever,
	UISplitViewControllerDisplayModeButtonVisibilityAlways,
};

static const UISplitViewControllerColumn UISplitViewControllerColumnInspector = (UISplitViewControllerColumn)4;
static const UISplitViewControllerDisplayMode UISplitViewControllerDisplayModePrimaryHidden = UISplitViewControllerDisplayModeSecondaryOnly;
static const UISplitViewControllerDisplayMode UISplitViewControllerDisplayModeAllVisible = UISplitViewControllerDisplayModeOneBesideSecondary;
static const UISplitViewControllerDisplayMode UISplitViewControllerDisplayModePrimaryOverlay = UISplitViewControllerDisplayModeOneOverSecondary;

@protocol UISplitViewControllerLayoutEnvironment <NSObject>
@end

UIKIT_EXTERN @interface UITraitSplitViewControllerLayoutEnvironment : NSObject <UITraitDefinition>
@end

@interface UISplitViewController (UIKitAdditions)
- (BOOL)isShowingColumn:(UISplitViewControllerColumn)column;
@property (nonatomic, readonly) UISplitViewControllerSplitBehavior splitBehavior;
@property (nonatomic, readonly) UIBarButtonItem *displayModeButtonItem;
@property (nonatomic) UISplitViewControllerDisplayModeButtonVisibility displayModeButtonVisibility;
@property (nonatomic) UISplitViewControllerBackgroundStyle primaryBackgroundStyle;
@property (nonatomic) CGFloat preferredSupplementaryColumnWidthFraction;
@property (nonatomic) CGFloat minimumSupplementaryColumnWidth;
@property (nonatomic) CGFloat maximumSupplementaryColumnWidth;
@property (nonatomic, readonly) CGFloat supplementaryColumnWidth;
@property (nonatomic) CGFloat preferredSecondaryColumnWidthFraction;
@property (nonatomic) CGFloat preferredSecondaryColumnWidth;
@property (nonatomic) CGFloat minimumSecondaryColumnWidth;
@property (nonatomic) CGFloat preferredInspectorColumnWidthFraction;
@property (nonatomic) CGFloat preferredInspectorColumnWidth;
@property (nonatomic) CGFloat minimumInspectorColumnWidth;
@property (nonatomic) CGFloat maximumInspectorColumnWidth;
@end

@interface UIViewController (UIKitSplitCollapse)
- (void)collapseSecondaryViewController:(UIViewController *)secondaryViewController
                 forSplitViewController:(UISplitViewController *)splitViewController;
- (nullable UIViewController *)separateSecondaryViewControllerForSplitViewController:(UISplitViewController *)splitViewController;
@end

@interface UIPageViewController (UIKitAdditions)
@property (nonatomic, readonly) NSArray<__kindof UIGestureRecognizer *> *gestureRecognizers;
@end

NS_ASSUME_NONNULL_END

#endif
