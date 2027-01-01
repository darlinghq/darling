// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test (see SoundManager.cpp, markQueueQuieted): when a quietCmd queued with SndDoCommand has been reached and nothing
// waits behind it, the channel record's qHead reads -1. A quietCmd behind a sound is reached only when the sound has played,
// and a command queued afterwards starts the queue again. 32-bit only. It asks for the null output, so it needs no sound device.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static volatile int g_count;

// CarbonSound plays into nothing when there is no sound device (SoundManager.cpp), so that the test runs everywhere
extern void _SndSetNullOutputWhenUnavailable(int enable);

static void callback(SndChannelPtr chan, SndCommand* cmd)
{
	(void) chan;
	(void) cmd;
	g_count++;
}

// The wait of a program that reads the record; gives up after two seconds.
static int wait_quiet(SndChannelPtr chan)
{
	for (int i = 0; i < 2000; i++)
	{
		if (*(volatile short*) &chan->qHead == -1)
			return 1;
		usleep(1000);
	}
	return 0;
}

int main(void)
{
	SndChannelPtr chan = NULL;
	SndCommand cmd;

	_SndSetNullOutputWhenUnavailable(1);
	OSErr err = SndNewChannel(&chan, sampledSynth, initMono, callback);

	if (err != noErr)
	{
		printf("SKIP: no sound device (SndNewChannel returned %d)\n", (int) err);
		return 0;
	}

	// on an idle channel
	memset(&cmd, 0, sizeof(cmd));
	cmd.cmd = quietCmd;
	CHECK(SndDoCommand(chan, &cmd, false) == noErr);
	CHECK(wait_quiet(chan));

	// behind a sound of 300 ms: not before the sound has played
	static unsigned char silence[6615];
	static SoundHeader header;

	memset(silence, 128, sizeof(silence));
	header.samplePtr = (Ptr) silence;
	header.length = sizeof(silence);
	header.sampleRate = 22050U << 16;
	header.encode = stdSH;
	header.baseFrequency = 60;
	cmd.cmd = bufferCmd;
	cmd.param2 = (long) &header;
	CHECK(SndDoCommand(chan, &cmd, false) == noErr);
	CHECK(chan->qHead == chan->qTail);
	cmd.cmd = quietCmd;
	cmd.param2 = 0;
	CHECK(SndDoCommand(chan, &cmd, false) == noErr);
	usleep(50000);
	CHECK(chan->qHead != -1);
	CHECK(wait_quiet(chan));

	// the next command starts the queue again, and is carried out
	cmd.cmd = callBackCmd;
	CHECK(SndDoCommand(chan, &cmd, false) == noErr);
	CHECK(chan->qHead == 1 && chan->qTail == 1);
	for (int i = 0; i < 2000 && g_count < 1; i++)
		usleep(1000);
	CHECK(g_count == 1);

	CHECK(SndDisposeChannel(chan, true) == noErr);
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}

#endif
