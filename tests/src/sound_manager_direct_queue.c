// Copyright (C) 2026 Lubos Dolezel
//
// QUIRK test (index convention: see sound_manager_queue_record.c): commands that a callback puts into the channel's own queue (SndChannel.queue, qHead, qTail) instead of calling
// SndDoCommand. The program of a classic music player keeps its sound going this way: its callback puts a callBackCmd and then
// a bufferCmd in front of the (empty) queue, by writing queue[qHead] after moving qHead one slot down, and expects the
// buffer to be played and the callback to come again. The chain below does that with silent 8-bit buffers of 20 ms: it must
// run five times, at the pace of the buffers, and leave the queue empty (qHead == qTail). 32-bit only, as the Sound Manager's
// command interface is. A system without a sound device skips the test (SndNewChannel fails with -2004).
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

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kChain = 5, kFrames = 441 };

static unsigned char g_silence[kFrames];
static SoundHeader g_header;
static volatile int g_calls;
static double g_times[kChain + 1];
static short g_param1[kChain + 1];
static long g_param2[kChain + 1];
static int g_layout_ok = 1;

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// puts a command in front of the queue, the way a program does it by writing the channel's fields
static void put_in_front(SndChannelPtr chan, const SndCommand* cmd)
{
	if (chan->qHead == -1)
		chan->qHead = chan->qTail;
	if (chan->qHead < 1)
		chan->qHead = chan->qTail;
	else
		chan->qHead--;
	chan->queue[chan->qHead] = *cmd;
}

static void callback(SndChannelPtr chan, SndCommand* cmd)
{
	int n = g_calls + 1;

	g_times[n] = now_ms();
	g_param1[n] = cmd->param1;
	g_param2[n] = cmd->param2;
	if (n < kChain)
	{
		SndCommand again = *cmd, buffer;

		again.param1 = (short) (cmd->param1 ? 0 : 1);
		buffer.cmd = bufferCmd;
		buffer.param1 = 0;
		buffer.param2 = (long) &g_header;
		put_in_front(chan, &again);
		put_in_front(chan, &buffer);
		// the buffer is in front of the callback, and both are in front of the end of the queue
		if (!(chan->qHead >= 0 && chan->qHead + 2 == chan->qTail && chan->queue[chan->qHead].cmd == bufferCmd
			&& chan->queue[chan->qHead + 1].cmd == callBackCmd))
			g_layout_ok = 0;
	}
	g_calls = n;
}

int main(void)
{
	SndChannelPtr chan = NULL;
	OSErr err = SndNewChannel(&chan, sampledSynth, initMono, callback);
	SndCommand cmd;

	if (err != noErr)
	{
		printf("SKIP: no sound device (SndNewChannel returned %d)\n", (int) err);
		return 0;
	}
	CHECK(chan->qHead == chan->qTail);
	memset(g_silence, 128, sizeof(g_silence));
	memset(&g_header, 0, sizeof(g_header));
	g_header.samplePtr = (Ptr) g_silence;
	g_header.length = kFrames;
	g_header.sampleRate = 22050U << 16;
	g_header.encode = stdSH;
	g_header.baseFrequency = 60;

	cmd.cmd = bufferCmd;
	cmd.param1 = 0;
	cmd.param2 = (long) &g_header;
	CHECK(SndDoCommand(chan, &cmd, true) == noErr);
	cmd.cmd = callBackCmd;
	cmd.param1 = 1;
	cmd.param2 = 0x5eed;
	CHECK(SndDoCommand(chan, &cmd, true) == noErr);
	for (int i = 0; i < 300 && g_calls < kChain; i++)
		usleep(10000);

	CHECK(g_calls == kChain);
	CHECK(g_layout_ok);
	for (int i = 1; i <= g_calls; i++)
	{
		CHECK(g_param2[i] == 0x5eed);
		CHECK(g_param1[i] == (i % 2));
	}
	// each callback comes after the 20 ms buffer that was put in front of it, not at once
	CHECK(g_calls == kChain && g_times[kChain] - g_times[1] >= 60);
	usleep(100000);
	CHECK(g_calls == kChain);
	CHECK(chan->qHead == chan->qTail);
	SndDisposeChannel(chan, true);
	printf(g_failures ? "FAILED\n" : "PASSED\n");
	return g_failures != 0;
}
#endif
