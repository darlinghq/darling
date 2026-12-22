/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <Foundation/Foundation.h>

extern NSString * const MLPhotosAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosAlbumsGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosAllCollectionsGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosAllMomentsGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosAllPhotosAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10.3, 10.15));
extern NSString * const MLPhotosAllYearsGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosAnimatedGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.13, 10.15));
extern NSString * const MLPhotosBurstGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10.3, 10.15));
extern NSString * const MLPhotosCollectionGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosDepthEffectGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.12.1, 10.15));
extern NSString * const MLPhotosFacesAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10.3, 10.15));
extern NSString * const MLPhotosFavoritesGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosFolderTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosFrontCameraGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.11, 10.15));
extern NSString * const MLPhotosLastImportGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosLivePhotosGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.13, 10.15));
extern NSString * const MLPhotosLongExposureGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.13, 10.15));
extern NSString * const MLPhotosMomentGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosMyPhotoStreamTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosPanoramasGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosPublishedAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosScreenshotGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.11, 10.15));
extern NSString * const MLPhotosSharedGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosSharedPhotoStreamTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosSloMoGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10.3, 10.15));
extern NSString * const MLPhotosSmartAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosTimelapseGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10.3, 10.15));
extern NSString * const MLPhotosVideosGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLPhotosYearGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLiPhotoAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoEventAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoEventsFolderTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFacebookAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFacebookGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFacesAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFlaggedAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFlickrAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFlickrGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoFolderAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoLastImportAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoLastNMonthsAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoLastViewedEventAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoLibraryAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoPhotoStreamAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoPlacesAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoPlacesCityAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoPlacesCountryAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoPlacesPointOfInterestAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoPlacesProvinceAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoSlideShowAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoSmartAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiPhotoSubscribedAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));

@interface MLMediaGroup : NSObject

@end
