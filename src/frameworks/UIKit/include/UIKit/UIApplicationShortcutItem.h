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
#ifndef UIKIT_UIAPPLICATIONSHORTCUTITEM_H
#define UIKIT_UIAPPLICATIONSHORTCUTITEM_H

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, UIApplicationShortcutIconType) {
	UIApplicationShortcutIconTypeCompose,
	UIApplicationShortcutIconTypePlay,
	UIApplicationShortcutIconTypePause,
	UIApplicationShortcutIconTypeAdd,
	UIApplicationShortcutIconTypeLocation,
	UIApplicationShortcutIconTypeSearch,
	UIApplicationShortcutIconTypeShare,
	UIApplicationShortcutIconTypeProhibit,
	UIApplicationShortcutIconTypeContact,
	UIApplicationShortcutIconTypeHome,
	UIApplicationShortcutIconTypeMarkLocation,
	UIApplicationShortcutIconTypeFavorite,
	UIApplicationShortcutIconTypeLove,
	UIApplicationShortcutIconTypeCloud,
	UIApplicationShortcutIconTypeInvitation,
	UIApplicationShortcutIconTypeConfirmation,
	UIApplicationShortcutIconTypeMail,
	UIApplicationShortcutIconTypeMessage,
	UIApplicationShortcutIconTypeDate,
	UIApplicationShortcutIconTypeTime,
	UIApplicationShortcutIconTypeCapturePhoto,
	UIApplicationShortcutIconTypeCaptureVideo,
	UIApplicationShortcutIconTypeTask,
	UIApplicationShortcutIconTypeTaskCompleted,
	UIApplicationShortcutIconTypeAlarm,
	UIApplicationShortcutIconTypeBookmark,
	UIApplicationShortcutIconTypeShuffle,
	UIApplicationShortcutIconTypeAudio,
	UIApplicationShortcutIconTypeUpdate,
};

@interface UIApplicationShortcutIcon : NSObject <NSCopying>
+ (instancetype)iconWithType:(UIApplicationShortcutIconType)type;
+ (instancetype)iconWithTemplateImageName:(NSString *)templateImageName;
+ (instancetype)iconWithSystemImageName:(NSString *)systemImageName;
@end

@interface UIApplicationShortcutItem : NSObject <NSCopying, NSMutableCopying>
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)initWithType:(NSString *)type localizedTitle:(NSString *)localizedTitle localizedSubtitle:(nullable NSString *)localizedSubtitle icon:(nullable UIApplicationShortcutIcon *)icon userInfo:(nullable NSDictionary<NSString *, id<NSSecureCoding>> *)userInfo NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithType:(NSString *)type localizedTitle:(NSString *)localizedTitle;
@property (nonatomic, readonly, copy) NSString *type;
@property (nonatomic, readonly, copy) NSString *localizedTitle;
@property (nullable, nonatomic, readonly, copy) NSString *localizedSubtitle;
@property (nullable, nonatomic, readonly, copy) UIApplicationShortcutIcon *icon;
@property (nullable, nonatomic, readonly, copy) NSDictionary<NSString *, id<NSSecureCoding>> *userInfo;
@property (nullable, nonatomic, readonly, copy) id targetContentIdentifier;
@end

@interface UIMutableApplicationShortcutItem : UIApplicationShortcutItem
@property (nonatomic, copy) NSString *type;
@property (nonatomic, copy) NSString *localizedTitle;
@property (nullable, nonatomic, copy) NSString *localizedSubtitle;
@property (nullable, nonatomic, copy) UIApplicationShortcutIcon *icon;
@property (nullable, nonatomic, copy) NSDictionary<NSString *, id<NSSecureCoding>> *userInfo;
@property (nullable, nonatomic, copy) id targetContentIdentifier;
@end

NS_ASSUME_NONNULL_END

#endif /* UIKIT_UIAPPLICATIONSHORTCUTITEM_H */
