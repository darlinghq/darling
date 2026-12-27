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

#import <AppKit/AppKit.h>

NS_ASSUME_NONNULL_BEGIN

typedef NSString *PHProjectType NS_EXTENSIBLE_STRING_ENUM;
FOUNDATION_EXPORT PHProjectType const PHProjectTypeUndefined API_AVAILABLE(macos(10.13));

typedef NSString *PHProjectCategory NS_EXTENSIBLE_STRING_ENUM;
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryBook API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryCalendar API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryCard API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryPrints API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategorySlideshow API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryWallDecor API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryOther API_AVAILABLE(macos(10.14));
FOUNDATION_EXPORT PHProjectCategory const PHProjectCategoryUndefined API_AVAILABLE(macos(10.14.2));

API_AVAILABLE(macos(10.13))
@interface PHProjectTypeDescription : NSObject <NSSecureCoding>
@property (nonatomic, readonly, copy) PHProjectType projectType;
@property (nonatomic, readonly, copy) NSString *localizedTitle;
@property (nonatomic, readonly, copy, nullable) NSString *localizedDescription;
@property (nonatomic, readonly, copy, nullable) NSAttributedString *localizedAttributedDescription API_AVAILABLE(macos(10.14));
@property (nonatomic, readonly, copy, nullable) NSImage *image;
@property (nonatomic, readonly, copy) NSArray<PHProjectTypeDescription *> *subtypeDescriptions;
@property (nonatomic, readonly) BOOL canProvideSubtypes API_AVAILABLE(macos(10.14));

- (instancetype)initWithProjectType:(PHProjectType)projectType
                              title:(NSString *)localizedTitle
                        description:(nullable NSString *)localizedDescription
                              image:(nullable NSImage *)image
                subtypeDescriptions:(NSArray<PHProjectTypeDescription *> *)subtypeDescriptions NS_DESIGNATED_INITIALIZER;
- (instancetype)initWithProjectType:(PHProjectType)projectType
                              title:(NSString *)localizedTitle
              attributedDescription:(nullable NSAttributedString *)localizedAttributedDescription
                              image:(nullable NSImage *)image
                subtypeDescriptions:(NSArray<PHProjectTypeDescription *> *)subtypeDescriptions
    NS_DESIGNATED_INITIALIZER API_AVAILABLE(macos(10.14));
- (instancetype)initWithProjectType:(PHProjectType)projectType
                              title:(NSString *)localizedTitle
                        description:(nullable NSString *)localizedDescription
                              image:(nullable NSImage *)image
                 canProvideSubtypes:(BOOL)canProvideSubtypes NS_DESIGNATED_INITIALIZER API_AVAILABLE(macos(10.14));
- (instancetype)initWithProjectType:(PHProjectType)projectType
                              title:(NSString *)localizedTitle
              attributedDescription:(nullable NSAttributedString *)localizedAttributedDescription
                              image:(nullable NSImage *)image
                 canProvideSubtypes:(BOOL)canProvideSubtypes NS_DESIGNATED_INITIALIZER API_AVAILABLE(macos(10.14));
- (instancetype)initWithProjectType:(PHProjectType)projectType
                              title:(NSString *)localizedTitle
                        description:(nullable NSString *)localizedDescription
                              image:(nullable NSImage *)image;
- (nullable instancetype)initWithCoder:(NSCoder *)coder NS_DESIGNATED_INITIALIZER;
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END
