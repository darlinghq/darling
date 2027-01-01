// CFLAGS: -framework Foundation -framework MediaPlayer
// Copyright (C) 2026 Darling Developers
// The media library and the music player without permission and without anything to play, as on macOS 26.7.3 (the test
// passes there in a Mac Catalyst process).
#import <Foundation/Foundation.h>
#import <MediaPlayer/MediaPlayer.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

static MPMediaPropertyPredicate *titled(id value)
{
	return [MPMediaPropertyPredicate predicateWithValue:value forProperty:MPMediaItemPropertyTitle];
}

static BOOL accepts(NSString *property)
{
	@try {
		return [MPMediaPropertyPredicate predicateWithValue:@1 forProperty:property] != nil;
	} @catch (NSException *e) {
		return ![e.name isEqual:NSInvalidArgumentException];
	}
}

static BOOL groups(MPMediaQuery *query, MPMediaGrouping grouping, NSUInteger predicates, NSUInteger types)
{
	BOOL found = types == 0;
	for (MPMediaPropertyPredicate *predicate in query.filterPredicates)
		found |= [predicate.property isEqual:MPMediaItemPropertyMediaType] && [predicate.value unsignedIntegerValue] == types;
	return query.groupingType == grouping && query.filterPredicates.count == predicates && found;
}

static void queries(void)
{
	MPMediaPropertyPredicate *title = titled(@"x");
	MPMediaPropertyPredicate *contains = [MPMediaPropertyPredicate predicateWithValue:@"x" forProperty:MPMediaItemPropertyTitle comparisonType:MPMediaPredicateComparisonContains];
	CHECK([title.value isEqual:@"x"] && [title.property isEqual:@"title"] && title.comparisonType == 0 && contains.comparisonType == 1);
	CHECK([title isEqual:titled(@"x")] && title.hash == titled(@"x").hash && ![title isEqual:contains] && ![title isEqual:titled(@"y")]);
	CHECK([contains isEqual:coded(contains)] && titled(nil).value == nil);
	for (NSString *property in @[@"persistentID", @"title", @"albumArtistPID", @"assetURL", @"isCloudItem", @"rating", @"name", @"playlistPersistentID"])
		CHECK(accepts(property));
	for (NSString *property in @[@"lyrics", @"playbackDuration", @"artwork", @"nonsense"])
		CHECK(!accepts(property));
	CHECK([MPMediaItem canFilterByProperty:@"title"] && ![MPMediaItem canFilterByProperty:@"lyrics"] && [MPMediaEntity canFilterByProperty:MPMediaEntityPropertyPersistentID] && [MPMediaItem conformsToProtocol:@protocol(NSCopying)] && ![MPMediaEntity canFilterByProperty:@"title"]);

	MPMediaQuery *query = [[[MPMediaQuery alloc] initWithFilterPredicates:nil] autorelease];
	CHECK(query.filterPredicates == nil && query.groupingType == MPMediaGroupingTitle);
	[query addFilterPredicate:title];
	[query addFilterPredicate:titled(@"x")];
	CHECK(query.filterPredicates.count == 1);
	[query addFilterPredicate:contains];
	query.groupingType = MPMediaGroupingAlbum;
	MPMediaQuery *copy = [[query copy] autorelease];
	CHECK(copy != query && [copy isEqual:query] && copy.hash == query.hash && copy.groupingType == MPMediaGroupingAlbum && copy.filterPredicates.count == 2);
	CHECK([query isEqual:coded(query)]);
	[copy removeFilterPredicate:title];
	CHECK(copy.filterPredicates.count == 1 && query.filterPredicates.count == 2 && ![copy isEqual:query]);
	[copy removeFilterPredicate:contains];
	CHECK(copy.filterPredicates == nil);
	CHECK(query.items == nil && query.collections == nil && query.itemSections == nil && query.collectionSections == nil);

	CHECK(groups([MPMediaQuery albumsQuery], MPMediaGroupingAlbum, 1, 2049) && groups([MPMediaQuery artistsQuery], MPMediaGroupingArtist, 2, 2049));
	CHECK(groups([MPMediaQuery songsQuery], MPMediaGroupingTitle, 1, 2049) && groups([MPMediaQuery playlistsQuery], MPMediaGroupingPlaylist, 0, 0));
	CHECK(groups([MPMediaQuery podcastsQuery], MPMediaGroupingPodcastTitle, 1, 1026) && groups([MPMediaQuery audiobooksQuery], MPMediaGroupingAlbum, 1, 4));
	CHECK(groups([MPMediaQuery compilationsQuery], MPMediaGroupingAlbum, 2, 2049) && groups([MPMediaQuery composersQuery], MPMediaGroupingComposer, 1, 2049) && groups([MPMediaQuery genresQuery], MPMediaGroupingGenre, 1, 2049));
	CHECK([[MPMediaQuery songsQuery] isEqual:[MPMediaQuery songsQuery]] && ![[MPMediaQuery songsQuery] isEqual:[MPMediaQuery albumsQuery]]);

	NSString *ids[] = { @"persistentID", @"albumPID", @"artistPID", @"albumArtistPID", @"composerPID", @"genrePID", @"playlistPersistentID", @"podcastPID" };
	NSString *titles[] = { @"title", @"albumTitle", @"artist", @"albumArtist", @"composer", @"genre", @"title", @"podcastTitle" };
	for (int i = 0; i < 8; i++)
		CHECK([[MPMediaItem persistentIDPropertyForGroupingType:i] isEqual:ids[i]] && [[MPMediaItem titlePropertyForGroupingType:i] isEqual:titles[i]]);
}

static void library(void)
{
	MPMediaLibrary *library = [MPMediaLibrary defaultMediaLibrary];
	CHECK(library != nil && library == [MPMediaLibrary defaultMediaLibrary] && library.lastModifiedDate != nil && coded(library) == library);
	[library beginGeneratingLibraryChangeNotifications];
	[library endGeneratingLibraryChangeNotifications];

	__block NSString *errors = @"";
	[library addItemWithProductID:@"1" completionHandler:^(NSArray *entities, NSError *error) {
		CHECK(entities == nil && [error.domain isEqual:MPErrorDomain] && error.code == MPErrorPermissionDenied && [NSThread isMainThread]);
		errors = [[errors stringByAppendingString:@"add "] retain];
	}];
	[library getPlaylistWithUUID:[NSUUID UUID] creationMetadata:nil completionHandler:^(MPMediaPlaylist *playlist, NSError *error) {
		CHECK(playlist == nil && [error.domain isEqual:MPErrorDomain] && error.code == MPErrorNotFound && [NSThread isMainThread]);
		errors = [[errors stringByAppendingString:@"playlist "] retain];
	}];
	for (int i = 0; i < 200 && errors.length < 13; i++)
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
	CHECK(errors.length == 13);

	// macOS waits for the user. Darling has no library, so it says at once that access is restricted.
	__block NSInteger answer = -1;
	MPMediaLibraryAuthorizationStatus status = [MPMediaLibrary authorizationStatus];
	[MPMediaLibrary requestAuthorization:^(MPMediaLibraryAuthorizationStatus given) { answer = given; }];
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:1]];
	CHECK(status == MPMediaLibraryAuthorizationStatusRestricted ? answer == status : status == MPMediaLibraryAuthorizationStatusNotDetermined);
}

static void player(void)
{
	MPMusicPlayerStoreQueueDescriptor *queue = [[[MPMusicPlayerStoreQueueDescriptor alloc] initWithStoreIDs:@[@"1", @"2"]] autorelease];
	MPMusicPlayerStoreQueueDescriptor *twin = [[[MPMusicPlayerStoreQueueDescriptor alloc] initWithStoreIDs:@[@"1", @"2"]] autorelease];
	CHECK([queue.storeIDs isEqual:(@[@"1", @"2"])] && queue.startItemID == nil && [queue isEqual:twin]);
	[twin setStartTime:1 forItemWithStoreID:@"1"];
	CHECK(![queue isEqual:twin]);
	queue.startItemID = @"2";
	[queue setEndTime:9 forItemWithStoreID:@"2"];
	MPMusicPlayerStoreQueueDescriptor *decoded = coded(queue);
	CHECK([decoded.storeIDs isEqual:queue.storeIDs] && [decoded.startItemID isEqual:@"2"] && [decoded isEqual:queue]);

	MPMusicPlayerController *app = MPMusicPlayerController.applicationMusicPlayer, *system = MPMusicPlayerController.systemMusicPlayer;
	CHECK(app == MPMusicPlayerController.applicationMusicPlayer && system == MPMusicPlayerController.systemMusicPlayer && app != system && system == MPMusicPlayerController.iPodMusicPlayer);
	CHECK(app.playbackState == MPMusicPlaybackStateStopped && app.repeatMode == MPMusicRepeatModeNone && app.shuffleMode == MPMusicShuffleModeOff);
	CHECK(app.nowPlayingItem == nil && app.indexOfNowPlayingItem == 0 && app.currentPlaybackTime == 0 && app.currentPlaybackRate == 0 && !app.isPreparedToPlay);
	app.repeatMode = MPMusicRepeatModeAll;
	app.shuffleMode = MPMusicShuffleModeSongs;
	CHECK(app.repeatMode == MPMusicRepeatModeAll && app.shuffleMode == MPMusicShuffleModeSongs);

	__block NSInteger code = -1;
	__block BOOL main = NO;
	[app prepareToPlayWithCompletionHandler:^(NSError *error) {
		main = [NSThread isMainThread];
		code = [error.domain isEqual:@"MPMusicPlayerControllerErrorDomain"] ? error.code : 0;
	}];
	for (int i = 0; i < 100 && code == -1; i++)
		[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.1]];
	CHECK(code == 1 && main);
	CHECK(app == MPMusicPlayerController.applicationQueuePlayer && ![app respondsToSelector:@selector(openToPlayQueueDescriptor:)]);
	CHECK([system conformsToProtocol:@protocol(MPSystemMusicPlayerController)] && ![system respondsToSelector:@selector(performQueueTransaction:completionHandler:)]);
	code = -1;
	[MPMusicPlayerController.applicationQueuePlayer performQueueTransaction:^(MPMusicPlayerControllerMutableQueue *items) {
		CHECK(items.items != nil && items.items.count == 0);
		[items insertQueueDescriptor:queue afterItem:nil];
	} completionHandler:^(MPMusicPlayerControllerQueue *items, NSError *error) {
		code = items.items.count == 0 && [error.domain isEqual:@"MPMusicPlayerControllerErrorDomain"] ? error.code : 0;
	}];
	CHECK(code == 10);
	[app setQueueWithDescriptor:queue];
	[app setQueueWithQuery:[MPMediaQuery songsQuery]];
	[app play];
	[app pause];
	[app stop];
	CHECK(app.playbackState == MPMusicPlaybackStateStopped && app.nowPlayingItem == nil);
}

int main(void)
{
	@autoreleasepool {
		queries();
		library();
		player();
	}
	printf(failures ? "FAIL (%d)\n" : "PASS\n", failures);
	return failures != 0;
}
