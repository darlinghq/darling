// CFLAGS: -fobjc-arc -framework Foundation -framework Intents
// Copyright (C) 2026 Darling Developers
// The price and media playback classes of Intents, as on macOS 26.7.3 (the test passes there in a Mac Catalyst process).
#import <Foundation/Foundation.h>
#import <Intents/Intents.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static id coded(id object)
{
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:object requiringSecureCoding:YES error:NULL];
	return data ? [NSKeyedUnarchiver unarchivedObjectOfClass:[object class] fromData:data error:NULL] : nil;
}

static BOOL equal(id a, id b)
{
	return [a isEqual:b] && [b isEqual:a] && [a hash] == [b hash];
}

static NSDecimalNumber *price(NSString *text)
{
	return [NSDecimalNumber decimalNumberWithString:text];
}

#define AMOUNT(p, c) [[INCurrencyAmount alloc] initWithAmount:price(p) currencyCode:c]
#define ITEM(i, t, k, w, a) [[INMediaItem alloc] initWithIdentifier:i title:t type:k artwork:w artist:a]
#define PLAY(items, container) [[INPlayMediaIntent alloc] initWithMediaItems:items mediaContainer:container playShuffled:@YES \
	playbackRepeatMode:INPlaybackRepeatModeAll resumePlayback:@NO playbackQueueLocation:INPlaybackQueueLocationNext playbackSpeed:@1.5 mediaSearch:nil]

static void prices(void)
{
	INCurrencyAmount *amount = AMOUNT(@"1.50", @"EUR");
	CHECK([amount.amount isEqual:price(@"1.5")] && [amount.currencyCode isEqual:@"EUR"]);
	CHECK(equal(amount, AMOUNT(@"1.5", @"EUR")) && equal(amount, coded(amount)) && [amount copy] == amount);
	CHECK(![amount isEqual:AMOUNT(@"1.5", @"USD")] && ![amount isEqual:AMOUNT(@"2", @"EUR")] && ![amount isEqual:@"EUR"]);

	NSDecimalNumber *low = price(@"1.5"), *high = price(@"9");
	INPriceRange *range = [[INPriceRange alloc] initWithRangeBetweenPrice:high andPrice:low currencyCode:@"EUR"];
	CHECK([range.minimumPrice isEqual:low] && [range.maximumPrice isEqual:high] && [range.currencyCode isEqual:@"EUR"]);
	CHECK(equal(range, [[INPriceRange alloc] initWithRangeBetweenPrice:low andPrice:high currencyCode:@"EUR"]) && equal(range, coded(range)));
	INPriceRange *upTo = [[INPriceRange alloc] initWithMaximumPrice:high currencyCode:@"EUR"];
	INPriceRange *from = [[INPriceRange alloc] initWithMinimumPrice:low currencyCode:@"EUR"];
	INPriceRange *one = [[INPriceRange alloc] initWithPrice:low currencyCode:@"EUR"];
	CHECK(upTo.minimumPrice == nil && [upTo.maximumPrice isEqual:high] && [from.minimumPrice isEqual:low] && from.maximumPrice == nil);
	CHECK([one.minimumPrice isEqual:low] && [one.maximumPrice isEqual:low]);
	CHECK(![range isEqual:upTo] && ![range isEqual:from] && ![range isEqual:[[INPriceRange alloc] initWithRangeBetweenPrice:low andPrice:high currencyCode:@"USD"]]);
}

static void media(void)
{
	INImage *cover = [INImage imageNamed:@"cover"], *other = [INImage imageNamed:@"other"];
	INMediaItem *song = ITEM(@"id", @"title", INMediaItemTypeSong, cover, @"artist");
	CHECK([song.identifier isEqual:@"id"] && [song.title isEqual:@"title"] && song.type == 1 && song.artwork != nil && [song.artist isEqual:@"artist"]);
	CHECK(equal(song, ITEM(@"id", @"title", INMediaItemTypeSong, cover, @"artist")) && equal(song, coded(song)) && [song copy] == song);
	CHECK([((INMediaItem *)coded(song)).artwork isEqual:song.artwork]);
	CHECK(![song isEqual:ITEM(@"x", @"title", INMediaItemTypeSong, cover, @"artist")] && ![song isEqual:ITEM(@"id", @"x", INMediaItemTypeSong, cover, @"artist")]);
	CHECK(![song isEqual:ITEM(@"id", @"title", INMediaItemTypeNews, cover, @"artist")] && ![song isEqual:ITEM(@"id", @"title", INMediaItemTypeSong, cover, @"x")]);
	CHECK(equal(song, ITEM(@"id", @"title", INMediaItemTypeSong, nil, @"artist")) && equal(song, ITEM(@"id", @"title", INMediaItemTypeSong, other, @"artist")));
	CHECK([[INMediaItem alloc] initWithIdentifier:nil title:nil type:INMediaItemTypeNews artwork:nil].artist == nil && INMediaItemTypeNews == 20);

	INMediaItem *album = ITEM(@"album", @"album", INMediaItemTypeAlbum, other, nil), *plain = ITEM(@"p", @"p", INMediaItemTypeSong, nil, nil);
	INPlayMediaIntent *play = PLAY(@[song], album);
	for (INPlayMediaIntent *intent in @[play, [play copy], coded(play) ?: [NSNull null]]) {
		if (![intent isKindOfClass:[INPlayMediaIntent class]]) {
			CHECK(!"INPlayMediaIntent can be decoded");
			continue;
		}
		CHECK([intent.mediaItems isEqual:@[song]] && [intent.mediaContainer isEqual:album] && [intent.identifier isEqual:play.identifier]);
		CHECK([intent.playShuffled isEqual:@YES] && [intent.resumePlayback isEqual:@NO] && [intent.playbackSpeed isEqual:@1.5]);
		CHECK(intent.playbackRepeatMode == 2 && intent.playbackQueueLocation == 2 && intent.mediaSearch == nil);
	}
	// The first item that has artwork, else the container.
	CHECK([[play keyImage] isEqual:song.artwork] && [[PLAY((@[plain, song]), album) keyImage] isEqual:song.artwork]);
	CHECK([[PLAY(@[plain], album) keyImage] isEqual:album.artwork] && [[PLAY(nil, album) keyImage] isEqual:album.artwork]);
	CHECK([PLAY(@[plain], nil) keyImage] == nil && [PLAY(nil, nil) keyImage] == nil);

	INPlayMediaIntent *older = [[INPlayMediaIntent alloc] initWithMediaItems:@[song] mediaContainer:album playShuffled:@NO playbackRepeatMode:INPlaybackRepeatModeOne resumePlayback:@YES];
	CHECK([older.mediaItems isEqual:@[song]] && [older.mediaContainer isEqual:album] && [older.playShuffled isEqual:@NO] && [older.resumePlayback isEqual:@YES]);
	CHECK(older.playbackRepeatMode == 3 && older.playbackQueueLocation == 0 && older.playbackSpeed == nil && older.mediaSearch == nil);

	NSUserActivity *activity = [[NSUserActivity alloc] initWithActivityType:@"org.example.play"];
	INPlayMediaIntentResponse *response = [[INPlayMediaIntentResponse alloc] initWithCode:INPlayMediaIntentResponseCodeSuccess userActivity:activity];
	CHECK(response.code == 4 && response.userActivity == activity && response.nowPlayingInfo == nil);
	response.nowPlayingInfo = @{ @"title": @"x" };
	INPlayMediaIntentResponse *copy = [response copy];
	CHECK(copy.code == 4 && [copy.nowPlayingInfo isEqual:@{ @"title": @"x" }]);
	INPlayMediaIntentResponse *plainResponse = [[INPlayMediaIntentResponse alloc] initWithCode:INPlayMediaIntentResponseCodeFailureMaxStreamLimitReached userActivity:nil];
	plainResponse.nowPlayingInfo = @{ @"title": @"x" };
	INPlayMediaIntentResponse *decoded = coded(plainResponse);
	CHECK(decoded.code == 11 && [decoded.nowPlayingInfo isEqual:@{ @"title": @"x" }]);

	INUpcomingMediaManager *manager = [INUpcomingMediaManager sharedManager];
	CHECK(manager != nil && manager == [INUpcomingMediaManager sharedManager]);
	[manager setSuggestedMediaIntents:[NSOrderedSet orderedSetWithObject:play]];
	[manager setPredictionMode:INUpcomingMediaPredictionModeOnlyPredictSuggestedIntents forType:INMediaItemTypeSong];
	// macOS answers NotDetermined, Darling Restricted: there is nothing to ask for.
	INSiriAuthorizationStatus status = [INPreferences siriAuthorizationStatus];
	CHECK(status == INSiriAuthorizationStatusRestricted || status == INSiriAuthorizationStatusNotDetermined);
	if (status == INSiriAuthorizationStatusRestricted) {
		dispatch_semaphore_t answered = dispatch_semaphore_create(0);
		__block INSiriAuthorizationStatus answer = INSiriAuthorizationStatusNotDetermined;
		[INPreferences requestSiriAuthorization:^(INSiriAuthorizationStatus given) {
			answer = given;
			dispatch_semaphore_signal(answered);
		}];
		CHECK(dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0 && answer == INSiriAuthorizationStatusRestricted);
	}
	CHECK([INPreferences siriLanguageCode] == nil);
}

int main(void)
{
	@autoreleasepool {
		prices();
		media();
		extern NSString * const INIntentsServiceExtensionPointName, * const INIntentsUIServiceExtensionPointName;
		CHECK([INIntentsServiceExtensionPointName isEqual:@"com.apple.intents-service"]);
		CHECK([INIntentsUIServiceExtensionPointName isEqual:@"com.apple.intents-ui-service"]);
	}
	printf("%s\n", failures ? "FAIL" : "PASS");
	return failures != 0;
}
