// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The play-from-disk routines of the Sound Manager, SndControl and SndAddModifier, and the sound input device list
// (Inside Macintosh: Sound). A short AIFF file is written to a temporary file and played synchronously and asynchronously, with a
// completion routine, paused and stopped. The channel uses the Sound Manager's null output when the system has no sound device
// (_SndSetNullOutputWhenUnavailable), so no audio is needed. Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static volatile int g_completed;

static void completion(SndChannelPtr chan)
{
	(void) chan;
	g_completed++;
}

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

static void put32(unsigned char* p, unsigned v)
{
	p[0] = v >> 24;
	p[1] = v >> 16;
	p[2] = v >> 8;
	p[3] = v;
}

// half a second of 8-bit mono silence at 22050 Hz
enum { RATE = 22050, FRAMES = RATE / 2 };

static int write_aiff(const char* path)
{
	static unsigned char file[54 + FRAMES];
	memcpy(file, "FORM", 4);
	put32(file + 4, sizeof(file) - 8);
	memcpy(file + 8, "AIFFCOMM", 8);
	put32(file + 16, 18);
	file[21] = 1; // channels
	put32(file + 22, FRAMES);
	file[27] = 8; // bits
	// 22050 as an 80-bit extended number
	static const unsigned char rate[10] = { 0x40, 0x0D, 0xAC, 0x44, 0, 0, 0, 0, 0, 0 };
	memcpy(file + 28, rate, 10);
	memcpy(file + 38, "SSND", 4);
	put32(file + 42, 8 + FRAMES);
	// offset and block size are zero, the samples are zero (silence)
	int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0600);
	if (fd < 0)
		return 0;
	int ok = write(fd, file, sizeof(file)) == (ssize_t) sizeof(file);
	close(fd);
	return ok;
}

static int wait_for_completion(double limit_ms)
{
	double start = now_ms();
	while (!g_completed && now_ms() - start < limit_ms)
		usleep(10 * 1000);
	return g_completed;
}

int main(void)
{
	char path[] = "/tmp/sound_file_play.XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0);
	close(fd);
	CHECK(write_aiff(path));

	FSRef ref;
	CHECK(FSPathMakeRef((const UInt8*) path, &ref, NULL) == noErr);
	HFSUniStr255 fork;
	FSIORefNum file = 0;
	CHECK(FSGetDataForkName(&fork) == noErr);
	CHECK(FSOpenFork(&ref, fork.length, fork.unicode, fsRdPerm, &file) == noErr);

	_SndSetNullOutputWhenUnavailable(1);
	SndChannelPtr chan = NULL;
	CHECK(SndNewChannel(&chan, sampledSynth, 0, NULL) == noErr);

	// synchronous: returns when the sound (500 ms) has been played, without calling the completion routine
	double start = now_ms();
	CHECK(SndStartFilePlay(chan, file, 0, 20480, NULL, NULL, completion, false) == noErr);
	CHECK(now_ms() - start > 350);
	CHECK(!g_completed);

	// a selection of the first 0.1 s
	AudioSelection selection = { unitTypeSeconds, 0, 0x10000 / 10 };
	start = now_ms();
	CHECK(SndStartFilePlay(NULL, file, 0, 0, NULL, &selection, NULL, false) == noErr);
	CHECK(now_ms() - start < 400);
	CHECK(SndStartFilePlay(NULL, file, 0, 0, NULL, NULL, NULL, true) == badChannel);

	// asynchronous: returns at once, the completion routine is called at the end
	start = now_ms();
	CHECK(SndStartFilePlay(chan, file, 0, 20480, NULL, NULL, completion, true) == noErr);
	CHECK(now_ms() - start < 300);
	CHECK(SndStartFilePlay(chan, file, 0, 0, NULL, NULL, NULL, true) == channelBusy);
	CHECK(wait_for_completion(4000) == 1);

	// pause holds the play, a second pause resumes it
	g_completed = 0;
	CHECK(SndPauseFilePlay(chan) == channelNotBusy);
	CHECK(SndStartFilePlay(chan, file, 0, 0, NULL, NULL, completion, true) == noErr);
	CHECK(SndPauseFilePlay(chan) == noErr);
	usleep(900 * 1000);
	CHECK(!g_completed);
	CHECK(SndPauseFilePlay(chan) == noErr);
	CHECK(wait_for_completion(4000) == 1);

	// a stopped play does not call its completion routine, and the channel is free again
	g_completed = 0;
	CHECK(SndStartFilePlay(chan, file, 0, 0, NULL, NULL, completion, true) == noErr);
	CHECK(SndStopFilePlay(chan, true) == noErr);
	usleep(700 * 1000);
	CHECK(!g_completed);
	CHECK(SndPauseFilePlay(chan) == channelNotBusy);
	CHECK(SndStopFilePlay(chan, true) == noErr);

	// without quietNow the call returns when the sound has been played
	CHECK(SndStartFilePlay(chan, file, 0, 0, NULL, NULL, completion, true) == noErr);
	start = now_ms();
	CHECK(SndStopFilePlay(chan, false) == noErr);
	CHECK(now_ms() - start > 300);

	// modifiers only set the data type of a channel
	CHECK(SndAddModifier(chan, NULL, sampledSynth, 0) == noErr);
	CHECK(SndAddModifier(chan, NULL, 1, 0) == resProblem);
	CHECK(SndDisposeChannel(chan, true) == noErr);
	CHECK(SndStopFilePlay(chan, true) == badChannel);
	CHECK(FSCloseFork(file) == noErr);
	unlink(path);

	SndCommand cmd = { availableCmd, 0, 0 };
	CHECK(SndControl(sampledSynth, &cmd) == noErr && cmd.param1 == 1);
	cmd.param1 = 0;
	CHECK(SndControl(1, &cmd) == noErr && cmd.param1 == 0);
	cmd.cmd = versionCmd;
	cmd.param2 = 0;
	CHECK(SndControl(sampledSynth, &cmd) == noErr && cmd.param2 != 0);

	// signed-in sound input devices are listed from index 1
	Str255 name;
	Handle icon;
	CHECK(SPBGetIndexedDevice(1, name, &icon) == siBadSoundInDevice);
	CHECK(SPBSignInDevice(-40, (ConstStr255Param) "\012Test input") == noErr);
	CHECK(SPBGetIndexedDevice(1, name, &icon) == noErr && name[0] == 10 && memcmp(name + 1, "Test input", 10) == 0);
	CHECK(SPBGetIndexedDevice(2, name, &icon) == siBadSoundInDevice);
	CHECK(SPBSignOutDevice(-40) == noErr);
	CHECK(SPBSignOutDevice(-40) == siBadSoundInDevice);
	CHECK(SPBGetIndexedDevice(1, name, &icon) == siBadSoundInDevice);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures ? 1 : 0;
}

#endif
