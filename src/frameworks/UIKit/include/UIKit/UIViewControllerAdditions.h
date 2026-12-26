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
#ifndef UIKIT_UIVIEWCONTROLLERADDITIONS_H
#define UIKIT_UIVIEWCONTROLLERADDITIONS_H

#import <UIKit/UIViewController.h>
#import <UIKit/UIViewControllerTransitioning.h>
#import <UIKit/UIContainerControllers.h>
#import <UIKit/UIDevice.h>
#import <UIKit/UIGeometry.h>
#import <UIKit/UIApplicationServices.h>
#import <UIKit/UITraitCollection.h>
#import <AppKit/NSCollectionViewCompositionalLayout.h>
#import <AppKit/NSLayoutConstraint.h>

NS_ASSUME_NONNULL_BEGIN

@class UIPresentationController, UITraitCollection, UISearchDisplayController;
@class UIPreviewAction, UIPreviewActionGroup, NSExtensionContext, UIScrollView;

UIKIT_EXTERN NSExceptionName const UIViewControllerHierarchyInconsistencyException;
UIKIT_EXTERN NSNotificationName const UIViewControllerShowDetailTargetDidChangeNotification;

@protocol UIContentContainer <NSObject>
@property (nonatomic, readonly) CGSize preferredContentSize;
- (void)preferredContentSizeDidChangeForChildContentContainer:(id<UIContentContainer>)container;
- (void)systemLayoutFittingSizeDidChangeForChildContentContainer:(id<UIContentContainer>)container;
- (CGSize)sizeForChildContentContainer:(id<UIContentContainer>)container withParentContainerSize:(CGSize)parentSize;
- (void)viewWillTransitionToSize:(CGSize)size withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator;
- (void)willTransitionToTraitCollection:(UITraitCollection *)newCollection
              withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator;
@end

@interface UIViewController (UIContentContainer) <UIContentContainer>
@end

@protocol UIViewControllerPreviewing <NSObject>
@property (nonatomic, readonly) UIGestureRecognizer *previewingGestureRecognizerForFailureRelationship;
@property (nonatomic, readonly) id delegate;
@property (nonatomic, readonly) UIView *sourceView;
@property (nonatomic) CGRect sourceRect;
@end

@protocol UIViewControllerPreviewingDelegate <NSObject>
- (nullable UIViewController *)previewingContext:(id<UIViewControllerPreviewing>)previewingContext
                       viewControllerForLocation:(CGPoint)location;
- (void)previewingContext:(id<UIViewControllerPreviewing>)previewingContext
     commitViewController:(UIViewController *)viewControllerToCommit;
@end

typedef NS_ENUM(NSInteger, UIPreviewActionStyle) {
	UIPreviewActionStyleDefault = 0,
	UIPreviewActionStyleSelected,
	UIPreviewActionStyleDestructive,
};

@protocol UIPreviewActionItem <NSObject>
@property (nonatomic, readonly, copy) NSString *title;
@end

@interface UIPreviewAction : NSObject <NSCopying, UIPreviewActionItem>
+ (instancetype)actionWithTitle:(NSString *)title style:(UIPreviewActionStyle)style
                        handler:(void (^)(UIPreviewAction *action, UIViewController *previewViewController))handler;
@property (nonatomic, readonly) void (^handler)(UIPreviewAction *, UIViewController *);
@end

@interface UIPreviewActionGroup : NSObject <NSCopying, UIPreviewActionItem>
+ (instancetype)actionGroupWithTitle:(NSString *)title style:(UIPreviewActionStyle)style
                             actions:(NSArray<UIPreviewAction *> *)actions;
@end

@interface UIViewController (UIKitAppearanceForwarding)
- (void)viewIsAppearing:(BOOL)animated;
- (void)beginAppearanceTransition:(BOOL)isAppearing animated:(BOOL)animated;
- (void)endAppearanceTransition;
@property (nonatomic, readonly) BOOL shouldAutomaticallyForwardAppearanceMethods;
@property (nonatomic, readonly) BOOL shouldAutomaticallyForwardRotationMethods;
@property (nonatomic, readonly) BOOL automaticallyForwardAppearanceAndRotationMethodsToChildViewControllers;
- (void)transitionFromViewController:(UIViewController *)fromViewController
                    toViewController:(UIViewController *)toViewController duration:(NSTimeInterval)duration
                             options:(NSUInteger)options animations:(nullable void (^)(void))animations
                          completion:(nullable void (^)(BOOL finished))completion;
- (void)viewLayoutMarginsDidChange;
- (void)viewSafeAreaInsetsDidChange;
- (void)viewWillUnload;
- (void)viewDidUnload;
- (void)didReceiveMemoryWarning;
- (void)setNeedsUpdateProperties;
- (void)updateProperties;
- (void)updatePropertiesIfNeeded;
@end

@interface UIViewController (UIKitAppearancePreferences)
- (void)setNeedsStatusBarAppearanceUpdate;
@property (nonatomic, readonly) UIStatusBarStyle preferredStatusBarStyle;
@property (nonatomic, readonly) BOOL prefersStatusBarHidden;
@property (nonatomic, readonly) UIStatusBarAnimation preferredStatusBarUpdateAnimation;
@property (nullable, nonatomic, readonly) UIViewController *childViewControllerForStatusBarStyle;
@property (nullable, nonatomic, readonly) UIViewController *childViewControllerForStatusBarHidden;
@property (nonatomic) BOOL modalPresentationCapturesStatusBarAppearance;

@property (nonatomic, readonly) BOOL prefersHomeIndicatorAutoHidden;
@property (nullable, nonatomic, readonly) UIViewController *childViewControllerForHomeIndicatorAutoHidden;
- (void)setNeedsUpdateOfHomeIndicatorAutoHidden;
@property (nonatomic, readonly) BOOL prefersPointerLocked;
@property (nullable, nonatomic, readonly) UIViewController *childViewControllerForPointerLock;
- (void)setNeedsUpdateOfPrefersPointerLocked;
@property (nonatomic, readonly) UIRectEdge preferredScreenEdgesDeferringSystemGestures;
@property (nullable, nonatomic, readonly) UIViewController *childViewControllerForScreenEdgesDeferringSystemGestures;
- (void)setNeedsUpdateOfScreenEdgesDeferringSystemGestures;
@property (nonatomic, readonly) BOOL prefersInterfaceOrientationLocked;
@property (nullable, nonatomic, readonly) UIViewController *childViewControllerForInterfaceOrientationLock;
- (void)setNeedsUpdateOfPrefersInterfaceOrientationLocked;

@property (nonatomic, readonly) BOOL shouldAutorotate;
@property (nonatomic, readonly) UIInterfaceOrientationMask supportedInterfaceOrientations;
@property (nonatomic, readonly) UIInterfaceOrientation preferredInterfaceOrientationForPresentation;
- (void)setNeedsUpdateOfSupportedInterfaceOrientations;
+ (void)attemptRotationToDeviceOrientation;
- (BOOL)shouldAutorotateToInterfaceOrientation:(UIInterfaceOrientation)orientation;
- (nullable UIView *)rotatingHeaderView;
- (nullable UIView *)rotatingFooterView;
- (void)willRotateToInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration;
- (void)didRotateFromInterfaceOrientation:(UIInterfaceOrientation)orientation;
- (void)willAnimateRotationToInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration;
- (void)willAnimateFirstHalfOfRotationToInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration;
- (void)didAnimateFirstHalfOfRotationToInterfaceOrientation:(UIInterfaceOrientation)orientation;
- (void)willAnimateSecondHalfOfRotationFromInterfaceOrientation:(UIInterfaceOrientation)orientation duration:(NSTimeInterval)duration;

@property (nonatomic) UIRectEdge edgesForExtendedLayout;
@property (nonatomic) BOOL extendedLayoutIncludesOpaqueBars;
@property (nonatomic) BOOL automaticallyAdjustsScrollViewInsets;
@property (nonatomic) BOOL wantsFullScreenLayout;
@property (nonatomic) BOOL viewRespectsSystemMinimumLayoutMargins;
@property (nonatomic, readonly) NSDirectionalEdgeInsets systemMinimumLayoutMargins;
@property (nonatomic, readonly) BOOL disablesAutomaticKeyboardDismissal;
@property (nonatomic) BOOL performsActionsWhilePresentingModally;
@property (nonatomic) BOOL restoresFocusAfterTransition;
@property (nullable, nonatomic, copy) NSString *interactionActivityTrackingBaseName;
@property (nullable, nonatomic, readonly) NSExtensionContext *extensionContext;
@property (nullable, nonatomic, readonly) UIPresentationController *activePresentationController;

- (void)setContentScrollView:(nullable UIScrollView *)scrollView forEdge:(NSDirectionalRectEdge)edge;
- (nullable UIScrollView *)contentScrollViewForEdge:(NSDirectionalRectEdge)edge;
@end

@interface UIViewController (UIKitEditing)
@property (nonatomic, getter=isEditing) BOOL editing;
- (void)setEditing:(BOOL)editing animated:(BOOL)animated;
- (UIBarButtonItem *)editButtonItem;
@property (nullable, nonatomic, readonly) UISearchDisplayController *searchDisplayController;
@end

@interface UIViewController (UIKitShowTargets)
- (nullable UIViewController *)targetViewControllerForAction:(SEL)action sender:(nullable id)sender;
@end

@class UIContentUnavailableConfigurationState;

@interface UIViewController (UIKitContentUnavailable)
/* A content configuration shown over the view while there is nothing else to show. */
@property (nullable, nonatomic, copy) id contentUnavailableConfiguration;
@property (nonatomic, readonly) UIContentUnavailableConfigurationState *contentUnavailableConfigurationState;
- (void)setNeedsUpdateContentUnavailableConfiguration;
- (void)updateContentUnavailableConfigurationUsingState:(UIContentUnavailableConfigurationState *)state;
@end

@interface UIViewController (UIKitTraitAndLegacy)
- (void)setOverrideTraitCollection:(nullable UITraitCollection *)collection forChildViewController:(UIViewController *)child;
- (nullable UITraitCollection *)overrideTraitCollectionForChildViewController:(UIViewController *)child;
- (void)updateTraitsIfNeeded;
- (id<UIViewControllerPreviewing>)registerForPreviewingWithDelegate:(id<UIViewControllerPreviewingDelegate>)delegate
                                                          sourceView:(UIView *)sourceView;
- (void)unregisterForPreviewingWithContext:(id<UIViewControllerPreviewing>)previewing;
@property (nonatomic, readonly) NSArray<id<UIPreviewActionItem>> *previewActionItems;
- (void)presentModalViewController:(UIViewController *)modalViewController animated:(BOOL)animated;
- (void)dismissModalViewControllerAnimated:(BOOL)animated;
@property (nullable, nonatomic, readonly) UIViewController *modalViewController;
@property (nonatomic, getter=isModalInPopover) BOOL modalInPopover;
@property (nonatomic) CGSize contentSizeForViewInPopover;
@end

NS_ASSUME_NONNULL_END

#endif
