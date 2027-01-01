// CFLAGS: -framework Foundation -framework MediaLibrary
// Copyright (C) 2026 Darling developers
//
// MediaLibrary string constants: the strings are the ones Apple's library holds.
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <MediaLibrary/MediaLibrary.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(MLMediaLoadAppFoldersKey, @"MLMediaLoadAppFolders")},
	{ROW(MLMediaLoadAppleLoops, @"com.apple.MediaLibrary.AppleLoops")},
	{ROW(MLMediaLoadExcludeSourcesKey, @"MLMediaLoadExcludeSources")},
	{ROW(MLMediaLoadFoldersKey, @"MLMediaLoadFolders")},
	{ROW(MLMediaLoadIncludeSourcesKey, @"MLMediaLoadIncludeSources")},
	{ROW(MLMediaLoadMoviesFolder, @"com.apple.iLifeMediaBrowser.MoviesFolder")},
	{ROW(MLMediaLoadSourceTypesKey, @"MLMediaLoadSourceTypes")},
	{ROW(MLMediaObjectAlbumKey, @"Album")},
	{ROW(MLMediaObjectArtistKey, @"Artist")},
	{ROW(MLMediaObjectBitRateKey, @"Bit Rate")},
	{ROW(MLMediaObjectChannelCountKey, @"channel count")},
	{ROW(MLMediaObjectCommentsKey, @"Comment")},
	{ROW(MLMediaObjectDurationKey, @"Duration")},
	{ROW(MLMediaObjectGenreKey, @"Genre")},
	{ROW(MLMediaObjectKeywordsKey, @"ILMediaObjectKeywordsAttribute")},
	{ROW(MLMediaObjectKindKey, @"Kind")},
	{ROW(MLMediaObjectProtectedKey, @"Protected")},
	{ROW(MLMediaObjectResolutionStringKey, @"resolutionString")},
	{ROW(MLMediaObjectSampleRateKey, @"Sample Rate")},
	{ROW(MLMediaObjectTrackNumberKey, @"Track Number")},
	{ROW(MLMediaSourceApertureIdentifier, @"com.apple.Aperture")},
	{ROW(MLMediaSourceAppDefinedFoldersIdentifier, @"com.apple.iLifeMediaBrowser.AppDefFolder")},
	{ROW(MLMediaSourceCustomFoldersIdentifier, @"com.apple.iLifeMediaBrowser.FolderManager")},
	{ROW(MLMediaSourceFinalCutIdentifier, @"com.apple.FinalCut")},
	{ROW(MLMediaSourceGarageBandIdentifier, @"com.apple.GarageBand")},
	{ROW(MLMediaSourceLogicIdentifier, @"com.apple.Logic")},
	{ROW(MLMediaSourceMoviesFolderIdentifier, @"com.apple.iLifeMediaBrowser.MoviesFolder")},
	{ROW(MLMediaSourcePhotoBoothIdentifier, @"com.apple.PhotoBooth")},
	{ROW(MLMediaSourcePhotosIdentifier, @"com.apple.Photos")},
	{ROW(MLMediaSourceiMovieIdentifier, @"com.apple.iMovie")},
	{ROW(MLMediaSourceiPhotoIdentifier, @"com.apple.iPhoto")},
	{ROW(MLMediaSourceiTunesIdentifier, @"com.apple.iTunes")},
	{ROW(MLPhotosAlbumTypeIdentifier, @"com.apple.Photos.Album")},
	{ROW(MLPhotosAlbumsGroupTypeIdentifier, @"com.apple.Photos.AlbumsGroup")},
	{ROW(MLPhotosAllCollectionsGroupTypeIdentifier, @"com.apple.Photos.AllCollectionsGroup")},
	{ROW(MLPhotosAllMomentsGroupTypeIdentifier, @"com.apple.Photos.AllMomentsGroup")},
	{ROW(MLPhotosAllPhotosAlbumTypeIdentifier, @"com.apple.Photos.AllPhotosAlbum")},
	{ROW(MLPhotosAllYearsGroupTypeIdentifier, @"com.apple.Photos.AllYearsGroup")},
	{ROW(MLPhotosAnimatedGroupTypeIdentifier, @"com.apple.Photos.AnimatedGroup")},
	{ROW(MLPhotosBurstGroupTypeIdentifier, @"com.apple.Photos.BurstGroup")},
	{ROW(MLPhotosCollectionGroupTypeIdentifier, @"com.apple.Photos.CollectionGroup")},
	{ROW(MLPhotosDepthEffectGroupTypeIdentifier, @"com.apple.Photos.DepthEffectGroup")},
	{ROW(MLPhotosFacesAlbumTypeIdentifier, @"com.apple.Photos.FacesAlbum")},
	{ROW(MLPhotosFavoritesGroupTypeIdentifier, @"com.apple.Photos.FavoritesGroup")},
	{ROW(MLPhotosFolderTypeIdentifier, @"com.apple.Photos.Folder")},
	{ROW(MLPhotosFrontCameraGroupTypeIdentifier, @"com.apple.Photos.FrontCameraGroup")},
	{ROW(MLPhotosLastImportGroupTypeIdentifier, @"com.apple.Photos.LastImportGroup")},
	{ROW(MLPhotosLivePhotosGroupTypeIdentifier, @"com.apple.Photos.LivePhotosGroup")},
	{ROW(MLPhotosLongExposureGroupTypeIdentifier, @"com.apple.Photos.LongExposureGroup")},
	{ROW(MLPhotosMomentGroupTypeIdentifier, @"com.apple.Photos.MomentGroup")},
	{ROW(MLPhotosMyPhotoStreamTypeIdentifier, @"com.apple.Photos.MyPhotoStream")},
	{ROW(MLPhotosPanoramasGroupTypeIdentifier, @"com.apple.Photos.PanoramasGroup")},
	{ROW(MLPhotosPublishedAlbumTypeIdentifier, @"com.apple.Photos.PublishedAlbum")},
	{ROW(MLPhotosRootGroupTypeIdentifier, @"com.apple.Photos.RootGroup")},
	{ROW(MLPhotosScreenshotGroupTypeIdentifier, @"com.apple.Photos.ScreenshotGroup")},
	{ROW(MLPhotosSharedGroupTypeIdentifier, @"com.apple.Photos.SharedGroup")},
	{ROW(MLPhotosSharedPhotoStreamTypeIdentifier, @"com.apple.Photos.SharedPhotoStream")},
	{ROW(MLPhotosSloMoGroupTypeIdentifier, @"com.apple.Photos.SloMoGroup")},
	{ROW(MLPhotosSmartAlbumTypeIdentifier, @"com.apple.Photos.SmartAlbum")},
	{ROW(MLPhotosTimelapseGroupTypeIdentifier, @"com.apple.Photos.TimelapseGroup")},
	{ROW(MLPhotosVideosGroupTypeIdentifier, @"com.apple.Photos.VideosGroup")},
	{ROW(MLPhotosYearGroupTypeIdentifier, @"com.apple.Photos.YearGroup")},
	{ROW(MLiPhotoAlbumTypeIdentifier, @"com.apple.iPhoto.Album")},
	{ROW(MLiPhotoEventAlbumTypeIdentifier, @"com.apple.iPhoto.RollAlbum")},
	{ROW(MLiPhotoEventsFolderTypeIdentifier, @"com.apple.iPhoto.EventsFolder")},
	{ROW(MLiPhotoFacebookAlbumTypeIdentifier, @"com.apple.iPhoto.FacebookAlbum")},
	{ROW(MLiPhotoFacebookGroupTypeIdentifier, @"com.apple.iPhoto.FacebookProject")},
	{ROW(MLiPhotoFacesAlbumTypeIdentifier, @"com.apple.iPhoto.FacesAlbum")},
	{ROW(MLiPhotoFlaggedAlbumTypeIdentifier, @"com.apple.iPhoto.FlaggedAlbum")},
	{ROW(MLiPhotoFlickrAlbumTypeIdentifier, @"com.apple.iPhoto.FlickrAlbum")},
	{ROW(MLiPhotoFlickrGroupTypeIdentifier, @"com.apple.iPhoto.FlickrProject")},
	{ROW(MLiPhotoFolderAlbumTypeIdentifier, @"com.apple.iPhoto.FolderAlbum")},
	{ROW(MLiPhotoLastImportAlbumTypeIdentifier, @"com.apple.iPhoto.SpecialAlbum")},
	{ROW(MLiPhotoLastNMonthsAlbumTypeIdentifier, @"com.apple.iPhoto.MonthAlbum")},
	{ROW(MLiPhotoLastViewedEventAlbumTypeIdentifier, @"com.apple.iPhoto.LastViewedEvent")},
	{ROW(MLiPhotoLibraryAlbumTypeIdentifier, @"com.apple.iPhoto.LibraryAlbum")},
	{ROW(MLiPhotoPhotoStreamAlbumTypeIdentifier, @"com.apple.iPhoto.PhotoStreamAlbum")},
	{ROW(MLiPhotoPlacesAlbumTypeIdentifier, @"com.apple.iPhoto.PlacesAlbum")},
	{ROW(MLiPhotoPlacesCityAlbumTypeIdentifier, @"com.apple.iPhoto.PlacesCityAlbum")},
	{ROW(MLiPhotoPlacesCountryAlbumTypeIdentifier, @"com.apple.iPhoto.PlacesCountryAlbum")},
	{ROW(MLiPhotoPlacesPointOfInterestAlbumTypeIdentifier, @"com.apple.iPhoto.PlacesPointOfInterestAlbum")},
	{ROW(MLiPhotoPlacesProvinceAlbumTypeIdentifier, @"com.apple.iPhoto.PlacesProvinceAlbum")},
	{ROW(MLiPhotoRootGroupTypeIdentifier, @"com.apple.iPhoto.RootGroup")},
	{ROW(MLiPhotoSlideShowAlbumTypeIdentifier, @"com.apple.iPhoto.SlideShow")},
	{ROW(MLiPhotoSmartAlbumTypeIdentifier, @"com.apple.iPhoto.SmartAlbum")},
	{ROW(MLiPhotoSubscribedAlbumTypeIdentifier, @"com.apple.iPhoto.SubscribedAlbum")},
	{ROW(MLApertureAllPhotosTypeIdentifier, @"com.apple.Aperture.AllPhotos")},
	{ROW(MLApertureAllProjectsTypeIdentifier, @"com.apple.Aperture.AllProjects")},
	{ROW(MLApertureFacebookAlbumTypeIdentifier, @"com.apple.Aperture.AlbumFacebook")},
	{ROW(MLApertureFacebookGroupTypeIdentifier, @"com.apple.Aperture.ProjectFacebook")},
	{ROW(MLApertureFacesAlbumTypeIdentifier, @"com.apple.Aperture.FacesAlbum")},
	{ROW(MLApertureFlaggedTypeIdentifier, @"com.apple.Aperture.Flagged")},
	{ROW(MLApertureFlickrAlbumTypeIdentifier, @"com.apple.Aperture.AlbumFlickr")},
	{ROW(MLApertureFlickrGroupTypeIdentifier, @"com.apple.Aperture.ProjectFlickr")},
	{ROW(MLApertureFolderAlbumTypeIdentifier, @"com.apple.Aperture.FolderAlbum")},
	{ROW(MLApertureLastImportAlbumTypeIdentifier, @"com.apple.Aperture.LastImportAlbum")},
	{ROW(MLApertureLastNMonthsAlbumTypeIdentifier, @"com.apple.Aperture.MonthAlbum")},
	{ROW(MLApertureLastViewedEventAlbumTypeIdentifier, @"com.apple.Aperture.LastViewedEvent")},
	{ROW(MLApertureLightTableTypeIdentifier, @"com.apple.Aperture.LightTable")},
	{ROW(MLAperturePhotoStreamAlbumTypeIdentifier, @"com.apple.Aperture.PhotoStreamAlbum")},
	{ROW(MLAperturePlacesAlbumTypeIdentifier, @"com.apple.Aperture.PlacesAlbum")},
	{ROW(MLAperturePlacesCityAlbumTypeIdentifier, @"com.apple.Aperture.PlacesCityAlbum")},
	{ROW(MLAperturePlacesCountryAlbumTypeIdentifier, @"com.apple.Aperture.PlacesCountryAlbum")},
	{ROW(MLAperturePlacesPointOfInterestAlbumTypeIdentifier, @"com.apple.Aperture.PlacesPointOfInterestAlbum")},
	{ROW(MLAperturePlacesProvinceAlbumTypeIdentifier, @"com.apple.Aperture.PlacesProvinceAlbum")},
	{ROW(MLApertureProjectAlbumTypeIdentifier, @"com.apple.Aperture.ProjectAlbum")},
	{ROW(MLApertureProjectFolderAlbumTypeIdentifier, @"com.apple.Aperture.ProjectFolderAlbum")},
	{ROW(MLApertureRootGroupTypeIdentifier, @"com.apple.Aperture.RootGroup")},
	{ROW(MLApertureSlideShowTypeIdentifier, @"com.apple.Aperture.SlideShow")},
	{ROW(MLApertureSmugMugAlbumTypeIdentifier, @"com.apple.Aperture.AlbumSmugMug")},
	{ROW(MLApertureSmugMugGroupTypeIdentifier, @"com.apple.Aperture.ProjectSmugMug")},
	{ROW(MLApertureUserAlbumTypeIdentifier, @"com.apple.Aperture.UserAlbum")},
	{ROW(MLApertureUserSmartAlbumTypeIdentifier, @"com.apple.Aperture.UserSmartAlbum")},
	{ROW(MLFinalCutEventCalendarGroupTypeIdentifier, @"com.apple.FinalCut.EventCalendarGroup")},
	{ROW(MLFinalCutEventGroupTypeIdentifier, @"com.apple.FinalCut.EventGroup")},
	{ROW(MLFinalCutEventLibraryGroupTypeIdentifier, @"com.apple.FinalCut.EventLibraryGroup")},
	{ROW(MLFinalCutFolderGroupTypeIdentifier, @"com.apple.FinalCut.FolderGroup")},
	{ROW(MLFinalCutProjectGroupTypeIdentifier, @"com.apple.FinalCut.ProjectGroup")},
	{ROW(MLFinalCutRootGroupTypeIdentifier, @"com.apple.FinalCut.RootGroup")},
	{ROW(MLFolderGroupTypeIdentifier, @"com.apple.iLifeMediaBrowser.FolderGroup")},
	{ROW(MLFolderRootGroupTypeIdentifier, @"com.apple.iLifeMediaBrowser.FolderRootGroup")},
	{ROW(MLGarageBandFolderGroupTypeIdentifier, @"com.apple.GarageBand.FolderGroup")},
	{ROW(MLGarageBandRootGroupTypeIdentifier, @"com.apple.GarageBand.RootGroup")},
	{ROW(MLLogicBouncesGroupTypeIdentifier, @"com.apple.Logic.BouncesGroup")},
	{ROW(MLLogicProjectTypeIdentifier, @"com.apple.Logic.Project")},
	{ROW(MLLogicProjectsGroupTypeIdentifier, @"com.apple.Logic.ProjectsGroup")},
	{ROW(MLLogicRootGroupTypeIdentifier, @"com.apple.Logic.RootGroup")},
	{ROW(MLiMovieEventCalendarGroupTypeIdentifier, @"com.apple.iMovie.EventCalendarGroup")},
	{ROW(MLiMovieEventGroupTypeIdentifier, @"com.apple.iMovie.EventGroup")},
	{ROW(MLiMovieEventLibraryGroupTypeIdentifier, @"com.apple.iMovie.EventLibraryGroup")},
	{ROW(MLiMovieFolderGroupTypeIdentifier, @"com.apple.iMovie.FolderGroup")},
	{ROW(MLiMovieProjectGroupTypeIdentifier, @"com.apple.iMovie.ProjectGroup")},
	{ROW(MLiMovieRootGroupTypeIdentifier, @"com.apple.iMovie.RootGroup")},
	{ROW(MLiTunesAudioBooksPlaylistTypeIdentifier, @"com.apple.iTunes.AudioBooksPlaylist")},
	{ROW(MLiTunesFolderPlaylistTypeIdentifier, @"com.apple.iTunes.FolderPlaylist")},
	{ROW(MLiTunesGeniusPlaylistTypeIdentifier, @"com.apple.iTunes.GeniusPlaylist")},
	{ROW(MLiTunesMoviesPlaylistTypeIdentifier, @"com.apple.iTunes.MoviesPlaylist")},
	{ROW(MLiTunesMusicPlaylistTypeIdentifier, @"com.apple.iTunes.MusicPlaylist")},
	{ROW(MLiTunesMusicVideosPlaylistTypeIdentifier, @"com.apple.iTunes.MusicVideosPlaylist")},
	{ROW(MLiTunesPlaylistTypeIdentifier, @"com.apple.iTunes.Playlist")},
	{ROW(MLiTunesPodcastPlaylistTypeIdentifier, @"com.apple.iTunes.PodcastPlaylist")},
	{ROW(MLiTunesPurchasedPlaylistTypeIdentifier, @"com.apple.iTunes.PurchasedPlaylist")},
	{ROW(MLiTunesRootGroupTypeIdentifier, @"com.apple.iTunes.RootGroup")},
	{ROW(MLiTunesSavedGeniusPlaylistTypeIdentifier, @"com.apple.iTunes.SavedGeniusPlaylist")},
	{ROW(MLiTunesSmartPlaylistTypeIdentifier, @"com.apple.iTunes.SmartPlaylist")},
	{ROW(MLiTunesTVShowsPlaylistTypeIdentifier, @"com.apple.iTunes.TVShowsPlaylist")},
	{ROW(MLiTunesVideoPlaylistTypeIdentifier, @"com.apple.iTunes.VideoPlaylist")},
	{ROW(MLiTunesiTunesUPlaylistTypeIdentifier, @"com.apple.iTunes.iTunesUPlaylist")},
};

int main(void)
{
	int failures = 0;

	@autoreleasepool {
		for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			NSString *value = *rows[i].constant;
			if (![value isEqualToString:rows[i].expected]) {
				printf("FAIL: %s is \"%s\", expected \"%s\"\n", rows[i].name, [value UTF8String] ?: "(nil)", [rows[i].expected UTF8String]);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
