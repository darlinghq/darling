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
#ifndef UIKIT_UISYSTEMCONTROLLERS_H
#define UIKIT_UISYSTEMCONTROLLERS_H

#import <UIKit/UIViewController.h>
#import <UIKit/UINavigationController.h>

NS_ASSUME_NONNULL_BEGIN

@class UICloudSharingController, UIActivityItemsConfiguration;

/* The CloudKit share and container are passed through as objects. */
@protocol UICloudSharingControllerDelegate <NSObject>
- (void)cloudSharingController:(UICloudSharingController *)csc failedToSaveShareWithError:(NSError *)error;
- (nullable NSString *)itemTitleForCloudSharingController:(UICloudSharingController *)csc;
@optional
- (void)cloudSharingControllerDidSaveShare:(UICloudSharingController *)csc;
- (void)cloudSharingControllerDidStopSharing:(UICloudSharingController *)csc;
@end

@interface UICloudSharingController : UIViewController
- (instancetype)initWithShare:(id)share container:(id)container;
- (instancetype)initWithPreparationHandler:(void (^)(UICloudSharingController *controller, void (^preparationCompletionHandler)(id _Nullable share, id _Nullable container, NSError * _Nullable error)))preparationHandler;
@property (nullable, nonatomic, weak) id<UICloudSharingControllerDelegate> delegate;
@property (nonatomic) NSUInteger availablePermissions;
@property (nullable, nonatomic, readonly) UIActivityItemsConfiguration *activityItemSource;
@end

@interface UIReferenceLibraryViewController : UIViewController
+ (BOOL)dictionaryHasDefinitionForTerm:(NSString *)term;
- (instancetype)initWithTerm:(NSString *)term;
@end

@interface UIVideoEditorController : UINavigationController
+ (BOOL)canEditVideoAtPath:(NSString *)path;
@property (nonatomic, copy) NSString *videoPath;
@property (nonatomic) NSTimeInterval videoMaximumDuration;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISYSTEMCONTROLLERS_H */
