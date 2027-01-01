// CFLAGS: -framework Foundation -framework AVFAudio -framework AudioToolbox -framework CoreAudio
// Copyright (C) 2026 Darling Developers
//
// AVAudioPlayerNode playing files and parts of them, checked with offline manual rendering at 48 kHz stereo
// (https://developer.apple.com/documentation/avfaudio/avaudioplayernode). Files at that rate are compared exactly.
// Cases marked GUESS pin choices that the pages leave open (see AVAudioPlayerNode.m). No audio device is needed. The
// alarm makes a deadlock fail instead of hang.
// Prints PASS, or the failures with a non-zero exit status.
#import <AVFAudio/AVFAudio.h>
#import <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { FRAMES = 100000, STEP = 4096 }; // more frames than the player reads at once

static float ramp(int64_t frame)
{
	return (frame % 4001 + 1) / 8192.0f;
}

// At 24 kHz. Slow enough to survive the resampler, and it rises all the time.
static float slope(int64_t frame)
{
	return 0.1f + frame / 100000.0f;
}

// Any channel but the first has the opposite sign.
static AVAudioPCMBuffer* bufferOf(AVAudioFormat* format, int frames, float (*sample)(int64_t))
{
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:format frameCapacity:frames] autorelease];
	buffer.frameLength = frames;
	for (AVAudioChannelCount c = 0; c < format.channelCount; c++)
		for (int i = 0; i < frames; i++)
			buffer.floatChannelData[c][i * buffer.stride] = (c ? -1 : 1) * sample(i);
	return buffer;
}

static AVAudioFile* makeFile(NSString* name, double rate, int channels, int frames, float (*sample)(int64_t))
{
	NSURL* url = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"playernode-%d-%@.caf", getpid(), name]]];
	NSError* error = nil;
	AVAudioFile* file = [[AVAudioFile alloc] initForWriting:url settings:@{ AVFormatIDKey: @(kAudioFormatLinearPCM),
		AVSampleRateKey: @(rate), AVNumberOfChannelsKey: @(channels), AVLinearPCMBitDepthKey: @32,
		AVLinearPCMIsFloatKey: @YES } error:&error];
	CHECK(file && [file writeFromBuffer:bufferOf(file.processingFormat, frames, sample) error:&error]);
	[file release]; // completes the file
	file = [[[AVAudioFile alloc] initForReading:url error:&error] autorelease];
	CHECK(file.length == frames);
	return file;
}

static AVAudioEngine* startEngine(AVAudioPlayerNode* player)
{
	AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
	AVAudioFormat* format = [[[AVAudioFormat alloc] initStandardFormatWithSampleRate:48000 channels:2] autorelease];
	NSError* error = nil;
	CHECK([engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline format:format maximumFrameCount:STEP error:&error]);
	[engine attachNode:player];
	[engine connect:player to:engine.mainMixerNode format:format];
	CHECK([engine startAndReturnError:&error]);
	return engine;
}

// Renders frames in steps: all samples of the left channel, then all of the right one.
static const float* render(AVAudioEngine* engine, int frames)
{
	NSMutableData* data = [NSMutableData dataWithLength:2 * frames * sizeof(float)];
	float* out = data.mutableBytes;
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:engine.manualRenderingFormat frameCapacity:STEP] autorelease];
	for (int done = 0; done < frames; done += buffer.frameLength)
	{
		NSError* error = nil;
		const AVAudioFrameCount count = MIN(STEP, frames - done);
		if ([engine renderOffline:count toBuffer:buffer error:&error] != AVAudioEngineManualRenderingStatusSuccess || buffer.frameLength != count)
		{
			CHECK(!"render");
			break;
		}
		for (int c = 0; c < 2; c++)
			for (AVAudioFrameCount i = 0; i < count; i++)
				out[c * frames + done + i] = buffer.floatChannelData[c][i * buffer.stride];
	}
	return out;
}

// The frames [from, from + count) of a render of total frames are the ramp starting at first.
static BOOL isRamp(const float* out, int total, int from, int count, int64_t first)
{
	for (int i = from; i < from + count; i++)
		if (out[i] != ramp(first + i - from) || out[total + i] != -out[i])
		{
			printf("frame %d is %f %f, not %f\n", i, out[i], out[total + i], ramp(first + i - from));
			return NO;
		}
	return YES;
}

static BOOL silent(const float* out, int total, int from)
{
	for (int i = from; i < total; i++)
		if (out[i] != 0 || out[total + i] != 0)
			return NO;
	return YES;
}

static BOOL signalled(dispatch_semaphore_t done, int milliseconds)
{
	return dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, milliseconds * 1000000LL)) == 0;
}

static void testWholeFile(void)
{
	printf("== a whole file, twice\n");
	AVAudioFile* file = makeFile(@"whole", 48000, 2, FRAMES, ramp);
	file.framePosition = 1234;
	AVAudioPlayerNode* player = [[[AVAudioPlayerNode alloc] init] autorelease];
	AVAudioEngine* engine = startEngine(player);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	for (int i = 0; i < 2; i++)
		[player scheduleFile:file atTime:nil completionHandler:^{ dispatch_semaphore_signal(done); }];
	[player play];
	const int total = 2 * FRAMES + 1000;
	const float* out = render(engine, FRAMES / 2);
	CHECK(isRamp(out, FRAMES / 2, 0, FRAMES / 2, 0));
	CHECK(!signalled(done, 100));
	out = render(engine, total - FRAMES / 2);
	CHECK(isRamp(out, total - FRAMES / 2, 0, FRAMES / 2, FRAMES / 2));
	CHECK(isRamp(out, total - FRAMES / 2, FRAMES / 2, FRAMES, 0));
	CHECK(silent(out, total - FRAMES / 2, FRAMES / 2 + FRAMES));
	CHECK(signalled(done, 1000) && signalled(done, 1000));
	CHECK(file.framePosition == 1234); // GUESS
	unlink(file.url.fileSystemRepresentation);
	dispatch_release(done);
}

static void testSegments(void)
{
	printf("== parts of a file, and a buffer between them\n");
	AVAudioFile* file = makeFile(@"parts", 48000, 2, FRAMES, ramp);
	AVAudioPlayerNode* player = [[[AVAudioPlayerNode alloc] init] autorelease];
	AVAudioEngine* engine = startEngine(player);
	NSMutableArray* order = [NSMutableArray array];
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	AVAudioNodeCompletionHandler (^handler)(int) = ^AVAudioNodeCompletionHandler(int i) {
		return [[^{ @synchronized(order) { [order addObject:@(i)]; } dispatch_semaphore_signal(done); } copy] autorelease];
	};
	[player scheduleSegment:file startingFrame:40000 frameCount:40000 atTime:nil completionHandler:handler(0)];
	[player scheduleBuffer:bufferOf(file.processingFormat, 500, ramp) completionHandler:handler(1)];
	[player scheduleSegment:file startingFrame:7 frameCount:0 atTime:nil completionHandler:handler(2)];
	[player scheduleSegment:file startingFrame:FRAMES - 300 frameCount:1000 atTime:nil completionHandler:handler(3)]; // past the end
	[player play];
	const float* out = render(engine, 41000);
	CHECK(isRamp(out, 41000, 0, 40000, 40000));
	CHECK(isRamp(out, 41000, 40000, 500, 0));
	CHECK(isRamp(out, 41000, 40500, 300, FRAMES - 300));
	CHECK(silent(out, 41000, 40800));
	for (int i = 0; i < 4; i++)
		CHECK(signalled(done, 1000));
	CHECK([order isEqual:(@[ @0, @1, @2, @3 ])]);
	unlink(file.url.fileSystemRepresentation);
	dispatch_release(done);
}

static void testConversion(void)
{
	printf("== another sample rate and channel count\n");
	AVAudioFile* file = makeFile(@"slow", 24000, 1, FRAMES / 2, slope);
	AVAudioPlayerNode* player = [[[AVAudioPlayerNode alloc] init] autorelease];
	AVAudioEngine* engine = startEngine(player);
	const struct { int start, count; } parts[] = { { 0, FRAMES / 2 }, { 20000, 10000 } };
	for (int p = 0; p < 2; p++)
	{
		[player scheduleSegment:file startingFrame:parts[p].start frameCount:parts[p].count atTime:nil completionHandler:nil];
		[player play];
		const int total = 2 * parts[p].count + 5000;
		const float* out = render(engine, total);
		// A mono file may be played more quietly on two channels, so the first part sets the gain.
		static float gain;
		if (p == 0)
			gain = out[50000] / slope(25000);
		CHECK(gain > 0.5f && gain < 1.1f);
		for (int i = 1000; i < 2 * parts[p].count - 1000; i++)
		{
			const float want = gain * slope(parts[p].start + i / 2);
			if (fabsf(out[i] - want) > 0.002f || out[total + i] != out[i])
			{
				printf("part %d frame %d is %f %f, not %f\n", p, i, out[i], out[total + i], want);
				CHECK(!"the converted file");
				break;
			}
		}
		CHECK(silent(out, total, 2 * parts[p].count + 1000));
	}
	unlink(file.url.fileSystemRepresentation);
}

static void testStop(void)
{
	printf("== stop, and a file that is gone\n");
	AVAudioFile* file = makeFile(@"stop", 48000, 2, FRAMES, ramp);
	AVAudioPlayerNode* player = [[[AVAudioPlayerNode alloc] init] autorelease];
	AVAudioEngine* engine = startEngine(player);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	for (int i = 0; i < 20; i++) // stop while the reader is at work
	{
		[player scheduleFile:file atTime:nil completionHandler:^{ dispatch_semaphore_signal(done); }];
		[player play];
		if (i & 1)
			CHECK(isRamp(render(engine, STEP), STEP, 0, STEP, 0));
		[player stop];
		CHECK(signalled(done, 1000));
		CHECK(!player.playing && silent(render(engine, 100), 100, 0));
	}
	// A part that cannot be read keeps its place: its handler waits for the part before it.
	dispatch_semaphore_t gone = dispatch_semaphore_create(0);
	AVAudioFile* missing = makeFile(@"gone", 48000, 2, 100, ramp);
	unlink(missing.url.fileSystemRepresentation);
	[player scheduleSegment:file startingFrame:0 frameCount:1000 atTime:nil completionHandler:^{ dispatch_semaphore_signal(done); }];
	[player scheduleFile:missing atTime:nil completionHandler:^{ dispatch_semaphore_signal(gone); }];
	[player play];
	CHECK(isRamp(render(engine, 500), 500, 0, 500, 0) && !signalled(gone, 100));
	CHECK(silent(render(engine, 1000), 1000, 500));
	CHECK(signalled(done, 1000) && signalled(gone, 1000)); // GUESS
	dispatch_release(gone);

	// stop from another thread while the render is busy with files
	for (int i = 0; i < 20; i++)
	{
		[player scheduleFile:file atTime:nil completionHandler:^{ dispatch_semaphore_signal(done); }];
		[player play];
		dispatch_async(dispatch_get_global_queue(0, 0), ^{ [player stop]; });
		render(engine, 2 * STEP);
		CHECK(signalled(done, 1000));
	}

	// play lasts through a stop of the engine, and so does the waiting of an offline render
	[player play];
	[engine stop];
	NSError* error = nil;
	CHECK([engine startAndReturnError:&error] && player.playing);
	[player scheduleFile:file atTime:nil completionHandler:nil];
	CHECK(isRamp(render(engine, STEP), STEP, 0, STEP, 0));
	unlink(file.url.fileSystemRepresentation);
	dispatch_release(done);
}

int main(void)
{
	alarm(60);
	setvbuf(stdout, NULL, _IONBF, 0);
	void (*tests[])(void) = { testWholeFile, testSegments, testConversion, testStop };
	for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++)
		@autoreleasepool
		{
			tests[i]();
		}
	puts(g_failures ? "FAILED" : "PASS");
	return g_failures != 0;
}
