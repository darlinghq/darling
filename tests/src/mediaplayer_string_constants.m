// CFLAGS: -framework Foundation -fno-objc-arc
// Copyright (C) 2026 Darling Developers
// String constants that Podcasts, Books and Journal import from MediaPlayer.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void *open_library(const char *path)
{
	void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
	if (!library) {
		printf("FAIL dlopen: %s\n", dlerror());
		failures++;
	}
	return library;
}

static void checkString(void *library, const char *name, NSString *expected)
{
	NSString **value = library ? dlsym(library, name) : NULL;
	if (!value || ![*value isEqualToString:expected]) {
		printf("FAIL %s: %s\n", name, value ? [*value UTF8String] : "missing");
		failures++;
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	void *library;
	library = open_library("/System/Library/Frameworks/MediaPlayer.framework/MediaPlayer");
	checkString(library, "MPAVRouteConnectionErrorDomain", @"MPAVRouteConnectionErrorDomain");
	checkString(library, "MPAVRouteDidChangeNotification", @"MPAVRouteDidChangeNotification");
	checkString(library, "MPMediaItemPropertyMediaType", @"mediaType");
	checkString(library, "MPMediaItemPropertyPersistentID", @"persistentID");
	checkString(library, "MPMediaLibraryDidChangeNotification", @"MPMediaLibraryDidChangeNotification");
	checkString(library, "MPModelPropertyPodcastAuthorName", @"MPModelPropertyPersonName");
	checkString(library, "MPModelPropertyPodcastEpisodeAreChaptersGenerated", @"MPModelPropertyPodcastEpisodeAreChaptersGenerated");
	checkString(library, "MPModelPropertyPodcastEpisodeArtwork", @"MPModelPropertyPodcastEpisodeArtwork");
	checkString(library, "MPModelPropertyPodcastEpisodeArtworkInfo", @"MPModelPropertyPodcastEpisodeArtworkInfo");
	checkString(library, "MPModelPropertyPodcastEpisodeChapters", @"MPModelPropertyPodcastEpisodeChapters");
	checkString(library, "MPModelPropertyPodcastEpisodeDescriptionText", @"MPModelPropertyPodcastEpisodeDescriptionText");
	checkString(library, "MPModelPropertyPodcastEpisodeDownloadedMediaKinds", @"MPModelPropertyPodcastEpisodeDownloadedMediaKinds");
	checkString(library, "MPModelPropertyPodcastEpisodeDuration", @"MPModelPropertyPodcastEpisodeDuration");
	checkString(library, "MPModelPropertyPodcastEpisodeExplicit", @"MPModelPropertyPodcastEpisodeExplicit");
	checkString(library, "MPModelPropertyPodcastEpisodeHasVideo", @"MPModelPropertyPodcastEpisodeHasVideo");
	checkString(library, "MPModelPropertyPodcastEpisodeNumber", @"MPModelPropertyPodcastEpisodeNumber");
	checkString(library, "MPModelPropertyPodcastEpisodePriceType", @"MPModelPropertyPodcastEpisodePriceType");
	checkString(library, "MPModelPropertyPodcastEpisodeReleaseDateComponents", @"MPModelPropertyPodcastEpisodeReleaseDateComponents");
	checkString(library, "MPModelPropertyPodcastEpisodeSeasonNumber", @"MPModelPropertyPodcastEpisodeSeasonNumber");
	checkString(library, "MPModelPropertyPodcastEpisodeShareURL", @"MPModelPropertyPodcastEpisodeShareURL");
	checkString(library, "MPModelPropertyPodcastEpisodeShouldShowChapterArtwork", @"MPModelPropertyPodcastEpisodeShouldShowChapterArtwork");
	checkString(library, "MPModelPropertyPodcastEpisodeShowArtworkTemplateURL", @"MPModelPropertyPodcastEpisodeShowArtworkTemplateURL");
	checkString(library, "MPModelPropertyPodcastEpisodeStreamURL", @"MPModelPropertyPodcastEpisodeStreamURL");
	checkString(library, "MPModelPropertyPodcastEpisodeSubtitle", @"MPModelPropertyPodcastEpisodeSubtitle");
	checkString(library, "MPModelPropertyPodcastEpisodeSubtitleShort", @"MPModelPropertyPodcastEpisodeSubtitleShort");
	checkString(library, "MPModelPropertyPodcastEpisodeTitle", @"MPModelPropertyPodcastEpisodeTitle");
	checkString(library, "MPModelPropertyPodcastEpisodeTranscriptAlignments", @"MPModelPropertyPodcastEpisodeTranscriptAlignments");
	checkString(library, "MPModelPropertyPodcastEpisodeTranscriptIdentifier", @"MPModelPropertyPodcastEpisodeTranscriptIdentifier");
	checkString(library, "MPModelPropertyPodcastEpisodeTranscriptSource", @"MPModelPropertyPodcastEpisodeTranscriptSource");
	checkString(library, "MPModelPropertyPodcastEpisodeType", @"MPModelPropertyPodcastEpisodeType");
	checkString(library, "MPModelPropertyPodcastFeedURL", @"MPModelPropertyPodcastFeedURL");
	checkString(library, "MPModelPropertyPodcastShareURL", @"MPModelPropertyPodcastShareURL");
	checkString(library, "MPModelPropertyPodcastSortType", @"MPModelPropertyPodcastSortType");
	checkString(library, "MPModelPropertyPodcastSupportsSubscription", @"MPModelPropertyPodcastSupportsSubscription");
	checkString(library, "MPModelPropertyPodcastTitle", @"MPModelPropertyPodcastTitle");
	checkString(library, "MPModelRelationshipGenericPodcastEpisode", @"MPModelRelationshipGenericPodcastEpisode");
	checkString(library, "MPModelRelationshipPodcastAuthor", @"MPModelRelationshipPodcastAuthor");
	checkString(library, "MPModelRelationshipPodcastEpisodeAuthor", @"MPModelRelationshipPodcastEpisodeAuthor");
	checkString(library, "MPModelRelationshipPodcastEpisodePodcast", @"MPModelRelationshipPodcastEpisodePodcast");
	checkString(library, "MPMusicPlayerControllerPlaybackStateDidChangeNotification", @"MPMusicPlayerControllerPlaybackStateDidChangeNotification");
	checkString(library, "_MPNowPlayingCollectionInfoKeyIdentifiers", @"_MPNowPlayingCollectionInfoKeyIdentifiers");
	checkString(library, "_MPNowPlayingInfoPropertyiTunesStoreIdentifier", @"_MPNowPlayingInfoPropertyiTunesStoreIdentifier");
	printf("%s\n", failures ? "FAIL" : "PASS");
	[pool release];
	return failures != 0;
}
