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

#pragma once

#import <UIKit/UIKitDefines.h>
#import <Foundation/Foundation.h>
#import <CoreGraphics/CGGeometry.h>

typedef NS_ENUM(NSInteger, UIMenuSystemElementGroupPreference) {
	UIMenuSystemElementGroupPreferenceAutomatic = 0,
	UIMenuSystemElementGroupPreferenceRemoved = 1,
	UIMenuSystemElementGroupPreferenceIncluded = 2,
};

typedef NS_ENUM(NSInteger, UIMenuSystemFindElementGroupConfigurationStyle) {
	UIMenuSystemFindElementGroupConfigurationStyleAutomatic = 0,
	UIMenuSystemFindElementGroupConfigurationStyleSearch = 1,
	UIMenuSystemFindElementGroupConfigurationStyleNonEditableText = 2,
	UIMenuSystemFindElementGroupConfigurationStyleEditableText = 3,
};

#import <UIKit/UIMenuBuilder.h>
#import <UIKit/UIMenuElement.h>

NS_ASSUME_NONNULL_BEGIN

@class UIMainMenuSystemConfiguration;

@interface UIMenuDisplayPreferences : NSObject <NSCopying>
@property (nonatomic) NSInteger maximumNumberOfTitleLines;
@end

@interface UIDeferredMenuElementProvider : NSObject
+ (instancetype)providerWithElementProvider:(void (^)(void (^completion)(NSArray<UIMenuElement *> *elements)))elementProvider;
@end

@interface UIMenuSystemFindElementGroupConfiguration : NSObject <NSCopying>
@property (nonatomic) UIMenuSystemFindElementGroupConfigurationStyle style;
@end

@interface UIMainMenuSystemConfiguration : NSObject <NSCopying>
@property (nonatomic) UIMenuSystemElementGroupPreference newScenePreference;
@property (nonatomic) UIMenuSystemElementGroupPreference documentPreference;
@property (nonatomic) UIMenuSystemElementGroupPreference printingPreference;
@property (nonatomic) UIMenuSystemElementGroupPreference findingPreference;
@property (nonatomic, readonly, strong) UIMenuSystemFindElementGroupConfiguration *findingConfiguration;
@property (nonatomic) UIMenuSystemElementGroupPreference toolbarPreference;
@property (nonatomic) UIMenuSystemElementGroupPreference sidebarPreference;
@property (nonatomic) UIMenuSystemElementGroupPreference inspectorPreference;
@property (nonatomic) UIMenuSystemElementGroupPreference textFormattingPreference;
@end

@interface UIMainMenuSystem : UIMenuSystem
@property (class, nonatomic, readonly) UIMainMenuSystem *sharedSystem;
- (void)setBuildConfiguration:(UIMainMenuSystemConfiguration *)configuration
                 buildHandler:(void (^_Nullable)(id<UIMenuBuilder> builder))buildHandler;
@end

NS_ASSUME_NONNULL_END
