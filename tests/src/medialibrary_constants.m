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
