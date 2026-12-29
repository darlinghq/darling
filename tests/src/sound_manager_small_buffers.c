// Copyright (C) 2026 Lubos Dolezel
//
// A sound that comes in short pieces plays without gaps and at its own rate, however much the output device asks for at a time: two
// buffers of N frames that the double-back routine fills again (SndPlayDoubleBuffer; Inside Macintosh: Sound, "Playing Sounds Using
// Double Buffers"). The same for a chain of short sounds, each queued with bufferCmd from the callBackCmd routine of an earlier
// one ("Playing Sounds", callBackCmd). Also: quietCmd and SndDisposeChannel stop at once, and a buffer marked dbLastBuffer ends the sound. Build for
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

static ExtSoundHeader* g_piece;
static int g_queued;

static OSErr queue_piece(SndChannelPtr chan)
{
	SndCommand play = { bufferCmd, 0, (long) g_piece };
	SndCommand back = { callBackCmd, 0, 0 };
	OSErr err;
	g_queued++;
	err = SndDoCommand(chan, &play, true);
	return err != noErr ? err : SndDoCommand(chan, &back, true);
}

static void piece_done(SndChannelPtr chan, SndCommand* cmd)
{
	note_call();
	if (g_queued < g_total)
		CHECK(queue_piece(chan) == noErr);
}

// two pieces queued, and each callBackCmd queues the next one: a sound streamed with bufferCmd
static void chained(long frames)
{
	const int total = (int) (2 * RATE / frames);
	const double piece = (double) frames / RATE;
	const double start = now();
	SndChannelPtr chan = NULL;
	double took, expected;
	long i;

	g_total = total;
	g_skip = total / 4 < 64 ? total / 4 : 64;
	g_measuredSince = 0;
	g_calls = 0;
	g_queued = 0;
	g_longest = 0;
	g_piece = (ExtSoundHeader*) calloc(1, sizeof(ExtSoundHeader) + frames * 2);
	g_piece->encode = extSH;
	g_piece->numChannels = 1;
	g_piece->sampleSize = 16;
	g_piece->sampleRate = (UnsignedFixed) RATE << 16;
	g_piece->numFrames = frames;
	for (i = 0; i < frames; i++)
		((SInt16*) g_piece->sampleArea)[i] = EndianS16_NtoB((i / 25) & 1 ? 3000 : -3000);
	CHECK(SndNewChannel(&chan, sampledSynth, initMono, NewSndCallBackUPP(piece_done)) == noErr);
	CHECK(queue_piece(chan) == noErr);
	CHECK(queue_piece(chan) == noErr);
	while (g_calls < total && now() - start < 20)
		usleep(5000);
	expected = (total - g_skip - 1) * piece;
	took = now() - g_measuredSince;
	printf("chain of %ld frames: %.2f s of sound took %.2f s, callbacks %d of %d, longest distance %.0f ms (a sound: %.0f ms)\n",
		frames, expected, took, g_calls, total, g_longest * 1000, piece * 1000);
	CHECK(g_calls == total);
	CHECK(took > 0.9 * expected && took < 1.15 * expected + 0.2);
	CHECK(g_longest < 2.5 * piece + 0.045);
	usleep(200000);
	CHECK(!busy(chan));
	CHECK(SndDisposeChannel(chan, true) == noErr);
}

// quietCmd and SndDisposeChannel stop a chain at once, whatever of it has been sent ahead
static void stops_chain(void)
{
	SndCommand quiet = { quietCmd, 0, 0 }, flush = { flushCmd, 0, 0 };
	SndChannelPtr chan = NULL;
	int calls;

	g_total = 1000000;
	g_queued = 0;
	CHECK(SndNewChannel(&chan, sampledSynth, initMono, NewSndCallBackUPP(piece_done)) == noErr);
	CHECK(queue_piece(chan) == noErr);
	CHECK(queue_piece(chan) == noErr);
	usleep(500000);
	// (a callback that is being made may queue one more piece behind the first pair of commands)
	CHECK(SndDoImmediate(chan, &flush) == noErr);
	CHECK(SndDoImmediate(chan, &quiet) == noErr);
	usleep(50000);
	CHECK(SndDoImmediate(chan, &flush) == noErr);
	CHECK(SndDoImmediate(chan, &quiet) == noErr);
	usleep(50000);
	calls = g_calls;
	usleep(300000);
	CHECK(g_calls == calls);
	CHECK(!busy(chan));
	CHECK(SndDisposeChannel(chan, true) == noErr);
}

static ExtSoundHeader* make_piece(long frames, long rate)
{
	ExtSoundHeader* header = (ExtSoundHeader*) calloc(1, sizeof(ExtSoundHeader) + frames * 2);
	header->encode = extSH;
	header->numChannels = 1;
	header->sampleSize = 16;
	header->sampleRate = (UnsignedFixed) rate << 16;
	header->numFrames = frames;
	return header;
}

static volatile int g_held, g_replaced;

// a chain that holds the channel, from its sixth callback, with a sound that has been sent ahead still to be played
static void hold_chain(SndChannelPtr chan, SndCommand* cmd)
{
	SndCommand pause = { pauseCmd, 0, 0 };
	if (cmd->param1 == 1)
		g_replaced = 1;
	else if (g_held)
		return;
	else if (++g_calls < 6)
		CHECK(queue_piece(chan) == noErr);
	else
	{
		CHECK(SndDoImmediate(chan, &pause) == noErr);
		g_held = 1;
	}
}

// how long a sound given with bufferCmd to a held chain takes until the callBackCmd behind it
static double replace_in_chain(ExtSoundHeader* sound, Boolean quiet_first)
{
	SndCommand quiet = { quietCmd, 0, 0 }, resume = { resumeCmd, 0, 0 };
	SndCommand play = { bufferCmd, 0, (long) sound }, back = { callBackCmd, 1, 0 };
	SndChannelPtr chan = NULL;
	double start = now(), took;

	g_calls = g_held = g_replaced = 0;
	g_queued = 0;
	g_total = 1000;
	CHECK(SndNewChannel(&chan, sampledSynth, initMono, NewSndCallBackUPP(hold_chain)) == noErr);
	CHECK(queue_piece(chan) == noErr);
	CHECK(queue_piece(chan) == noErr);
	while (!g_held && now() - start < 10)
		usleep(1000);
	CHECK(g_held);
	if (quiet_first)
		CHECK(SndDoImmediate(chan, &quiet) == noErr);
	CHECK(SndDoImmediate(chan, &play) == noErr);
	CHECK(SndDoCommand(chan, &back, true) == noErr);
	start = now();
	CHECK(SndDoImmediate(chan, &resume) == noErr);
	while (!g_replaced && now() - start < 10)
		usleep(1000);
	took = now() - start;
	CHECK(g_replaced);
	CHECK(SndDisposeChannel(chan, true) == noErr);
	return took;
}

static int by_value(const void* a, const void* b)
{
	return (*(const double*) a > *(const double*) b) - (*(const double*) a < *(const double*) b);
}

// bufferCmd given at once from outside the callback replaces what was sent ahead, as quietCmd does: the new sound is played next.
// At 4000 Hz a request of the device lasts long (1024 frames: 256 ms), and a new sound of four requests shows any rest before it.
static void replaces_chain(void)
{
	enum { TRIES = 8 };
	ExtSoundHeader* sound = make_piece(4096, 4000);
	double plain[TRIES], quieted[TRIES];
	int i;

	g_piece = make_piece(300, 4000);
	// the start of a stream at a new rate may take a while: not timed
	replace_in_chain(sound, false);
	for (i = 0; i < TRIES; i++)
	{
		plain[i] = replace_in_chain(sound, false);
		quieted[i] = replace_in_chain(sound, true);
	}
	// (the median: a server may hold a single stream back)
	qsort(plain, TRIES, sizeof(double), by_value);
	qsort(quieted, TRIES, sizeof(double), by_value);
	printf("bufferCmd in a chain: its callBackCmd after %.2f s, %.2f s with a quietCmd before it\n", plain[TRIES / 2], quieted[TRIES / 2]);
	CHECK(plain[TRIES / 2] < quieted[TRIES / 2] + 0.12);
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
	chained(256);
	chained(512);
	chained(2048);
	stops_chain();
	replaces_chain();
	printf(g_failures ? "FAIL: small sound buffers\n" : "PASS: small sound buffers\n");
	return g_failures != 0;
}

#endif
