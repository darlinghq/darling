// CFLAGS: -framework Foundation -framework AVFAudio -framework CoreAudio
// Copyright (C) 2026 Darling developers
//
// Sources whose sample rate differs from the engine's, checked with offline manual rendering at
// 48 kHz: pitch, the number of frames a source is asked for, silence, and a connection made while
// rendering. The sources count their frames themselves: the macOS SDK (AVFAudio/AVAudioSourceNode.h)
// calls the timestamp's sample time not valid ahead of a rate conversion, and wants zeros from a
// block that reports silence. No audio device is needed. The alarm makes a deadlock fail instead
// of hang.
#import <AVFAudio/AVFAudio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static AVAudioFormat* format(AVAudioCommonFormat common, double rate, AVAudioChannelCount channels, BOOL interleaved)
{
	return [[[AVAudioFormat alloc] initWithCommonFormat:common sampleRate:rate channels:channels
		interleaved:interleaved] autorelease];
}

static AVAudioEngine* startEngine(AVAudioSourceNode* source, AVAudioFormat* connection)
{
	AVAudioEngine* engine = [[[AVAudioEngine alloc] init] autorelease];
	NSError* error = nil;
	CHECK([engine enableManualRenderingMode:AVAudioEngineManualRenderingModeOffline
		format:format(AVAudioPCMFormatFloat32, 48000, 2, NO) maximumFrameCount:4800 error:&error]);
	[engine attachNode:source];
	[engine connect:source to:engine.mainMixerNode format:connection];
	CHECK([engine startAndReturnError:&error]);
	return engine;
}

static AVAudioPCMBuffer* render(AVAudioEngine* engine, AVAudioFrameCount frames)
{
	AVAudioPCMBuffer* buffer = [[[AVAudioPCMBuffer alloc] initWithPCMFormat:engine.manualRenderingFormat
		frameCapacity:frames] autorelease];
	NSError* error = nil;
	CHECK([engine renderOffline:frames toBuffer:buffer error:&error] == AVAudioEngineManualRenderingStatusSuccess);
	CHECK(buffer.frameLength == frames);
	return buffer;
}

// Both channels, from the given frame on, are within 0.001 of level, or with hertz of that sine;
// offset is the position of the buffer in the rendered stream.
static BOOL matches(AVAudioPCMBuffer* buffer, AVAudioFrameCount from, int64_t offset, double level, double hertz)
{
	for (AVAudioFrameCount f = from; f < buffer.frameLength; f++)
	{
		const double want = hertz ? sin(2 * M_PI * hertz * (double) (offset + f) / 48000.0) : level;
		for (int c = 0; c < 2; c++)
		{
			const float got = buffer.floatChannelData[c][f * buffer.stride];
			if (!(fabs(got - want) < 0.001))
			{
				printf("frame %u channel %d: %f, expected %f\n", (unsigned) f, c, got, want);
				return NO;
			}
		}
	}
	return YES;
}

// A 1 kHz sine at 24 kHz mono stays at 1 kHz, and runs on when a second source is connected.
static void sine(BOOL formatAtInit)
{
	AVAudioFormat* mono = format(AVAudioPCMFormatFloat32, 24000, 1, NO);
	__block int64_t position = 0;
	AVAudioSourceNodeRenderBlock block = ^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp,
		AVAudioFrameCount frames, AudioBufferList* output) {
		if (output->mNumberBuffers != 1)
			return -1;
		float* out = output->mBuffers[0].mData;
		for (AVAudioFrameCount f = 0; f < frames; f++)
			out[f] = (float) sin(2 * M_PI * 1000.0 * (double) (position + f) / 24000.0);
		position += frames;
		return noErr;
	};
	AVAudioSourceNode* source = formatAtInit
		? [[[AVAudioSourceNode alloc] initWithFormat:mono renderBlock:block] autorelease]
		: [[[AVAudioSourceNode alloc] initWithRenderBlock:block] autorelease];
	AVAudioEngine* engine = startEngine(source, mono);

	// The first frames are the filter's run-in.
	CHECK(matches(render(engine, 2400), 64, 0, 0, 1000));

	AVAudioSourceNode* silent = [[[AVAudioSourceNode alloc] initWithFormat:mono renderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			*isSilence = YES;
			memset(output->mBuffers[0].mData, 0, output->mBuffers[0].mDataByteSize);
			return noErr;
		}] autorelease];
	[engine attachNode:silent];
	[engine connect:silent to:engine.mainMixerNode format:mono];
	CHECK(matches(render(engine, 2400), 0, 2400, 0, 1000));
	[engine stop];
}

static void interleavedInt16(void)
{
	AVAudioFormat* stereo = format(AVAudioPCMFormatInt16, 44100, 2, YES);
	__block int64_t asked = 0;
	AVAudioSourceNode* source = [[[AVAudioSourceNode alloc] initWithFormat:stereo renderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			int16_t* out = output->mBuffers[0].mData;
			for (AVAudioFrameCount f = 0; f < frames * 2; f++)
				out[f] = 16384;
			asked += frames;
			return noErr;
		}] autorelease];
	AVAudioEngine* engine = startEngine(source, nil);

	CHECK(matches(render(engine, 4800), 64, 0, 0.5, 0));
	// 4800 frames at 48 kHz last as long as 4410 at 44.1 kHz; the filter reads a little ahead.
	CHECK(llabs(asked - 4410) <= 64);
	[engine stop];
}

// Silence from a source is not the end of its stream: the sound after it comes at its place.
static void silenceThenSound(void)
{
	__block int64_t position = 0;
	__block int64_t start = -1;
	AVAudioSourceNode* source = [[[AVAudioSourceNode alloc]
		initWithFormat:format(AVAudioPCMFormatFloat32, 24000, 1, NO) renderBlock:
		^OSStatus(BOOL* isSilence, const AudioTimeStamp* timestamp, AVAudioFrameCount frames, AudioBufferList* output) {
			*isSilence = position < 2400;
			if (!*isSilence && start < 0)
				start = position;
			position += frames;
			float* out = output->mBuffers[0].mData;
			for (AVAudioFrameCount f = 0; f < frames; f++)
				out[f] = *isSilence ? 0.0f : 0.5f;
			return noErr;
		}] autorelease];
	AVAudioEngine* engine = startEngine(source, nil);

	CHECK(matches(render(engine, 2400), 0, 0, 0, 0));
	AVAudioPCMBuffer* after = render(engine, 4800);
	const int64_t edge = 2 * start - 2400; // 24 kHz to 48 kHz, after the 2400 frames of the first render
	CHECK(edge >= 40 && edge < 4700 && fabs(after.floatChannelData[0][edge - 40]) < 0.001
		&& matches(after, (AVAudioFrameCount) edge + 40, 2400, 0.5, 0));
	[engine stop];
}

int main(void)
{
	alarm(10);
	@autoreleasepool {
		sine(YES);
		sine(NO);
		interleavedInt16();
		silenceThenSound();
	}

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}
