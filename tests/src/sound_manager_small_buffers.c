// Copyright (C) 2026 Lubos Dolezel
//
// A sound that comes in short pieces plays without gaps and at its own rate, however much the output device asks for at a time: two
// buffers of N frames that the double-back routine fills again (SndPlayDoubleBuffer; Inside Macintosh: Sound, "Playing Sounds Using
// Double Buffers"). Also: quietCmd and SndDisposeChannel stop at once, and a buffer marked dbLastBuffer ends the sound. Build for
// PowerPC or i386 (x86_64 only prints that the test does not apply). Without an output device SndNewChannel returns -2004 and the test is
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
#include <mach/mach_time.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { RATE = 22050 };

static volatile int g_calls, g_total;
static double g_lastCall, g_longest, g_measuredSince;
static int g_skip; // the calls made while the sound starts
static long g_frames;

static double now(void)
{
	static mach_timebase_info_data_t tb;
	if (!tb.denom)
		mach_timebase_info(&tb);
	return (double) mach_absolute_time() * tb.numer / tb.denom / 1e9;
}

// From the call that ends the start of the sound: when that was, and the longest time between two calls. A sound server may take a
// while over the start of a stream (PulseAudio with a null sink: up to a second, for the sink's rewind).
static void note_call(void)
{
	const double t = now();
	if (g_calls == g_skip)
		g_measuredSince = t;
	if (g_calls > g_skip && g_calls < g_total - 2 && t - g_lastCall > g_longest)
		g_longest = t - g_lastCall;
	g_lastCall = t;
	g_calls++;
}

static void fill(SndDoubleBufferPtr buffer)
{
	long i;
	for (i = 0; i < g_frames; i++)
		((SInt16*) buffer->dbSoundData)[i] = EndianS16_NtoB((i / 25) & 1 ? 3000 : -3000);
	buffer->dbNumFrames = g_frames;
	buffer->dbFlags |= dbBufferReady;
}

static void doubleBack(SndChannelPtr chan, SndDoubleBufferPtr buffer)
{
	note_call();
	fill(buffer);
	// the two buffers that were ready at the start count too
	if (g_calls + 2 >= g_total)
		buffer->dbFlags |= dbLastBuffer;
}

static Boolean busy(SndChannelPtr chan)
{
	SCStatus status;
	CHECK(SndChannelStatus(chan, sizeof status, &status) == noErr);
	return status.scChannelBusy;
}

static SndChannelPtr start_double(long frames, int total, SndDoubleBufferPtr* buffers)
{
	SndChannelPtr chan = NULL;
	SndDoubleBufferHeader h;
	int i;

	g_frames = frames;
	g_total = total;
	g_skip = total / 4 < 64 ? total / 4 : 64;
	g_measuredSince = 0;
	g_calls = 0;
	g_longest = 0;
	CHECK(SndNewChannel(&chan, sampledSynth, initMono, NULL) == noErr);
	memset(&h, 0, sizeof h);
	h.dbhNumChannels = 1;
	h.dbhSampleSize = 16;
	h.dbhSampleRate = (UnsignedFixed) RATE << 16;
	for (i = 0; i < 2; i++)
	{
		buffers[i] = (SndDoubleBufferPtr) calloc(1, sizeof(SndDoubleBuffer) + frames * 2);
		fill(buffers[i]);
		h.dbhBufferPtr[i] = buffers[i];
	}
	h.dbhDoubleBack = NewSndDoubleBackUPP(doubleBack);
	CHECK(SndPlayDoubleBuffer(chan, &h) == noErr);
	return chan;
}

// one buffer of a sound that ends with it, waited for
static void start_up(void)
{
	SndDoubleBufferPtr buffers[2];
	const double start = now();
	SndChannelPtr chan = start_double(2048, 2, buffers);
	while (busy(chan) && now() - start < 10)
		usleep(5000);
	CHECK(SndDisposeChannel(chan, true) == noErr);
	// its output is released once its end has been heard; a stream that starts while another stops may start late
	sleep(3);
}

static void double_buffered(long frames)
{
	const int total = (int) (2 * RATE / frames); // two seconds of sound
	const double piece = (double) frames / RATE;
	SndDoubleBufferPtr buffers[2];
	const double start = now();
	SndChannelPtr chan = start_double(frames, total, buffers);
	double took, expected;

	while (busy(chan) && now() - start < 20)
		usleep(5000);
	// the sound that was left when the g_skip-th call was made: the buffers that were still to be filled, and the one filled then
	expected = (total - g_skip) * piece;
	took = now() - g_measuredSince;
	printf("double buffer %ld frames: %.2f s of sound took %.2f s, double backs %d of %d, longest distance %.0f ms (a buffer: %.0f ms)\n",
		frames, expected, took, g_calls, total - 2, g_longest * 1000, piece * 1000);
	CHECK(!busy(chan));
	CHECK(took > 0.9 * expected && took < 1.25 * expected + 0.2);
	// (the buffer that was filled before the one marked last may still be asked for again)
	CHECK(g_calls == total - 2 || g_calls == total - 1);
	// (a server may ask for several slices at once, some 60 ms apart; a stall or a sound that waits for each request is longer)
	CHECK(g_longest < 2.5 * piece + 0.045);
	CHECK(SndDisposeChannel(chan, true) == noErr);
}

static void stops(long frames)
{
	SndDoubleBufferPtr buffers[2];
	SndCommand quiet = { quietCmd, 0, 0 };
	SndChannelPtr chan = start_double(frames, 1000000, buffers);
	double t;
	int calls;

	usleep(500000);
	CHECK(SndDoImmediate(chan, &quiet) == noErr);
	CHECK(!busy(chan));
	usleep(50000);
	calls = g_calls;
	usleep(300000);
	CHECK(g_calls == calls);
	CHECK(SndDisposeChannel(chan, true) == noErr);

	chan = start_double(frames, 1000000, buffers);
	usleep(500000);
	t = now();
	CHECK(SndDisposeChannel(chan, true) == noErr);
	CHECK(now() - t < 0.2);
	calls = g_calls;
	usleep(300000);
	CHECK(g_calls == calls);
}

int main(void)
{
	SndChannelPtr probe = NULL;
	const OSErr err = SndNewChannel(&probe, sampledSynth, initMono, NULL);

	if (err == -2004)
	{
		printf("SKIP: no output device\n");
		return 0;
	}
	CHECK(err == noErr);
	CHECK(SndDisposeChannel(probe, true) == noErr);
	// the first sounds of the process connect to the sound server, which can take a second and is not what is measured here
	start_up();
	start_up();
	double_buffered(128);
	double_buffered(256);
	double_buffered(512);
	double_buffered(2048);
	stops(256);
	printf(g_failures ? "FAIL: small sound buffers\n" : "PASS: small sound buffers\n");
	return g_failures != 0;
}

#endif
