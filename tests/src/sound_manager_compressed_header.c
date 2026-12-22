// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Sound Manager (32-bit only): a bufferCmd whose sound header is a compressed header (encode cmpSH) with the compression ID
// notCompressed or fixedCompression (how GetCompressionInfo describes 16-bit PCM) and a plain format holds plain samples, in the
// format of the header, as a program that plays 16-bit stereo sound through a compressed header
// sends them: 'twos' (signed big-endian), 'sowt' (signed little-endian), 'raw ' (unsigned 8-bit), 'NONE' (kSoundNotCompressed: unsigned 8-bit or signed big-endian 16-bit). Other compression IDs and sample sizes
// that are not 8 or 16 bits are badFormat. Contract: Inside Macintosh: Sound, "Compressed Sound Header" and the SndDoCommand reference.
// The null output is used when the system has no sound device (see sound_manager_null_output.c). Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <stdlib.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static CmpSoundHeader *make_header(int frames, int channels, int bits, OSType format, short compressionID)
{
	size_t bytes = (size_t) frames * channels * (bits / 8);
	CmpSoundHeader *h = calloc(1, sizeof(CmpSoundHeader) + bytes);

	h->numChannels = channels;
	h->sampleRate = (UnsignedFixed) 44100 << 16;
	h->encode = cmpSH;
	h->baseFrequency = 60;
	h->numFrames = frames;
	h->format = format;
	h->compressionID = compressionID;
	h->sampleSize = bits;
	memset(&h->sampleArea[0], bits == 16 ? 0 : 128, bytes);
	return h;
}

static OSErr play(SndChannelPtr chan, CmpSoundHeader *h)
{
	SndCommand cmd = { bufferCmd, 0, (SInt32) (intptr_t) h };
	return SndDoCommand(chan, &cmd, 0);
}

int main(void)
{
	SndChannelPtr chan = NULL;

	_SndSetNullOutputWhenUnavailable(1);
	if (SndNewChannel(&chan, sampledSynth, 0, NULL) != noErr) {
		printf("SKIP: no sound output\n");
		return 0;
	}

	CmpSoundHeader *twos = make_header(441, 2, 16, 'twos', notCompressed);
	CmpSoundHeader *sowt = make_header(441, 2, 16, 'sowt', notCompressed);
	CmpSoundHeader *raw = make_header(441, 1, 8, 'raw ', notCompressed);
	CmpSoundHeader *plain = make_header(441, 2, 16, 0, notCompressed);
	CmpSoundHeader *mace = make_header(441, 1, 8, 0, threeToOne);
	CmpSoundHeader *odd = make_header(441, 2, 12, 'twos', notCompressed);
	CmpSoundHeader *other = make_header(441, 2, 16, 'ima4', notCompressed);
	CmpSoundHeader *none16 = make_header(441, 2, 16, kSoundNotCompressed, notCompressed);
	CmpSoundHeader *none8 = make_header(441, 1, 8, kSoundNotCompressed, notCompressed);
	CmpSoundHeader *fixedTwos = make_header(441, 2, 16, 'twos', fixedCompression);
	CmpSoundHeader *fixedNone = make_header(441, 2, 16, 0, fixedCompression);
	CmpSoundHeader *fixedOther = make_header(441, 2, 16, 'ima4', fixedCompression);

	CHECK(play(chan, twos) == noErr);
	CHECK(play(chan, sowt) == noErr);
	CHECK(play(chan, raw) == noErr);
	CHECK(play(chan, plain) == noErr);
	CHECK(play(chan, none16) == noErr);
	CHECK(play(chan, none8) == noErr);
	CHECK(play(chan, mace) == badFormat);
	CHECK(play(chan, odd) == badFormat);
	CHECK(play(chan, other) == badFormat);
	CHECK(play(chan, fixedTwos) == noErr);
	CHECK(play(chan, fixedNone) == badFormat);
	CHECK(play(chan, fixedOther) == badFormat);

	SndDisposeChannel(chan, true);
	free(twos); free(sowt); free(raw); free(plain); free(mace); free(odd); free(other); free(none16); free(none8); free(fixedTwos); free(fixedNone); free(fixedOther);
	if (g_failures)
		return 1;
	printf("PASS sound_manager_compressed_header\n");
	return 0;
}

#endif
