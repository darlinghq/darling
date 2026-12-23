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

#import <MediaLibrary/MLMediaGroup.h>
#import <darling-stub-forwarding.h>

// The strings are the ones Apple's library holds, read with dlsym.
// Test: tests/src/medialibrary_constants.m
NSString * const MLPhotosAlbumTypeIdentifier = @"com.apple.Photos.Album";
NSString * const MLPhotosAlbumsGroupTypeIdentifier = @"com.apple.Photos.AlbumsGroup";
NSString * const MLPhotosAllCollectionsGroupTypeIdentifier = @"com.apple.Photos.AllCollectionsGroup";
NSString * const MLPhotosAllMomentsGroupTypeIdentifier = @"com.apple.Photos.AllMomentsGroup";
NSString * const MLPhotosAllPhotosAlbumTypeIdentifier = @"com.apple.Photos.AllPhotosAlbum";
NSString * const MLPhotosAllYearsGroupTypeIdentifier = @"com.apple.Photos.AllYearsGroup";
NSString * const MLPhotosAnimatedGroupTypeIdentifier = @"com.apple.Photos.AnimatedGroup";
NSString * const MLPhotosBurstGroupTypeIdentifier = @"com.apple.Photos.BurstGroup";
NSString * const MLPhotosCollectionGroupTypeIdentifier = @"com.apple.Photos.CollectionGroup";
NSString * const MLPhotosDepthEffectGroupTypeIdentifier = @"com.apple.Photos.DepthEffectGroup";
NSString * const MLPhotosFacesAlbumTypeIdentifier = @"com.apple.Photos.FacesAlbum";
NSString * const MLPhotosFavoritesGroupTypeIdentifier = @"com.apple.Photos.FavoritesGroup";
NSString * const MLPhotosFolderTypeIdentifier = @"com.apple.Photos.Folder";
NSString * const MLPhotosFrontCameraGroupTypeIdentifier = @"com.apple.Photos.FrontCameraGroup";
NSString * const MLPhotosLastImportGroupTypeIdentifier = @"com.apple.Photos.LastImportGroup";
NSString * const MLPhotosLivePhotosGroupTypeIdentifier = @"com.apple.Photos.LivePhotosGroup";
NSString * const MLPhotosLongExposureGroupTypeIdentifier = @"com.apple.Photos.LongExposureGroup";
NSString * const MLPhotosMomentGroupTypeIdentifier = @"com.apple.Photos.MomentGroup";
NSString * const MLPhotosMyPhotoStreamTypeIdentifier = @"com.apple.Photos.MyPhotoStream";
NSString * const MLPhotosPanoramasGroupTypeIdentifier = @"com.apple.Photos.PanoramasGroup";
NSString * const MLPhotosPublishedAlbumTypeIdentifier = @"com.apple.Photos.PublishedAlbum";
NSString * const MLPhotosRootGroupTypeIdentifier = @"com.apple.Photos.RootGroup";
NSString * const MLPhotosScreenshotGroupTypeIdentifier = @"com.apple.Photos.ScreenshotGroup";
NSString * const MLPhotosSharedGroupTypeIdentifier = @"com.apple.Photos.SharedGroup";
NSString * const MLPhotosSharedPhotoStreamTypeIdentifier = @"com.apple.Photos.SharedPhotoStream";
NSString * const MLPhotosSloMoGroupTypeIdentifier = @"com.apple.Photos.SloMoGroup";
NSString * const MLPhotosSmartAlbumTypeIdentifier = @"com.apple.Photos.SmartAlbum";
NSString * const MLPhotosTimelapseGroupTypeIdentifier = @"com.apple.Photos.TimelapseGroup";
NSString * const MLPhotosVideosGroupTypeIdentifier = @"com.apple.Photos.VideosGroup";
NSString * const MLPhotosYearGroupTypeIdentifier = @"com.apple.Photos.YearGroup";
NSString * const MLiPhotoAlbumTypeIdentifier = @"com.apple.iPhoto.Album";
NSString * const MLiPhotoEventAlbumTypeIdentifier = @"com.apple.iPhoto.RollAlbum";
NSString * const MLiPhotoEventsFolderTypeIdentifier = @"com.apple.iPhoto.EventsFolder";
NSString * const MLiPhotoFacebookAlbumTypeIdentifier = @"com.apple.iPhoto.FacebookAlbum";
NSString * const MLiPhotoFacebookGroupTypeIdentifier = @"com.apple.iPhoto.FacebookProject";
NSString * const MLiPhotoFacesAlbumTypeIdentifier = @"com.apple.iPhoto.FacesAlbum";
NSString * const MLiPhotoFlaggedAlbumTypeIdentifier = @"com.apple.iPhoto.FlaggedAlbum";
NSString * const MLiPhotoFlickrAlbumTypeIdentifier = @"com.apple.iPhoto.FlickrAlbum";
NSString * const MLiPhotoFlickrGroupTypeIdentifier = @"com.apple.iPhoto.FlickrProject";
NSString * const MLiPhotoFolderAlbumTypeIdentifier = @"com.apple.iPhoto.FolderAlbum";
NSString * const MLiPhotoLastImportAlbumTypeIdentifier = @"com.apple.iPhoto.SpecialAlbum";
NSString * const MLiPhotoLastNMonthsAlbumTypeIdentifier = @"com.apple.iPhoto.MonthAlbum";
NSString * const MLiPhotoLastViewedEventAlbumTypeIdentifier = @"com.apple.iPhoto.LastViewedEvent";
NSString * const MLiPhotoLibraryAlbumTypeIdentifier = @"com.apple.iPhoto.LibraryAlbum";
NSString * const MLiPhotoPhotoStreamAlbumTypeIdentifier = @"com.apple.iPhoto.PhotoStreamAlbum";
NSString * const MLiPhotoPlacesAlbumTypeIdentifier = @"com.apple.iPhoto.PlacesAlbum";
NSString * const MLiPhotoPlacesCityAlbumTypeIdentifier = @"com.apple.iPhoto.PlacesCityAlbum";
NSString * const MLiPhotoPlacesCountryAlbumTypeIdentifier = @"com.apple.iPhoto.PlacesCountryAlbum";
NSString * const MLiPhotoPlacesPointOfInterestAlbumTypeIdentifier = @"com.apple.iPhoto.PlacesPointOfInterestAlbum";
NSString * const MLiPhotoPlacesProvinceAlbumTypeIdentifier = @"com.apple.iPhoto.PlacesProvinceAlbum";
NSString * const MLiPhotoRootGroupTypeIdentifier = @"com.apple.iPhoto.RootGroup";
NSString * const MLiPhotoSlideShowAlbumTypeIdentifier = @"com.apple.iPhoto.SlideShow";
NSString * const MLiPhotoSmartAlbumTypeIdentifier = @"com.apple.iPhoto.SmartAlbum";
NSString * const MLiPhotoSubscribedAlbumTypeIdentifier = @"com.apple.iPhoto.SubscribedAlbum";
NSString * const MLApertureAllPhotosTypeIdentifier = @"com.apple.Aperture.AllPhotos";
NSString * const MLApertureAllProjectsTypeIdentifier = @"com.apple.Aperture.AllProjects";
NSString * const MLApertureFacebookAlbumTypeIdentifier = @"com.apple.Aperture.AlbumFacebook";
NSString * const MLApertureFacebookGroupTypeIdentifier = @"com.apple.Aperture.ProjectFacebook";
NSString * const MLApertureFacesAlbumTypeIdentifier = @"com.apple.Aperture.FacesAlbum";
NSString * const MLApertureFlaggedTypeIdentifier = @"com.apple.Aperture.Flagged";
NSString * const MLApertureFlickrAlbumTypeIdentifier = @"com.apple.Aperture.AlbumFlickr";
NSString * const MLApertureFlickrGroupTypeIdentifier = @"com.apple.Aperture.ProjectFlickr";
NSString * const MLApertureFolderAlbumTypeIdentifier = @"com.apple.Aperture.FolderAlbum";
NSString * const MLApertureLastImportAlbumTypeIdentifier = @"com.apple.Aperture.LastImportAlbum";
NSString * const MLApertureLastNMonthsAlbumTypeIdentifier = @"com.apple.Aperture.MonthAlbum";
NSString * const MLApertureLastViewedEventAlbumTypeIdentifier = @"com.apple.Aperture.LastViewedEvent";
NSString * const MLApertureLightTableTypeIdentifier = @"com.apple.Aperture.LightTable";
NSString * const MLAperturePhotoStreamAlbumTypeIdentifier = @"com.apple.Aperture.PhotoStreamAlbum";
NSString * const MLAperturePlacesAlbumTypeIdentifier = @"com.apple.Aperture.PlacesAlbum";
NSString * const MLAperturePlacesCityAlbumTypeIdentifier = @"com.apple.Aperture.PlacesCityAlbum";
NSString * const MLAperturePlacesCountryAlbumTypeIdentifier = @"com.apple.Aperture.PlacesCountryAlbum";
NSString * const MLAperturePlacesPointOfInterestAlbumTypeIdentifier = @"com.apple.Aperture.PlacesPointOfInterestAlbum";
NSString * const MLAperturePlacesProvinceAlbumTypeIdentifier = @"com.apple.Aperture.PlacesProvinceAlbum";
NSString * const MLApertureProjectAlbumTypeIdentifier = @"com.apple.Aperture.ProjectAlbum";
NSString * const MLApertureProjectFolderAlbumTypeIdentifier = @"com.apple.Aperture.ProjectFolderAlbum";
NSString * const MLApertureRootGroupTypeIdentifier = @"com.apple.Aperture.RootGroup";
NSString * const MLApertureSlideShowTypeIdentifier = @"com.apple.Aperture.SlideShow";
NSString * const MLApertureSmugMugAlbumTypeIdentifier = @"com.apple.Aperture.AlbumSmugMug";
NSString * const MLApertureSmugMugGroupTypeIdentifier = @"com.apple.Aperture.ProjectSmugMug";
NSString * const MLApertureUserAlbumTypeIdentifier = @"com.apple.Aperture.UserAlbum";
NSString * const MLApertureUserSmartAlbumTypeIdentifier = @"com.apple.Aperture.UserSmartAlbum";
NSString * const MLFinalCutEventCalendarGroupTypeIdentifier = @"com.apple.FinalCut.EventCalendarGroup";
NSString * const MLFinalCutEventGroupTypeIdentifier = @"com.apple.FinalCut.EventGroup";
NSString * const MLFinalCutEventLibraryGroupTypeIdentifier = @"com.apple.FinalCut.EventLibraryGroup";
NSString * const MLFinalCutFolderGroupTypeIdentifier = @"com.apple.FinalCut.FolderGroup";
NSString * const MLFinalCutProjectGroupTypeIdentifier = @"com.apple.FinalCut.ProjectGroup";
NSString * const MLFinalCutRootGroupTypeIdentifier = @"com.apple.FinalCut.RootGroup";
NSString * const MLFolderGroupTypeIdentifier = @"com.apple.iLifeMediaBrowser.FolderGroup";
NSString * const MLFolderRootGroupTypeIdentifier = @"com.apple.iLifeMediaBrowser.FolderRootGroup";
NSString * const MLGarageBandFolderGroupTypeIdentifier = @"com.apple.GarageBand.FolderGroup";
NSString * const MLGarageBandRootGroupTypeIdentifier = @"com.apple.GarageBand.RootGroup";
NSString * const MLLogicBouncesGroupTypeIdentifier = @"com.apple.Logic.BouncesGroup";
NSString * const MLLogicProjectTypeIdentifier = @"com.apple.Logic.Project";
NSString * const MLLogicProjectsGroupTypeIdentifier = @"com.apple.Logic.ProjectsGroup";
NSString * const MLLogicRootGroupTypeIdentifier = @"com.apple.Logic.RootGroup";
NSString * const MLiMovieEventCalendarGroupTypeIdentifier = @"com.apple.iMovie.EventCalendarGroup";
NSString * const MLiMovieEventGroupTypeIdentifier = @"com.apple.iMovie.EventGroup";
NSString * const MLiMovieEventLibraryGroupTypeIdentifier = @"com.apple.iMovie.EventLibraryGroup";
NSString * const MLiMovieFolderGroupTypeIdentifier = @"com.apple.iMovie.FolderGroup";
NSString * const MLiMovieProjectGroupTypeIdentifier = @"com.apple.iMovie.ProjectGroup";
NSString * const MLiMovieRootGroupTypeIdentifier = @"com.apple.iMovie.RootGroup";
NSString * const MLiTunesAudioBooksPlaylistTypeIdentifier = @"com.apple.iTunes.AudioBooksPlaylist";
NSString * const MLiTunesFolderPlaylistTypeIdentifier = @"com.apple.iTunes.FolderPlaylist";
NSString * const MLiTunesGeniusPlaylistTypeIdentifier = @"com.apple.iTunes.GeniusPlaylist";
NSString * const MLiTunesMoviesPlaylistTypeIdentifier = @"com.apple.iTunes.MoviesPlaylist";
NSString * const MLiTunesMusicPlaylistTypeIdentifier = @"com.apple.iTunes.MusicPlaylist";
NSString * const MLiTunesMusicVideosPlaylistTypeIdentifier = @"com.apple.iTunes.MusicVideosPlaylist";
NSString * const MLiTunesPlaylistTypeIdentifier = @"com.apple.iTunes.Playlist";
NSString * const MLiTunesPodcastPlaylistTypeIdentifier = @"com.apple.iTunes.PodcastPlaylist";
NSString * const MLiTunesPurchasedPlaylistTypeIdentifier = @"com.apple.iTunes.PurchasedPlaylist";
NSString * const MLiTunesRootGroupTypeIdentifier = @"com.apple.iTunes.RootGroup";
NSString * const MLiTunesSavedGeniusPlaylistTypeIdentifier = @"com.apple.iTunes.SavedGeniusPlaylist";
NSString * const MLiTunesSmartPlaylistTypeIdentifier = @"com.apple.iTunes.SmartPlaylist";
NSString * const MLiTunesTVShowsPlaylistTypeIdentifier = @"com.apple.iTunes.TVShowsPlaylist";
NSString * const MLiTunesVideoPlaylistTypeIdentifier = @"com.apple.iTunes.VideoPlaylist";
NSString * const MLiTunesiTunesUPlaylistTypeIdentifier = @"com.apple.iTunes.iTunesUPlaylist";

@implementation MLMediaGroup

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
