// Input that the callback of AudioConverterFillComplexBuffer supplies beyond the request: the request
// is a minimum (see the header), so the rest is used by the following calls, without asking again.
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_failures++; } } while (0)

enum { kFeedError = 'feed', kFrames = 2000 };

// Left and right differ, so that a shifted or swapped channel shows
static short g_input[2 * kFrames], g_left[kFrames], g_right[kFrames];

struct feed
{
	UInt32 chunk, done, total;
	int planar, calls;
	OSStatus atEnd;
};

static OSStatus feedProc(AudioConverterRef c, UInt32* ioPackets, AudioBufferList* l, AudioStreamPacketDescription** pd, void* u)
{
	struct feed* f = u;
	UInt32 give = f->total - f->done;

	f->calls++;
	if (give == 0)
	{
		*ioPackets = 0;
		return f->atEnd;
	}
	if (give > f->chunk)
		give = f->chunk;
	if (f->planar)
	{
		l->mBuffers[0].mData = g_left + f->done;
		l->mBuffers[1].mData = g_right + f->done;
		l->mBuffers[0].mDataByteSize = l->mBuffers[1].mDataByteSize = give * 2;
	}
	else
	{
		l->mBuffers[0].mData = g_input + 2 * f->done;
		l->mBuffers[0].mDataByteSize = give * 4;
	}
	f->done += give;
	*ioPackets = give;
	return noErr;
}

static AudioConverterRef make(int planar)
{
	AudioStreamBasicDescription in, out;
	AudioConverterRef c = NULL;

	memset(&in, 0, sizeof(in));
	in.mSampleRate = 44100;
	in.mFormatID = kAudioFormatLinearPCM;
	in.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	in.mChannelsPerFrame = 2;
	in.mBitsPerChannel = 16;
	in.mFramesPerPacket = 1;
	in.mBytesPerFrame = in.mBytesPerPacket = 4;
	out = in;
	if (planar)
	{
		in.mFormatFlags |= kAudioFormatFlagIsNonInterleaved;
		in.mBytesPerFrame = in.mBytesPerPacket = 2;
	}
	CHECK(AudioConverterNew(&in, &out, &c) == noErr);
	return c;
}

// Asks for 'ask' frames into out + 2 * *total
static OSStatus pull(AudioConverterRef c, struct feed* f, UInt32 ask, short* out, UInt32* total)
{
	AudioBufferList l;
	UInt32 n = ask;
	OSStatus status;

	l.mNumberBuffers = 1;
	l.mBuffers[0].mNumberChannels = 2;
	l.mBuffers[0].mDataByteSize = ask * 4;
	l.mBuffers[0].mData = out + 2 * *total;
	status = AudioConverterFillComplexBuffer(c, feedProc, f, &n, &l, NULL);
	*total += n;
	return status;
}

// The whole stream in calls of 'ask' frames from chunks of 'chunk' frames
static void test_stream(UInt32 chunk, UInt32 ask, int planar, OSStatus atEnd)
{
	AudioConverterRef c = make(planar);
	struct feed f = { chunk, 0, kFrames, planar, 0, atEnd };
	static short out[2 * (kFrames + 1024)];
	UInt32 total = 0, before;
	OSStatus status = noErr;

	if (!c)
		return;
	do
	{
		before = total;
		status = pull(c, &f, ask, out, &total);
	} while (status == noErr && total != before && total <= kFrames);

	CHECK(status == atEnd);
	CHECK(total == kFrames);
	CHECK(memcmp(out, g_input, sizeof(g_input)) == 0);
	// One call for each chunk, and those that find the end
	CHECK(f.calls >= (kFrames + chunk - 1) / chunk + 1);
	CHECK(f.calls <= (kFrames + chunk - 1) / chunk + 2);
	AudioConverterDispose(c);
}

static void test_reset_and_other_calls(void)
{
	AudioConverterRef c = make(0);
	struct feed f = { 500, 0, kFrames, 0, 0, noErr };
	short out[2 * 300], other[2 * 8], converted[2 * 8];
	UInt32 total = 0, size = sizeof(converted);
	AudioBufferList in, to;

	if (!c)
		return;
	CHECK(pull(c, &f, 100, out, &total) == noErr);

	// Converting other buffers leaves the pending input alone
	CHECK(AudioConverterConvertBuffer(c, sizeof(other), g_input + 2000, &size, converted) == noErr);
	in.mNumberBuffers = to.mNumberBuffers = 1;
	in.mBuffers[0].mNumberChannels = to.mBuffers[0].mNumberChannels = 2;
	in.mBuffers[0].mDataByteSize = sizeof(other);
	in.mBuffers[0].mData = g_input + 2000;
	to.mBuffers[0].mDataByteSize = sizeof(other);
	to.mBuffers[0].mData = other;
	CHECK(AudioConverterConvertComplexBuffer(c, 8, &in, &to) == noErr);
	CHECK(pull(c, &f, 100, out, &total) == noErr);
	CHECK(f.calls == 1);
	CHECK(memcmp(out, g_input, 200 * 4) == 0);

	// A reset discards it
	CHECK(AudioConverterReset(c) == noErr);
	total = 0;
	CHECK(pull(c, &f, 100, out, &total) == noErr);
	CHECK(f.calls == 2);
	CHECK(total == 100 && memcmp(out, g_input + 2 * 500, 100 * 4) == 0);
	AudioConverterDispose(c);
}

int main(void)
{
	UInt32 i;

	for (i = 0; i < kFrames; i++)
	{
		g_left[i] = g_input[2 * i] = (short) i;
		g_right[i] = g_input[2 * i + 1] = (short) (-1 - (int) i);
	}

	test_stream(kFrames, 100, 0, noErr);
	// The output is filled exactly by one chunk, then by a chunk and a half
	test_stream(500, 500, 0, noErr);
	test_stream(1024, 512, 0, noErr);
	test_stream(1024, 700, 0, kFeedError);
	test_stream(300, 128, 1, noErr);
	test_stream(300, 128, 1, kFeedError);
	test_reset_and_other_calls();

	if (!g_failures)
		printf("PASS\n");
	return g_failures != 0;
}
