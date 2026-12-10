// Copyright (C) 2026 Lubos Dolezel
//
// AudioConverter streaming (observed on macOS 26.7.3, x86_64, IMA4): an input proc that has no data for now returns its own error with 0 packets; the converter must
// return that error with the output it has, keep its decoder state, and continue when data comes. Decodes packets in two slices fed across calls and compares with one call over all the packets. Native, any architecture.
#include <AudioToolbox/AudioConverter.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The codec is IMA4 (the observation was made with it); Darling's AudioConverter decodes MACE 3:1, so it is built with -DUSE_MACE
#ifdef USE_MACE
#define FORMAT kAudioFormatMACE3
#define PK 2
#define NP 400
#define FPP 6
#else
#define FORMAT kAudioFormatAppleIMA4
#define PK 34
#define NP 40
#define FPP 64
#endif
enum { NODATA = 'nodt' };

typedef struct { const unsigned char* d; int packets; int given; } Feed;

static OSStatus feed(AudioConverterRef c, UInt32* n, AudioBufferList* l, AudioStreamPacketDescription** pd, void* ref)
{
	Feed* f = ref;
	if (f->given >= f->packets) { *n = 0; return NODATA; }
	int take = f->packets - f->given;
	if (take > (int) *n) take = *n;
	l->mNumberBuffers = 1; l->mBuffers[0].mNumberChannels = 1;
	l->mBuffers[0].mDataByteSize = take * PK;
	l->mBuffers[0].mData = (void*) (f->d + f->given * PK);
	*n = take; f->given += take;
	return noErr;
}

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); fails++; } } while (0)

static AudioConverterRef mk(void)
{
	AudioStreamBasicDescription in = {0}, out = {0};
	in.mSampleRate = 22254.5454; in.mFormatID = FORMAT; in.mBytesPerPacket = PK; in.mFramesPerPacket = FPP; in.mChannelsPerFrame = 1;
	out.mSampleRate = 22254.5454; out.mFormatID = kAudioFormatLinearPCM;
	out.mFormatFlags = kAudioFormatFlagsNativeEndian | kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	out.mBytesPerPacket = out.mBytesPerFrame = 2; out.mFramesPerPacket = 1; out.mChannelsPerFrame = 1; out.mBitsPerChannel = 16;
	AudioConverterRef c = NULL;
	if (AudioConverterNew(&in, &out, &c) != noErr) return NULL;
	return c;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	unsigned char data[NP * PK];
	unsigned s = 5;
	for (int i = 0; i < NP * PK; i++) { s = s * 1664525u + 1013904223u; data[i] = s >> 24; }
#ifndef USE_MACE
	for (int p = 0; p < NP; p++) { data[p * PK] &= 0x7f; }
#endif
	static short whole[NP * FPP], split[NP * FPP];
	AudioConverterRef c = mk();
	CHECK(c != NULL);
	if (!c) return 1;
	Feed f = { data, NP, 0 };
	AudioBufferList l; UInt32 frames = NP * FPP;
	l.mNumberBuffers = 1; l.mBuffers[0].mNumberChannels = 1; l.mBuffers[0].mDataByteSize = frames * 2; l.mBuffers[0].mData = whole;
	OSStatus st = AudioConverterFillComplexBuffer(c, feed, &f, &frames, &l, NULL);
	printf("whole: status %d frames %u\n", (int) st, (unsigned) frames);
	CHECK(frames == NP * FPP);
	AudioConverterDispose(c);

	// split: 15 packets, then the proc has no data, then the rest
	c = mk();
	Feed g = { data, 15, 0 };
	frames = 15 * FPP;
	l.mBuffers[0].mDataByteSize = frames * 2; l.mBuffers[0].mData = split;
	st = AudioConverterFillComplexBuffer(c, feed, &g, &frames, &l, NULL);
	printf("slice 1 asked for 15 packets of output: status %d frames %u\n", (int) st, (unsigned) frames);
	CHECK(frames == 15 * FPP);
	// ask for more than there is: the proc says no data for now
	frames = FPP;
	l.mBuffers[0].mDataByteSize = frames * 2; l.mBuffers[0].mData = split + 15 * FPP;
	st = AudioConverterFillComplexBuffer(c, feed, &g, &frames, &l, NULL);
	printf("nothing more: status %d ('nodt' = %d) frames %u\n", (int) st, (int) NODATA, (unsigned) frames);
	CHECK(st == NODATA);
	CHECK(frames == 0);
	g.packets = NP;
	frames = (NP - 15) * FPP;
	l.mBuffers[0].mDataByteSize = frames * 2; l.mBuffers[0].mData = split + 15 * FPP;
	st = AudioConverterFillComplexBuffer(c, feed, &g, &frames, &l, NULL);
	printf("slice 2: status %d frames %u\n", (int) st, (unsigned) frames);
	CHECK(frames == (NP - 15) * FPP);
	CHECK(memcmp(whole, split, sizeof whole) == 0);
	AudioConverterDispose(c);
	if (!fails) printf("PASS\n");
	return fails != 0;
}
