/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_GENERAL_H_
#define _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_GENERAL_H_

#import <CoreSpotlight/CSSearchableItemAttributeSet.h>

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSGeneral)

@property (nullable, copy) NSString *displayName;
@property (nullable, copy) NSArray<NSString *> *alternateNames;
@property (nullable, copy) NSString *path;
@property (nullable, strong) NSURL *contentURL;
@property (nullable, strong) NSURL *thumbnailURL;
@property (nullable, copy) NSData *thumbnailData;
@property (nullable, strong) NSURL *darkThumbnailURL;
@property (nullable, copy) NSString *relatedUniqueIdentifier;
@property (nullable, copy) NSString *weakRelatedUniqueIdentifier CS_AVAILABLE(10_13, 10_0) CS_TVOS_UNAVAILABLE;
@property (nullable, strong) NSDate *metadataModificationDate;
@property (nullable, copy) NSString *contentType;
@property (nullable, copy) NSArray<NSString *> *contentTypeTree;
@property (nullable, copy) NSArray<NSString *> *keywords;
@property (nullable, copy) NSString *title;
@property (nullable, copy) NSString *version;
@property (nullable, strong, getter=isUserCreated) NSNumber *userCreated CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@property (nullable, strong, getter=isUserOwned) NSNumber *userOwned CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@property (nullable, strong, getter=isUserCurated) NSNumber *userCurated CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@property (nullable, strong) NSNumber *rankingHint CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@property (nullable, copy) NSString *domainIdentifier CS_AVAILABLE(10_13, 10_0) CS_TVOS_UNAVAILABLE;

@end

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSActionExtras)
@property (nullable, strong) NSNumber *supportsPhoneCall;
@property (nullable, strong) NSNumber *supportsNavigation;
@end

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSContainment)
@property (nullable, copy) NSString *containerTitle;
@property (nullable, copy) NSString *containerDisplayName;
@property (nullable, copy) NSString *containerIdentifier;
@property (nullable, strong) NSNumber *containerOrder;
@end

CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE
@interface CSSearchableItemAttributeSet (CSItemProvider)
@property (nullable, copy) NSArray<NSString *> *providerDataTypeIdentifiers CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@property (nullable, copy) NSArray<NSString *> *providerFileTypeIdentifiers CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@property (nullable, copy) NSArray<NSString *> *providerInPlaceFileTypeIdentifiers CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
@end

#endif /* _CORESPOTLIGHT_CSSEARCHABLEITEMATTRIBUTESET_GENERAL_H_ */
