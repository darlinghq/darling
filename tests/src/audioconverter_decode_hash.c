// Copyright (C) 2026 Lubos Dolezel
//
// Decodes a compressed audio file (AAC, MP3, ...) through ExtAudioFile to several client formats and prints the frame count and a
// checksum of each result, so that two builds of the converter can be compared line by line:
//   interleaved 16-bit signed, interleaved 32-bit float, non-interleaved 32-bit float, and 16-bit big-endian,
// each read in one go and in chunks whose sizes are not multiples of 1024 frames (1000, 777 and 1), which must give the same
// samples. Exits 1 if a chunked read differs from the single read or no sample is non-zero.
// Usage: audioconverter_decode_hash <file>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static unsigned long long fnv(const unsigned char* p, size_t n, unsigned long long h)
{
	for (size_t i = 0; i < n; i++)
		h = (h ^ p[i]) * 1099511628211ULL;
	return h;
}

enum { S16, F32, F32P, S16BE };

static const char* const kNames[] = { "s16", "f32", "f32-planar", "s16-be" };

// Reads the whole file in chunks of chunk frames (0: one read of everything); returns the checksum, 0 on failure
static unsigned long long decode(const char* path, int kind, UInt32 chunk, SInt64* framesOut, int* nonzero)
{
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) path, strlen(path), false);
	ExtAudioFileRef f = NULL;
	OSStatus st = ExtAudioFileOpenURL(url, &f);
	CFRelease(url);
	if (st != noErr)
		return 0;

	AudioStreamBasicDescription fileFmt;
	UInt32 sz = sizeof fileFmt;
	ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileDataFormat, &sz, &fileFmt);
	AudioStreamBasicDescription c;
	memset(&c, 0, sizeof c);
	c.mSampleRate = fileFmt.mSampleRate;
	c.mFormatID = kAudioFormatLinearPCM;
	const UInt32 ch = fileFmt.mChannelsPerFrame ? fileFmt.mChannelsPerFrame : 2;
	c.mChannelsPerFrame = ch;
	c.mFramesPerPacket = 1;
	switch (kind)
	{
		case S16:
			c.mFormatFlags = kAudioFormatFlagsNativeEndian | kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
			c.mBitsPerChannel = 16; c.mBytesPerFrame = c.mBytesPerPacket = 2 * ch;
			break;
		case S16BE:
			c.mFormatFlags = kAudioFormatFlagIsBigEndian | kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
			c.mBitsPerChannel = 16; c.mBytesPerFrame = c.mBytesPerPacket = 2 * ch;
			break;
		case F32:
			c.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
			c.mBitsPerChannel = 32; c.mBytesPerFrame = c.mBytesPerPacket = 4 * ch;
			break;
		case F32P:
			c.mFormatFlags = kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved;
			c.mBitsPerChannel = 32; c.mBytesPerFrame = c.mBytesPerPacket = 4;
			break;
	}
	if (ExtAudioFileSetProperty(f, kExtAudioFileProperty_ClientDataFormat, sizeof c, &c) != noErr)
	{
		ExtAudioFileDispose(f);
		return 0;
	}
	SInt64 total = 0;
	sz = sizeof total;
	ExtAudioFileGetProperty(f, kExtAudioFileProperty_FileLengthFrames, &sz, &total);

	const UInt32 buffers = kind == F32P ? ch : 1;
	const UInt32 maxFrames = chunk ? chunk : (UInt32) (total + 4096);
	AudioBufferList* l = malloc(sizeof(AudioBufferList) + 8 * sizeof(AudioBuffer));
	void* mem[8];
	if (buffers > 8)
		return 0;
	for (UInt32 b = 0; b < buffers; b++)
		mem[b] = malloc((size_t) maxFrames * c.mBytesPerFrame);
	unsigned long long hs[8];
	for (int b = 0; b < 8; b++)
		hs[b] = 14695981039346656037ULL;
	SInt64 frames = 0;
	*nonzero = 0;
	for (;;)
	{
		l->mNumberBuffers = buffers;
		for (UInt32 b = 0; b < buffers; b++)
		{
			l->mBuffers[b].mNumberChannels = kind == F32P ? 1 : ch;
			l->mBuffers[b].mDataByteSize = maxFrames * c.mBytesPerFrame;
			l->mBuffers[b].mData = mem[b];
		}
		UInt32 n = maxFrames;
		if (ExtAudioFileRead(f, &n, l) != noErr || n == 0)
			break;
		for (UInt32 b = 0; b < buffers; b++)
		{
			const unsigned char* p = mem[b];
			hs[b] = fnv(p, (size_t) n * c.mBytesPerFrame, hs[b]);
			for (size_t i = 0; i < (size_t) n * c.mBytesPerFrame && !*nonzero; i++)
				if (p[i])
					*nonzero = 1;
		}
		frames += n;
	}
	for (UInt32 b = 0; b < buffers; b++)
		free(mem[b]);
	free(l);
	ExtAudioFileDispose(f);
	*framesOut = frames;
	// the samples of each channel buffer in order, so that the chunk size does not matter
	unsigned long long h = 14695981039346656037ULL;
	for (UInt32 b = 0; b < buffers; b++)
		h = (h ^ hs[b]) * 1099511628211ULL;
	return h;
}

int main(int argc, char** argv)
{
	if (argc < 2)
	{
		printf("usage: audioconverter_decode_hash <file>\n");
		return 2;
	}
	for (int kind = S16; kind <= S16BE; kind++)
	{
		SInt64 frames = 0, f2 = 0;
		int nz, nz2;
		unsigned long long whole = decode(argv[1], kind, 0, &frames, &nz);
		CHECK(whole != 0 && frames > 0 && nz);
		printf("%s: frames %lld hash %016llx\n", kNames[kind], (long long) frames, whole);
		static const UInt32 chunks[] = { 1000, 777, 1 };
		for (int i = 0; i < 3; i++)
		{
			if (chunks[i] == 1 && frames > 20000)
				continue;
			unsigned long long h = decode(argv[1], kind, chunks[i], &f2, &nz2);
			printf("%s chunk %u: frames %lld hash %016llx\n", kNames[kind], (unsigned) chunks[i], (long long) f2, h);
			CHECK(h == whole && f2 == frames);
		}
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
