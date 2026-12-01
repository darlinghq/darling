// CFLAGS: -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo
// Copyright (C) 2026 Darling Developers
//
// A seek of a paused AVPlayer: the frame the AVPlayerItemVideoOutput hands out afterwards changes with the
// target (frame hashes before and after differ, and the same target gives the same frame again), and the
// decoder is fed from the last keyframe at or before the target, not from an earlier one. The second part
// is what makes a seek of a long-GOP 5.9K clip take a second instead of three: the demuxer deliberately
// lands a second before the target, and every packet from there to the target went through the decoder
// and the pixel conversion although only the last frame is shown.
//
// Fixtures: tests/avplayer-fixtures/redblue-h264.{mp4,mkv,ts}, 64x48, 10 fps, 12 frames, a keyframe every
// 6 frames (0.0 s and 0.6 s): red for the first 0.6 s, blue after. Pass one or more of their paths.
// The decoder is observed through avplayer-seek-frames-counter.dylib (insert it with DYLD_INSERT_LIBRARIES):
// it counts the packets AVFoundation submits to VideoToolbox. Without it the frame checks still run and the
// packet count checks are skipped.
//   guest-cc.sh -o avplayer-seek-frames tests/avplayer-seek-frames.m -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo
//   guest-cc.sh -dynamiclib -o libavplayer-seek-frames-counter.dylib tests/avplayer-seek-frames-counter.c -framework VideoToolbox -framework CoreMedia
//   DYLD_INSERT_LIBRARIES=$PWD/libavplayer-seek-frames-counter.dylib ./avplayer-seek-frames tests/avplayer-fixtures/redblue-h264.mp4
// Exits 0 if everything passed, 77 if the media cannot be opened at all, 1 on failure.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdint.h>
#include <time.h>

static int failures;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

// Present only when the counter dylib was inserted.
static int (*decodeCount)(void);
static void (*resetDecodeCount)(void);

static double nowSeconds(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static BOOL spin(double timeout, BOOL (^condition)(void))
{
	double end = nowSeconds() + timeout;
	while (nowSeconds() < end) {
		if (condition && condition())
			return YES;
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.01]];
	}
	return condition ? condition() : YES;
}

// A hash of the whole frame the output has for the time (FNV-1a over every byte of every row); 0 if none.
static uint64_t frameHash(AVPlayerItemVideoOutput *output, CMTime time, uint32_t *center)
{
	CVPixelBufferRef buffer = [output copyPixelBufferForItemTime:time itemTimeForDisplay:NULL];
	if (!buffer)
		return 0;
	uint64_t hash = 1469598103934665603ULL;
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	const uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
	size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer), stride = CVPixelBufferGetBytesPerRow(buffer);
	for (size_t y = 0; y < height; y++)
		for (size_t x = 0; x < width * 4; x++)
			hash = (hash ^ base[y * stride + x]) * 1099511628211ULL;
	const uint8_t *p = base + (height / 2) * stride + (width / 2) * 4;
	if (center)
		*center = (p[2] << 16) | (p[1] << 8) | p[0];
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	CVPixelBufferRelease(buffer);
	return hash;
}

static BOOL isRed(uint32_t p) { return ((p >> 16) & 0xff) > 180 && ((p >> 8) & 0xff) < 80 && (p & 0xff) < 80; }
static BOOL isBlue(uint32_t p) { return ((p >> 16) & 0xff) < 80 && ((p >> 8) & 0xff) < 80 && (p & 0xff) > 180; }

// Seeks to the time with the player paused and returns the hash of the frame afterwards; *decoded gets the
// number of packets the decoder was given for the seek.
static uint64_t pausedSeek(AVPlayer *player, AVPlayerItemVideoOutput *output, double seconds, uint32_t *center, int *decoded)
{
	__block BOOL done = NO, ok = NO;
	if (resetDecodeCount)
		resetDecodeCount();
	CMTime target = CMTimeMakeWithSeconds(seconds, 600);
	[player seekToTime:target toleranceBefore:kCMTimeZero toleranceAfter:kCMTimeZero completionHandler:^(BOOL finished) { ok = finished; done = YES; }];
	spin(5.0, ^BOOL { return done; });
	CHECK(ok, "the seek to %g s finishes", seconds);
	if (decoded)
		*decoded = decodeCount ? decodeCount() : -1;
	printf("seek to %.2f s: %d packets decoded\n", seconds, decodeCount ? decodeCount() : -1);
	return frameHash(output, target, center);
}

static void testPausedSeek(NSString *path)
{
	NSString *name = [path lastPathComponent];
	AVPlayerItem *item = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:path]];
	AVPlayerItemVideoOutput *output = [[[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:
		@{ (NSString *)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }] autorelease];
	[item addOutput:output];
	AVPlayer *player = [AVPlayer playerWithPlayerItem:item];
	CHECK(spin(3.0, ^BOOL { return [player status] == AVPlayerStatusReadyToPlay; }), "%s: the player becomes ready", [name UTF8String]);
	CHECK([player rate] == 0, "%s: the player is paused", [name UTF8String]);

	uint32_t colorStart = 0, colorEnd = 0, colorAgain = 0, colorBack = 0;
	int decoded = 0;
	uint64_t atStart = pausedSeek(player, output, 0.0, &colorStart, &decoded);
	uint64_t atEnd = pausedSeek(player, output, 1.1, &colorEnd, &decoded);
	CHECK(atStart != 0 && atEnd != 0, "%s: a frame is available after each paused seek", [name UTF8String]);
	CHECK(atStart != atEnd, "%s: the frame after a paused seek from 0.0 s to 1.1 s is a new one", [name UTF8String]);
	CHECK(isRed(colorStart) && isBlue(colorEnd), "%s: red at 0.0 s (%06x), blue at 1.1 s (%06x)", [name UTF8String], colorStart, colorEnd);
	// The packets of the last GOP are 6 frames (0.6 s to 1.1 s); the one before it is not decoded.
	CHECK(decoded < 0 || decoded <= 7, "%s: the seek to 1.1 s fed the decoder %d packets (the keyframe at 0.6 s is 6 frames away)", [name UTF8String], decoded);

	uint64_t backAtStart = pausedSeek(player, output, 0.0, &colorBack, &decoded);
	CHECK(backAtStart == atStart, "%s: seeking back to 0.0 s gives the first frame again", [name UTF8String]);
	uint64_t endAgain = pausedSeek(player, output, 1.1, &colorAgain, &decoded);
	CHECK(endAgain == atEnd, "%s: seeking to 1.1 s again gives the same frame", [name UTF8String]);

	// A target just after the second keyframe: that keyframe is the frame shown and the first GOP is not decoded.
	uint32_t colorKey = 0;
	uint64_t atKey = pausedSeek(player, output, 0.65, &colorKey, &decoded);
	CHECK(isBlue(colorKey), "%s: the frame for 0.65 s is the blue keyframe at 0.6 s (%06x)", [name UTF8String], colorKey);
	CHECK(atKey != 0 && atKey != atStart, "%s: the keyframe's picture differs from the first frame", [name UTF8String]);
	// The decoder may be fed the whole second GOP (6 packets) before the frame for the target comes out of it, but
	// nothing of the first one (a seek without the keyframe skip feeds 12).
	CHECK(decoded < 0 || decoded <= 6, "%s: the seek to 0.65 s fed the decoder %d packets (the second GOP has 6)", [name UTF8String], decoded);

	// Frame stepping: each step lands on the frame of its own time and a backward step on the one before.
	uint32_t colorStep = 0;
	pausedSeek(player, output, 0.5, &colorStep, &decoded);
	CHECK(isRed(colorStep), "%s: 0.5 s is red (%06x)", [name UTF8String], colorStep);
	pausedSeek(player, output, 0.6, &colorStep, &decoded);
	CHECK(isBlue(colorStep), "%s: one frame later, 0.6 s, is blue (%06x)", [name UTF8String], colorStep);
	pausedSeek(player, output, 0.5, &colorStep, &decoded);
	CHECK(isRed(colorStep), "%s: one frame back, 0.5 s, is red again (%06x)", [name UTF8String], colorStep);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 2) {
		printf("usage: avplayer-seek-frames fixture...\n");
		return 1;
	}
	@autoreleasepool {
		decodeCount = dlsym(RTLD_DEFAULT, "avplayer_seek_frames_decode_count");
		resetDecodeCount = dlsym(RTLD_DEFAULT, "avplayer_seek_frames_reset_decode_count");
		printf("decoder packet counter: %s\n", decodeCount ? "inserted" : "not inserted, packet count checks skipped");
		NSString *first = [NSString stringWithUTF8String:argv[1]];
		if (![[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:first] options:nil] isPlayable]) {
			printf("SKIP: %s cannot be opened (no host FFmpeg for this architecture?)\n", argv[1]);
			return 77;
		}
		for (int i = 1; i < argc; i++) {
			printf("== %s\n", argv[i]);
			testPausedSeek([NSString stringWithUTF8String:argv[i]]);
		}
	}
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: AVPlayer paused seeks\n");
	return 0;
}
