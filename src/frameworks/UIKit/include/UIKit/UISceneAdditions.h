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
#ifndef UIKIT_UISCENEADDITIONS_H
#define UIKIT_UISCENEADDITIONS_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKitDefines.h>
#import <UIKit/UIScene.h>
#import <UIKit/UIWindowScene.h>
#import <UIKit/UISceneRequests.h>
#import <UIKit/UIViewController.h>
#import <UIKit/UIAction.h>
#import <UIKit/UIInteraction.h>
#import <UIKit/UIUserActivity.h>

NS_ASSUME_NONNULL_BEGIN

@class UIView, UIGestureRecognizer, UIAction, UIImage, UITargetedPreview, UNNotificationResponse,
       CKShareMetadata, UIEventAttribution, UIWindowSceneActivationConfiguration, UIWindowSceneActivationAction,
       UIWindowSceneActivationInteraction, UIWindowScenePlacement;
@protocol UIActivityItemsConfigurationProviding;

typedef NS_ENUM(NSInteger, UISceneCaptureState) {
	UISceneCaptureStateUnspecified = -1,
	UISceneCaptureStateInactive = 0,
	UISceneCaptureStateActive = 1,
};

UIKIT_EXTERN UISceneSessionRole const UIWindowSceneSessionRoleAssistiveAccessApplication;
UIKIT_EXTERN NSNotificationName const UISceneSystemProtectionDidChangeNotification;

@interface UISceneDestructionCondition : NSObject <NSCopying>
+ (instancetype)userInitiatedDismissal;
+ (instancetype)systemDisconnection;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UIScene (UIKitSceneAdditions)
@property (nonatomic, copy) NSSet<UISceneDestructionCondition *> *destructionConditions;
/* Keeps the scene's state restoration open until completeStateRestoration. */
- (void)extendStateRestoration;
- (void)completeStateRestoration;
@end

@interface UISceneConnectionOptions (UIKitSceneAdditions)
@property (nullable, nonatomic, readonly) UNNotificationResponse *notificationResponse;
@property (nullable, nonatomic, readonly) CKShareMetadata *cloudKitShareMetadata;
@end

@interface UISceneOpenURLOptions (UIKitSceneAdditions)
@property (nullable, nonatomic, readonly) UIEventAttribution *eventAttribution;
@end

@interface UISceneOpenExternalURLOptions (UIKitSceneAdditions)
@property (nullable, nonatomic, copy) UIEventAttribution *eventAttribution;
@end

/* No data protection: user authentication is never enabled for a window. */
@interface UISceneSystemProtectionManager : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (getter=isUserAuthenticationEnabled, readonly) BOOL userAuthenticationEnabled;
@end

@interface UIScene (UIKitSystemProtection)
@property (nullable, nonatomic, readonly) UISceneSystemProtectionManager *systemProtectionManager;
@end

/* The close and minimise buttons of the scene's window. */
@interface UISceneWindowingBehaviors : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, getter=isClosable) BOOL closable;
@property (nonatomic, getter=isMiniaturizable) BOOL miniaturizable;
@end

@interface UISceneWindowingControlStyle : NSObject
@property (class, nonatomic, readonly) UISceneWindowingControlStyle *automaticStyle;
@property (class, nonatomic, readonly) UISceneWindowingControlStyle *unifiedStyle;
@property (class, nonatomic, readonly) UISceneWindowingControlStyle *minimalStyle;
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UIWindowScene (UIKitSceneAdditions)
@property (nonatomic, nullable, weak) id<UIActivityItemsConfigurationProviding> activityItemsConfigurationSource;
@property (nullable, nonatomic, readonly) UISceneWindowingBehaviors *windowingBehaviors;
@end

@interface UIWindowScenePlacement : NSObject <NSCopying>
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UIWindowSceneStandardPlacement : UIWindowScenePlacement
+ (instancetype)standardPlacement;
@end

@interface UIWindowSceneProminentPlacement : UIWindowScenePlacement
+ (instancetype)prominentPlacement;
@end

@interface UIWindowSceneActivationRequestOptions (UIKitPlacement)
@property (nullable, nonatomic, copy) UIWindowScenePlacement *placement;
@end

@interface UIWindowSceneActivationConfiguration : NSObject
@property (nonatomic, readonly, strong) NSUserActivity *userActivity;
@property (nullable, nonatomic, strong) UIWindowSceneActivationRequestOptions *options;
@property (nullable, nonatomic, strong) UITargetedPreview *preview;
- (instancetype)initWithUserActivity:(NSUserActivity *)userActivity NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

typedef UIWindowSceneActivationConfiguration * _Nullable (^UIWindowSceneActivationActionConfigurationProvider)(__kindof UIWindowSceneActivationAction *action);

/* Opens a window for the configuration's activity; where only one window is
 * allowed, performs the alternate action instead. */
@interface UIWindowSceneActivationAction : UIAction
@property (nonatomic, copy, null_resettable) NSString *title;
+ (instancetype)actionWithIdentifier:(nullable UIActionIdentifier)identifier
                     alternateAction:(nullable UIAction *)alternateAction
               configurationProvider:(UIWindowSceneActivationActionConfigurationProvider)configurationProvider;
@end

typedef UIWindowSceneActivationConfiguration * _Nullable (^UIWindowSceneActivationInteractionConfigurationProvider)(UIWindowSceneActivationInteraction *interaction, CGPoint location);

/* Opens a window when the user pinches outwards on the view. */
@interface UIWindowSceneActivationInteraction : NSObject <UIInteraction>
- (instancetype)initWithConfigurationProvider:(UIWindowSceneActivationInteractionConfigurationProvider)configurationProvider
                                 errorHandler:(void (^)(NSError *error))errorHandler NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

/* Dragging the view moves its window. */
@interface UIWindowSceneDragInteraction : NSObject <UIInteraction>
@end

@interface UIViewController (UIKitInterfaceOrientation)
@property (nonatomic, readonly) UIInterfaceOrientation interfaceOrientation;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISCENEADDITIONS_H */
