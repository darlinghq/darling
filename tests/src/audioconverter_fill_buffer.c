// AudioConverterFillBuffer, the byte-based form of AudioConverterFillComplexBuffer. The expected
// values follow the AudioConverter documentation and headers; none were observed on macOS.
#include <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_EQ(a, b) do { long long a_ = (a), b_ = (b); if (a_ != b_) { printf("FAIL %s:%d: %s = %lld, expected %lld\n", __FILE__, __LINE__, #a, a_, b_); g_failures++; } } while (0)

enum { kFeedError = 'feed' };

static AudioStreamBasicDescription pcm(double rate, UInt32 channels, UInt32 bits, UInt32 flags)
{
	AudioStreamBasicDescription d;

	memset(&d, 0, sizeof(d));
	d.mSampleRate = rate;
	d.mFormatID = kAudioFormatLinearPCM;
	d.mFormatFlags = flags | kAudioFormatFlagIsPacked;
	d.mChannelsPerFrame = channels;
	d.mBitsPerChannel = bits;
	d.mFramesPerPacket = 1;
	d.mBytesPerFrame = d.mBytesPerPacket = (flags & kAudioFormatFlagIsNonInterleaved ? 1 : channels) * bits / 8;
	return d;
}

static AudioStreamBasicDescription s16(double rate, UInt32 channels) { return pcm(rate, channels, 16, kAudioFormatFlagIsSignedInteger); }
static AudioStreamBasicDescription f32(double rate, UInt32 channels) { return pcm(rate, channels, 32, kAudioFormatFlagIsFloat); }

struct feed
{
	const char* data;
	// chunk: bytes to give however many are asked for; 0: what is asked for
	UInt32 size, done, chunk;
	OSStatus atEnd;
	int calls;
};

static OSStatus feedProc(AudioConverterRef c, UInt32* ioSize, void** outData, void* u)
{
	struct feed* f = u;
	UInt32 left = f->size - f->done;

	f->calls++;
	if (left == 0)
	{
		// With an error the size is left as asked for: it means nothing then
		if (f->atEnd == noErr)
			*ioSize = 0;
		*outData = NULL;
		return f->atEnd;
	}
	if (f->chunk)
		*ioSize = f->chunk;
	if (*ioSize > left)
		*ioSize = left;
	*outData = (void*) (f->data + f->done);
	f->done += *ioSize;
	return noErr;
}

static AudioConverterRef make(AudioStreamBasicDescription src, AudioStreamBasicDescription dst)
{
	AudioConverterRef c = NULL;

	CHECK_EQ(AudioConverterNew(&src, &dst, &c), noErr);
	return c;
}

static short g_input[2 * 4410];

static int isInput(const float* out, UInt32 samples)
{
	UInt32 i;

	for (i = 0; i < samples; i++)
		if (out[i] != g_input[i] / 32768.0f)
			return 0;
	return 1;
}

// Reads of 'chunk' bytes, however many are asked for, converted in calls of 'frames' frames. A
// packet that the input ends inside is left out.
static void test_surplus(UInt32 bytes, UInt32 chunk, UInt32 frames)
{
	AudioConverterRef c = make(s16(44100, 2), f32(44100, 2));
	struct feed f = { (const char*) g_input, bytes, 0, chunk, noErr, 0 };
	static float out[2 * (4410 + 512)];
	UInt32 total = 0, size;

	if (!c)
		return;
	do
	{
		size = frames * 8;
		CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, (char*) out + total), noErr);
		total += size;
	} while (size && total <= bytes / 4 * 8);

	CHECK_EQ(total, bytes / 4 * 8);
	CHECK(isInput(out, bytes / 4 * 2));
	CHECK(f.calls <= (int) ((bytes + chunk - 1) / chunk) + 2);
	AudioConverterDispose(c);
}

static void test_reset(void)
{
	AudioConverterRef c = make(s16(44100, 2), f32(44100, 2));
	struct feed f = { (const char*) g_input, sizeof(g_input), 0, 4096, noErr, 0 };
	float out[2 * 100];
	UInt32 size = sizeof(out);

	if (!c)
		return;
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, out), noErr);
	// What is left of the first 1024 frames goes
	CHECK_EQ(AudioConverterReset(c), noErr);
	size = sizeof(out);
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, out), noErr);
	CHECK_EQ(f.calls, 2);
	CHECK_EQ(size, sizeof(out));
	CHECK(out[0] == g_input[2 * 1024] / 32768.0f);
	AudioConverterDispose(c);
}

static void test_resampling(void)
{
	AudioConverterRef c = make(s16(44100, 2), f32(48000, 2));
	static short sine[2 * 4410];
	static float out[2 * 6000];
	struct feed f = { (const char*) sine, sizeof(sine), 0, 0, noErr, 0 };
	UInt32 total = 0, size, i;
	double worst = 0;

	if (!c)
		return;
	for (i = 0; i < 2 * 4410; i++)
		sine[i] = (short) lrint((i & 1 ? 8000 : 16000) * sin(2 * M_PI * 1000 * (i / 2) / 44100));
	do
	{
		size = 1000 * 8 + 5;
		CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, (char*) out + total), noErr);
		CHECK_EQ(size % 8, 0);
		total += size;
	} while (size && total <= 4800 * 8);

	// 4410 frames at 44100 are 4800 at 48000, each channel its own sine; the ends are left out
	CHECK_EQ(total, 4800 * 8);
	for (i = 2 * 100; i < 2 * 4700; i++)
	{
		double want = (i & 1 ? 8000 : 16000) / 32768.0 * sin(2 * M_PI * 1000 * (i / 2) / 48000);

		if (fabs(out[i] - want) > worst)
			worst = fabs(out[i] - want);
	}
	CHECK(worst < 0.01);
	AudioConverterDispose(c);
}

static void expectFill(AudioConverterRef c, struct feed* f, OSStatus status, UInt32 frames)
{
	float out[64];
	UInt32 size = sizeof(out);

	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, f, &size, out), status);
	CHECK_EQ(size, frames * 8);
}

static void test_bad_input(void)
{
	AudioConverterRef c = make(pcm(44100, 2, 24, kAudioFormatFlagIsSignedInteger), f32(44100, 2));
	// Reads of 16 frames and 4 bytes
	struct feed f = { (const char*) g_input, 300, 0, 100, noErr, 0 };
	float out[64];
	UInt32 size;

	if (!c)
		return;
	// More data after a split packet is refused, until a reset or the end of the input
	expectFill(c, &f, kAudioConverterErr_InvalidInputSize, 16);
	expectFill(c, &f, kAudioConverterErr_InvalidInputSize, 0);
	CHECK_EQ(AudioConverterReset(c), noErr);
	f.done = 0;
	f.size = f.chunk = 96;
	expectFill(c, &f, noErr, 16);

	// The callback's own error after a split packet
	CHECK_EQ(AudioConverterReset(c), noErr);
	f.done = 0;
	f.size = f.chunk = 100;
	f.atEnd = kFeedError;
	expectFill(c, &f, kFeedError, 16);

	// A read smaller than a packet is not the end by itself: the callback is asked again
	CHECK_EQ(AudioConverterReset(c), noErr);
	f.done = f.calls = 0;
	f.size = f.chunk = 4;
	f.atEnd = noErr;
	expectFill(c, &f, noErr, 0);
	CHECK_EQ(f.calls, 2);
	// New input after a clean end needs no reset
	f.done = 0;
	f.size = f.chunk = 96;
	expectFill(c, &f, noErr, 16);
	f.done = 0;
	f.size = 8;
	f.chunk = 4;
	expectFill(c, &f, kAudioConverterErr_InvalidInputSize, 0);

	// Not even one frame fits
	f.calls = 0;
	size = 7;
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, out), noErr);
	CHECK_EQ(size, 0);
	CHECK_EQ(f.calls, 0);

	size = 8;
	CHECK_EQ(AudioConverterFillBuffer(NULL, feedProc, &f, &size, out), paramErr);
	CHECK_EQ(size, 0);
	size = 8;
	CHECK_EQ(AudioConverterFillBuffer(c, NULL, &f, &size, out), paramErr);
	CHECK_EQ(size, 0);
	size = 8;
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, NULL), paramErr);
	CHECK_EQ(size, 0);
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, NULL, out), paramErr);
	AudioConverterDispose(c);
}

static void expectRefusal(AudioStreamBasicDescription src, AudioStreamBasicDescription dst, OSStatus expected)
{
	AudioConverterRef c = NULL;
	struct feed f = { (const char*) g_input, 64, 0, 0, noErr, 0 };
	char out[64];
	UInt32 size = sizeof(out);

	// Compressed formats need the host codecs
	if (AudioConverterNew(&src, &dst, &c) == kAudioConverterErr_FormatNotSupported)
		return;
	CHECK(c != NULL);
	if (!c)
		return;
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, out), expected);
	CHECK_EQ(size, 0);
	CHECK_EQ(f.calls, 0);
	AudioConverterDispose(c);
}

static void test_planar_mono(void)
{
	AudioConverterRef c = make(s16(44100, 1), pcm(44100, 1, 32, kAudioFormatFlagIsFloat | kAudioFormatFlagIsNonInterleaved));
	struct feed f = { (const char*) g_input, 200, 0, 0, noErr, 0 };
	float out[100];
	UInt32 size = sizeof(out);

	if (!c)
		return;
	CHECK_EQ(AudioConverterFillBuffer(c, feedProc, &f, &size, out), noErr);
	CHECK_EQ(size, sizeof(out));
	CHECK(isInput(out, 100));
	AudioConverterDispose(c);
}

int main(void)
{
	AudioStreamBasicDescription aac;
	UInt32 i;

	for (i = 0; i < sizeof(g_input) / sizeof(g_input[0]); i++)
		g_input[i] = (short) (i * 1237);

	test_surplus(sizeof(g_input), sizeof(g_input), 100);
	test_surplus(sizeof(g_input), 4096, 512);
	// 1000 frames and one byte of the next
	test_surplus(4001, 512, 100);
	test_surplus(4001, 4096, 100);
	test_surplus(4001, 100000, 100);
	test_reset();
	test_resampling();
	test_bad_input();
	// One channel is one buffer, interleaved or not
	test_planar_mono();

	memset(&aac, 0, sizeof(aac));
	aac.mSampleRate = 44100;
	aac.mFormatID = kAudioFormatMPEG4AAC;
	aac.mFramesPerPacket = 1024;
	aac.mChannelsPerFrame = 2;
	expectRefusal(aac, s16(44100, 2), kAudioConverterErr_RequiresPacketDescriptionsError);
	expectRefusal(s16(44100, 2), aac, kAudioConverterErr_RequiresPacketDescriptionsError);
	expectRefusal(pcm(44100, 2, 32, kAudioFormatFlagIsFloat | kAudioFormatFlagIsNonInterleaved), s16(44100, 2), kAudioConverterErr_OperationNotSupported);
	expectRefusal(s16(44100, 2), pcm(44100, 2, 32, kAudioFormatFlagIsFloat | kAudioFormatFlagIsNonInterleaved), kAudioConverterErr_OperationNotSupported);

	if (!g_failures)
		printf("PASS\n");
	return g_failures != 0;
}
