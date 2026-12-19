// Copyright (C) 2026 Darling Developers
//
// AVAsset and AVAssetTrack report a key as loaded when the property exists, including a BOOL property
// whose getter is isX ("playable", "readable", "enabled"), and as failed when the key is unknown.
// isReadable is YES for media that opened and has a track.
//
// Pass the path of a media file, for instance tests/avplayer-fixtures/redblue-h264.mp4:
//   guest-cc.sh -a x86_64 -o avasset-key-status tests/avasset-key-status.m -framework Foundation -framework AVFoundation -framework CoreMedia
// Exits 0 if everything passed, 77 if the media cannot be opened at all, 1 on failure.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static void checkKey(id object, NSString *key, AVKeyValueStatus expected)
{
	const char *cls = [[object className] UTF8String];
	NSError *error = nil;
	AVKeyValueStatus status = [object statusOfValueForKey:key error:&error];
	CHECK(status == expected, "%s: status of \"%s\" is %ld, expected %ld%s%s", cls, [key UTF8String], (long)status,
	      (long)expected, error ? ", error " : "", error ? [[error description] UTF8String] : "");
	if (expected == AVKeyValueStatusLoaded)
		CHECK(error == nil, "%s: loaded \"%s\" has an error: %s", cls, [key UTF8String],
		      error ? [[error description] UTF8String] : "");
	else
		CHECK([error isKindOfClass:[NSError class]] && [[error domain] isEqual:AVFoundationErrorDomain],
		      "%s: failed \"%s\" has no AVFoundationErrorDomain error", cls, [key UTF8String]);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 2) {
		printf("usage: avasset-key-status media-file\n");
		return 1;
	}
	@autoreleasepool {
		AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]]]
		                                        options:nil];
		if (![asset isPlayable]) {
			printf("SKIP: %s cannot be opened (no host FFmpeg for this architecture?)\n", argv[1]);
			return 77;
		}

		NSArray *keys = @[@"playable", @"readable", @"tracks"];
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		[asset loadValuesAsynchronouslyForKeys:keys completionHandler:^{ dispatch_semaphore_signal(done); }];
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC)) == 0,
		      "the load handler was not called");
		for (NSString *key in keys)
			checkKey(asset, key, AVKeyValueStatusLoaded);
		checkKey(asset, @"noSuchKey", AVKeyValueStatusFailed);
		CHECK([asset isReadable], "isReadable is NO for media with %lu tracks", (unsigned long)[[asset tracks] count]);

		AVAssetTrack *track = [[asset tracks] firstObject];
		CHECK(track != nil, "the asset has no track");
		for (NSString *key in @[@"enabled", @"playable", @"trackID", @"mediaType"])
			checkKey(track, key, AVKeyValueStatusLoaded);
		checkKey(track, @"noSuchKey", AVKeyValueStatusFailed);

		AVURLAsset *missing = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@"/nonexistent/clip.mp4"] options:nil];
		CHECK(![missing isReadable], "isReadable is YES for a file that does not exist");
	}
	printf(failures ? "FAILED: %d\n" : "PASS\n", failures);
	return failures ? 1 : 0;
}
