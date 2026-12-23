/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.
*/

/* Classes which the Swift half of UIKit needs from Objective-C. */

#ifndef UIKIT_UISWIFTSUPPORT_H
#define UIKIT_UISWIFTSUPPORT_H

#import <Foundation/Foundation.h>
#import <AppKit/NSDiffableDataSourceSnapshot.h>
#import <UIKit/UIBars.h>
#import <UIKit/UIMenu.h>
#import <UIKit/UIAction.h>
#import <UIKit/UIPointerInteraction.h>
#import <UIKit/UIPresentationController.h>
#import <UIKit/UITraitCollection.h>
#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

/* The class Swift's NSDiffableDataSourceSnapshot bridges to. */
typedef NSDiffableDataSourceSnapshot NSDiffableDataSourceSnapshotReference;

typedef NS_OPTIONS(NSUInteger, UIAxis) {
	UIAxisNeither = 0,
	UIAxisHorizontal = 1 << 0,
	UIAxisVertical = 1 << 1,
	UIAxisBoth = 3,
};

/* The Objective-C forms of the Swift configuration states. */
__attribute__((visibility("default")))
@interface UICellConfigurationState : NSObject
@property (nullable, nonatomic, strong) id darlingValue;
@end

__attribute__((visibility("default")))
@interface UIViewConfigurationState : NSObject
@property (nullable, nonatomic, strong) id darlingValue;
@end

/* The Objective-C form of UIButton.Configuration. */
__attribute__((visibility("default")))
@interface UIButtonConfiguration : NSObject
@property (nullable, nonatomic, strong) id darlingValue;
@end

/* The Objective-C form of NSDiffableDataSourceSectionSnapshot. */
__attribute__((visibility("default")))
@interface NSDiffableDataSourceSectionSnapshotReference : NSObject
- (instancetype)initWithValue:(id)value;
@property (nonatomic, readonly, strong) id value;
@end

@interface UIBarButtonItem (UIBarButtonItemActions)
@property (nullable, nonatomic, copy) UIAction *primaryAction;
@property (nullable, nonatomic, copy) UIMenu *menu;
@end

typedef uint64_t UIAccessibilityTraits NS_TYPED_ENUM;

typedef NS_ENUM(NSInteger, UIBarMinimizationBehavior) {
	UIBarMinimizationBehaviorAutomatic = 0,
	UIBarMinimizationBehaviorNever,
	UIBarMinimizationBehaviorOnScrollDown,
	UIBarMinimizationBehaviorOnScrollUp,
};

typedef NS_ENUM(NSInteger, UIBarMinimizationSafeAreaAdjustment) {
	UIBarMinimizationSafeAreaAdjustmentAutomatic = 0,
	UIBarMinimizationSafeAreaAdjustmentEnabled,
	UIBarMinimizationSafeAreaAdjustmentDisabled,
};

typedef NS_ENUM(NSInteger, UIBarMinimizationRestorationBehavior) {
	UIBarMinimizationRestorationBehaviorAutomatic = 0,
	UIBarMinimizationRestorationBehaviorAtScrollEdge,
};

@protocol UIFocusEnvironment <NSObject>
@property (nullable, nonatomic, readonly, weak) id<UIFocusEnvironment> parentFocusEnvironment NS_SWIFT_NAME(parentFocusEnvironment);
@end

@interface UIView (UIViewFocusEnvironment) <UIFocusEnvironment>
@end

@interface UIViewController (UIViewControllerFocusEnvironment) <UIFocusEnvironment>
@end

__attribute__((visibility("default")))
@interface UIFocusSystem : NSObject
@end

@protocol UIPopoverPresentationControllerSourceItem <NSObject>
- (CGRect)frameInView:(UIView *)referenceView;
@end

@interface UIView (UIViewPopoverSourceItem) <UIPopoverPresentationControllerSourceItem>
@end

@interface UIBarButtonItem (UIBarButtonItemPopoverSourceItem) <UIPopoverPresentationControllerSourceItem>
@end

@protocol UISheetPresentationControllerDetentResolutionContext <NSObject>
@property (nonatomic, readonly) UITraitCollection *containerTraitCollection;
@property (nonatomic, readonly) CGFloat maximumDetentValue;
@end

@interface UISheetPresentationControllerDetent (UIResolution)
- (CGFloat)resolvedValueInContext:(id<UISheetPresentationControllerDetentResolutionContext>)context;
@end

@interface UIPointerStyle (UIPointerStyleSwift)
+ (instancetype)styleWithDarlingEffect:(nullable id)effect shape:(nullable id)shape;
@end

__attribute__((visibility("default")))
@interface UIZoomTransitionOptions : NSObject <NSCopying>
@property (nullable, nonatomic, strong) UIColor *dimmingColor;
@end

__attribute__((visibility("default")))
@interface UIZoomTransitionSourceViewProviderContext : NSObject
@property (nonatomic, readonly, strong) UIViewController *zoomedViewController;
@end

__attribute__((visibility("default")))
@interface UIViewControllerTransition : NSObject
+ (instancetype)darlingZoom;
/* The Swift source view or bar button item provider of a zoom transition. */
@property (nullable, nonatomic, strong) id darlingSourceProvider;
@property (nullable, nonatomic, strong) UIZoomTransitionOptions *darlingOptions;
@end

@interface UIViewController (UIViewControllerPreferredTransition)
@property (nullable, nonatomic, strong) UIViewControllerTransition *preferredTransition;
@end

NS_ASSUME_NONNULL_END

#endif
