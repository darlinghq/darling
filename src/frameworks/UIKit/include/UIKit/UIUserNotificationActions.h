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
#ifndef UIKIT_UIUSERNOTIFICATIONACTIONS_H
#define UIKIT_UIUSERNOTIFICATIONACTIONS_H

#import <Foundation/Foundation.h>
#import <UIKit/UIKitDefines.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSUInteger, UIUserNotificationActionBehavior) {
	UIUserNotificationActionBehaviorDefault,
	UIUserNotificationActionBehaviorTextInput,
};

typedef NS_ENUM(NSUInteger, UIUserNotificationActivationMode) {
	UIUserNotificationActivationModeForeground,
	UIUserNotificationActivationModeBackground,
};

typedef NS_ENUM(NSUInteger, UIUserNotificationActionContext) {
	UIUserNotificationActionContextDefault,
	UIUserNotificationActionContextMinimal,
};

UIKIT_EXTERN NSString *const UIUserNotificationTextInputActionButtonTitleKey;
UIKIT_EXTERN NSString *const UIUserNotificationActionResponseTypedTextKey;

@interface UIUserNotificationAction : NSObject <NSCopying, NSMutableCopying, NSSecureCoding>
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property (nullable, nonatomic, copy, readonly) NSString *identifier;
@property (nullable, nonatomic, copy, readonly) NSString *title;
@property (nonatomic, readonly) UIUserNotificationActionBehavior behavior;
@property (nonatomic, copy, readonly) NSDictionary *parameters;
@property (nonatomic, readonly) UIUserNotificationActivationMode activationMode;
@property (nonatomic, readonly, getter=isAuthenticationRequired) BOOL authenticationRequired;
@property (nonatomic, readonly, getter=isDestructive) BOOL destructive;
@end

@interface UIMutableUserNotificationAction : UIUserNotificationAction
@property (nullable, nonatomic, copy) NSString *identifier;
@property (nullable, nonatomic, copy) NSString *title;
@property (nonatomic) UIUserNotificationActionBehavior behavior;
@property (nonatomic, copy) NSDictionary *parameters;
@property (nonatomic) UIUserNotificationActivationMode activationMode;
@property (nonatomic, getter=isAuthenticationRequired) BOOL authenticationRequired;
@property (nonatomic, getter=isDestructive) BOOL destructive;
@end

@interface UIUserNotificationCategory : NSObject <NSCopying, NSMutableCopying, NSSecureCoding>
- (instancetype)init NS_DESIGNATED_INITIALIZER;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
@property (nullable, nonatomic, copy, readonly) NSString *identifier;
- (nullable NSArray<UIUserNotificationAction *> *)actionsForContext:(UIUserNotificationActionContext)context;
@end

@interface UIMutableUserNotificationCategory : UIUserNotificationCategory
@property (nullable, nonatomic, copy) NSString *identifier;
- (void)setActions:(nullable NSArray<UIUserNotificationAction *> *)actions forContext:(UIUserNotificationActionContext)context;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIUSERNOTIFICATIONACTIONS_H */
