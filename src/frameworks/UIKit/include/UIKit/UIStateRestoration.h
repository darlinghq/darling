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
#ifndef UIKIT_UISTATERESTORATION_H
#define UIKIT_UISTATERESTORATION_H

#import <Foundation/Foundation.h>
#import <UIKit/UIApplication.h>
#import <UIKit/UIView.h>
#import <UIKit/UIViewController.h>

NS_ASSUME_NONNULL_BEGIN

@class UIViewController, UIView, NSIndexPath;
@protocol UIStateRestoring;

UIKIT_EXTERN NSString *const UIStateRestorationViewControllerStoryboardKey;
UIKIT_EXTERN NSString *const UIApplicationStateRestorationBundleVersionKey;
UIKIT_EXTERN NSString *const UIApplicationStateRestorationUserInterfaceIdiomKey;
UIKIT_EXTERN NSString *const UIApplicationStateRestorationTimestampKey;
UIKIT_EXTERN NSString *const UIApplicationStateRestorationSystemVersionKey;

@protocol UIViewControllerRestoration
+ (nullable UIViewController *)viewControllerWithRestorationIdentifierPath:(NSArray<NSString *> *)identifierComponents coder:(NSCoder *)coder;
@end

@protocol UIObjectRestoration
+ (nullable id<UIStateRestoring>)objectWithRestorationIdentifierPath:(NSArray<NSString *> *)identifierComponents coder:(NSCoder *)coder;
@end

@protocol UIStateRestoring <NSObject>
@optional
@property (nullable, nonatomic, readonly) id<UIStateRestoring> restorationParent;
@property (nullable, nonatomic, readonly) Class<UIObjectRestoration> objectRestorationClass;
- (void)encodeRestorableStateWithCoder:(NSCoder *)coder;
- (void)decodeRestorableStateWithCoder:(NSCoder *)coder;
- (void)applicationFinishedRestoringState;
@end

@protocol UIDataSourceModelAssociation
- (nullable NSString *)modelIdentifierForElementAtIndexPath:(NSIndexPath *)indexPath inView:(UIView *)view;
- (nullable NSIndexPath *)indexPathForElementWithModelIdentifier:(NSString *)identifier inView:(UIView *)view;
@end

/* The restoration properties and coding methods.  No state is saved or
 * restored yet, so the methods are only called by the application itself. */
@interface UIViewController (UIStateRestoration) <UIStateRestoring>
@property (nullable, nonatomic, copy) NSString *restorationIdentifier;
@property (nullable, nonatomic) Class<UIViewControllerRestoration> restorationClass;
- (void)encodeRestorableStateWithCoder:(NSCoder *)coder;
- (void)decodeRestorableStateWithCoder:(NSCoder *)coder;
- (void)applicationFinishedRestoringState;
@end

@interface UIView (UIStateRestoration)
@property (nullable, nonatomic, copy) NSString *restorationIdentifier;
- (void)encodeRestorableStateWithCoder:(NSCoder *)coder;
- (void)decodeRestorableStateWithCoder:(NSCoder *)coder;
@end

@interface UIApplication (UIStateRestoration)
+ (void)registerObjectForStateRestoration:(id<UIStateRestoring>)object restorationIdentifier:(NSString *)restorationIdentifier;
- (void)extendStateRestoration;
- (void)completeStateRestoration;
- (void)ignoreSnapshotOnNextApplicationLaunch;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISTATERESTORATION_H */
