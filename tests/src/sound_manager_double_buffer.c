// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager double buffering (32-bit only, where macOS has the command interface): SndPlayDoubleBuffer plays two buffers of samples
// one after the other and calls the header's double-back routine with the channel and the buffer each time a buffer has been played, so
// that the routine can fill it again; the routine marks a buffer ready with dbBufferReady and the one that ends the sound with
// dbLastBuffer too (Inside Macintosh: Sound, "Double Buffering"). The sound starts with the first buffer, the routine is called for the
// buffers alternately, it is not called for the buffer marked as the last, and the channel is idle once that has played.
// The error code for a channel that does not exist is the one every other Sound Manager call returns (-205, badChannel, observed on
// macOS 10.14.4 i386 in sound_manager_channels.c). What a bad header returns (badFormat for a compressed or a three-channel one,
// paramErr for a NULL header) is GUESS: the interfaces list no codes for it.
// Without an output device SndNewChannel returns -2004 and the test is skipped. Build for i386 (x86_64 only prints that the test does not
// apply).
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
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { FRAMES = 1024, ENDS_AFTER = 6 };

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static SndDoubleBufferPtr g_buffers[2];
static SndDoubleBufferPtr g_seen[64];
static int g_calls;
static int g_end_after; // the call after which the sound ends; 0 for never
static int g_alternates = 1;

static void doubleBack(SndChannelPtr chan, SndDoubleBufferPtr buffer)
{
	pthread_mutex_lock(&g_lock);
	if (g_calls < 64)
		g_seen[g_calls] = buffer;
	g_calls++;
	// the application's own data in the buffer: how many times this buffer was refilled
	buffer->dbUserInfo[0]++;
	buffer->dbNumFrames = FRAMES;
	buffer->dbFlags |= dbBufferReady;
	if (g_end_after != 0 && g_calls >= g_end_after)
		buffer->dbFlags |= dbLastBuffer;
	pthread_mutex_unlock(&g_lock);
}

static SndDoubleBufferPtr make_buffer(void)
{
	SndDoubleBufferPtr b = (SndDoubleBufferPtr) calloc(1, sizeof(SndDoubleBuffer) + FRAMES);
	b->dbNumFrames = FRAMES;
	b->dbFlags = dbBufferReady;
	for (int i = 0; i < FRAMES; i++)
		b->dbSoundData[i] = (i / 16) % 2 ? 0x40 : 0xC0;
	return b;
}

static void fill_header(SndDoubleBufferHeader* h)
{
	memset(h, 0, sizeof *h);
	h->dbhNumChannels = 1;
	h->dbhSampleSize = 8;
	h->dbhCompressionID = 0;
	h->dbhSampleRate = 0x56EE8BA3; // 22254.5 Hz, the rate of the 22 kHz Macintosh
	h->dbhBufferPtr[0] = g_buffers[0];
	h->dbhBufferPtr[1] = g_buffers[1];
	h->dbhDoubleBack = NewSndDoubleBackUPP(doubleBack);
}

static int calls(void)
{
	pthread_mutex_lock(&g_lock);
	int n = g_calls;
	pthread_mutex_unlock(&g_lock);
	return n;
}

static int wait_calls(int n, int ms)
{
	for (int t = 0; t < ms; t += 10)
	{
		if (calls() >= n)
			return 1;
		usleep(10000);
	}
	return 0;
}

static int busy(SndChannelPtr chan)
{
	SCStatus st;
	memset(&st, 0, sizeof st);
	CHECK(SndChannelStatus(chan, sizeof st, &st) == noErr);
	return st.scChannelBusy;
}

int main(void)
{
	SndChannelPtr chan = NULL;
	OSErr err = SndNewChannel(&chan, sampledSynth, initMono, NULL);
	if (err == -2004)
	{
		printf("SKIP: no output device\n");
		return 0;
	}
	CHECK(err == noErr && chan != NULL);

	g_buffers[0] = make_buffer();
	g_buffers[1] = make_buffer();
	SndDoubleBufferHeader hdr;
	fill_header(&hdr);

	// errors
	CHECK(SndPlayDoubleBuffer(NULL, &hdr) == badChannel);
	CHECK(SndPlayDoubleBuffer(chan, NULL) == paramErr);
	SndDoubleBufferHeader bad = hdr;
	bad.dbhCompressionID = 100;				// no coding; 3 and 4 are MACE (Inside Macintosh: Sound)
	CHECK(SndPlayDoubleBuffer(chan, &bad) == badFormat);
	bad = hdr;
	bad.dbhNumChannels = 3;
	CHECK(SndPlayDoubleBuffer(chan, &bad) == badFormat);
	CHECK(!busy(chan));

	// a sound that is stopped: the routine is called again and again, for the buffers one after the other
	g_end_after = 0;
	CHECK(SndPlayDoubleBuffer(chan, &hdr) == noErr);
	CHECK(busy(chan));
	CHECK(wait_calls(5, 3000)); // a buffer is 46 ms
	SndCommand quiet = { quietCmd, 0, 0 };
	CHECK(SndDoImmediate(chan, &quiet) == noErr);
	usleep(100000);
	int n = calls();
	CHECK(n >= 5);
	CHECK(!busy(chan));
	usleep(200000);
	CHECK(calls() == n); // silenced: no more calls
	for (int i = 0; i + 1 < n && i < 63; i++)
		if (g_seen[i] == g_seen[i + 1])
			g_alternates = 0;
	CHECK(g_alternates);
	CHECK(g_seen[0] == g_buffers[0]); // the first buffer plays first, so it is the first to need refilling
	CHECK(g_buffers[0]->dbUserInfo[0] + g_buffers[1]->dbUserInfo[0] == n);

	// a sound that ends with a buffer marked dbLastBuffer: the channel is idle after it, and nothing is called for the last buffer
	pthread_mutex_lock(&g_lock);
	g_calls = 0;
	g_end_after = ENDS_AFTER;
	g_buffers[0]->dbFlags = dbBufferReady;
	g_buffers[1]->dbFlags = dbBufferReady;
	pthread_mutex_unlock(&g_lock);
	CHECK(SndPlayDoubleBuffer(chan, &hdr) == noErr);
	CHECK(wait_calls(ENDS_AFTER, 3000));
	for (int t = 0; t < 1000 && busy(chan); t += 10)
		usleep(10000);
	CHECK(!busy(chan));
	int final = calls();
	usleep(200000);
	// the buffer refilled by call ENDS_AFTER was marked dbLastBuffer; the other buffer plays before it and is asked for once more (GUESS:
	// the interfaces do not say whether that call is made), and nothing is called for the last buffer or after the sound
	CHECK(final == ENDS_AFTER || final == ENDS_AFTER + 1);
	CHECK(calls() == final);

	CHECK(SndDisposeChannel(chan, true) == noErr);
	CHECK(SndPlayDoubleBuffer(chan, &hdr) == badChannel);

	if (g_failures == 0)
		printf("PASS sound_manager_double_buffer\n");
	return g_failures != 0;
}

#endif
