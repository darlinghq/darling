// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The null output of the Sound Manager (32-bit only). QUIRK test: a program that asks for it (_SndSetNullOutputWhenUnavailable, which the
// launcher of classic programs calls) gets a channel when the system has no sound device, and the channel drains at the pace of real
// time: SndChannelStatus reports it busy while the sound is "playing" and idle when it has been played, and a callback queued after
// the sound is made. Without the request, and without a device, SndNewChannel fails with -2004 (see sound_manager_channels.c).
// Run it with no sound server (for example PULSE_SERVER=/nonexistent in the environment); with a device the checks that need the
// missing device are skipped. Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static volatile int g_called;

static void callback(SndChannelPtr chan, SndCommand* cmd)
{
	(void) chan;
	(void) cmd;
	g_called = 1;
}

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

int main(void)
{
	const int rate = 22050, frames = rate / 2; // half a second of 8-bit mono silence
	SndChannelPtr chan = NULL;
	OSErr err = SndNewChannel(&chan, sampledSynth, 0, callback);

	if (err == noErr) {
		printf("SKIP: this system has a sound device, so the null output is not used\n");
		SndDisposeChannel(chan, 1);
		return 0;
	}
	CHECK(err == -2004); // no device, and no request for the null output: macOS' answer

	_SndSetNullOutputWhenUnavailable(1);
	chan = NULL;
	err = SndNewChannel(&chan, sampledSynth, 0, callback);
	CHECK(err == noErr);
	if (err != noErr || chan == NULL) {
		printf("FAIL: SndNewChannel with the null output asked for: %d\n", (int) err);
		return 1;
	}

	ExtSoundHeader* h = calloc(1, sizeof(ExtSoundHeader) + frames);
	h->numChannels = 1;
	h->sampleRate = (UnsignedFixed) rate << 16;
	h->encode = extSH;
	h->baseFrequency = 60;
	h->numFrames = frames;
	h->sampleSize = 8;
	memset(&h->sampleArea[0], 128, frames);

	SndCommand play = { bufferCmd, 0, (SInt32) (intptr_t) h };
	SndCommand after = { callBackCmd, 0, 7 };
	double start = now_ms();
	CHECK(SndDoCommand(chan, &play, 0) == noErr);
	CHECK(SndDoCommand(chan, &after, 0) == noErr);

	SCStatus st;
	CHECK(SndChannelStatus(chan, sizeof st, &st) == noErr && st.scChannelBusy);
	// the sound lasts 500 ms: the channel must not finish at once, and must finish
	usleep(150 * 1000);
	CHECK(SndChannelStatus(chan, sizeof st, &st) == noErr && st.scChannelBusy);
	int idle = 0;
	while (now_ms() - start < 4000) {
		if (SndChannelStatus(chan, sizeof st, &st) == noErr && !st.scChannelBusy) {
			idle = 1;
			break;
		}
		usleep(10 * 1000);
	}
	double took = now_ms() - start;
	CHECK(idle);
	CHECK(took > 350 && took < 2500);
	for (int i = 0; i < 100 && !g_called; i++)
		usleep(10 * 1000);
	CHECK(g_called);
	CHECK(SndDisposeChannel(chan, 0) == noErr);
	free(h);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}

#endif
