// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Darling developers
//
// AVAudioPlayerNode playing PCM buffers, with and without Loops, checked with offline manual
// rendering at 48 kHz stereo. Ramp samples are compared exactly. Cases marked GUESS check what the
// implementation chose where the documentation and the SDK headers are silent. No audio device is
// needed. The alarm makes a deadlock fail instead of hang.
#import <AVFAudio/AVFAudio.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static AVAudioFormat* format(double rate, AVAudioChannelCount channels, BOOL interleaved)
{
	return [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatFloat32 sampleRate:rate
		channels:channels interleaved:interleaved] autorelease];
}

static AVAudioPCMBuffer* emptyBuffer(AVAudioFormat* fmt, AVAudioFrameCount frames)
{
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:fmt frameCapacity:frames] autorelease];
	buffer.frameLength = frames;
	return buffer;
}

// Frame f holds (first + f) / 4096 on the left and its negative on any other channel.
static AVAudioPCMBuffer* ramp(AVAudioFormat* fmt, AVAudioFrameCount frames, int first)
{
	AVAudioPCMBuffer* buffer = emptyBuffer(fmt, frames);
	for (AVAudioChannelCount c = 0; c < fmt.channelCount; c++)
		for (AVAudioFrameCount f = 0; f < frames; f++)
			buffer.floatChannelData[c][f * buffer.stride] = (c ? -1 : 1) * (first + (int) f) / 4096.0f;
	return buffer;
}

// An engine in manual rendering mode with the player connected to its main mixer, not started.
static AVAudioEngine* makeEngine(AVAudioPlayerNode* player, AVAudioFormat* connection)
{
	AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
	NSError* error = nil;
	CHECK([engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline
		format:format(48000, 2, NO) maximumFrameCount:4096 error:&error]);
	[engine attachNode:player];
	[engine connect:player to:engine.mainMixerNode format:connection];
	return engine;
}

static AVAudioEngine* startEngine(AVAudioPlayerNode* player, AVAudioFormat* connection)
{
	AVAudioEngine* engine = makeEngine(player, connection);
	NSError* error = nil;
	CHECK([engine startAndReturnError:&error]);
	return engine;
}

static AVAudioPlayerNode* newPlayer(void)
{
	return [[[AVAudioPlayerNode alloc] init] autorelease];
}

static AVAudioPCMBuffer* render(AVAudioEngine* engine, AVAudioFrameCount frames)
{
	AVAudioPCMBuffer* buffer = emptyBuffer(engine.manualRenderingFormat, frames);
	NSError* error = nil;
	CHECK([engine renderOffline:frames toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
	return buffer;
}

// The frames [from, from + count) are the ramp starting at first, repeating after period frames.
static BOOL isRamp(AVAudioPCMBuffer* buffer, AVAudioFrameCount from, AVAudioFrameCount count, int first,
	int period, float gain)
{
	for (AVAudioFrameCount f = 0; f < count; f++)
	{
		const float want = gain * ((first + (int) f) % period) / 4096.0f;
		const float left = buffer.floatChannelData[0][(from + f) * buffer.stride];
		const float right = buffer.floatChannelData[1][(from + f) * buffer.stride];
		if (left != want || right != -want)
		{
			printf("frame %u: %f %f, expected %f\n", (unsigned) (from + f), left, right, want);
			return NO;
		}
	}
	return YES;
}

static BOOL silent(AVAudioPCMBuffer* buffer, AVAudioFrameCount from)
{
	for (AVAudioFrameCount f = from; f < buffer.frameLength; f++)
		if (buffer.floatChannelData[0][f * buffer.stride] != 0 || buffer.floatChannelData[1][f * buffer.stride] != 0)
			return NO;
	return YES;
}

static AVAudioNodeCompletionHandler signaller(dispatch_semaphore_t done)
{
	return [[^{ dispatch_semaphore_signal(done); } copy] autorelease];
}

static BOOL signalled(dispatch_semaphore_t done, int64_t milliseconds)
{
	return dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, milliseconds * 1000000)) == 0;
}

static void schedule(AVAudioPlayerNode* player, AVAudioPCMBuffer* buffer, AVAudioPlayerNodeBufferOptions options,
	dispatch_semaphore_t done)
{
	[player scheduleBuffer:buffer atTime:nil options:options completionHandler:done ? signaller(done) : nil];
}

static void order(void)
{
	AVAudioFormat* stereo = format(48000, 2, NO);
	AVAudioPlayerNode* player = newPlayer();
	AVAudioEngine* engine = makeEngine(player, stereo);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);

	// GUESS: both are taken before the engine runs.
	[player scheduleBuffer:ramp(stereo, 100, 0) completionHandler:signaller(done)];
	[player play];
	schedule(player, ramp(stereo, 50, 100), 0, done);
	CHECK(player.playing);
	NSError* error = nil;
	CHECK([engine startAndReturnError:&error]);

	AVAudioPCMBuffer* out = render(engine, 200);
	CHECK(isRamp(out, 0, 150, 0, 4096, 1) && silent(out, 150));
	CHECK(signalled(done, 1000) && signalled(done, 1000));
	CHECK(player.playing); // GUESS: with nothing left to play

	// A handler comes only after the last frame.
	schedule(player, ramp(stereo, 100, 0), 0, done);
	CHECK(isRamp(render(engine, 50), 0, 50, 0, 4096, 1));
	CHECK(!signalled(done, 100));
	player.volume = 0.5f;
	out = render(engine, 100);
	CHECK(isRamp(out, 0, 50, 50, 4096, 0.5f) && silent(out, 50));
	CHECK(signalled(done, 1000));
	[engine stop];
	dispatch_release(done);
}

static void loop(void)
{
	AVAudioFormat* stereo = format(48000, 2, NO);
	AVAudioPlayerNode* player = newPlayer();
	AVAudioEngine* engine = startEngine(player, stereo);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block int stopped = 0;

	[player scheduleBuffer:ramp(stereo, 100, 0) atTime:nil options:AVAudioPlayerNodeBufferLoops
		completionHandler:^{ CHECK(!pthread_main_np()); CHECK(stopped++ == 0); dispatch_semaphore_signal(done); }];
	[player play];
	CHECK(isRamp(render(engine, 1024), 0, 1024, 0, 100, 1));
	// GUESS: a buffer behind a loop waits.
	[player scheduleBuffer:ramp(stereo, 10, 200) completionHandler:
		^{ CHECK(!pthread_main_np()); CHECK(stopped++ == 1); dispatch_semaphore_signal(done); }];
	CHECK(isRamp(render(engine, 500), 0, 500, 24, 100, 1));
	CHECK(!signalled(done, 100));

	[player pause];
	CHECK(!player.playing && silent(render(engine, 100), 0));
	[player play];
	CHECK(isRamp(render(engine, 150), 0, 150, 24, 100, 1));

	// GUESS: the engine stops and starts without the player losing its place.
	[engine stop];
	NSError* error = nil;
	CHECK([engine startAndReturnError:&error] && player.playing);
	CHECK(isRamp(render(engine, 150), 0, 150, 74, 100, 1));

	[player stop];
	CHECK(!player.playing && silent(render(engine, 100), 0));
	// GUESS: the handlers of dropped buffers come in scheduling order.
	CHECK(signalled(done, 1000) && signalled(done, 1000));

	// The loop was stopped in its middle: the next buffer starts at its own first frame.
	schedule(player, ramp(stereo, 10, 0), 0, done);
	[player play];
	AVAudioPCMBuffer* out = render(engine, 20);
	CHECK(isRamp(out, 0, 10, 0, 4096, 1) && silent(out, 10));
	CHECK(signalled(done, 1000));

	// GUESS: a buffer of zero frames is consumed, also with Loops.
	schedule(player, emptyBuffer(stereo, 0), AVAudioPlayerNodeBufferLoops, done);
	schedule(player, ramp(stereo, 100, 0), 0, done);
	CHECK(isRamp(render(engine, 100), 0, 100, 0, 4096, 1));
	CHECK(signalled(done, 1000) && signalled(done, 1000) && !signalled(done, 100));

	// A handler may stop the player and the engine.
	[player scheduleBuffer:ramp(stereo, 10, 0) completionHandler:
		^{ [player stop]; [engine stop]; dispatch_semaphore_signal(done); }];
	render(engine, 20);
	CHECK(signalled(done, 1000) && !player.playing && !engine.running);
	dispatch_release(done);
}

static void formats(void)
{
	AVAudioFormat* mono = format(48000, 1, NO);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);

	// Interleaved and deinterleaved buffers into both kinds of connection.
	for (int i = 0; i < 4; i++)
	{
		AVAudioPlayerNode* player = newPlayer();
		AVAudioEngine* engine = startEngine(player, format(48000, 2, i & 1));
		schedule(player, ramp(format(48000, 2, (i & 2) != 0), 100, 0), 0, nil);
		[player play];
		CHECK(isRamp(render(engine, 100), 0, 100, 0, 4096, 1));
		[engine stop];
	}

	AVAudioPlayerNode* player = newPlayer();
	AVAudioEngine* engine = startEngine(player, mono);
	[player play];
	schedule(player, ramp(mono, 100, 1), 0, nil);
	AVAudioPCMBuffer* out = render(engine, 100);
	for (int f = 0; f < 100; f++)
		CHECK(out.floatChannelData[0][f] == (f + 1) / 4096.0f && out.floatChannelData[1][f] == (f + 1) / 4096.0f);

	// GUESS: another channel count or sample type is not played, and the handler is called.
	schedule(player, ramp(format(48000, 2, NO), 100, 1), AVAudioPlayerNodeBufferLoops, done);
	CHECK(silent(render(engine, 100), 0) && signalled(done, 1000));
	AVAudioFormat* int16 = [[[AVAudioFormat alloc] initWithCommonFormat:AVAudioPCMFormatInt16
		sampleRate:48000 channels:1 interleaved:NO] autorelease];
	schedule(player, emptyBuffer(int16, 100), 0, done);
	CHECK(signalled(done, 1000));
	[engine stop];

	// GUESS: a connection in int16 is silent and consumes nothing.
	player = newPlayer();
	engine = startEngine(player, int16);
	schedule(player, ramp(mono, 100, 1), 0, done);
	[player play];
	CHECK(silent(render(engine, 100), 0) && !signalled(done, 100));
	[player stop];
	CHECK(signalled(done, 1000));
	[engine stop];
	dispatch_release(done);
}

// Ten periods of 1 kHz at 24 kHz, looped through the rate conversion.
static void convertedLoop(void)
{
	AVAudioFormat* mono = format(24000, 1, NO);
	AVAudioPCMBuffer* sine = emptyBuffer(mono, 240);
	for (int f = 0; f < 240; f++)
		sine.floatChannelData[0][f] = (float) sin(2 * M_PI * 1000.0 * f / 24000.0);
	AVAudioPlayerNode* player = newPlayer();
	AVAudioEngine* engine = startEngine(player, mono);
	schedule(player, sine, AVAudioPlayerNodeBufferLoops, nil);
	[player play];

	// The first frames are the filter's run-in.
	for (int pass = 0, from = 64; pass < 2; pass++, from = 0)
	{
		AVAudioPCMBuffer* out = render(engine, 2400);
		BOOL matches = YES;
		for (int f = from; f < 2400; f++)
			matches = matches && fabs(out.floatChannelData[0][f]
				- sin(2 * M_PI * 1000.0 * (pass * 2400 + f) / 48000.0)) < 0.001;
		CHECK(matches);
	}
	[engine stop];
}

static void released(void)
{
	AVAudioFormat* stereo = format(48000, 2, NO);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);

	// Releasing a player calls the handlers and releases the buffers it still held. The second
	// buffer has no handler: its deallocator signals.
	@autoreleasepool {
		static float samples[100];
		AudioBufferList list = { 1, { { 1, sizeof(samples), samples } } };
		AVAudioPCMBuffer* own = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:format(48000, 1, NO)
			bufferListNoCopy:&list deallocator:^(const AudioBufferList* unused) {
				dispatch_semaphore_signal(done);
			}] autorelease];
		AVAudioPlayerNode* player = newPlayer();
		schedule(player, ramp(stereo, 100, 0), 0, done);
		schedule(player, own, 0, nil);
	}
	CHECK(signalled(done, 1000) && signalled(done, 1000));

	// A source block detaches and releases a playing player while the engine renders.
	__block AVAudioPlayerNode* player = [[AVAudioPlayerNode alloc] init];
	__block AVAudioEngine* engine = nil;
	AVAudioSourceNode* source = [[[AVAudioSourceNode alloc] initWithRenderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			*isSilence = YES;
			[engine detachNode:player];
			[player release];
			player = nil;
			return noErr;
		}] autorelease];
	// Building the engine's list of sources autoreleases references to the player.
	@autoreleasepool {
		engine = [makeEngine(player, stereo) retain];
		[engine attachNode:source];
		[engine connect:source to:engine.mainMixerNode format:stereo];
		NSError* error = nil;
		CHECK([engine startAndReturnError:&error]);
		schedule(player, ramp(stereo, 100, 0), AVAudioPlayerNodeBufferLoops, done);
		[player play];
	}
	render(engine, 100);
	CHECK(player == nil && signalled(done, 1000));
	[engine stop];
	[engine release];
	dispatch_release(done);
}

// One thread schedules, plays and stops while another renders: every handler is called once.
static void threads(void)
{
	AVAudioFormat* stereo = format(48000, 2, NO);
	AVAudioPlayerNode* player = newPlayer();
	AVAudioEngine* engine = startEngine(player, stereo);
	AVAudioPCMBuffer* buffer = ramp(stereo, 100, 0);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	dispatch_group_t group = dispatch_group_create();

	dispatch_group_async(group, dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
		for (int i = 0; i < 500; i++)
		{
			@autoreleasepool {
				schedule(player, buffer, i % 3 ? 0 : AVAudioPlayerNodeBufferLoops, done);
				[player play];
				if (i % 7 == 0)
					[player stop];
			}
		}
	});
	for (int i = 0; i < 1000; i++)
	{
		@autoreleasepool {
			render(engine, 64);
		}
	}
	dispatch_group_wait(group, DISPATCH_TIME_FOREVER);
	[player stop];
	int called = 0;
	while (called < 500 && signalled(done, 1000))
		called++;
	CHECK(called == 500 && !signalled(done, 100));
	[engine stop];
	dispatch_release(group);
	dispatch_release(done);
}

int main(void)
{
	alarm(10);
	@autoreleasepool {
		order();
		loop();
		formats();
		convertedLoop();
		released();
		threads();
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
