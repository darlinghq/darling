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

// 81 public constants. No library can be opened, so no entity has a value for these
// properties, and nothing posts the notification. Values are those of macOS 26.7.3.
// Test: tests/src/ituneslibrary_property_names.m

#import <iTunesLibrary/iTunesLibrary.h>

NSString * const ITLibMediaEntityPropertyPersistentID = @"PersistentID";
NSString * const ITLibMediaItemPropertyAddedDate = @"AddedDate";
NSString * const ITLibMediaItemPropertyAlbumArtist = @"AlbumArtist";
NSString * const ITLibMediaItemPropertyAlbumDiscCount = @"AlbumDiscCount";
NSString * const ITLibMediaItemPropertyAlbumDiscNumber = @"AlbumDiscNumber";
NSString * const ITLibMediaItemPropertyAlbumIsCompilation = @"AlbumIsCompilation";
NSString * const ITLibMediaItemPropertyAlbumIsGapless = @"AlbumIsGapless";
NSString * const ITLibMediaItemPropertyAlbumRating = @"AlbumRating";
NSString * const ITLibMediaItemPropertyAlbumRatingComputed = @"AlbumRatingComputed";
NSString * const ITLibMediaItemPropertyAlbumTitle = @"AlbumTitle";
NSString * const ITLibMediaItemPropertyAlbumTrackCount = @"AlbumTrackCount";
NSString * const ITLibMediaItemPropertyArtistName = @"Artist";
NSString * const ITLibMediaItemPropertyArtwork = @"Artwork";
NSString * const ITLibMediaItemPropertyBeatsPerMinute = @"BPM";
NSString * const ITLibMediaItemPropertyBitRate = @"BitRate";
NSString * const ITLibMediaItemPropertyCategory = @"Category";
NSString * const ITLibMediaItemPropertyComments = @"Comments";
NSString * const ITLibMediaItemPropertyComposer = @"Composer";
NSString * const ITLibMediaItemPropertyContentRating = @"ContentRating";
NSString * const ITLibMediaItemPropertyDescription = @"Description";
NSString * const ITLibMediaItemPropertyFileSize = @"FileSize";
NSString * const ITLibMediaItemPropertyFileType = @"FileType";
NSString * const ITLibMediaItemPropertyGenre = @"Genre";
NSString * const ITLibMediaItemPropertyGrouping = @"Grouping";
NSString * const ITLibMediaItemPropertyHasArtwork = @"HasArtwork";
NSString * const ITLibMediaItemPropertyIsDRMProtected = @"IsDRMProtected";
NSString * const ITLibMediaItemPropertyIsPurchased = @"IsPurchased";
NSString * const ITLibMediaItemPropertyIsUserDisabled = @"IsUserDisabled";
NSString * const ITLibMediaItemPropertyIsVideo = @"IsVideo";
NSString * const ITLibMediaItemPropertyKind = @"Kind";
NSString * const ITLibMediaItemPropertyLastPlayDate = @"LastPlayDate";
NSString * const ITLibMediaItemPropertyLocation = @"Location";
NSString * const ITLibMediaItemPropertyLocationType = @"LocationType";
NSString * const ITLibMediaItemPropertyLyricsContentRating = @"LyricsContentRating";
NSString * const ITLibMediaItemPropertyMediaKind = @"Media Kind";
NSString * const ITLibMediaItemPropertyModifiedDate = @"ModifiedDate";
NSString * const ITLibMediaItemPropertyMovementCount = @"MovementCount";
NSString * const ITLibMediaItemPropertyMovementName = @"MovementName";
NSString * const ITLibMediaItemPropertyMovementNumber = @"MovementNumber";
NSString * const ITLibMediaItemPropertyPlayCount = @"PlayCount";
NSString * const ITLibMediaItemPropertyPlayStatus = @"PlayStatus";
NSString * const ITLibMediaItemPropertyRating = @"Rating";
NSString * const ITLibMediaItemPropertyRatingComputed = @"RatingComputed";
NSString * const ITLibMediaItemPropertyReleaseDate = @"ReleaseDate";
NSString * const ITLibMediaItemPropertySampleRate = @"SampleRate";
NSString * const ITLibMediaItemPropertySize = @"Size";
NSString * const ITLibMediaItemPropertySkipDate = @"Skip Date";
NSString * const ITLibMediaItemPropertySortAlbumArtist = @"SortAlbumArtist";
NSString * const ITLibMediaItemPropertySortAlbumTitle = @"SortAlbumTitle";
NSString * const ITLibMediaItemPropertySortArtistName = @"SortArtist";
NSString * const ITLibMediaItemPropertySortComposer = @"SortComposer";
NSString * const ITLibMediaItemPropertySortTitle = @"SortTitle";
NSString * const ITLibMediaItemPropertyStartTime = @"StartTime";
NSString * const ITLibMediaItemPropertyStopTime = @"StopTime";
NSString * const ITLibMediaItemPropertyTitle = @"Title";
NSString * const ITLibMediaItemPropertyTotalTime = @"TotalTime";
NSString * const ITLibMediaItemPropertyTrackNumber = @"TrackNumber";
NSString * const ITLibMediaItemPropertyUserSkipCount = @"SkipCount";
NSString * const ITLibMediaItemPropertyVideoEpisode = @"VideoEpisode";
NSString * const ITLibMediaItemPropertyVideoEpisodeOrder = @"VideoEpisodeOrder";
NSString * const ITLibMediaItemPropertyVideoHeight = @"VideoHeight";
NSString * const ITLibMediaItemPropertyVideoIsHD = @"VideoIsHD";
NSString * const ITLibMediaItemPropertyVideoSeason = @"VideoSeason";
NSString * const ITLibMediaItemPropertyVideoSeries = @"VideoSeries";
NSString * const ITLibMediaItemPropertyVideoSortSeries = @"VideoSortSeries";
NSString * const ITLibMediaItemPropertyVideoWidth = @"VideoWidth";
NSString * const ITLibMediaItemPropertyVoiceOverLanguage = @"VoiceOverLanguage";
NSString * const ITLibMediaItemPropertyVolumeAdjustment = @"VolumeAdjustment";
NSString * const ITLibMediaItemPropertyVolumeNormalizationEnergy = @"VolumeNormalizationEnergy";
NSString * const ITLibMediaItemPropertyWork = @"Work";
NSString * const ITLibMediaItemPropertyYear = @"Year";
NSString * const ITLibPlaylistPropertyAllItemsPlaylist = @"All Items";
NSString * const ITLibPlaylistPropertyDistinguisedKind = @"Distinguished Kind";
NSString * const ITLibPlaylistPropertyItems = @"Items";
NSString * const ITLibPlaylistPropertyKind = @"Kind";
NSString * const ITLibPlaylistPropertyMaster = @"Primary";
NSString * const ITLibPlaylistPropertyName = @"Name";
NSString * const ITLibPlaylistPropertyParentPersistentID = @"Parent Persistent ID";
NSString * const ITLibPlaylistPropertyPrimary = @"Primary";
NSString * const ITLibPlaylistPropertyVisible = @"Visible";
NSNotificationName const ITLibraryDidChangeNotification = @"com.apple.AMPLibraryAgent.libraryChanged";
