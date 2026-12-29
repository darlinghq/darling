// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// rateCmd, getRateCmd, ampCmd and getAmpCmd of the Sound Manager (32-bit only): ampCmd sets the amplitude, 0 to 255 (255 until set),
// getAmpCmd reads it back as a short; getRateCmd answers the rate of the channel's sampled sound as a Fixed
// relative to 22254.5 Hz, rateCmd sets it for the sound that is playing (Inside Macintosh: Sound, "Using Sound Commands to Change the
// Pitch"). A sound played at twice the rate lasts half as long, and a rate of 0 stops it until a rate is set again. Run it with no
// sound server (PULSE_SERVER=/nonexistent) so that the null output paces the channel; with a device it is skipped.
// rateMultiplierCmd (Sound Manager 3.1) multiplies the rate of every sampled sound of the channel, the next ones included, and
// getRateMultiplierCmd reads the factor back (1.0 until set); a factor that is not positive is accepted and changes nothing. Build
// for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

enum { ampCmd = 43, getAmpCmd = 45, rateCmd = 82, getRateCmd = 85 }; // documented, but not in the public header (rateMultiplierCmd and getRateMultiplierCmd are)

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// what becomes of the sound once it plays
enum { rateKept = 0, rateDoubled = 2, rateStoppedThenReplaced = -1 };

static double playUntilIdle(SndChannelPtr chan, int rateAfterStart)
{
	const int rate = 22050, frames = rate * 2; // two seconds of 8-bit mono silence
	ExtSoundHeader* h = calloc(1, sizeof(ExtSoundHeader) + frames);
	SndCommand play, change;
	SCStatus st;
	double start;

	h->numChannels = 1;
	h->sampleRate = (UnsignedFixed) rate << 16;
	h->encode = extSH;
	h->baseFrequency = 60;
	h->numFrames = frames;
	h->sampleSize = 8;
	memset(&h->sampleArea[0], 128, frames);
	play.cmd = bufferCmd; play.param1 = 0; play.param2 = (SInt32) (intptr_t) h;
	start = now_ms();
	CHECK(SndDoCommand(chan, &play, 0) == noErr);
	if (rateAfterStart == rateStoppedThenReplaced) {
		// a rate of 0 stops the sound that is playing, not the sound that takes its place
		usleep(200 * 1000);
		change.cmd = rateCmd; change.param1 = 0; change.param2 = 0;
		CHECK(SndDoImmediate(chan, &change) == noErr);
		start = now_ms();
		CHECK(SndDoImmediate(chan, &play) == noErr);
	} else if (rateAfterStart != rateKept) {
		SInt32 current = 0;
		SndCommand get = { getRateCmd, 0, (SInt32) (intptr_t) &current };
		CHECK(SndDoImmediate(chan, &get) == noErr);
		CHECK(current > 0x00008000 && current < 0x00020000); // 22050 Hz is a bit under 22254.5 Hz
		change.cmd = rateCmd; change.param1 = 0; change.param2 = current * rateAfterStart;
		CHECK(SndDoImmediate(chan, &change) == noErr);
		get.param2 = (SInt32) (intptr_t) &current;
		CHECK(SndDoImmediate(chan, &get) == noErr);
		CHECK(current == change.param2);
	}
	while (now_ms() - start < 6000) {
		if (SndChannelStatus(chan, sizeof st, &st) == noErr && !st.scChannelBusy)
			break;
		usleep(10 * 1000);
	}
	free(h);
	return now_ms() - start;
}

int main(void)
{
	SndChannelPtr chan = NULL;
	OSErr err = SndNewChannel(&chan, sampledSynth, 0, NULL);
	double normal, fast;

	if (err == noErr) {
		printf("SKIP: this system has a sound device\n");
		SndDisposeChannel(chan, 1);
		return 0;
	}
	_SndSetNullOutputWhenUnavailable(1);
	CHECK(SndNewChannel(&chan, sampledSynth, 0, NULL) == noErr);
	if (chan == NULL)
		return 1;

	// the amplitude is 255 until set, and what ampCmd sets is read back (clamped to 0 to 255)
	{
		short amp = 0;
		SndCommand get = { getAmpCmd, 0, (SInt32) (intptr_t) &amp };
		SndCommand set = { ampCmd, 100, 0 };
		CHECK(SndDoImmediate(chan, &get) == noErr && amp == 255);
		CHECK(SndDoImmediate(chan, &set) == noErr);
		CHECK(SndDoImmediate(chan, &get) == noErr && amp == 100);
		set.param1 = 300;
		CHECK(SndDoImmediate(chan, &set) == noErr);
		CHECK(SndDoImmediate(chan, &get) == noErr && amp == 255);
	}

	// with nothing playing, rateCmd is accepted and has no effect
	SndCommand idle = { rateCmd, 0, 0x00020000 };
	CHECK(SndDoImmediate(chan, &idle) == noErr);

	normal = playUntilIdle(chan, 0);
	fast = playUntilIdle(chan, 2);
	CHECK(normal > 1700 && normal < 3500);
	CHECK(fast > 700 && fast < normal * 0.75);

	// with the last sound over, a rate of 0 has nothing to stop: the next sound plays
	{
		SndCommand stop = { rateCmd, 0, 0 };
		double later, replaced;
		usleep(300 * 1000);
		CHECK(SndDoImmediate(chan, &stop) == noErr);
		later = playUntilIdle(chan, rateKept);
		CHECK(later > 1700 && later < 3500);
		replaced = playUntilIdle(chan, rateStoppedThenReplaced);
		CHECK(replaced > 1700 && replaced < 3500);
	}

	// the rate multiplier: 1.0 until set, read back as set, applied to the next sound (which then plays in about half the time)
	{
		SInt32 factor = 0;
		SndCommand get = { getRateMultiplierCmd, 0, (SInt32) (intptr_t) &factor };
		SndCommand set = { rateMultiplierCmd, 0, 0x00020000 };
		SndCommand bad = { rateMultiplierCmd, 0, 0 };
		double doubled;
		CHECK(SndDoImmediate(chan, &get) == noErr && factor == 0x00010000);
		CHECK(SndDoImmediate(chan, &bad) == noErr);
		CHECK(SndDoImmediate(chan, &get) == noErr && factor == 0x00010000);
		bad.param2 = -0x00010000;
		CHECK(SndDoImmediate(chan, &bad) == noErr);
		CHECK(SndDoImmediate(chan, &get) == noErr && factor == 0x00010000);
		CHECK(SndDoImmediate(chan, &set) == noErr);
		CHECK(SndDoImmediate(chan, &get) == noErr && factor == 0x00020000);
		doubled = playUntilIdle(chan, 0);
		CHECK(doubled > 700 && doubled < normal * 0.75);
		set.param2 = 0x00010000;
		CHECK(SndDoImmediate(chan, &set) == noErr);
		CHECK(SndDoImmediate(chan, &get) == noErr && factor == 0x00010000);
	}
	CHECK(SndDisposeChannel(chan, 0) == noErr);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}

#endif
