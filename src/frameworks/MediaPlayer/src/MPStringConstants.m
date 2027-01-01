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

#import <MediaPlayer/MediaPlayer.h>

// Strings that Podcasts, Books and Journal import. They were read with dlsym on macOS 26.7.3, where the macOS and
// the Mac Catalyst MediaPlayer have the same values. Test: tests/src/mediaplayer_string_constants.m

NSString *const MPAVRouteConnectionErrorDomain = @"MPAVRouteConnectionErrorDomain";
NSString *const MPAVRouteDidChangeNotification = @"MPAVRouteDidChangeNotification";
NSString *const MPMediaItemPropertyMediaType = @"mediaType";
NSString *const MPMediaItemPropertyPersistentID = @"persistentID";
NSString *const MPMediaItemPropertyAssetURL = @"assetURL";
NSString *const MPMediaItemPropertyHasProtectedAsset = @"hasProtectedAsset";
NSString *const MPMediaItemPropertyIsCloudItem = @"isCloudItem";
NSString *const MPMediaItemPropertyIsExplicit = @"isExplicit";
NSString *const MPMediaItemPropertyLyrics = @"lyrics";
NSString *const MPMediaItemPropertyBookmarkTime = @"bookmarkTime";
NSString *const MPMediaItemPropertyBeatsPerMinute = @"beatsPerMinute";
NSString *const MPMediaItemPropertySkipCount = @"skipCount";
NSString *const MPMediaItemPropertyLastPlayedDate = @"lastPlayedDate";
NSString *const MPMediaItemPropertyDateAdded = @"dateAdded";
NSString *const MPMediaItemPropertyPodcastTitle = @"podcastTitle";
NSString *const MPMediaItemPropertyAlbumPersistentID = @"albumPID";
NSString *const MPMediaItemPropertyArtistPersistentID = @"artistPID";
NSString *const MPMediaLibraryDidChangeNotification = @"MPMediaLibraryDidChangeNotification";
NSString *const MPModelPropertyPodcastAuthorName = @"MPModelPropertyPersonName";
NSString *const MPModelPropertyPodcastEpisodeAreChaptersGenerated = @"MPModelPropertyPodcastEpisodeAreChaptersGenerated";
NSString *const MPModelPropertyPodcastEpisodeArtwork = @"MPModelPropertyPodcastEpisodeArtwork";
NSString *const MPModelPropertyPodcastEpisodeArtworkInfo = @"MPModelPropertyPodcastEpisodeArtworkInfo";
NSString *const MPModelPropertyPodcastEpisodeChapters = @"MPModelPropertyPodcastEpisodeChapters";
NSString *const MPModelPropertyPodcastEpisodeDescriptionText = @"MPModelPropertyPodcastEpisodeDescriptionText";
NSString *const MPModelPropertyPodcastEpisodeDownloadedMediaKinds = @"MPModelPropertyPodcastEpisodeDownloadedMediaKinds";
NSString *const MPModelPropertyPodcastEpisodeDuration = @"MPModelPropertyPodcastEpisodeDuration";
NSString *const MPModelPropertyPodcastEpisodeExplicit = @"MPModelPropertyPodcastEpisodeExplicit";
NSString *const MPModelPropertyPodcastEpisodeHasVideo = @"MPModelPropertyPodcastEpisodeHasVideo";
NSString *const MPModelPropertyPodcastEpisodeNumber = @"MPModelPropertyPodcastEpisodeNumber";
NSString *const MPModelPropertyPodcastEpisodePriceType = @"MPModelPropertyPodcastEpisodePriceType";
NSString *const MPModelPropertyPodcastEpisodeReleaseDateComponents = @"MPModelPropertyPodcastEpisodeReleaseDateComponents";
NSString *const MPModelPropertyPodcastEpisodeSeasonNumber = @"MPModelPropertyPodcastEpisodeSeasonNumber";
NSString *const MPModelPropertyPodcastEpisodeShareURL = @"MPModelPropertyPodcastEpisodeShareURL";
NSString *const MPModelPropertyPodcastEpisodeShouldShowChapterArtwork = @"MPModelPropertyPodcastEpisodeShouldShowChapterArtwork";
NSString *const MPModelPropertyPodcastEpisodeShowArtworkTemplateURL = @"MPModelPropertyPodcastEpisodeShowArtworkTemplateURL";
NSString *const MPModelPropertyPodcastEpisodeStreamURL = @"MPModelPropertyPodcastEpisodeStreamURL";
NSString *const MPModelPropertyPodcastEpisodeSubtitle = @"MPModelPropertyPodcastEpisodeSubtitle";
NSString *const MPModelPropertyPodcastEpisodeSubtitleShort = @"MPModelPropertyPodcastEpisodeSubtitleShort";
NSString *const MPModelPropertyPodcastEpisodeTitle = @"MPModelPropertyPodcastEpisodeTitle";
NSString *const MPModelPropertyPodcastEpisodeTranscriptAlignments = @"MPModelPropertyPodcastEpisodeTranscriptAlignments";
NSString *const MPModelPropertyPodcastEpisodeTranscriptIdentifier = @"MPModelPropertyPodcastEpisodeTranscriptIdentifier";
NSString *const MPModelPropertyPodcastEpisodeTranscriptSource = @"MPModelPropertyPodcastEpisodeTranscriptSource";
NSString *const MPModelPropertyPodcastEpisodeType = @"MPModelPropertyPodcastEpisodeType";
NSString *const MPModelPropertyPodcastFeedURL = @"MPModelPropertyPodcastFeedURL";
NSString *const MPModelPropertyPodcastShareURL = @"MPModelPropertyPodcastShareURL";
NSString *const MPModelPropertyPodcastSortType = @"MPModelPropertyPodcastSortType";
NSString *const MPModelPropertyPodcastSupportsSubscription = @"MPModelPropertyPodcastSupportsSubscription";
NSString *const MPModelPropertyPodcastTitle = @"MPModelPropertyPodcastTitle";
NSString *const MPModelRelationshipGenericPodcastEpisode = @"MPModelRelationshipGenericPodcastEpisode";
NSString *const MPModelRelationshipPodcastAuthor = @"MPModelRelationshipPodcastAuthor";
NSString *const MPModelRelationshipPodcastEpisodeAuthor = @"MPModelRelationshipPodcastEpisodeAuthor";
NSString *const MPModelRelationshipPodcastEpisodePodcast = @"MPModelRelationshipPodcastEpisodePodcast";
NSString *const MPMusicPlayerControllerPlaybackStateDidChangeNotification = @"MPMusicPlayerControllerPlaybackStateDidChangeNotification";
NSString *const _MPNowPlayingCollectionInfoKeyIdentifiers = @"_MPNowPlayingCollectionInfoKeyIdentifiers";
NSString *const _MPNowPlayingInfoPropertyiTunesStoreIdentifier = @"_MPNowPlayingInfoPropertyiTunesStoreIdentifier";
NSString *const MPNowPlayingInfoPropertyExternalContentIdentifier = @"MPNowPlayingInfoPropertyExternalContentIdentifier";
