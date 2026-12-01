// CFLAGS: -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo
// Copyright (C) 2026 Lubos Dolezel
//
// A seek of a paused AVPlayer shows the frame of the requested time, wherever the keyframes are. The fixtures
// tests/avplayer-fixtures/framecount-h264.{mp4,mkv} are 64x48 at 20 fps, 12 s (240 frames), with a keyframe every
// 40 frames (2 s) and B-frames that reorder the decode order; frame N is a row of 8 black or white blocks
// holding the number N in binary, so the picture says which frame it is, whatever the colour conversion.
// The frame shown for a time t is the one whose presentation time is the last at or before t, N = floor(t * 20).
// seekToTime:toleranceBefore:toleranceAfter: may land anywhere inside the tolerance (AVPlayer documents the
// tolerance as the allowed deviation); a zero tolerance must land on the frame of t exactly.
//   guest-cc.sh -o avplayer-seek-exact tests/avplayer-seek-exact.m -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo
//   ./avplayer-seek-exact tests/avplayer-fixtures/framecount-h264.mp4 tests/avplayer-fixtures/framecount-h264.mkv
// Exits 0 if everything passed, 77 if the media cannot be opened at all, 1 on failure.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#define FPS 20
#define FRAMES 240

static int failures;
static double slowest;
#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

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
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.005]];
	}
	return condition ? condition() : YES;
}

// The frame number the picture the output has for the time shows; -1 if there is none.
static int frameNumber(AVPlayerItemVideoOutput *output, CMTime time)
{
	CVPixelBufferRef buffer = [output copyPixelBufferForItemTime:time itemTimeForDisplay:NULL];
	if (!buffer)
		return -1;
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	const uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
	size_t stride = CVPixelBufferGetBytesPerRow(buffer);
	int number = 0;
	for (int bit = 0; bit < 8; bit++) {
		const uint8_t *p = base + 24 * stride + (bit * 8 + 4) * 4;
		if ((p[0] + p[1] + p[2]) / 3 > 128)
			number |= 1 << bit;
	}
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	CVPixelBufferRelease(buffer);
	return number;
}

static int expectedFrame(double seconds)
{
	int n = (int)floor(seconds * FPS + 1e-6);
	return n < 0 ? 0 : n >= FRAMES ? FRAMES - 1 : n;
}

// Seeks the paused player; returns the frame number shown afterwards (-1: none, -2: the seek did not finish).
static int seek(AVPlayer *player, AVPlayerItemVideoOutput *output, double seconds, double tolerance)
{
	__block BOOL done = NO, ok = NO;
	CMTime target = CMTimeMakeWithSeconds(seconds, 600);
	CMTime tol = tolerance == 0 ? kCMTimeZero : CMTimeMakeWithSeconds(tolerance, 600);
	double start = nowSeconds();
	[player seekToTime:target toleranceBefore:tol toleranceAfter:tol completionHandler:^(BOOL finished) { ok = finished; done = YES; }];
	spin(10.0, ^BOOL { return done; });
	double took = nowSeconds() - start;
	if (took > slowest)
		slowest = took;
	return ok ? frameNumber(output, target) : -2;
}

static void expectExact(AVPlayer *player, AVPlayerItemVideoOutput *output, NSString *name, double seconds)
{
	int shown = seek(player, output, seconds, 0), want = expectedFrame(seconds);
	CHECK(shown == want, "%s: a paused seek to %.3f s shows frame %d, want %d", [name UTF8String], seconds, shown, want);
}

static void testFile(NSString *path)
{
	NSString *name = [path lastPathComponent];
	AVPlayerItem *item = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:path]];
	AVPlayerItemVideoOutput *output = [[[AVPlayerItemVideoOutput alloc] initWithPixelBufferAttributes:
		@{ (NSString *)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }] autorelease];
	[item addOutput:output];
	AVPlayer *player = [AVPlayer playerWithPlayerItem:item];
	CHECK(spin(5.0, ^BOOL { return [player status] == AVPlayerStatusReadyToPlay; }), "%s: the player becomes ready", [name UTF8String]);
	CHECK([player rate] == 0, "%s: the player is paused", [name UTF8String]);

	// the keyframes (every 2 s) and the frames around them, and the first and the last frame
	static const double edges[] = { 0.0, 0.05, 1.95, 1.99, 2.0, 2.01, 2.04, 2.05, 2.1, 3.95, 4.0, 4.049, 4.05, 5.0, 5.5, 7.9, 8.0, 11.9, 11.95, 11.99 };
	for (size_t i = 0; i < sizeof edges / sizeof *edges; i++)
		expectExact(player, output, name, edges[i]);

	// frame stepping forward over a keyframe, then backward over it
	for (int n = 76; n <= 84; n++)
		expectExact(player, output, name, n / (double)FPS);
	for (int n = 84; n >= 76; n--)
		expectExact(player, output, name, n / (double)FPS);

	// seeks to unrelated places, forward and back, each not on a frame time
	srand(7);
	for (int i = 0; i < 40; i++)
		expectExact(player, output, name, (rand() % 11900) / 1000.0);

	// a tolerance lets the player land inside it, never outside
	for (int i = 0; i < 12; i++) {
		double t = 0.5 + (rand() % 10500) / 1000.0, tol = (i % 3 + 1) * 0.25;
		int shown = seek(player, output, t, tol);
		int lo = expectedFrame(t - tol) - 1, hi = expectedFrame(t + tol) + 1;
		CHECK(shown >= lo && shown <= hi, "%s: a paused seek to %.3f s with tolerance %.2f s shows frame %d, want %d to %d",
			[name UTF8String], t, tol, shown, lo, hi);
	}
	printf("%s: slowest seek %.2f s\n", [name UTF8String], slowest);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc < 2) {
		printf("usage: avplayer-seek-exact fixture...\n");
		return 1;
	}
	@autoreleasepool {
		NSString *first = [NSString stringWithUTF8String:argv[1]];
		if (![[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:first] options:nil] isPlayable]) {
			printf("SKIP: %s cannot be opened (no host FFmpeg for this architecture?)\n", argv[1]);
			return 77;
		}
		for (int i = 1; i < argc; i++) {
			printf("== %s\n", argv[i]);
			testFile([NSString stringWithUTF8String:argv[i]]);
		}
	}
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: AVPlayer paused seeks show the frame of the target\n");
	return 0;
}
