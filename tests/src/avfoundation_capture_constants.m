// CFLAGS: -framework Foundation -framework AVFoundation
// Copyright (C) 2026 Darling developers
//
// AVFoundation constants: the strings and the number are the ones Apple's library
// holds (macOS 26.6.2, 25G83, read with dlsym inside Darling).
// Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

// The test reads every constant, whatever its availability.
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

#define ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	NSString *const *constant;
	NSString *expected;
} rows[] = {
	{ROW(AVAssetChapterMetadataGroupsDidChangeNotification, @"AVAssetChapterMetadataGroupsDidChangeNotification")},
	{ROW(AVAssetContainsFragmentsDidChangeNotification, @"AVAssetContainsFragmentsDidChangeNotification")},
	{ROW(AVAssetDownloadTaskMediaSelectionKey, @"AVAssetDownloadTaskMediaSelectionKey")},
	{ROW(AVAssetDownloadTaskMediaSelectionPrefersMultichannelKey, @"AVAssetDownloadTaskMediaSelectionPrefersMultichannelKey")},
	{ROW(AVAssetDownloadTaskMinimumRequiredMediaBitrateKey, @"AVAssetDownloadTaskMinimumRequiredMediaBitrateKey")},
	{ROW(AVAssetDownloadTaskMinimumRequiredPresentationSizeKey, @"AVAssetDownloadTaskMinimumRequiredPresentationSizeKey")},
	{ROW(AVAssetDownloadTaskPrefersHDRKey, @"AVAssetDownloadTaskPrefersHDRKey")},
	{ROW(AVAssetDownloadTaskPrefersLosslessAudioKey, @"AVAssetDownloadTaskPrefersLosslessAudioKey")},
	{ROW(AVAssetDownloadedAssetEvictionPriorityDefault, @"default")},
	{ROW(AVAssetDownloadedAssetEvictionPriorityImportant, @"important")},
	{ROW(AVAssetDurationDidChangeNotification, @"AVAssetDurationDidChangeNotification")},
	{ROW(AVAssetMediaSelectionGroupsDidChangeNotification, @"AVAssetMediaSelectionGroupsDidChangeNotification")},
	{ROW(AVAssetResourceLoadingRequestStreamingContentKeyRequestRequiresPersistentKey, @"StreamingContentKeyRequestRequiresPersistentKey")},
	{ROW(AVAssetTrackSegmentsDidChangeNotification, @"AVAssetTrackSegmentsDidChangeNotification")},
	{ROW(AVAssetTrackTimeRangeDidChangeNotification, @"AVAssetTrackTimeRangeDidChangeNotification")},
	{ROW(AVAssetTrackTrackAssociationsDidChangeNotification, @"AVAssetTrackTrackAssociationsDidChangeNotification")},
	{ROW(AVAssetWasDefragmentedNotification, @"AVAssetWasDefragmentedNotification")},
	{ROW(AVFragmentedMovieContainsMovieFragmentsDidChangeNotification, @"AVFragmentedMovieContainsMovieFragmentsDidChangeNotification")},
	{ROW(AVFragmentedMovieDurationDidChangeNotification, @"AVFragmentedMovieDurationDidChangeNotification")},
	{ROW(AVFragmentedMovieTrackSegmentsDidChangeNotification, @"AVFragmentedMovieTrackSegmentsDidChangeNotification")},
	{ROW(AVFragmentedMovieTrackTimeRangeDidChangeNotification, @"AVFragmentedMovieTrackTimeRangeDidChangeNotification")},
	{ROW(AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification, @"AVFragmentedMovieTrackTotalSampleDataLengthDidChangeNotification")},
	{ROW(AVFragmentedMovieWasDefragmentedNotification, @"AVFragmentedMovieWasDefragmentedNotification")},
	{ROW(AVMovieReferenceRestrictionsKey, @"AVMovieReferenceRestrictionsKey")},
	{ROW(AVMovieShouldSupportAliasDataReferencesKey, @"AVMovieShouldSupportAliasDataReferencesKey")},
	{ROW(AVTrackAssociationTypeAudioFallback, @"fall")},
	{ROW(AVTrackAssociationTypeChapterList, @"chap")},
	{ROW(AVTrackAssociationTypeForcedSubtitlesOnly, @"forc")},
	{ROW(AVTrackAssociationTypeMetadataReferent, @"cdsc")},
	{ROW(AVTrackAssociationTypeRenderMetadataSource, @"rndr")},
	{ROW(AVTrackAssociationTypeSelectionFollower, @"folw")},
	{ROW(AVTrackAssociationTypeTimecode, @"tmcd")},
	{ROW(AVURLAssetAllowsCellularAccessKey, @"AVURLAssetAllowsCellularAccessKey")},
	{ROW(AVURLAssetAllowsConstrainedNetworkAccessKey, @"AVURLAssetAllowsConstrainedNetworkAccessKey")},
	{ROW(AVURLAssetAllowsExpensiveNetworkAccessKey, @"AVURLAssetAllowsExpensiveNetworkAccessKey")},
	{ROW(AVURLAssetHTTPCookiesKey, @"AVURLAssetHTTPCookiesKey")},
	{ROW(AVURLAssetHTTPUserAgentKey, @"AVURLAssetHTTPUserAgentKey")},
	{ROW(AVURLAssetOverrideMIMETypeKey, @"AVURLAssetOutOfBandMIMETypeKey")},
	{ROW(AVURLAssetPrimarySessionIdentifierKey, @"AVURLAssetPrimarySessionIdentifierKey")},
	{ROW(AVURLAssetReferenceRestrictionsKey, @"AVURLAssetReferenceRestrictionsKey")},
	{ROW(AVURLAssetShouldSupportAliasDataReferencesKey, @"AVURLAssetShouldSupportAliasDataReferencesKey")},
	{ROW(AVURLAssetURLRequestAttributionKey, @"AVURLAssetURLRequestAttributionKey")},
};

#define NUMBER_ROW(constant, expected) #constant, &constant, expected

static const struct {
	const char *name;
	const CFTimeInterval *constant;
	CFTimeInterval expected;
} numberRows[] = {
	{NUMBER_ROW(AVCoreAnimationBeginTimeAtZero, 1e-100)},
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
		for (size_t i = 0; i < sizeof(numberRows) / sizeof(numberRows[0]); i++) {
			if (*numberRows[i].constant != numberRows[i].expected) {
				printf("FAIL: %s is %g, expected %g\n", numberRows[i].name, *numberRows[i].constant, numberRows[i].expected);
				failures++;
			}
		}
	}
	if (failures == 0) {
		printf("OK\n");
	}
	return failures ? 1 : 0;
}
