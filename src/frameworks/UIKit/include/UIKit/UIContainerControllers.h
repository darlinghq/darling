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
#ifndef UIKIT_UICONTAINERCONTROLLERS_H
#define UIKIT_UICONTAINERCONTROLLERS_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIBars.h>

NS_ASSUME_NONNULL_BEGIN

@class UITabBarController, UISplitViewController, UIPageViewController, UITab;

@protocol UITabBarControllerDelegate <NSObject>
@optional
- (BOOL)tabBarController:(UITabBarController *)tabBarController shouldSelectViewController:(UIViewController *)viewController;
- (void)tabBarController:(UITabBarController *)tabBarController didSelectViewController:(UIViewController *)viewController;
- (BOOL)tabBarController:(UITabBarController *)tabBarController shouldSelectTab:(UITab *)tab;
- (void)tabBarController:(UITabBarController *)tabBarController didSelectTab:(UITab *)selectedTab previousTab:(nullable UITab *)previousTab;
@end

@interface UITabBarController : UIViewController <UITabBarDelegate>
@property (nonatomic, readonly, strong) UILayoutGuide *contentLayoutGuide;
@property (nullable, nonatomic, copy) NSArray<__kindof UIViewController *> *viewControllers;
- (void)setViewControllers:(nullable NSArray<__kindof UIViewController *> *)viewControllers animated:(BOOL)animated;
@property (nullable, nonatomic, assign) __kindof UIViewController *selectedViewController;
@property (nonatomic) NSUInteger selectedIndex;
@property (nonatomic, readonly) UITabBar *tabBar;
@property (nullable, nonatomic, weak) id<UITabBarControllerDelegate> delegate;
@end

typedef NS_ENUM(NSInteger, UISplitViewControllerDisplayMode) {
	UISplitViewControllerDisplayModeAutomatic,
	UISplitViewControllerDisplayModeSecondaryOnly,
	UISplitViewControllerDisplayModeOneBesideSecondary,
	UISplitViewControllerDisplayModeOneOverSecondary,
	UISplitViewControllerDisplayModeTwoBesideSecondary,
	UISplitViewControllerDisplayModeTwoOverSecondary,
	UISplitViewControllerDisplayModeTwoDisplaceSecondary,
};

typedef NS_ENUM(NSInteger, UISplitViewControllerColumn) {
	UISplitViewControllerColumnPrimary,
	UISplitViewControllerColumnSupplementary,
	UISplitViewControllerColumnSecondary,
	UISplitViewControllerColumnCompact,
};

typedef NS_ENUM(NSInteger, UISplitViewControllerStyle) {
	UISplitViewControllerStyleUnspecified,
	UISplitViewControllerStyleDoubleColumn,
	UISplitViewControllerStyleTripleColumn,
};

typedef NS_ENUM(NSInteger, UISplitViewControllerSplitBehavior) {
	UISplitViewControllerSplitBehaviorAutomatic,
	UISplitViewControllerSplitBehaviorTile,
	UISplitViewControllerSplitBehaviorOverlay,
	UISplitViewControllerSplitBehaviorDisplace,
};

typedef NS_ENUM(NSInteger, UISplitViewControllerPrimaryEdge) {
	UISplitViewControllerPrimaryEdgeLeading,
	UISplitViewControllerPrimaryEdgeTrailing,
};

UIKIT_EXTERN const CGFloat UISplitViewControllerAutomaticDimension;

@protocol UISplitViewControllerDelegate <NSObject>
@optional
- (void)splitViewController:(UISplitViewController *)svc willChangeToDisplayMode:(UISplitViewControllerDisplayMode)displayMode;
@end

/* The columns are shown side by side; it never collapses. */
@interface UISplitViewController : UIViewController
- (instancetype)initWithStyle:(UISplitViewControllerStyle)style;
@property (nonatomic, readonly) UISplitViewControllerStyle style;
@property (nonatomic, copy) NSArray<__kindof UIViewController *> *viewControllers;
- (void)setViewController:(nullable UIViewController *)viewController forColumn:(UISplitViewControllerColumn)column;
- (nullable __kindof UIViewController *)viewControllerForColumn:(UISplitViewControllerColumn)column;
- (void)showColumn:(UISplitViewControllerColumn)column;
- (void)hideColumn:(UISplitViewControllerColumn)column;
@property (nullable, nonatomic, weak) id<UISplitViewControllerDelegate> delegate;
@property (nonatomic) UISplitViewControllerDisplayMode preferredDisplayMode;
@property (nonatomic, readonly) UISplitViewControllerDisplayMode displayMode;
@property (nonatomic) UISplitViewControllerSplitBehavior preferredSplitBehavior;
@property (nonatomic) UISplitViewControllerPrimaryEdge primaryEdge;
@property (nonatomic) CGFloat preferredPrimaryColumnWidthFraction;
@property (nonatomic) CGFloat preferredPrimaryColumnWidth;
@property (nonatomic) CGFloat minimumPrimaryColumnWidth;
@property (nonatomic) CGFloat maximumPrimaryColumnWidth;
@property (nonatomic) CGFloat preferredSupplementaryColumnWidth;
@property (nonatomic, readonly) CGFloat primaryColumnWidth;
@property (nonatomic, readonly, getter=isCollapsed) BOOL collapsed;
@property (nonatomic) BOOL presentsWithGesture;
@property (nonatomic) BOOL showsSecondaryOnlyButton;
@end

typedef NS_ENUM(NSInteger, UIPageViewControllerTransitionStyle) {
	UIPageViewControllerTransitionStylePageCurl,
	UIPageViewControllerTransitionStyleScroll,
};

typedef NS_ENUM(NSInteger, UIPageViewControllerNavigationOrientation) {
	UIPageViewControllerNavigationOrientationHorizontal,
	UIPageViewControllerNavigationOrientationVertical,
};

typedef NS_ENUM(NSInteger, UIPageViewControllerNavigationDirection) {
	UIPageViewControllerNavigationDirectionForward,
	UIPageViewControllerNavigationDirectionReverse,
};

typedef NS_ENUM(NSInteger, UIPageViewControllerSpineLocation) {
	UIPageViewControllerSpineLocationNone,
	UIPageViewControllerSpineLocationMin,
	UIPageViewControllerSpineLocationMid,
	UIPageViewControllerSpineLocationMax,
};

typedef NSString *UIPageViewControllerOptionsKey NS_TYPED_ENUM;
UIKIT_EXTERN UIPageViewControllerOptionsKey const UIPageViewControllerOptionSpineLocationKey;
UIKIT_EXTERN UIPageViewControllerOptionsKey const UIPageViewControllerOptionInterPageSpacingKey;

@protocol UIPageViewControllerDataSource <NSObject>
@required
- (nullable UIViewController *)pageViewController:(UIPageViewController *)pageViewController viewControllerBeforeViewController:(UIViewController *)viewController;
- (nullable UIViewController *)pageViewController:(UIPageViewController *)pageViewController viewControllerAfterViewController:(UIViewController *)viewController;
@end

@protocol UIPageViewControllerDelegate <NSObject>
@optional
- (void)pageViewController:(UIPageViewController *)pageViewController willTransitionToViewControllers:(NSArray<UIViewController *> *)pendingViewControllers;
- (void)pageViewController:(UIPageViewController *)pageViewController didFinishAnimating:(BOOL)finished previousViewControllers:(NSArray<UIViewController *> *)previousViewControllers transitionCompleted:(BOOL)completed;
@end

/* Pages change when the app sets them; there is no swiping yet. */
@interface UIPageViewController : UIViewController
- (instancetype)initWithTransitionStyle:(UIPageViewControllerTransitionStyle)style navigationOrientation:(UIPageViewControllerNavigationOrientation)navigationOrientation options:(nullable NSDictionary<UIPageViewControllerOptionsKey, id> *)options;
@property (nullable, nonatomic, weak) id<UIPageViewControllerDelegate> delegate;
@property (nullable, nonatomic, weak) id<UIPageViewControllerDataSource> dataSource;
@property (nonatomic, readonly) UIPageViewControllerTransitionStyle transitionStyle;
@property (nonatomic, readonly) UIPageViewControllerNavigationOrientation navigationOrientation;
@property (nonatomic, readonly) UIPageViewControllerSpineLocation spineLocation;
@property (nonatomic, getter=isDoubleSided) BOOL doubleSided;
@property (nullable, nonatomic, readonly) NSArray<__kindof UIViewController *> *viewControllers;
- (void)setViewControllers:(nullable NSArray<UIViewController *> *)viewControllers direction:(UIPageViewControllerNavigationDirection)direction animated:(BOOL)animated completion:(void (^ __nullable)(BOOL finished))completion;
@end

@interface UIViewController (UIContainerItems)
@property (nonatomic, readonly, strong) UINavigationItem *navigationItem;
@property (null_resettable, nonatomic, strong) UITabBarItem *tabBarItem;
@property (nullable, nonatomic, readonly, strong) UITabBarController *tabBarController;
@property (nullable, nonatomic, readonly, strong) UISplitViewController *splitViewController;
@property (nullable, nonatomic, copy) NSArray<__kindof UIBarButtonItem *> *toolbarItems;
- (void)setToolbarItems:(nullable NSArray<UIBarButtonItem *> *)toolbarItems animated:(BOOL)animated;
@property (nonatomic) BOOL hidesBottomBarWhenPushed;
- (void)showViewController:(UIViewController *)vc sender:(nullable id)sender;
- (void)showDetailViewController:(UIViewController *)vc sender:(nullable id)sender;
@end

NS_ASSUME_NONNULL_END

#endif
