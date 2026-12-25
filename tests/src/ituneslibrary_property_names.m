// CFLAGS: -framework Foundation -framework iTunesLibrary
//
// Copyright (C) 2026 Darling developers
//
// 81 public constants: the iTunesLibrary property names and the change notification.
// Values are what a public-API program printed for each constant on macOS 26.7.3.
// Each constant is declared here, so the program links only if the symbol is exported.
// Prints OK, or one line per failure with a non-zero exit status.

#import <Foundation/Foundation.h>
#include <stdio.h>

extern NSString * const ITLibMediaEntityPropertyPersistentID;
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
extern NSString * const ITLibPlaylistPropertyAllItemsPlaylist;
extern NSString * const ITLibPlaylistPropertyDistinguisedKind;
extern NSString * const ITLibPlaylistPropertyItems;
extern NSString * const ITLibPlaylistPropertyKind;
extern NSString * const ITLibPlaylistPropertyMaster;
extern NSString * const ITLibPlaylistPropertyName;
extern NSString * const ITLibPlaylistPropertyParentPersistentID;
extern NSString * const ITLibPlaylistPropertyPrimary;
extern NSString * const ITLibPlaylistPropertyVisible;
extern NSString * const ITLibraryDidChangeNotification;

int main(void)
{
	int failures = 0;
	setvbuf(stdout, NULL, _IONBF, 0);

	@autoreleasepool {
		const struct { const char *name; NSString *value; NSString *expected; } rows[] = {
			{ "ITLibMediaEntityPropertyPersistentID", ITLibMediaEntityPropertyPersistentID, @"PersistentID" },
			{ "ITLibMediaItemPropertyAddedDate", ITLibMediaItemPropertyAddedDate, @"AddedDate" },
			{ "ITLibMediaItemPropertyAlbumArtist", ITLibMediaItemPropertyAlbumArtist, @"AlbumArtist" },
			{ "ITLibMediaItemPropertyAlbumDiscCount", ITLibMediaItemPropertyAlbumDiscCount, @"AlbumDiscCount" },
			{ "ITLibMediaItemPropertyAlbumDiscNumber", ITLibMediaItemPropertyAlbumDiscNumber, @"AlbumDiscNumber" },
			{ "ITLibMediaItemPropertyAlbumIsCompilation", ITLibMediaItemPropertyAlbumIsCompilation, @"AlbumIsCompilation" },
			{ "ITLibMediaItemPropertyAlbumIsGapless", ITLibMediaItemPropertyAlbumIsGapless, @"AlbumIsGapless" },
			{ "ITLibMediaItemPropertyAlbumRating", ITLibMediaItemPropertyAlbumRating, @"AlbumRating" },
			{ "ITLibMediaItemPropertyAlbumRatingComputed", ITLibMediaItemPropertyAlbumRatingComputed, @"AlbumRatingComputed" },
			{ "ITLibMediaItemPropertyAlbumTitle", ITLibMediaItemPropertyAlbumTitle, @"AlbumTitle" },
			{ "ITLibMediaItemPropertyAlbumTrackCount", ITLibMediaItemPropertyAlbumTrackCount, @"AlbumTrackCount" },
			{ "ITLibMediaItemPropertyArtistName", ITLibMediaItemPropertyArtistName, @"Artist" },
			{ "ITLibMediaItemPropertyArtwork", ITLibMediaItemPropertyArtwork, @"Artwork" },
			{ "ITLibMediaItemPropertyBeatsPerMinute", ITLibMediaItemPropertyBeatsPerMinute, @"BPM" },
			{ "ITLibMediaItemPropertyBitRate", ITLibMediaItemPropertyBitRate, @"BitRate" },
			{ "ITLibMediaItemPropertyCategory", ITLibMediaItemPropertyCategory, @"Category" },
			{ "ITLibMediaItemPropertyComments", ITLibMediaItemPropertyComments, @"Comments" },
			{ "ITLibMediaItemPropertyComposer", ITLibMediaItemPropertyComposer, @"Composer" },
			{ "ITLibMediaItemPropertyContentRating", ITLibMediaItemPropertyContentRating, @"ContentRating" },
			{ "ITLibMediaItemPropertyDescription", ITLibMediaItemPropertyDescription, @"Description" },
			{ "ITLibMediaItemPropertyFileSize", ITLibMediaItemPropertyFileSize, @"FileSize" },
			{ "ITLibMediaItemPropertyFileType", ITLibMediaItemPropertyFileType, @"FileType" },
			{ "ITLibMediaItemPropertyGenre", ITLibMediaItemPropertyGenre, @"Genre" },
			{ "ITLibMediaItemPropertyGrouping", ITLibMediaItemPropertyGrouping, @"Grouping" },
			{ "ITLibMediaItemPropertyHasArtwork", ITLibMediaItemPropertyHasArtwork, @"HasArtwork" },
			{ "ITLibMediaItemPropertyIsDRMProtected", ITLibMediaItemPropertyIsDRMProtected, @"IsDRMProtected" },
			{ "ITLibMediaItemPropertyIsPurchased", ITLibMediaItemPropertyIsPurchased, @"IsPurchased" },
			{ "ITLibMediaItemPropertyIsUserDisabled", ITLibMediaItemPropertyIsUserDisabled, @"IsUserDisabled" },
			{ "ITLibMediaItemPropertyIsVideo", ITLibMediaItemPropertyIsVideo, @"IsVideo" },
			{ "ITLibMediaItemPropertyKind", ITLibMediaItemPropertyKind, @"Kind" },
			{ "ITLibMediaItemPropertyLastPlayDate", ITLibMediaItemPropertyLastPlayDate, @"LastPlayDate" },
			{ "ITLibMediaItemPropertyLocation", ITLibMediaItemPropertyLocation, @"Location" },
			{ "ITLibMediaItemPropertyLocationType", ITLibMediaItemPropertyLocationType, @"LocationType" },
			{ "ITLibMediaItemPropertyLyricsContentRating", ITLibMediaItemPropertyLyricsContentRating, @"LyricsContentRating" },
			{ "ITLibMediaItemPropertyMediaKind", ITLibMediaItemPropertyMediaKind, @"Media Kind" },
			{ "ITLibMediaItemPropertyModifiedDate", ITLibMediaItemPropertyModifiedDate, @"ModifiedDate" },
			{ "ITLibMediaItemPropertyMovementCount", ITLibMediaItemPropertyMovementCount, @"MovementCount" },
			{ "ITLibMediaItemPropertyMovementName", ITLibMediaItemPropertyMovementName, @"MovementName" },
			{ "ITLibMediaItemPropertyMovementNumber", ITLibMediaItemPropertyMovementNumber, @"MovementNumber" },
			{ "ITLibMediaItemPropertyPlayCount", ITLibMediaItemPropertyPlayCount, @"PlayCount" },
			{ "ITLibMediaItemPropertyPlayStatus", ITLibMediaItemPropertyPlayStatus, @"PlayStatus" },
			{ "ITLibMediaItemPropertyRating", ITLibMediaItemPropertyRating, @"Rating" },
			{ "ITLibMediaItemPropertyRatingComputed", ITLibMediaItemPropertyRatingComputed, @"RatingComputed" },
			{ "ITLibMediaItemPropertyReleaseDate", ITLibMediaItemPropertyReleaseDate, @"ReleaseDate" },
			{ "ITLibMediaItemPropertySampleRate", ITLibMediaItemPropertySampleRate, @"SampleRate" },
			{ "ITLibMediaItemPropertySize", ITLibMediaItemPropertySize, @"Size" },
			{ "ITLibMediaItemPropertySkipDate", ITLibMediaItemPropertySkipDate, @"Skip Date" },
			{ "ITLibMediaItemPropertySortAlbumArtist", ITLibMediaItemPropertySortAlbumArtist, @"SortAlbumArtist" },
			{ "ITLibMediaItemPropertySortAlbumTitle", ITLibMediaItemPropertySortAlbumTitle, @"SortAlbumTitle" },
			{ "ITLibMediaItemPropertySortArtistName", ITLibMediaItemPropertySortArtistName, @"SortArtist" },
			{ "ITLibMediaItemPropertySortComposer", ITLibMediaItemPropertySortComposer, @"SortComposer" },
			{ "ITLibMediaItemPropertySortTitle", ITLibMediaItemPropertySortTitle, @"SortTitle" },
			{ "ITLibMediaItemPropertyStartTime", ITLibMediaItemPropertyStartTime, @"StartTime" },
			{ "ITLibMediaItemPropertyStopTime", ITLibMediaItemPropertyStopTime, @"StopTime" },
			{ "ITLibMediaItemPropertyTitle", ITLibMediaItemPropertyTitle, @"Title" },
			{ "ITLibMediaItemPropertyTotalTime", ITLibMediaItemPropertyTotalTime, @"TotalTime" },
			{ "ITLibMediaItemPropertyTrackNumber", ITLibMediaItemPropertyTrackNumber, @"TrackNumber" },
			{ "ITLibMediaItemPropertyUserSkipCount", ITLibMediaItemPropertyUserSkipCount, @"SkipCount" },
			{ "ITLibMediaItemPropertyVideoEpisode", ITLibMediaItemPropertyVideoEpisode, @"VideoEpisode" },
			{ "ITLibMediaItemPropertyVideoEpisodeOrder", ITLibMediaItemPropertyVideoEpisodeOrder, @"VideoEpisodeOrder" },
			{ "ITLibMediaItemPropertyVideoHeight", ITLibMediaItemPropertyVideoHeight, @"VideoHeight" },
			{ "ITLibMediaItemPropertyVideoIsHD", ITLibMediaItemPropertyVideoIsHD, @"VideoIsHD" },
			{ "ITLibMediaItemPropertyVideoSeason", ITLibMediaItemPropertyVideoSeason, @"VideoSeason" },
			{ "ITLibMediaItemPropertyVideoSeries", ITLibMediaItemPropertyVideoSeries, @"VideoSeries" },
			{ "ITLibMediaItemPropertyVideoSortSeries", ITLibMediaItemPropertyVideoSortSeries, @"VideoSortSeries" },
			{ "ITLibMediaItemPropertyVideoWidth", ITLibMediaItemPropertyVideoWidth, @"VideoWidth" },
			{ "ITLibMediaItemPropertyVoiceOverLanguage", ITLibMediaItemPropertyVoiceOverLanguage, @"VoiceOverLanguage" },
			{ "ITLibMediaItemPropertyVolumeAdjustment", ITLibMediaItemPropertyVolumeAdjustment, @"VolumeAdjustment" },
			{ "ITLibMediaItemPropertyVolumeNormalizationEnergy", ITLibMediaItemPropertyVolumeNormalizationEnergy, @"VolumeNormalizationEnergy" },
			{ "ITLibMediaItemPropertyWork", ITLibMediaItemPropertyWork, @"Work" },
			{ "ITLibMediaItemPropertyYear", ITLibMediaItemPropertyYear, @"Year" },
			{ "ITLibPlaylistPropertyAllItemsPlaylist", ITLibPlaylistPropertyAllItemsPlaylist, @"All Items" },
			{ "ITLibPlaylistPropertyDistinguisedKind", ITLibPlaylistPropertyDistinguisedKind, @"Distinguished Kind" },
			{ "ITLibPlaylistPropertyItems", ITLibPlaylistPropertyItems, @"Items" },
			{ "ITLibPlaylistPropertyKind", ITLibPlaylistPropertyKind, @"Kind" },
			{ "ITLibPlaylistPropertyMaster", ITLibPlaylistPropertyMaster, @"Primary" },
			{ "ITLibPlaylistPropertyName", ITLibPlaylistPropertyName, @"Name" },
			{ "ITLibPlaylistPropertyParentPersistentID", ITLibPlaylistPropertyParentPersistentID, @"Parent Persistent ID" },
			{ "ITLibPlaylistPropertyPrimary", ITLibPlaylistPropertyPrimary, @"Primary" },
			{ "ITLibPlaylistPropertyVisible", ITLibPlaylistPropertyVisible, @"Visible" },
			{ "ITLibraryDidChangeNotification", ITLibraryDidChangeNotification, @"com.apple.AMPLibraryAgent.libraryChanged" },
		};
		for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
			if (![rows[i].value isEqualToString: rows[i].expected]) {
				printf("FAIL: %s is %s\n", rows[i].name, [rows[i].value UTF8String]);
				failures++;
			}
		}
	}

	if (!failures)
		printf("OK\n");
	return failures != 0;
}
