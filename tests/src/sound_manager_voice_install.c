// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Sound Manager's soundCmd (32-bit only). Inside Macintosh: Sound ("Sound Command Numbers") documents soundCmd as the command
// that installs a sampled sound as a voice of a channel, as opposed to bufferCmd, which plays a buffer of samples. So soundCmd does
// not start any sound, and it does not read the samples: a program may issue it with a header whose sample pointer is not
// (or no longer) valid memory, because the samples are used only when a note is played with the voice. The test sends soundCmd
// with a header whose samples are unmapped memory, and expects noErr and an idle channel; bufferCmd with a valid header must still
// play. The errors for a header that cannot be a voice are those of bufferCmd.
// Run it with no sound server (for example PULSE_SERVER=/nonexistent in the environment); the channel is made with the null output
// when there is no device. Build for i386 or ppc.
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
#include <sys/mman.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void callback(SndChannelPtr chan, SndCommand* cmd)
{
	(void) chan;
	(void) cmd;
}

static int busy(SndChannelPtr chan)
{
	SCStatus st;
	return SndChannelStatus(chan, sizeof st, &st) == noErr && st.scChannelBusy;
}

// A header of 16-bit mono samples at 22.05 kHz that holds the samples at `samples` (not its own sample area)
static void makeHeader(ExtSoundHeader* h, void* samples, UInt32 frames)
{
	memset(h, 0, sizeof *h);
	h->samplePtr = samples;
	h->numChannels = 1;
	h->sampleRate = (UnsignedFixed) 22050 << 16;
	h->encode = extSH;
	h->baseFrequency = 60;
	h->numFrames = frames;
	h->sampleSize = 16;
}

int main(void)
{
	_SndSetNullOutputWhenUnavailable(1);
	SndChannelPtr chan = NULL;
	OSErr err = SndNewChannel(&chan, sampledSynth, 0, callback);
	if (err != noErr || chan == NULL) {
		printf("FAIL: SndNewChannel: %d\n", (int) err);
		return 1;
	}

	const long page = sysconf(_SC_PAGESIZE);
	const UInt32 frames = 4096;
	const size_t size = (size_t) frames * 2;
	// two pages of samples that are then unmapped, as the buffer of a sound the program has disposed of
	void* gone = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	CHECK(gone != MAP_FAILED);
	CHECK(2 * (size_t) page >= size);
	munmap(gone, 2 * page);

	ExtSoundHeader voice;
	makeHeader(&voice, gone, frames);
	SndCommand install = { soundCmd, 0, (SInt32) (intptr_t) &voice };
	// the samples are unmapped: reading them would fault
	CHECK(SndDoImmediate(chan, &install) == noErr);
	CHECK(SndDoCommand(chan, &install, 0) == noErr);
	CHECK(!busy(chan)); // nothing plays

	// a header that cannot be a voice has the errors of bufferCmd
	SndCommand none = { soundCmd, 0, 0 };
	CHECK(SndDoImmediate(chan, &none) == paramErr);
	ExtSoundHeader odd;
	makeHeader(&odd, gone, frames);
	odd.encode = 77;
	SndCommand bad = { soundCmd, 0, (SInt32) (intptr_t) &odd };
	CHECK(SndDoImmediate(chan, &bad) == badFormat);
	makeHeader(&odd, gone, frames);
	odd.sampleSize = 12;
	CHECK(SndDoImmediate(chan, &bad) == badFormat);

	// bufferCmd plays the samples
	void* samples = calloc(1, size);
	CHECK(samples != NULL);
	ExtSoundHeader sound;
	makeHeader(&sound, samples, frames);
	SndCommand play = { bufferCmd, 0, (SInt32) (intptr_t) &sound };
	CHECK(SndDoCommand(chan, &play, 0) == noErr);
	CHECK(busy(chan));

	CHECK(SndDisposeChannel(chan, 1) == noErr);
	free(samples);
	if (g_failures == 0)
		printf("PASS sound_manager_voice_install\n");
	return g_failures ? 1 : 0;
}

#endif
