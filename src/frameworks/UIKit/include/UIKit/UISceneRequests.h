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
#ifndef UIKIT_UISCENEREQUESTS_H
#define UIKIT_UISCENEREQUESTS_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIApplicationServices.h>
#import <UIKit/UIScene.h>
#import <UIKit/UIWindow.h>
#import <UIKit/UIWindowScene.h>

NS_ASSUME_NONNULL_BEGIN

@class UIWindowScene, UIWindowSceneDestructionRequestOptions, UIApplicationShortcutItem, NSToolbar, CADisplayLink, UIScreen;
@protocol UICoordinateSpace;

UIKIT_EXTERN NSErrorDomain const UISceneErrorDomain;
typedef NS_ERROR_ENUM(UISceneErrorDomain, UISceneErrorCode) {
	UISceneErrorCodeMultipleScenesNotSupported,
	UISceneErrorCodeRequestDenied,
	UISceneErrorCodeGeometryRequestUnsupported = 100,
	UISceneErrorCodeGeometryRequestDenied,
};

UIKIT_EXTERN UISceneSessionRole const UIWindowSceneSessionRoleExternalDisplay;
UIKIT_EXTERN UISceneSessionRole const UIWindowSceneSessionRoleExternalDisplayNonInteractive;

typedef NS_ENUM(NSInteger, UISceneCollectionJoinBehavior) {
	UISceneCollectionJoinBehaviorAutomatic,
	UISceneCollectionJoinBehaviorPreferred,
	UISceneCollectionJoinBehaviorDisallowed,
	UISceneCollectionJoinBehaviorPreferredWithoutActivating,
};

@interface UISceneActivationRequestOptions : NSObject
@property (nullable, nonatomic, strong) UIScene *requestingScene;
@property (nonatomic) UISceneCollectionJoinBehavior collectionJoinBehavior;
@end

typedef NS_ENUM(NSUInteger, UIWindowScenePresentationStyle) {
	UIWindowScenePresentationStyleAutomatic,
	UIWindowScenePresentationStyleStandard,
	UIWindowScenePresentationStyleProminent,
};

@interface UIWindowSceneActivationRequestOptions : UISceneActivationRequestOptions
@property (nonatomic) UIWindowScenePresentationStyle preferredPresentationStyle;
@end

@interface UISceneDestructionRequestOptions : NSObject
@end

typedef NS_ENUM(NSInteger, UIWindowSceneDismissalAnimation) {
	UIWindowSceneDismissalAnimationStandard = 1,
	UIWindowSceneDismissalAnimationCommit = 2,
	UIWindowSceneDismissalAnimationDecline = 3,
};

@interface UIWindowSceneDestructionRequestOptions : UISceneDestructionRequestOptions
@property (nonatomic) UIWindowSceneDismissalAnimation windowDismissalAnimation;
@end

@interface UISceneSessionActivationRequest : NSObject
+ (instancetype)request;
+ (instancetype)requestWithRole:(UISceneSessionRole)role;
+ (instancetype)requestWithSession:(UISceneSession *)session;
@property (nonatomic, readonly) UISceneSessionRole role;
@property (nullable, nonatomic, readonly) UISceneSession *session;
@property (nullable, nonatomic, strong) NSUserActivity *userActivity;
@property (nullable, nonatomic, strong) UISceneActivationRequestOptions *options;
@end

@interface UISceneActivationConditions : NSObject <NSSecureCoding>
@property (nonatomic, copy) NSPredicate *canActivateForTargetContentIdentifierPredicate;
@property (nonatomic, copy) NSPredicate *prefersToActivateForTargetContentIdentifierPredicate;
@end

@interface UISceneOpenURLOptions : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nullable, nonatomic, readonly) NSString *sourceApplication;
@property (nullable, nonatomic, readonly) id annotation;
@property (nonatomic, readonly) BOOL openInPlace;
@end

@interface UIOpenURLContext : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly, copy) NSURL *URL;
@property (nonatomic, readonly, strong) UISceneOpenURLOptions *options;
@end

@interface UISceneOpenExternalURLOptions : NSObject
@property (nonatomic) BOOL universalLinksOnly;
@end

@interface UIApplication (UISceneRequests)
- (void)requestSceneSessionActivation:(nullable UISceneSession *)sceneSession
                         userActivity:(nullable NSUserActivity *)userActivity
                              options:(nullable UISceneActivationRequestOptions *)options
                         errorHandler:(nullable void (^)(NSError *error))errorHandler;
- (void)activateSceneSessionForRequest:(UISceneSessionActivationRequest *)request
                          errorHandler:(nullable void (^)(NSError *error))errorHandler;
- (void)requestSceneSessionDestruction:(UISceneSession *)sceneSession
                               options:(nullable UISceneDestructionRequestOptions *)options
                          errorHandler:(nullable void (^)(NSError *error))errorHandler;
- (void)requestSceneSessionRefresh:(UISceneSession *)sceneSession;
@end

@interface UIScene (UISceneRequests)
@property (nonatomic, copy) NSString *subtitle;
@property (nonatomic, strong) UISceneActivationConditions *activationConditions;
- (void)openURL:(NSURL *)url options:(nullable UISceneOpenExternalURLOptions *)options completionHandler:(void (^ _Nullable)(BOOL success))completion;
@end

@interface UISceneConnectionOptions (UISceneRequests)
@property (nullable, nonatomic, readonly) UIApplicationShortcutItem *shortcutItem;
@end

/* Window geometry */

typedef NS_ENUM(NSInteger, UIWindowSceneResizingRestrictions) {
	UIWindowSceneResizingRestrictionsUnspecified = 0,
	UIWindowSceneResizingRestrictionsNone,
	UIWindowSceneResizingRestrictionsUniform,
	UIWindowSceneResizingRestrictionsFreeform,
};

@interface UIWindowSceneGeometry : NSObject <NSCopying>
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) CGRect systemFrame;
@property (nonatomic, readonly) id<UICoordinateSpace> coordinateSpace;
@property (nonatomic, readonly) UIInterfaceOrientation interfaceOrientation;
@property (nonatomic, readonly, getter=isInterfaceOrientationLocked) BOOL interfaceOrientationLocked;
@property (nonatomic, readonly) CGSize minimumSize;
@property (nonatomic, readonly) CGSize maximumSize;
@property (nonatomic, readonly) UIWindowSceneResizingRestrictions resizingRestrictions;
@property (nonatomic, readonly, getter=isInteractivelyResizing) BOOL interactivelyResizing;
@end

@interface UIWindowSceneGeometryPreferences : NSObject
- (instancetype)init NS_UNAVAILABLE;
@end

@interface UIWindowSceneGeometryPreferencesIOS : UIWindowSceneGeometryPreferences
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithInterfaceOrientations:(UIInterfaceOrientationMask)orientations;
@property (nonatomic) UIInterfaceOrientationMask interfaceOrientations;
@end

@interface UIWindowSceneGeometryPreferencesMac : UIWindowSceneGeometryPreferences
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithSystemFrame:(CGRect)systemFrame;
@property (nonatomic) CGRect systemFrame;
@end

@interface UISceneSizeRestrictions : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic) CGSize minimumSize;
@property (nonatomic) CGSize maximumSize;
@property (nonatomic) BOOL allowsFullScreen;
@end

typedef NS_ENUM(NSInteger, UITitlebarTitleVisibility) {
	UITitlebarTitleVisibilityVisible,
	UITitlebarTitleVisibilityHidden,
};

typedef NS_ENUM(NSInteger, UITitlebarToolbarStyle) {
	UITitlebarToolbarStyleAutomatic,
	UITitlebarToolbarStyleExpanded,
	UITitlebarToolbarStylePreference,
	UITitlebarToolbarStyleUnified,
	UITitlebarToolbarStyleUnifiedCompact,
};

typedef NS_ENUM(NSInteger, UITitlebarSeparatorStyle) {
	UITitlebarSeparatorStyleAutomatic,
	UITitlebarSeparatorStyleNone,
	UITitlebarSeparatorStyleLine,
	UITitlebarSeparatorStyleShadow,
};

@interface UITitlebar : NSObject
@property (nonatomic) UITitlebarTitleVisibility titleVisibility;
@property (nonatomic) UITitlebarToolbarStyle toolbarStyle;
@property (nonatomic) UITitlebarSeparatorStyle separatorStyle;
@property (nullable, nonatomic, strong) NSToolbar *toolbar;
@property (nonatomic) BOOL autoHidesToolbarInFullScreen;
@property (nullable, nonatomic, copy) NSURL *representedURL;
@end

@interface UIStatusBarManager : NSObject
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) UIStatusBarStyle statusBarStyle;
@property (nonatomic, readonly, getter=isStatusBarHidden) BOOL statusBarHidden;
@property (nonatomic, readonly) CGRect statusBarFrame;
@end

@interface UIWindowScene (UISceneRequests)
@property (nullable, nonatomic, readonly) UITitlebar *titlebar;
@property (nullable, nonatomic, readonly) UISceneSizeRestrictions *sizeRestrictions;
@property (nullable, nonatomic, readonly) UIStatusBarManager *statusBarManager;
@property (nonatomic, readonly) UIInterfaceOrientation interfaceOrientation;
@property (nonatomic, readonly) id<UICoordinateSpace> coordinateSpace;
@property (nonatomic, readonly) UIWindowSceneGeometry *effectiveGeometry;
@property (nonatomic, readonly, getter=isFullScreen) BOOL fullScreen;
- (void)requestGeometryUpdateWithPreferences:(UIWindowSceneGeometryPreferences *)preferences
                                errorHandler:(nullable void (^)(NSError *error))errorHandler;
- (nullable CADisplayLink *)displayLinkWithTarget:(id)target selector:(SEL)selector;
@end

@interface UIWindow (UISceneRequests)
/* Whether the window's size follows its root view controller's content. */
@property (nonatomic) BOOL canResizeToFitContent;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UISCENEREQUESTS_H */
