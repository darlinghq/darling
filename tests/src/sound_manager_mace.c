// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager MACE expansion: Exp1to3 and Exp1to6 (32-bit only, as macOS). The contract is the documented one
// (Inside Macintosh: Sound, "Sound Manager Reference"): cnt counts the packets of the chosen channel (2 bytes for
// 3:1, 1 byte for 6:1), each packet expands to 6 bytes, the packets of several channels are interleaved packet by
// packet, whichChannel selects one, and a zeroed 128-byte state block starts a stream; inState and outState may be
// the same block and NULL is allowed for both. MACE decoding has no invalid packet, so deterministic data is
// enough: the expansion is compared with the AudioConverter of AudioToolbox, the layer it is built on (that the
// two give the same samples is also the layering check). Continuity across calls is kept by the implementation (see SoundCompression.cpp):
// one block as inState and outState, separate blocks, and a zeroed block or an earlier block (which cannot wind the
// decoder back) that starts the initial state. A last check expands data in 1 KiB chunks and requires the time to
// be about linear in the length (a call must not redo the work of the earlier ones).
// Build for i386 (x86_64 only prints that the test does not apply). No sound device is needed.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager MACE routines are 32-bit only\n");
	return 0;
}

#else

#include <AudioToolbox/AudioConverter.h>
#include <Carbon/Carbon.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { MAX_PACKETS = 256 };

typedef void (*ExpandProc)(const void*, void*, unsigned long, const void*, void*, unsigned long, unsigned long);

static void fillData(unsigned char* p, unsigned long n, unsigned seed)
{
	for (unsigned long i = 0; i < n; i++)
	{
		seed = seed * 1664525u + 1013904223u;
		p[i] = (unsigned char) (seed >> 24);
	}
}

typedef struct { const unsigned char* data; UInt32 bytes; UInt32 packetBytes; int given; } Feed;

static OSStatus feedProc(AudioConverterRef c, UInt32* packets, AudioBufferList* list, AudioStreamPacketDescription** d, void* refCon)
{
	Feed* f = (Feed*) refCon;
	if (f->given)
	{
		*packets = 0;
		return noErr;
	}
	f->given = 1;
	*packets = f->bytes / f->packetBytes;
	list->mNumberBuffers = 1;
	list->mBuffers[0].mNumberChannels = 1;
	list->mBuffers[0].mDataByteSize = f->bytes;
	list->mBuffers[0].mData = (void*) f->data;
	return noErr;
}

// The reference: the AudioConverter of AudioToolbox, then the 8-bit offset binary of the upper byte
static int referenceDecode(int kind, const unsigned char* packets, unsigned long cnt, unsigned char* out)
{
	AudioStreamBasicDescription in, o;
	memset(&in, 0, sizeof in);
	memset(&o, 0, sizeof o);
	in.mSampleRate = 22254.5454;
	in.mFormatID = kind == 3 ? kAudioFormatMACE3 : kAudioFormatMACE6;
	in.mFramesPerPacket = 6;
	in.mBytesPerPacket = kind == 3 ? 2 : 1;
	in.mChannelsPerFrame = 1;
	o.mSampleRate = in.mSampleRate;
	o.mFormatID = kAudioFormatLinearPCM;
	o.mFormatFlags = kAudioFormatFlagsNativeEndian | kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	o.mFramesPerPacket = 1;
	o.mBytesPerPacket = o.mBytesPerFrame = 2;
	o.mChannelsPerFrame = 1;
	o.mBitsPerChannel = 16;

	AudioConverterRef c = NULL;
	if (AudioConverterNew(&in, &o, &c) != noErr)
		return 0;
	short* pcm = malloc(cnt * 6 * 2);
	Feed f = { packets, (UInt32) (cnt * in.mBytesPerPacket), in.mBytesPerPacket, 0 };
	AudioBufferList list;
	UInt32 frames = (UInt32) (cnt * 6);
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 1;
	list.mBuffers[0].mDataByteSize = frames * 2;
	list.mBuffers[0].mData = pcm;
	AudioConverterFillComplexBuffer(c, feedProc, &f, &frames, &list, NULL);
	AudioConverterDispose(c);
	for (UInt32 i = 0; i < frames; i++)
		out[i] = (unsigned char) ((pcm[i] >> 8) + 128);
	free(pcm);
	return frames == cnt * 6;
}

static void checkKind(int kind, ExpandProc expand)
{
	const unsigned pb = kind == 3 ? 2 : 1;
	unsigned char in[MAX_PACKETS * 2 * 2];
	unsigned char ref[MAX_PACKETS * 6], out[MAX_PACKETS * 6 + 16], second[MAX_PACKETS * 6];
	StateBlock s, t;
	const unsigned long cnt = 100;

	fillData(in, sizeof in, 7 + kind);

	// mono: the expansion is the AudioConverter's decode, 6 bytes per packet
	CHECK(referenceDecode(kind, in, cnt, ref));
	memset(out, 0xA5, sizeof out);
	memset(&s, 0, sizeof s);
	expand(in, out, cnt, &s, &t, 1, 1);
	CHECK(memcmp(out, ref, cnt * 6) == 0);
	CHECK(out[cnt * 6] == 0xA5); // nothing past cnt * 6
	CHECK(sizeof(StateBlock) == 128);

	// NULL state blocks give the same samples as zeroed ones
	memset(out, 0xA5, sizeof out);
	expand(in, out, cnt, NULL, NULL, 1, 1);
	CHECK(memcmp(out, ref, cnt * 6) == 0);

	// the same block as inState and outState: two halves continue where the first one stopped
	unsigned char whole[MAX_PACKETS * 6];
	memset(&s, 0, sizeof s);
	expand(in, whole, 40, &s, &s, 1, 1);
	expand(in + 40 * pb, whole + 40 * 6, cnt - 40, &s, &s, 1, 1);
	CHECK(memcmp(whole, ref, cnt * 6) == 0);

	// a block saved after the first half is not at the position the stream has reached after later calls: the
	// decoder cannot be wound back, so it starts a new stream (GUESS T23), which is the initial state
	StateBlock mid;
	unsigned char fresh[MAX_PACKETS * 6];
	memset(&s, 0, sizeof s);
	expand(in, whole, 40, &s, &s, 1, 1);
	mid = s;
	expand(in + 40 * pb, whole, cnt - 40, &s, &s, 1, 1);
	CHECK(referenceDecode(kind, in + 40 * pb, cnt - 40, fresh));
	expand(in + 40 * pb, whole, cnt - 40, &mid, NULL, 1, 1);
	CHECK(memcmp(whole, fresh, (cnt - 40) * 6) == 0);

	// separate blocks, chained the other way round
	StateBlock a, b;
	memset(&a, 0, sizeof a);
	expand(in, whole, 30, &a, &b, 1, 1);
	expand(in + 30 * pb, whole + 30 * 6, cnt - 30, &b, &a, 1, 1);
	CHECK(memcmp(whole, ref, cnt * 6) == 0);

	// a zeroed block starts again with the initial state, whatever came before
	memset(&s, 0, sizeof s);
	expand(in, second, 40, &s, &s, 1, 1);
	memset(&s, 0, sizeof s);
	expand(in, second, 40, &s, &s, 1, 1);
	CHECK(memcmp(second, ref, 40 * 6) == 0);

	// stereo: the packets are interleaved, each call expands one channel, and the two give the mono decodes
	unsigned char left[MAX_PACKETS * 2], right[MAX_PACKETS * 2], interleaved[MAX_PACKETS * 2 * 2];
	unsigned char refL[MAX_PACKETS * 6], refR[MAX_PACKETS * 6], outL[MAX_PACKETS * 6], outR[MAX_PACKETS * 6];
	for (unsigned long i = 0; i < cnt; i++)
	{
		memcpy(left + i * pb, in + (2 * i) * pb, pb);
		memcpy(right + i * pb, in + (2 * i + 1) * pb, pb);
	}
	memcpy(interleaved, in, cnt * 2 * pb);
	CHECK(referenceDecode(kind, left, cnt, refL));
	CHECK(referenceDecode(kind, right, cnt, refR));
	StateBlock sl, sr;
	memset(&sl, 0, sizeof sl);
	memset(&sr, 0, sizeof sr);
	expand(interleaved, outL, 50, &sl, &sl, 2, 1);
	expand(interleaved, outR, 50, &sr, &sr, 2, 2);
	expand(interleaved + 50 * 2 * pb, outL + 50 * 6, cnt - 50, &sl, &sl, 2, 1);
	expand(interleaved + 50 * 2 * pb, outR + 50 * 6, cnt - 50, &sr, &sr, 2, 2);
	CHECK(memcmp(outL, refL, cnt * 6) == 0);
	CHECK(memcmp(outR, refR, cnt * 6) == 0);
	CHECK(memcmp(refL, refR, cnt * 6) != 0);

	// invalid channels and a count of zero do not touch the output
	memset(out, 0xA5, sizeof out);
	expand(in, out, cnt, NULL, NULL, 1, 0);
	expand(in, out, cnt, NULL, NULL, 2, 3);
	expand(in, out, cnt, NULL, NULL, 0, 1);
	expand(in, out, 0, NULL, NULL, 1, 1);
	expand(NULL, out, cnt, NULL, NULL, 1, 1);
	CHECK(out[0] == 0xA5 && out[cnt * 6 - 1] == 0xA5);
}

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

// Expands total bytes of 6:1 packets in chunks of 1 KiB, one stream; returns the seconds it took
static double chunked(unsigned long total, const unsigned char* in)
{
	unsigned char* out = malloc(1024 * 6);
	StateBlock s;
	memset(&s, 0, sizeof s);
	double t0 = now();
	for (unsigned long at = 0; at < total; at += 1024)
		Exp1to6(in + at, out, 1024, &s, &s, 1, 1);
	double t = now() - t0;
	free(out);
	return t;
}

int main(void)
{
	checkKind(3, Exp1to3);
	checkKind(6, Exp1to6);

	// a state block of the other kind is not a continuation: the 6:1 expansion of a block written by Exp1to3 is the initial state
	unsigned char in[60], ref[60 * 6], out[60 * 6];
	StateBlock s;
	fillData(in, sizeof in, 99);
	CHECK(referenceDecode(6, in, 60, ref));
	memset(&s, 0, sizeof s);
	Exp1to3(in, out, 10, &s, &s, 1, 1);
	Exp1to6(in, out, 60, &s, &s, 1, 1);
	CHECK(memcmp(out, ref, 60 * 6) == 0);

	// Comp3to1 and Comp6to1 cannot encode (no MACE encoder): they leave the output and the state blocks alone
	memset(out, 0x5A, sizeof out);
	memset(&s, 0x33, sizeof s);
	StateBlock keep = s;
	Comp3to1(in, out, 60, &s, &s, 1, 1);
	Comp6to1(in, out, 60, &s, &s, 1, 1);
	CHECK(memcmp(&s, &keep, sizeof s) == 0);
	for (int i = 0; i < (int) sizeof out; i++)
		CHECK(out[i] == 0x5A);

	// 1 KiB chunks: 4 times the data must take about 4 times as long (16 times if every call redid the earlier ones)
	enum { SMALL = 64 * 1024, LARGE = 256 * 1024, WHOLE = 1024 * 1024 };
	unsigned char* big = malloc(WHOLE);
	fillData(big, WHOLE, 4);
	double t1 = chunked(SMALL, big), t4 = chunked(LARGE, big), t16 = chunked(WHOLE, big);
	printf("chunked 6:1 expansion: 64 KiB %.3f s, 256 KiB %.3f s, 1 MiB %.3f s\n", t1, t4, t16);
	CHECK(t4 < t1 * 8 + 0.05);
	CHECK(t16 < t4 * 8 + 0.05);
	free(big);

	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}

#endif
