// Copyright (C) 2026 Lubos Dolezel
//
// The callback and double-back routines of sound channels run at interrupt time (Inside Macintosh: Sound, "Callback
// Procedures" and "Doubleback Procedures"), so on a Mac no two of them run at once and applications share globals
// between them. Channels are played together and every routine notes whether another one was running; channels are
// disposed of while routines run and wait. A dead lock ends the test by its alarm. Build for PowerPC or i386 (x86_64
// only prints that the test does not apply). Without an output device SndNewChannel returns -2004 and the test is
// skipped.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <CarbonSound/Sound.h>
#include <CoreServices/CoreServices.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { CHANNELS = 2 };

static SndChannelPtr g_chan[CHANNELS], g_commands;
static volatile int g_inside, g_overlaps;
static volatile int g_calls[CHANNELS], g_commandCalls;
static volatile int g_sleepUs = 8000;
// what the routine of channel 0 does to channel 1, once
static volatile int g_disposeOther, g_immediateOther, g_done;

static void enter(void)
{
	if (__sync_add_and_fetch(&g_inside, 1) > 1)
		__sync_add_and_fetch(&g_overlaps, 1);
}

static void doubleBack(SndChannelPtr chan, SndDoubleBufferPtr buffer)
{
	const int which = chan == g_chan[0] ? 0 : 1;

	enter();
	g_calls[which]++;
	usleep(g_sleepUs);
	if (which == 0 && g_immediateOther) {
		SndCommand quiet = { quietCmd, 0, 0 };
		g_immediateOther = 0;
		CHECK(SndDoImmediate(g_chan[1], &quiet) == noErr);
		g_done++;
	}
	if (which == 0 && g_disposeOther) {
		g_disposeOther = 0;
		// not quiet: a routine cannot wait for the other channel's sound and callbacks
		CHECK(SndDisposeChannel(g_chan[1], false) == noErr);
		g_done++;
	}
	buffer->dbFlags |= dbBufferReady;
	__sync_sub_and_fetch(&g_inside, 1);
}

static void command(SndChannelPtr chan, SndCommand* cmd)
{
	enter();
	g_commandCalls++;
	usleep(2000);
	if (g_commandCalls < 40) {
		SndCommand again = { callBackCmd, 0, 0 };
		SndDoCommand(chan, &again, true);
	}
	__sync_sub_and_fetch(&g_inside, 1);
}

static SndDoubleBufferPtr make_buffer(long frames)
{
	SndDoubleBufferPtr b = (SndDoubleBufferPtr) calloc(1, sizeof(SndDoubleBuffer) + frames);
	b->dbNumFrames = frames;
	b->dbFlags = dbBufferReady;
	memset(b->dbSoundData, 0x80, frames);
	return b;
}

// channel 0 plays buffers of 1024 frames, channel 1 of 512
static void play(int which)
{
	SndDoubleBufferHeader h;
	const long frames = which ? 512 : 1024;

	CHECK(SndNewChannel(&g_chan[which], sampledSynth, initMono, NULL) == noErr);
	memset(&h, 0, sizeof h);
	h.dbhNumChannels = 1;
	h.dbhSampleSize = 8;
	h.dbhSampleRate = 0x56220000; // 22050 Hz
	h.dbhBufferPtr[0] = make_buffer(frames);
	h.dbhBufferPtr[1] = make_buffer(frames);
	h.dbhDoubleBack = NewSndDoubleBackUPP(doubleBack);
	CHECK(SndPlayDoubleBuffer(g_chan[which], &h) == noErr);
}

static void wait_for(volatile int* value, int at_least)
{
	int t;
	for (t = 0; t < 500 && *value < at_least; t++)
		usleep(10000);
	CHECK(*value >= at_least);
}

static void dead_lock(int sig)
{
	(void) sig;
	write(1, "FAIL: dead lock\n", 16);
	_exit(1);
}

int main(void)
{
	SndCommand callBack = { callBackCmd, 0, 0 };
	OSErr err;
	int before;

	signal(SIGALRM, dead_lock);
	alarm(60);
	err = SndNewChannel(&g_commands, sampledSynth, initMono, NewSndCallBackUPP(command));
	if (err == -2004) {
		printf("SKIP: no output device\n");
		return 0;
	}
	CHECK(err == noErr);

	// two double-buffered channels and one with callback commands: no routine meets another, none is kept waiting for good
	play(0);
	play(1);
	CHECK(SndDoCommand(g_commands, &callBack, true) == noErr);
	wait_for(&g_calls[0], 20);
	wait_for(&g_calls[1], 40);
	wait_for(&g_commandCalls, 40);
	CHECK(g_overlaps == 0);
	printf("overlaps %d, double backs %d and %d, callbacks %d\n", g_overlaps, g_calls[0], g_calls[1], g_commandCalls);

	// a routine that sends a command to the other channel while that one's routine waits its turn
	g_sleepUs = 100000;
	g_done = 0;
	g_immediateOther = 1;
	wait_for(&g_done, 1);
	CHECK(SndDisposeChannel(g_chan[1], true) == noErr);

	// a routine that disposes of the other channel while that one's routine waits its turn
	play(1);
	before = g_calls[1];
	wait_for(&g_calls[1], before + 1);
	g_done = 0;
	g_disposeOther = 1;
	wait_for(&g_done, 1);
	before = g_calls[1];
	usleep(300000);
	CHECK(g_calls[1] == before);

	// the main thread disposes of a channel whose routine waits for the other one's, which is running
	play(1);
	before = g_calls[0];
	wait_for(&g_calls[0], before + 2);
	CHECK(SndDisposeChannel(g_chan[1], true) == noErr);
	before = g_calls[1];
	usleep(300000);
	CHECK(g_calls[1] == before);

	// and of one whose own routine may be running
	CHECK(SndDisposeChannel(g_chan[0], true) == noErr);
	before = g_calls[0];
	usleep(300000);
	CHECK(g_calls[0] == before);
	CHECK(SndDisposeChannel(g_commands, true) == noErr);

	CHECK(g_overlaps == 0);
	printf(g_failures ? "FAIL: sound interrupt level\n" : "PASS: sound interrupt level\n");
	return g_failures != 0;
}

#endif
