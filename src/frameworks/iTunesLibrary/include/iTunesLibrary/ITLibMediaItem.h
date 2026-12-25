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

#import <iTunesLibrary/ITLibMediaEntity.h>

extern NSString * const ITLibMediaItemPropertyAddedDate;
extern NSString * const ITLibMediaItemPropertyAlbumArtist;
extern NSString * const ITLibMediaItemPropertyAlbumDiscCount;
extern NSString * const ITLibMediaItemPropertyAlbumDiscNumber;
extern NSString * const ITLibMediaItemPropertyAlbumIsCompilation;
extern NSString * const ITLibMediaItemPropertyAlbumIsGapless;
extern NSString * const ITLibMediaItemPropertyAlbumRating;
extern NSString * const ITLibMediaItemPropertyAlbumRatingComputed;
extern NSString * const ITLibMediaItemPropertyAlbumTitle;
extern NSString * const ITLibMediaItemPropertyAlbumTrackCount;
extern NSString * const ITLibMediaItemPropertyArtistName;
extern NSString * const ITLibMediaItemPropertyArtwork;
extern NSString * const ITLibMediaItemPropertyBeatsPerMinute;
extern NSString * const ITLibMediaItemPropertyBitRate;
extern NSString * const ITLibMediaItemPropertyCategory;
extern NSString * const ITLibMediaItemPropertyComments;
extern NSString * const ITLibMediaItemPropertyComposer;
extern NSString * const ITLibMediaItemPropertyContentRating;
extern NSString * const ITLibMediaItemPropertyDescription;
extern NSString * const ITLibMediaItemPropertyFileSize;
extern NSString * const ITLibMediaItemPropertyFileType;
extern NSString * const ITLibMediaItemPropertyGenre;
extern NSString * const ITLibMediaItemPropertyGrouping;
extern NSString * const ITLibMediaItemPropertyHasArtwork;
extern NSString * const ITLibMediaItemPropertyIsDRMProtected;
extern NSString * const ITLibMediaItemPropertyIsPurchased;
extern NSString * const ITLibMediaItemPropertyIsUserDisabled;
extern NSString * const ITLibMediaItemPropertyIsVideo;
extern NSString * const ITLibMediaItemPropertyKind;
extern NSString * const ITLibMediaItemPropertyLastPlayDate;
extern NSString * const ITLibMediaItemPropertyLocation;
extern NSString * const ITLibMediaItemPropertyLocationType;
extern NSString * const ITLibMediaItemPropertyLyricsContentRating;
extern NSString * const ITLibMediaItemPropertyMediaKind;
extern NSString * const ITLibMediaItemPropertyModifiedDate;
extern NSString * const ITLibMediaItemPropertyMovementCount;
extern NSString * const ITLibMediaItemPropertyMovementName;
extern NSString * const ITLibMediaItemPropertyMovementNumber;
extern NSString * const ITLibMediaItemPropertyPlayCount;
extern NSString * const ITLibMediaItemPropertyPlayStatus;
extern NSString * const ITLibMediaItemPropertyRating;
extern NSString * const ITLibMediaItemPropertyRatingComputed;
extern NSString * const ITLibMediaItemPropertyReleaseDate;
extern NSString * const ITLibMediaItemPropertySampleRate;
extern NSString * const ITLibMediaItemPropertySize;
extern NSString * const ITLibMediaItemPropertySkipDate;
extern NSString * const ITLibMediaItemPropertySortAlbumArtist;
extern NSString * const ITLibMediaItemPropertySortAlbumTitle;
extern NSString * const ITLibMediaItemPropertySortArtistName;
extern NSString * const ITLibMediaItemPropertySortComposer;
extern NSString * const ITLibMediaItemPropertySortTitle;
extern NSString * const ITLibMediaItemPropertyStartTime;
extern NSString * const ITLibMediaItemPropertyStopTime;
extern NSString * const ITLibMediaItemPropertyTitle;
extern NSString * const ITLibMediaItemPropertyTotalTime;
extern NSString * const ITLibMediaItemPropertyTrackNumber;
extern NSString * const ITLibMediaItemPropertyUserSkipCount;
extern NSString * const ITLibMediaItemPropertyVideoEpisode;
extern NSString * const ITLibMediaItemPropertyVideoEpisodeOrder;
extern NSString * const ITLibMediaItemPropertyVideoHeight;
extern NSString * const ITLibMediaItemPropertyVideoIsHD;
extern NSString * const ITLibMediaItemPropertyVideoSeason;
extern NSString * const ITLibMediaItemPropertyVideoSeries;
extern NSString * const ITLibMediaItemPropertyVideoSortSeries;
extern NSString * const ITLibMediaItemPropertyVideoWidth;
extern NSString * const ITLibMediaItemPropertyVoiceOverLanguage;
extern NSString * const ITLibMediaItemPropertyVolumeAdjustment;
extern NSString * const ITLibMediaItemPropertyVolumeNormalizationEnergy;
extern NSString * const ITLibMediaItemPropertyWork;
extern NSString * const ITLibMediaItemPropertyYear;

API_AVAILABLE(macos(10.13))
@interface ITLibMediaItem : ITLibMediaEntity
@end
