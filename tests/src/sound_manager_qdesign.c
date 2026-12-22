// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager sound converters with QDesign Music ('QDMC', 'QDM2') input (32-bit only, as macOS). The contract is
// the documented one (Inside Macintosh: Sound, "Sound Manager Reference"; the QuickTime documentation of the sound
// description extension atoms): a converter whose input format is compressed is opened with SoundConverterOpen, is
// given its decompression parameters, the atoms of the sound description (a pointer to them, not a Handle), with
// SoundConverterSetInfo(siDecompressionParams), and only then converts. The frames of a compressed input are its packets.
//
// There is no license-clean QDesign Music stream (no free encoder exists and no public-domain sample was found), so
// this checks what a hand-made description can: which formats open, what the parameters need to be, the buffer sizes
// that follow from them, that nothing converts without them, and that data the decoder cannot read gives an error and not
// a crash. The same description is given to the AudioConverter of AudioToolbox, the layer the decoding is built on: both
// entry points must agree on what a description is. Decoding a real stream is checked by hand.
// Build for i386 (x86_64 only prints that the test does not apply); tests/ppc-audio/ppc_sound_qdesign.c builds it for
// PowerPC. No sound device is needed.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager converters are 32-bit only\n");
	return 0;
}

#else

#include <AudioToolbox/AudioConverter.h>
#ifdef __ppc__
#include <CarbonSound/Sound.h>
#include <CoreServices/CoreServices.h>
#else
#include <Carbon/Carbon.h>
#endif
#include <stdlib.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kPacketBytes = 2228, kPacketFrames = 8192 };

static void be32(unsigned char* p, unsigned v)
{
	p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

// The atoms of a QDesign Music sound description: 'frma', 'QDCA' with seven numbers and the empty atom that ends the
// list, optionally inside a 'wave' atom. `numbers` numbers are written (7 are complete).
static int makeAtoms(unsigned char* out, int wrapped, unsigned numbers, int withFrma)
{
	unsigned char* p = out;
	unsigned char* wave = NULL;
	const unsigned values[7] = { 1, 2, 44100, 96000, kPacketFrames, 256, kPacketBytes };

	if (wrapped)
	{
		wave = p;
		memcpy(p + 4, "wave", 4);
		p += 8;
	}
	if (withFrma)
	{
		be32(p, 12);
		memcpy(p + 4, "frma", 4);
		memcpy(p + 8, "QDMC", 4);
		p += 12;
	}
	be32(p, 8 + numbers * 4);
	memcpy(p + 4, "QDCA", 4);
	for (unsigned i = 0; i < numbers; i++)
		be32(p + 8 + i * 4, values[i]);
	p += 8 + numbers * 4;
	be32(p, 8);
	memset(p + 4, 0, 4);
	p += 8;
	if (wrapped)
		be32(wave, (unsigned) (p - wave));
	return (int) (p - out);
}

// A copy of the atoms that SoundConverterSetInfo(siDecompressionParams) is given a pointer to: it is not told the size, so the
// copy is followed by zeros (a damaged list then ends in an atom of size 0, which no list has)
static unsigned char* handleOf(const unsigned char* data, int size)
{
	unsigned char* p = calloc(size + 64, 1);
	memcpy(p, data, size);
	return p;
}

static SoundComponentData description(OSType format, short channels)
{
	SoundComponentData d;
	memset(&d, 0, sizeof d);
	d.format = format;
	d.numChannels = channels;
	d.sampleSize = 16;
	d.sampleRate = 44100u << 16;
	return d;
}

typedef struct { const unsigned char* data; int bytes; int given; } Feed;

static OSStatus feedProc(AudioConverterRef c, UInt32* packets, AudioBufferList* list, AudioStreamPacketDescription** d, void* refCon)
{
	Feed* f = (Feed*) refCon;
	if (f->given)
	{
		*packets = 0;
		return noErr;
	}
	f->given = 1;
	*packets = f->bytes / kPacketBytes;
	list->mNumberBuffers = 1;
	list->mBuffers[0].mNumberChannels = 2;
	list->mBuffers[0].mDataByteSize = f->bytes;
	list->mBuffers[0].mData = (void*) f->data;
	return noErr;
}

static AudioConverterRef newConverter(OSType format)
{
	AudioStreamBasicDescription in, out;
	memset(&in, 0, sizeof in);
	memset(&out, 0, sizeof out);
	in.mSampleRate = 44100;
	in.mFormatID = format;
	in.mChannelsPerFrame = 2;
	out.mSampleRate = 44100;
	out.mFormatID = kAudioFormatLinearPCM;
	out.mFormatFlags = kAudioFormatFlagsNativeEndian | kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
	out.mFramesPerPacket = 1;
	out.mBytesPerPacket = out.mBytesPerFrame = 4;
	out.mChannelsPerFrame = 2;
	out.mBitsPerChannel = 16;
	AudioConverterRef c = NULL;
	if (AudioConverterNew(&in, &out, &c) != noErr)
		return NULL;
	return c;
}

static unsigned char g_garbage[2 * kPacketBytes];

static Boolean garbageCallback(SoundComponentDataPtr* data, void* refCon)
{
	static SoundComponentData d;
	int* calls = (int*) refCon;
	memset(&d, 0, sizeof d);
	d.format = 'QDMC';
	d.numChannels = 2;
	d.sampleCount = 2;
	d.buffer = g_garbage;
	*data = &d;
	(*calls)++;
	return *calls < 3;
}

static void test_open(void)
{
	SoundComponentData qd = description('QDMC', 2), qd2 = description('QDM2', 2), pcm = description('twos', 2);
	SoundConverter sc = NULL;

	CHECK(SoundConverterOpen(&qd, &pcm, &sc) == 0 && sc);
	CHECK(SoundConverterClose(sc) == 0);
	CHECK(SoundConverterOpen(&qd2, &pcm, &sc) == 0 && sc);
	CHECK(SoundConverterClose(sc) == 0);

	// mono input, other output formats and rates are fine
	SoundComponentData mono = description('QDMC', 1), lower = description('sowt', 2);
	lower.sampleRate = 22050u << 16;
	CHECK(SoundConverterOpen(&mono, &pcm, &sc) == 0 && SoundConverterClose(sc) == 0);
	CHECK(SoundConverterOpen(&qd, &lower, &sc) == 0 && SoundConverterClose(sc) == 0);

	// there is no encoder: QDesign Music is not an output format; three channels are not a format of the converters
	CHECK(SoundConverterOpen(&pcm, &qd, &sc) == siInvalidCompression);
	CHECK(SoundConverterOpen(&qd, &qd, &sc) == siInvalidCompression);
	SoundComponentData three = description('QDMC', 3);
	CHECK(SoundConverterOpen(&three, &pcm, &sc) == siInvalidCompression);
	SoundComponentData none = description('QDMC', 0);
	CHECK(SoundConverterOpen(&none, &pcm, &sc) == siInvalidCompression);
}

static void test_needs_parameters(void)
{
	SoundComponentData qd = description('QDMC', 2), pcm = description('twos', 2);
	SoundConverter sc = NULL;
	unsigned long inFrames, inBytes, outBytes, f, b, w;
	unsigned char in[kPacketBytes], out[64];
	int calls = 0;

	memset(in, 0x5A, sizeof in);
	CHECK(SoundConverterOpen(&qd, &pcm, &sc) == 0);
	// the size of a packet is in the parameters: nothing is known, and nothing converts, before they are set
	CHECK(SoundConverterGetBufferSizes(sc, 64000, &inFrames, &inBytes, &outBytes) == siInvalidCompression);
	CHECK(SoundConverterBeginConversion(sc) == siInvalidCompression);
	CHECK(SoundConverterConvertBuffer(sc, in, 1, out, &f, &b) == siInvalidCompression);
	unsigned long flags;
	CHECK(SoundConverterFillBuffer(sc, NewSoundConverterFillBufferDataUPP(garbageCallback), &calls, out, sizeof out, &b, &w, &flags)
		== siInvalidCompression);
	CHECK(calls == 0);
	SoundConverterClose(sc);
}

static void test_parameters(void)
{
	SoundComponentData qd = description('QDMC', 2), pcm = description('twos', 2), plain = description('twos', 2);
	SoundConverter sc = NULL, other = NULL;
	unsigned char atoms[256];
	int n;

	CHECK(SoundConverterOpen(&qd, &pcm, &sc) == 0);

	// no parameters, and parameters that are not atoms of the format
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, NULL) == paramErr);
	unsigned char noise[56];
	for (unsigned i = 0; i < sizeof noise; i++)
		noise[i] = (unsigned char) (i * 37 + 11);
	unsigned char* h = handleOf(noise, sizeof noise);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == siInvalidCompression);
	free(h);
	unsigned char zeros[56];
	memset(zeros, 0, sizeof zeros);
	h = handleOf(zeros, sizeof zeros);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == siInvalidCompression);
	free(h);
	h = handleOf(noise, 3);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == siInvalidCompression);
	free(h);

	// atoms that name a size beyond the data, and a description without the atom that has the packet size or with half of it
	n = makeAtoms(atoms, 0, 7, 1);
	h = handleOf(atoms, n - 5);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == siInvalidCompression);
	free(h);
	n = makeAtoms(atoms, 0, 3, 1);
	h = handleOf(atoms, n);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == siInvalidCompression);
	free(h);
	n = makeAtoms(atoms, 0, 0, 1);
	h = handleOf(atoms, n);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == siInvalidCompression);
	free(h);

	// after the failures nothing has been set
	unsigned long inFrames, inBytes, outBytes;
	CHECK(SoundConverterGetBufferSizes(sc, 64000, &inFrames, &inBytes, &outBytes) == siInvalidCompression);

	// a complete description, bare or in its 'wave' atom: accepted, and the same sizes follow
	n = makeAtoms(atoms, 0, 7, 1);
	h = handleOf(atoms, n);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == 0);
	free(h);
	CHECK(SoundConverterOpen(&qd, &pcm, &other) == 0);
	n = makeAtoms(atoms, 1, 7, 1);
	h = handleOf(atoms, n);
	CHECK(SoundConverterSetInfo(other, siDecompressionParams, h) == 0);
	free(h);

	SoundConverter both[2] = { sc, other };
	for (int i = 0; i < 2; i++)
	{
		// a frame of the input is a packet; it decodes to 8192 stereo frames of 4 bytes, and the output has room for two more
		CHECK(SoundConverterGetBufferSizes(both[i], 64000, &inFrames, &inBytes, &outBytes) == 0);
		CHECK(inFrames == 1 && inBytes == kPacketBytes && outBytes == (kPacketFrames + 2) * 4);
		CHECK(SoundConverterGetBufferSizes(both[i], 10 * 32768, &inFrames, &inBytes, &outBytes) == 0);
		CHECK(inFrames == 10 && inBytes == 10 * kPacketBytes && outBytes == (10 * kPacketFrames + 2) * 4);
		// QUIRK pinned here: a target too small for one frame is -207 (observed on macOS 10.14.4), not zero frames
		CHECK(SoundConverterGetBufferSizes(both[i], 8192, &inFrames, &inBytes, &outBytes) == -207);
		CHECK(SoundConverterBeginConversion(both[i]) == 0);
	}
	SoundConverterClose(other);

	// the parameters belong to a converter of compressed input
	CHECK(SoundConverterOpen(&plain, &pcm, &other) == 0);
	n = makeAtoms(atoms, 0, 7, 1);
	h = handleOf(atoms, n);
	CHECK(SoundConverterSetInfo(other, siDecompressionParams, h) == siUnknownInfoType);
	free(h);
	SoundConverterClose(other);

	SoundConverterClose(sc);
}

// Data that is no QDesign Music stream: an error from the conversion, no crash, no output
static void test_garbage_data(void)
{
	SoundComponentData qd = description('QDMC', 2), pcm = description('twos', 2);
	SoundConverter sc = NULL;
	unsigned char atoms[256], out[kPacketFrames * 4 * 2 + 64];
	unsigned long f = 0, b = 0, w = 0, flags = 0;
	int n, calls = 0;

	for (unsigned i = 0; i < sizeof g_garbage; i++)
		g_garbage[i] = (unsigned char) (i * 251 + (i >> 3));
	CHECK(SoundConverterOpen(&qd, &pcm, &sc) == 0);
	n = makeAtoms(atoms, 0, 7, 1);
	unsigned char* h = handleOf(atoms, n);
	CHECK(SoundConverterSetInfo(sc, siDecompressionParams, h) == 0);
	free(h);
	CHECK(SoundConverterBeginConversion(sc) == 0);

	CHECK(SoundConverterConvertBuffer(sc, g_garbage, 2, out, &f, &b) == siInvalidCompression);
	CHECK(SoundConverterBeginConversion(sc) == 0);
	CHECK(SoundConverterFillBuffer(sc, NewSoundConverterFillBufferDataUPP(garbageCallback), &calls, out, sizeof out, &b, &w, &flags)
		== siInvalidCompression);
	CHECK(calls >= 1);

	// an input with no packets converts to nothing
	CHECK(SoundConverterBeginConversion(sc) == 0);
	f = b = 99;
	CHECK(SoundConverterConvertBuffer(sc, g_garbage, 0, out, &f, &b) == 0 && f == 0 && b == 0);
	CHECK(SoundConverterEndConversion(sc, out, &f, &b) == 0);
	SoundConverterClose(sc);
}

// The AudioConverter that the Sound Manager decodes with, entered directly: it must accept and refuse the same descriptions
static void test_audio_converter(void)
{
	unsigned char atoms[256], noise[56], in[kPacketBytes], out[kPacketFrames * 4];
	AudioBufferList list;
	UInt32 size = sizeof(UInt32), packet = 0, frames = kPacketFrames;
	int n;

	AudioConverterRef c = newConverter(kAudioFormatQDesign);
	CHECK(c != NULL);
	if (!c)
		return;

	// no decoder before its description
	memset(in, 0x5A, sizeof in);
	Feed feed = { in, sizeof in, 0 };
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 2;
	list.mBuffers[0].mDataByteSize = sizeof out;
	list.mBuffers[0].mData = out;
	CHECK(AudioConverterFillComplexBuffer(c, feedProc, &feed, &frames, &list, NULL) != noErr);
	CHECK(AudioConverterGetProperty(c, kAudioConverterPropertyMaximumInputPacketSize, &size, &packet) != noErr);

	for (unsigned i = 0; i < sizeof noise; i++)
		noise[i] = (unsigned char) (i * 37 + 11);
	CHECK(AudioConverterSetProperty(c, kAudioConverterDecompressionMagicCookie, sizeof noise, noise) != noErr);
	n = makeAtoms(atoms, 0, 3, 1);
	CHECK(AudioConverterSetProperty(c, kAudioConverterDecompressionMagicCookie, n, atoms) != noErr);

	n = makeAtoms(atoms, 1, 7, 1);
	CHECK(AudioConverterSetProperty(c, kAudioConverterDecompressionMagicCookie, n, atoms) == noErr);
	size = sizeof packet;
	CHECK(AudioConverterGetProperty(c, kAudioConverterPropertyMaximumInputPacketSize, &size, &packet) == noErr && packet == kPacketBytes);

	// a packet that is no stream is an error
	feed.given = 0;
	frames = kPacketFrames;
	list.mBuffers[0].mDataByteSize = sizeof out;
	CHECK(AudioConverterFillComplexBuffer(c, feedProc, &feed, &frames, &list, NULL) != noErr);
	AudioConverterDispose(c);

	c = newConverter(kAudioFormatQDesign);
	n = makeAtoms(atoms, 0, 7, 1);
	CHECK(AudioConverterSetProperty(c, kAudioConverterDecompressionMagicCookie, n, atoms) == noErr);
	packet = 0;
	size = sizeof packet;
	CHECK(AudioConverterGetProperty(c, kAudioConverterPropertyMaximumInputPacketSize, &size, &packet) == noErr && packet == kPacketBytes);
	AudioConverterDispose(c);
}

int main(void)
{
	// the host's libavcodec has the decoder, or the test does not apply
	AudioConverterRef probe = newConverter(kAudioFormatQDesign);
	if (!probe)
	{
		printf("SKIP: the system has no decoder for QDesign Music\n");
		return 0;
	}
	AudioConverterDispose(probe);

	test_open();
	test_needs_parameters();
	test_parameters();
	test_garbage_data();
	test_audio_converter();
	if (g_failures)
	{
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
