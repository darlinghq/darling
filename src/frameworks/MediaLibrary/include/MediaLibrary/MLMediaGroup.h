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
extern NSString * const MLApertureAllPhotosTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureAllProjectsTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFacebookAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFacebookGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFacesAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFlaggedTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFlickrAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFlickrGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureFolderAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureLastImportAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureLastNMonthsAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureLastViewedEventAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureLightTableTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLAperturePhotoStreamAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLAperturePlacesAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLAperturePlacesCityAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLAperturePlacesCountryAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLAperturePlacesPointOfInterestAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLAperturePlacesProvinceAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureProjectAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureProjectFolderAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureSlideShowTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureSmugMugAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureSmugMugGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureUserAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLApertureUserSmartAlbumTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFinalCutEventCalendarGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFinalCutEventGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFinalCutEventLibraryGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFinalCutFolderGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFinalCutProjectGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFinalCutRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFolderGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLFolderRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLGarageBandFolderGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLGarageBandRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLLogicBouncesGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLLogicProjectTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLLogicProjectsGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLLogicRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiMovieEventCalendarGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiMovieEventGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiMovieEventLibraryGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiMovieFolderGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiMovieProjectGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiMovieRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesAudioBooksPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesFolderPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesGeniusPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesMoviesPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesMusicPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesMusicVideosPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLiTunesPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesPodcastPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesPurchasedPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesRootGroupTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesSavedGeniusPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesSmartPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesTVShowsPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));
extern NSString * const MLiTunesVideoPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.10, 10.15));
extern NSString * const MLiTunesiTunesUPlaylistTypeIdentifier API_DEPRECATED("No longer supported", macos(10.9, 10.15));

@interface MLMediaGroup : NSObject

@end
