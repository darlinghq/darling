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

#import <PhotosUI/PHProjectElement.h>
#import <PhotosUI/PHProjectTypeDescription.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, PHProjectCreationSource) {
    PHProjectCreationSourceUndefined = 0,
    PHProjectCreationSourceUserSelection = 1,
    PHProjectCreationSourceAlbum = 2,
    PHProjectCreationSourceMemory = 3,
    PHProjectCreationSourceMoment = 4,
    PHProjectCreationSourceProject = 20,
    PHProjectCreationSourceProjectBook = 21,
    PHProjectCreationSourceProjectCalendar = 22,
    PHProjectCreationSourceProjectCard = 23,
    PHProjectCreationSourceProjectPrintOrder = 24,
    PHProjectCreationSourceProjectSlideshow = 25,
    PHProjectCreationSourceProjectExtension = 26,
} API_AVAILABLE(macos(10.13));

typedef NS_ENUM(NSInteger, PHProjectSectionType) {
    PHProjectSectionTypeUndefined = 0,
    PHProjectSectionTypeCover = 1,
    PHProjectSectionTypeContent = 2,
    PHProjectSectionTypeAuxiliary = 3,
} API_AVAILABLE(macos(10.13));

API_AVAILABLE(macos(10.13))
@interface PHProjectSectionContent : NSObject <NSSecureCoding>
@property (nonatomic, readonly, copy) NSArray<__kindof PHProjectElement *> *elements;
@property (nonatomic, readonly) NSInteger numberOfColumns;
@property (nonatomic, readonly) double aspectRatio;
@property (nonatomic, readonly, copy) NSArray<PHCloudIdentifier *> *cloudAssetIdentifiers;
@property (nonatomic, readonly, nullable) NSColor *backgroundColor API_AVAILABLE(macos(10.14));
- (instancetype)init NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(10.13))
@interface PHProjectSection : NSObject <NSSecureCoding>
@property (nonatomic, readonly, copy) NSArray<PHProjectSectionContent *> *sectionContents;
@property (nonatomic, readonly) PHProjectSectionType sectionType;
@property (nonatomic, readonly, copy) NSString *title;
- (instancetype)init NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(10.13))
@interface PHProjectInfo : NSObject <NSSecureCoding>
@property (nonatomic, readonly) PHProjectCreationSource creationSource;
@property (nonatomic, readonly) PHProjectType projectType;
@property (nonatomic, readonly, copy) NSArray<PHProjectSection *> *sections;
@property (nonatomic, readonly) BOOL brandingEnabled API_AVAILABLE(macos(10.14));
@property (nonatomic, readonly) BOOL pageNumbersEnabled API_AVAILABLE(macos(10.14));
@property (nonatomic, readonly, nullable) NSString *productIdentifier API_AVAILABLE(macos(10.14));
@property (nonatomic, readonly, nullable) NSString *themeIdentifier API_AVAILABLE(macos(10.14));
- (instancetype)init NS_UNAVAILABLE;
@end

NS_ASSUME_NONNULL_END
