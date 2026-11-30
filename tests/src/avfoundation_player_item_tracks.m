// CFLAGS: -framework AVFoundation -framework CoreMedia -framework Foundation
// Copyright (C) 2026 Darling Developers
//
// AVPlayerItem.tracks and AVPlayerItemTrack, from the documented contract: the item has one
// AVPlayerItemTrack for each track of its asset, in the asset's order; assetTrack is that asset
// track; a track is enabled to begin with; setEnabled: is read back and, since -tracks returns the
// same track objects each time, it persists; an item whose asset has no tracks has an empty array.
#import <AVFoundation/AVFoundation.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSString *makeWav(NSString *dir)
{
	int rate = 8000, n = rate;
	NSMutableData *d = [NSMutableData data];
	uint32_t v; uint16_t s;
#define W32(x) v = (x); [d appendBytes:&v length:4]
#define W16(x) s = (x); [d appendBytes:&s length:2]
	[d appendBytes:"RIFF" length:4]; W32(36 + n * 2); [d appendBytes:"WAVEfmt " length:8];
	W32(16); W16(1); W16(1); W32(rate); W32(rate * 2); W16(2); W16(16);
	[d appendBytes:"data" length:4]; W32(n * 2);
	for (int i = 0; i < n; i++) { s = (uint16_t)(i * 37); [d appendBytes:&s length:2]; }
	NSString *path = [dir stringByAppendingPathComponent:@"item-tracks.wav"];
	[d writeToFile:path atomically:NO];
	return path;
}

int main(void)
{
	@autoreleasepool {
		NSString *path = makeWav(NSTemporaryDirectory());
		AVURLAsset *asset = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:path] options:nil];
		NSArray<AVAssetTrack *> *assetTracks = [asset tracks];
		CHECK([assetTracks count] == 1);

		AVPlayerItem *item = [AVPlayerItem playerItemWithAsset:asset];
		NSArray<AVPlayerItemTrack *> *tracks = item.tracks;
		CHECK(tracks != nil);
		CHECK([tracks count] == [assetTracks count]);
		AVPlayerItemTrack *track = [tracks firstObject];
		CHECK([track isKindOfClass:[AVPlayerItemTrack class]]);
		CHECK(track.assetTrack != nil);
		CHECK(track.assetTrack.trackID == [assetTracks firstObject].trackID);
		CHECK([track.assetTrack.mediaType isEqualToString:AVMediaTypeAudio]);
		CHECK(track.enabled == YES);

		// A change of the enabled state stays with the track.
		track.enabled = NO;
		CHECK(track.enabled == NO);
		CHECK([item.tracks firstObject] == track);
		CHECK([item.tracks firstObject].enabled == NO);
		track.enabled = YES;
		CHECK([item.tracks firstObject].enabled == YES);

		// The state of one item's track does not reach another item of the same asset.
		AVPlayerItem *other = [AVPlayerItem playerItemWithAsset:asset];
		track.enabled = NO;
		CHECK([other.tracks count] == 1);
		CHECK([other.tracks firstObject] != track);
		CHECK([other.tracks firstObject].enabled == YES);

		// An asset without tracks gives an empty array, not nil.
		AVPlayerItem *empty = [AVPlayerItem playerItemWithAsset:[AVMutableComposition composition]];
		CHECK(empty.tracks != nil);
		CHECK([empty.tracks count] == 0);
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
