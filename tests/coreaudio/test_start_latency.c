// Copyright (C) 2026 Lubos Dolezel
// tests/coreaudio/test_start_latency.c
// Plays a 1000 Hz tone through the default output unit twice and checks that the render callback runs from
// AudioOutputUnitStart on, at the pace of the device. For each round it prints the wall-clock time of the start,
// which test_start_latency.sh compares with the time the tone appears in a recording of the output.
#include <AudioToolbox/AudioToolbox.h>
#include <AudioUnit/AudioUnit.h>
#include <CoreAudio/HostTime.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#define CHECK(expr) do { OSStatus s_ = (expr); if (s_ != noErr) { printf("FAIL %s:%d: %s = %d\n", __FILE__, __LINE__, #expr, (int) s_); exit(1); } } while (0)

#define RATE 44100
// Far more than any IO buffer period: the machine may be busy.
#define LIMIT_NS 250000000ull

// Written by the render thread, read after the unit is stopped.
static UInt64 g_first, g_last, g_longestGap;
static double g_phase;

static OSStatus renderTone(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time,
	UInt32 bus, UInt32 frames, AudioBufferList* data)
{
	const UInt64 now = AudioGetCurrentHostTime();
	if (!g_first)
		g_first = now;
	else if (now - g_last > g_longestGap)
		g_longestGap = now - g_last;
	g_last = now;

	SInt16* samples = data->mBuffers[0].mData;
	for (UInt32 i = 0; i < frames; i++, g_phase += 2 * M_PI * 1000 / RATE)
		samples[i] = 16000 * sin(g_phase);
	return noErr;
}

int main(void)
{
	AudioStreamBasicDescription format = { RATE, kAudioFormatLinearPCM,
		kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 2, 1, 2, 1, 16, 0 };
	AudioComponentDescription description = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
		kAudioUnitManufacturer_Apple, 0, 0 };
	AURenderCallbackStruct callback = { renderTone, NULL };
	AudioUnit unit = NULL;
	int failed = 0;

	CHECK(AudioComponentInstanceNew(AudioComponentFindNext(NULL, &description), &unit));
	CHECK(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof(format)));
	CHECK(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &callback, sizeof(callback)));
	CHECK(AudioUnitInitialize(unit));

	for (int round = 0; round < 2; round++)
	{
		struct timeval wall;
		g_first = g_last = g_longestGap = 0;

		gettimeofday(&wall, NULL);
		const UInt64 start = AudioGetCurrentHostTime();
		CHECK(AudioOutputUnitStart(unit));
		sleep(1);
		const UInt64 end = AudioGetCurrentHostTime();
		CHECK(AudioOutputUnitStop(unit));

		const UInt64 first = g_first ? AudioConvertHostTimeToNanos(g_first - start) : ~0ull;
		// A callback that stops coming counts as a gap too.
		if (g_first && end - g_last > g_longestGap)
			g_longestGap = end - g_last;
		const UInt64 gap = AudioConvertHostTimeToNanos(g_longestGap);
		const int ok = first < LIMIT_NS && gap < LIMIT_NS;

		printf("start %ld.%06d\n", (long) wall.tv_sec, (int) wall.tv_usec);
		printf("%s: round %d: first render after %.3f s, longest gap %.3f s\n", ok ? "ok" : "FAIL", round,
			g_first ? first / 1e9 : -1.0, gap / 1e9);
		failed |= !ok;

		usleep(1500000);
	}

	AudioUnitUninitialize(unit);
	AudioComponentInstanceDispose(unit);
	return failed;
}
