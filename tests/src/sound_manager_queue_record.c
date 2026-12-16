// Copyright (C) 2026 Lubos Dolezel
//
// The command queue of a Sound Manager channel is the queue array of the channel record (Inside Macintosh: Sound, the Sound
// Manager chapter: the record has qLength, qHead, qTail and queue, "the sound commands pending for the sound channel", processed
// first in, first out; the indexes are "used internally"). QUIRK test for the index convention Darling reads (see SoundManager.cpp):
// a new channel has an empty queue (qHead == qTail), SndDoCommand stores each command at qTail and moves qTail on, commands wait
// in first-in, first-out order, a full queue answers queueFull (-203) to a call that does not wait, and SndDoImmediate does not
// touch the queue. 32-bit only. A system without a sound device skips the test.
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

static int g_order[8];
static volatile int g_count;

static void callback(SndChannelPtr chan, SndCommand* cmd)
{
	(void) chan;
	if (g_count < 8)
		g_order[g_count] = cmd->param2;
	g_count++;
}

int main(void)
{
	SndChannelPtr chan = NULL;
	SndCommand cmd;
	OSErr err = SndNewChannel(&chan, sampledSynth, initMono, callback);

	if (err != noErr)
	{
		printf("SKIP: no sound device (SndNewChannel returned %d)\n", (int) err);
		return 0;
	}
	CHECK(chan->qLength == stdQLength);
	CHECK(chan->qHead == chan->qTail);

	// SndDoImmediate does not use the queue
	memset(&cmd, 0, sizeof(cmd));
	cmd.cmd = quietCmd;
	CHECK(SndDoImmediate(chan, &cmd) == noErr);
	CHECK(chan->qHead == chan->qTail);

	// a silent sound of 100 ms and three callBackCmd commands wait in the order they were given
	static unsigned char silence[2205];
	static SoundHeader header;
	short first = chan->qTail;

	memset(silence, 128, sizeof(silence));
	header.samplePtr = (Ptr) silence;
	header.length = sizeof(silence);
	header.sampleRate = 22050U << 16;
	header.encode = stdSH;
	header.baseFrequency = 60;
	cmd.cmd = bufferCmd;
	cmd.param1 = 0;
	cmd.param2 = (long) &header;
	CHECK(SndDoCommand(chan, &cmd, true) == noErr);
	for (int i = 1; i <= 3; i++)
	{
		cmd.cmd = callBackCmd;
		cmd.param2 = i;
		CHECK(SndDoCommand(chan, &cmd, true) == noErr);
	}
	CHECK(chan->queue[first].cmd == bufferCmd);
	for (int i = 1; i <= 3; i++)
	{
		const SndCommand* stored = &chan->queue[(first + i) % chan->qLength];

		CHECK(stored->cmd == callBackCmd && stored->param2 == i);
	}
	CHECK(chan->qTail == (first + 4) % chan->qLength);

	// first in, first out: the callbacks come after the sound, in the order of the commands
	for (int i = 0; i < 200 && g_count < 3; i++)
		usleep(10000);
	CHECK(g_count == 3 && g_order[0] == 1 && g_order[1] == 2 && g_order[2] == 3);

	// the queue holds qLength commands: while the channel is paused, the 129th command that does not wait is queueFull
	cmd.cmd = pauseCmd;
	CHECK(SndDoImmediate(chan, &cmd) == noErr);
	int accepted = 0, full = 0;
	for (int i = 0; i < 140 && !full; i++)
	{
		cmd.cmd = volumeCmd;
		cmd.param2 = 0x01000100;
		if (SndDoCommand(chan, &cmd, true) == queueFull)
			full = 1;
		else
			accepted++;
	}
	CHECK(full && accepted == stdQLength);
	SndDisposeChannel(chan, true);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
