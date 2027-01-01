// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// freqDurationCmd and restCmd of the Sound Manager (32-bit only, Inside Macintosh: Sound, "Sound Command Numbers"): with a sampled
// sound installed as the voice of a channel by soundCmd, freqDurationCmd plays it as a MIDI note for the duration in param1
// (half-milliseconds): a voice shorter than the duration is followed by silence, a longer one is cut off. restCmd keeps the channel
// silent for its duration. Run it with no sound server (PULSE_SERVER=/nonexistent) so that the null output paces the channel; with a
// device it is skipped. Build for i386.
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

enum { freqDurationCmd = 40, restCmd = 41 }; // documented, but not in the public header

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// the time until the channel is idle after a queued command
static double timeCommand(SndChannelPtr chan, SndCommand* cmd)
{
	SCStatus st;
	double start = now_ms(), took = -1;

	CHECK(SndDoCommand(chan, cmd, true) == noErr);
	while (now_ms() - start < 4000) {
		if (SndChannelStatus(chan, sizeof st, &st) == noErr && !st.scChannelBusy) {
			took = now_ms() - start;
			break;
		}
		usleep(10 * 1000);
	}
	return took;
}

int main(void)
{
	SndChannelPtr chan = NULL;
	const int rate = 22050, frames = rate; // a voice of one second
	SoundHeader* h = calloc(1, sizeof(SoundHeader) + frames);

	_SndSetNullOutputWhenUnavailable(1);
	if (SndNewChannel(&chan, sampledSynth, 0, NULL) != noErr || chan == NULL) {
		printf("FAIL: SndNewChannel\n");
		return 1;
	}
	h->length = frames;
	h->sampleRate = (UnsignedFixed) rate << 16;
	h->encode = stdSH;
	h->baseFrequency = 60;
	memset(&h->sampleArea[0], 128, frames);

	{
		// without a voice the note is not played
		SndCommand note = { freqDurationCmd, 1000, 60 };
		CHECK(SndDoImmediate(chan, &note) != noErr);
	}
	{
		SndCommand install = { soundCmd, 0, (SInt32) (intptr_t) h };
		CHECK(SndDoImmediate(chan, &install) == noErr);
	}
	{
		// 3000 half-milliseconds is 1.5 s: the 1 s voice and then silence
		SndCommand longer = { freqDurationCmd, 3000, 60 };
		double took = timeCommand(chan, &longer);
		printf("1.5 s note: %.0f ms\n", took);
		CHECK(took > 1300 && took < 2500);
	}
	{
		// 500 half-milliseconds is 0.25 s: the voice is cut off
		SndCommand shorter = { freqDurationCmd, 500, 60 };
		double took = timeCommand(chan, &shorter);
		printf("0.25 s note: %.0f ms\n", took);
		CHECK(took > 100 && took < 700);
	}
	{
		SndCommand rest = { restCmd, 1000, 0 };
		double took = timeCommand(chan, &rest);
		printf("0.5 s rest: %.0f ms\n", took);
		CHECK(took > 350 && took < 1200);
	}
	{
		// a value that is no MIDI note is not taken
		SndCommand bad = { freqDurationCmd, 1000, 128 };
		CHECK(SndDoImmediate(chan, &bad) != noErr);
	}
	{
		// a negative duration requests more than 32767 half-milliseconds
		SCStatus st;
		SndCommand longNote = { freqDurationCmd, -1, 60 };
		CHECK(SndDoCommand(chan, &longNote, true) == noErr);
		usleep(100 * 1000);
		CHECK(SndChannelStatus(chan, sizeof st, &st) == noErr && st.scChannelBusy);
	}
	free(h);
	SndDisposeChannel(chan, true);
	if (g_failures) {
		printf("FAILED %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
