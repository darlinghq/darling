// Copyright (C) 2026 Darling Developers
//
// AVPlayer seeks while it plays, over and over, at random intervals: the audio thread of the playback
// engine resets its AudioQueue on every seek (AudioQueueReset, whose buffers come back through the
// queue's callback thread) while the queue's render thread hands more of them back.
// Before the pthread_cond_wait fix in libpthread (see tests/src/psynch_cond_wait_shared.c), a seek could
// abort the process with "condition_variable wait failed: Invalid argument" from
// AudioQueueOutput::drainCallbacks.
//
// Each file (video+audio or audio only: tests/avplayer-fixtures/redblue-h264-aac.mp4, tones-aac.m4a, and so
// on) is played on a looping player; the program seeks it iterations times, with a pause of 0 to 50 ms
// between seeks, and every 40th pause 1 to 2 s so that the queue reaches a steady state, then checks that
// every seek completed (or was replaced by a later one), that the player still plays, and that the process
// survived.
//
// Usage: avplayer-seek-stress [-n iterations] [-s seed] file...   (default 600 seeks, seed 1)
//   guest-cc.sh -a x86_64 -o avplayer-seek-stress tests/avplayer-seek-stress.m -framework Foundation -framework AVFoundation -framework CoreMedia
// Exits 0 if everything passed, 77 if the media cannot be opened at all, 1 on failure.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <Foundation/Foundation.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int failures;
static uint64_t rng;

#define CHECK(cond, ...) do { if (!(cond)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static uint64_t nextRandom(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 7;
	rng ^= rng << 17;
	return rng;
}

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
		[[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.002]];
	}
	return condition ? condition() : YES;
}

static void stress(NSString *path, long iterations)
{
	AVPlayerItem *item = [AVPlayerItem playerItemWithURL:[NSURL fileURLWithPath:path]];
	AVPlayer *player = [AVPlayer playerWithPlayerItem:item];
	// Play to the end, then start again: the player never runs out of audio.
	id token = [[NSNotificationCenter defaultCenter] addObserverForName:AVPlayerItemDidPlayToEndTimeNotification object:item
		queue:nil usingBlock:^(NSNotification *note) {
			[player seekToTime:kCMTimeZero];
			[player play];
		}];
	spin(3.0, ^BOOL { return [player status] == AVPlayerStatusReadyToPlay; });
	CHECK([player status] == AVPlayerStatusReadyToPlay, "%s: the player is ready", [path UTF8String]);
	double duration = CMTimeGetSeconds([[item asset] duration]);
	if (!(duration > 0.5))
		duration = 1.0;
	[player play];
	spin(0.2, NULL);

	__block long completions = 0;
	long issued = 0;
	double start = nowSeconds();
	for (long i = 0; i < iterations; i++) {
		double target = duration * (nextRandom() % 1000) / 1000.0;
		issued++;
		[player seekToTime:CMTimeMakeWithSeconds(target, 600) completionHandler:^(BOOL finished) { completions++; }];
		double pause = (nextRandom() % 51) / 1000.0;
		if (i % 40 == 39)
			pause = 1.0 + (nextRandom() % 1000) / 1000.0;
		spin(pause, NULL);
	}
	CHECK(spin(5.0, ^BOOL { return completions == issued; }), "%s: every seek calls its completion handler (%ld of %ld)",
		[path UTF8String], completions, issued);
	CHECK([player rate] > 0, "%s: the player still plays after %ld seeks (rate %g)", [path UTF8String], issued, [player rate]);
	double before = CMTimeGetSeconds([player currentTime]);
	spin(0.3, NULL);
	CHECK(CMTimeGetSeconds([player currentTime]) != before || before >= duration - 0.05,
		"%s: the clock still moves", [path UTF8String]);
	printf("%s: %ld seeks in %.1f s\n", [path UTF8String], issued, nowSeconds() - start);
	[[NSNotificationCenter defaultCenter] removeObserver:token];
	[player pause];
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	long iterations = 600;
	uint64_t seed = 1;
	int first = 1;
	for (; first < argc && argv[first][0] == '-'; first += 2) {
		if (first + 1 >= argc)
			break;
		if (!strcmp(argv[first], "-n"))
			iterations = atol(argv[first + 1]);
		else if (!strcmp(argv[first], "-s"))
			seed = strtoull(argv[first + 1], NULL, 10);
	}
	if (first >= argc) {
		printf("usage: avplayer-seek-stress [-n iterations] [-s seed] file...\n");
		return 1;
	}
	rng = seed * 0x9E3779B97F4A7C15ull | 1;
	@autoreleasepool {
		NSString *probe = [NSString stringWithUTF8String:argv[first]];
		if (![[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:probe] options:nil] isPlayable]) {
			printf("SKIP: %s cannot be opened (no host FFmpeg for this architecture?)\n", argv[first]);
			return 77;
		}
		for (int i = first; i < argc; i++) {
			@autoreleasepool {
				stress([NSString stringWithUTF8String:argv[i]], iterations);
			}
		}
	}
	if (failures) {
		printf("%d failure(s)\n", failures);
		return 1;
	}
	printf("PASS: AVPlayer seek stress\n");
	return 0;
}
