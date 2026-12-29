// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// freqCmd of the Sound Manager (32-bit only, Inside Macintosh: Sound, "Sound Command Numbers"): with a sampled sound installed as
// the voice of a channel by soundCmd, freqCmd plays it at a pitch given as a MIDI note value. At the sound's base frequency it plays at
// its own rate; an octave up it plays twice as fast, so it lasts half as long. Run it with no sound server (PULSE_SERVER=/nonexistent)
// so that the null output paces the channel; with a device it is skipped. Build for i386.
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

enum { freqCmd = 42 }; // documented, but not in the public header

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// installs one second of silence at 22050 Hz, base frequency middle C, as the voice and plays it at `note`; the time until the
// channel is idle again
static double playNote(SndChannelPtr chan, SInt32 note)
{
	const int rate = 22050, frames = rate;
	SoundHeader* h = calloc(1, sizeof(SoundHeader) + frames);
	SndCommand install = { soundCmd, 0, 0 }, freq = { freqCmd, 0, note };
	SCStatus st;
	double start, took = -1;

	h->length = frames;
	h->sampleRate = (UnsignedFixed) rate << 16;
	h->encode = stdSH;
	h->baseFrequency = 60;
	memset(&h->sampleArea[0], 128, frames);
	install.param2 = (SInt32) (intptr_t) h;
	CHECK(SndDoImmediate(chan, &install) == noErr);
	start = now_ms();
	CHECK(SndDoImmediate(chan, &freq) == noErr);
	CHECK(SndChannelStatus(chan, sizeof st, &st) == noErr && st.scChannelBusy);
	while (now_ms() - start < 4000) {
		if (SndChannelStatus(chan, sizeof st, &st) == noErr && !st.scChannelBusy) {
			took = now_ms() - start;
			break;
		}
		usleep(10 * 1000);
	}
	free(h);
	return took;
}

int main(void)
{
	SndChannelPtr chan = NULL;

	_SndSetNullOutputWhenUnavailable(1);
	if (SndNewChannel(&chan, sampledSynth, 0, NULL) != noErr || chan == NULL) {
		printf("FAIL: SndNewChannel\n");
		return 1;
	}
	{
		// a value that is no MIDI note is not taken
		SndCommand bad = { freqCmd, 0, 128 };
		SoundHeader h;
		memset(&h, 0, sizeof h);
		h.sampleRate = 22050U << 16;
		h.encode = stdSH;
		h.baseFrequency = 60;
		SndCommand install = { soundCmd, 0, (SInt32) (intptr_t) &h };
		CHECK(SndDoImmediate(chan, &install) == noErr);
		CHECK(SndDoImmediate(chan, &bad) != noErr);
	}
	double base = playNote(chan, 60), octave = playNote(chan, 72);
	printf("middle C: %.0f ms, an octave up: %.0f ms\n", base, octave);
	CHECK(base > 800 && base < 2000);
	CHECK(octave > 0 && octave < base * 0.75);
	SndDisposeChannel(chan, true);
	if (g_failures) {
		printf("FAILED %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
