// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager sound converters (32-bit only, as macOS): SoundConverterOpen/Close, GetBufferSizes,
// BeginConversion, ConvertBuffer, EndConversion, GetInfo/SetInfo and FillBuffer between linear PCM
// formats, mono and stereo, the logarithmic formats and sample rates.
// The expected samples and buffer sizes were observed on macOS 10.14.4 (i386),
// vd-upstream/mac-probes/rl1207-host6/sound/sp5.c, sp5b.c and sp6.c; no sound device is needed.
// Sample rate conversion is checked only for the buffer sizes and the number of frames of a long
// buffer: macOS delays the output of a short buffer by its filter length. 'ima4' and MACE are not converted.
// Build for i386 (x86_64 only prints that the test does not apply).
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager converters are 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { IN_S16, IN_B16, IN_R8, IN_U8, IN_I24 };

static const struct ConvCase { const char* name; const char* inFmt; short inCh, inSs; unsigned inRate; const char* outFmt; short outCh, outSs; unsigned outRate; int input; unsigned long frames; unsigned long target, bufInFrames, bufInBytes, bufOutBytes, outFrames, outBytes; const char* hex; } kConv[] = {
	{ "twos16->sowt16", "twos", 1, 16, 0xac440000, "sowt", 1, 16, 0xac440000, IN_B16, 8, 800, 400, 800, 804, 8, 16, "0000e80318fcff7f0080000100ff3930" },
	{ "sowt16->twos16", "sowt", 1, 16, 0xac440000, "twos", 1, 16, 0xac440000, IN_S16, 8, 800, 400, 800, 804, 8, 16, "000003e8fc187fff80000100ff003039" },
	{ "twos16->raw8", "twos", 1, 16, 0xac440000, "raw ", 1, 8, 0xac440000, IN_B16, 8, 800, 400, 800, 402, 8, 8, "80847cff00817fb0" },
	{ "raw8->twos16", "raw ", 1, 8, 0xac440000, "twos", 1, 16, 0xac440000, IN_R8, 8, 800, 400, 400, 804, 8, 16, "00000101ffff7f7f80804040c0c01010" },
	{ "twos16 mono->stereo", "twos", 1, 16, 0xac440000, "twos", 2, 16, 0xac440000, IN_B16, 8, 800, 200, 400, 808, 8, 32, "0000000003e803e8fc18fc187fff7fff8000800001000100ff00ff0030393039" },
	{ "twos16 stereo->mono", "twos", 2, 16, 0xac440000, "twos", 1, 16, 0xac440000, IN_B16, 4, 400, 100, 400, 204, 4, 8, "01f43e0bc080179c" },
	{ "sowt16->ulaw", "sowt", 1, 16, 0xac440000, "ulaw", 1, 16, 0xac440000, IN_S16, 8, 800, 400, 800, 402, 8, 8, "ffce4e8002e76797" },
	{ "sowt16->alaw", "sowt", 1, 16, 0xac440000, "alaw", 1, 16, 0xac440000, IN_S16, 8, 800, 400, 800, 402, 8, 8, "d5fa7aaa2ac545bd" },
	{ "ulaw->sowt16", "ulaw", 1, 16, 0xac440000, "sowt", 1, 16, 0xac440000, IN_U8, 8, 800, 400, 400, 804, 8, 16, "000084827c7d0000fc1434fdcc0204eb" },
	{ "alaw->sowt16", "alaw", 1, 16, 0xac440000, "sowt", 1, 16, 0xac440000, IN_U8, 8, 800, 400, 400, 804, 8, 16, "500380ea8015b0fc007ef8ff08000082" },
	{ "sowt16 44k->22k", "sowt", 1, 16, 0xac440000, "sowt", 1, 16, 0x56220000, IN_S16, 8, 800, 400, 800, 404, 0, 0, "" },
	{ "sowt16 22k->44k", "sowt", 1, 16, 0x56220000, "sowt", 1, 16, 0xac440000, IN_S16, 8, 800, 200, 400, 804, 0, 0, "" },
	{ "sowt16->fl32", "sowt", 1, 16, 0xac440000, "fl32", 1, 32, 0xac440000, IN_S16, 8, 800, 200, 400, 808, 8, 32, "000000003cfa0000bcfa00003f7ffe00bf8000003c000000bc0000003ec0e400" },
	{ "in24->sowt16", "in24", 1, 24, 0xac440000, "sowt", 1, 16, 0xac440000, IN_I24, 2, 200, 66, 198, 136, 2, 4, "004000c0" },
	{ "sowt16->in24", "sowt", 1, 16, 0xac440000, "in24", 1, 24, 0xac440000, IN_S16, 8, 800, 266, 532, 804, 8, 24, "00000003e803fc18fc7fff7f800080010001ff00ff303930" },
	{ "sowt16->in32", "sowt", 1, 16, 0xac440000, "in32", 1, 32, 0xac440000, IN_S16, 8, 800, 200, 400, 808, 8, 32, "0000000003e803e8fc18fc187fff7fff8000800001000100ff00ff0030393039" },
	{ "sowt16 ->identity", "sowt", 1, 16, 0xac440000, "sowt", 1, 16, 0xac440000, IN_S16, 8, 800, 400, 800, 804, 8, 16, "0000e80318fcff7f0080000100ff3930" },
	{ "QUIRK twos16->NONE16", "twos", 1, 16, 0xac440000, "NONE", 1, 16, 0xac440000, IN_B16, 8, 800, 400, 800, 804, 8, 16, "0000e80318fcff7f0080000100ff3930" },
	{ "QUIRK NONE16->twos16", "NONE", 1, 16, 0xac440000, "twos", 1, 16, 0xac440000, IN_S16, 8, 800, 400, 800, 804, 8, 16, "000003e8fc187fff80000100ff003039" },
	{ "QUIRK NONE0->twos16", "NONE", 1, 0, 0xac440000, "twos", 1, 16, 0xac440000, IN_S16, 8, 800, 400, 800, 804, 8, 16, "000003e8fc187fff80000100ff003039" },
	{ "QUIRK raw8->NONE16", "raw ", 1, 8, 0xac440000, "NONE", 1, 16, 0xac440000, IN_R8, 8, 800, 400, 400, 804, 8, 16, "00000101ffff7f7f80804040c0c01010" },
	{ "QUIRK NONE8->twos16", "NONE", 1, 8, 0xac440000, "twos", 1, 16, 0xac440000, IN_R8, 8, 800, 400, 400, 804, 8, 16, "00000101ffff7f7f80804040c0c01010" },
	{ "QUIRK twos16->NONE8", "twos", 1, 16, 0xac440000, "NONE", 1, 8, 0xac440000, IN_B16, 8, 800, 400, 800, 402, 8, 8, "80847cff00817fb0" },
};


static OSType four(const char* s)
{
	return ((OSType) (unsigned char) s[0] << 24) | ((OSType) (unsigned char) s[1] << 16) | ((OSType) (unsigned char) s[2] << 8) | (unsigned char) s[3];
}

static SoundComponentData describe(const char* fmt, short ch, short ss, unsigned rate)
{
	SoundComponentData d;
	memset(&d, 0, sizeof(d));
	d.format = four(fmt);
	d.numChannels = ch;
	d.sampleSize = ss;
	d.sampleRate = rate;
	return d;
}

static const short kS16[8] = { 0, 1000, -1000, 32767, -32768, 256, -256, 12345 };
static const unsigned char kB16[16] = { 0x00, 0x00, 0x03, 0xE8, 0xFC, 0x18, 0x7F, 0xFF, 0x80, 0x00, 0x01, 0x00, 0xFF, 0x00, 0x30, 0x39 };
static const unsigned char kR8[8] = { 0x80, 0x81, 0x7F, 0xFF, 0x00, 0xC0, 0x40, 0x90 };
static const unsigned char kU8[8] = { 0xFF, 0x00, 0x80, 0x7F, 0xAA, 0x55, 0xD5, 0x2A };
static const unsigned char kI24[6] = { 0x40, 0x00, 0x00, 0xC0, 0x00, 0x00 };

static void test_conversions(void)
{
	for (unsigned i = 0; i < sizeof(kConv) / sizeof(kConv[0]); i++)
	{
		const struct ConvCase* c = &kConv[i];
		SoundComponentData in = describe(c->inFmt, c->inCh, c->inSs, c->inRate);
		SoundComponentData out = describe(c->outFmt, c->outCh, c->outSs, c->outRate);
		const void* src = c->input == IN_S16 ? (const void*) kS16 : c->input == IN_B16 ? (const void*) kB16
			: c->input == IN_R8 ? (const void*) kR8 : c->input == IN_U8 ? (const void*) kU8 : (const void*) kI24;

		SoundConverter sc = NULL;
		OSErr e = SoundConverterOpen(&in, &out, &sc);
		CHECK(e == 0 && sc);
		if (e)
			continue;

		unsigned long inFrames = 0, inBytes = 0, outBytes = 0;
		CHECK(SoundConverterGetBufferSizes(sc, c->target, &inFrames, &inBytes, &outBytes) == 0);
		if (inFrames != c->bufInFrames || inBytes != c->bufInBytes || outBytes != c->bufOutBytes)
			printf("%s: buffer sizes %lu %lu %lu, want %lu %lu %lu\n", c->name, inFrames, inBytes, outBytes, c->bufInFrames, c->bufInBytes, c->bufOutBytes);
		CHECK(inFrames == c->bufInFrames && inBytes == c->bufInBytes && outBytes == c->bufOutBytes);

		CHECK(SoundConverterBeginConversion(sc) == 0);
		unsigned char buf[4096];
		memset(buf, 0xEE, sizeof(buf));
		unsigned long outFrames = 0, outB = 0;
		e = SoundConverterConvertBuffer(sc, src, c->frames, buf, &outFrames, &outB);
		CHECK(e == 0);
		if (c->inRate == c->outRate)
		{
			char hex[200];
			for (unsigned long k = 0; k < outB && k < 90; k++)
				sprintf(hex + 2 * k, "%02x", buf[k]);
			hex[2 * (outB < 90 ? outB : 90)] = 0;
			if (outFrames != c->outFrames || outB != c->outBytes || strcmp(hex, c->hex) != 0)
				printf("%s: %lu frames %lu bytes %s, want %lu %lu %s\n", c->name, outFrames, outB, hex, c->outFrames, c->outBytes, c->hex);
			CHECK(outFrames == c->outFrames);
			CHECK(outB == c->outBytes);
			CHECK(strcmp(hex, c->hex) == 0);
		}
		unsigned long endFrames = 5, endBytes = 5;
		unsigned char tail[256];
		CHECK(SoundConverterEndConversion(sc, tail, &endFrames, &endBytes) == 0);
		CHECK(endFrames == 0 && endBytes == 0);
		CHECK(SoundConverterClose(sc) == 0);
	}
}

static void test_rate_conversion(void)
{
	SoundComponentData in = describe("sowt", 1, 16, 0xAC440000), out = describe("sowt", 1, 16, 0x56220000);
	SoundConverter sc;
	CHECK(SoundConverterOpen(&in, &out, &sc) == 0);
	static short src[4410], dst[4410];
	for (int i = 0; i < 4410; i++)
		src[i] = (short) (8000 * sin(i * 0.05));
	unsigned long frames = 0, bytes = 0;
	CHECK(SoundConverterBeginConversion(sc) == 0);
	CHECK(SoundConverterConvertBuffer(sc, src, 4410, dst, &frames, &bytes) == 0);
	// half the frames, give or take the filter delay
	CHECK(frames >= 2190 && frames <= 2210);
	CHECK(bytes == frames * 2);
	// the low frequency sine comes out as a sine of the same amplitude
	short peak = 0;
	for (unsigned long i = 0; i < frames; i++)
		if (dst[i] > peak)
			peak = dst[i];
	CHECK(peak > 7000 && peak <= 8100);
	SoundConverterClose(sc);
}

static void test_info(void)
{
	SoundComponentData fmt = describe("sowt", 1, 16, 0xAC440000);
	SoundConverter sc;
	CHECK(SoundConverterOpen(&fmt, &fmt, &sc) == 0);

	CompressionInfo ci;
	memset(&ci, 0, sizeof(ci));
	CHECK(SoundConverterGetInfo(sc, 'cmfa', &ci) == 0);
	CHECK(ci.format == 'sowt' && ci.compressionID == -1);
	UnsignedFixed mult = 0;
	CHECK(SoundConverterGetInfo(sc, 'rmul', &mult) == 0 && mult == 0x10000);
	short vol[2] = { 0, 0 };
	CHECK(SoundConverterGetInfo(sc, 'volu', vol) == 0 && vol[0] == 0x100 && vol[1] == 0x100);
	long slope = 7;
	CHECK(SoundConverterGetInfo(sc, 'rcdb', &slope) == 0 && slope == 0);
	long clock;
	CHECK(SoundConverterGetInfo(sc, 'sclk', &clock) == -2003);

	static const OSType unknownGet[] = { 'srat', 'ssiz', 'chan', 'comp', 'cnam', 'cmav', 'qual', 'asyn', 'cont', 'srcx', 'cvbr', 'cmxp', 'exfl', 'flap', 'olte', 'zzzz' };
	for (unsigned i = 0; i < sizeof(unknownGet) / sizeof(unknownGet[0]); i++)
	{
		unsigned char b[64];
		CHECK(SoundConverterGetInfo(sc, unknownGet[i], b) == -231);
	}
	unsigned char zero[64];
	memset(zero, 0, sizeof(zero));
	static const OSType okSet[] = { 'srat', 'rmul', 'volu', 'qual', 'rcdb', 'sclk' };
	for (unsigned i = 0; i < sizeof(okSet) / sizeof(okSet[0]); i++)
		CHECK(SoundConverterSetInfo(sc, okSet[i], zero) == 0);
	static const OSType badSet[] = { 'ssiz', 'chan', 'comp', 'cmfa', 'asyn', 'cont', 'cvbr', 'zzzz' };
	for (unsigned i = 0; i < sizeof(badSet) / sizeof(badSet[0]); i++)
		CHECK(SoundConverterSetInfo(sc, badSet[i], zero) == -231);
	CHECK(SoundConverterSetInfo(sc, 'zzzz', NULL) == -231);
	SoundConverterClose(sc);

	// formats without decompression parameters do not know the selector, whatever is passed (macOS 10.14.4, i386)
	static const OSType noParameters[] = { 'twos', 'sowt', 'ulaw' };
	for (unsigned i = 0; i < sizeof(noParameters) / sizeof(noParameters[0]); i++)
	{
		SoundComponentData in = { 0, noParameters[i], 1, 16, 44100u << 16, 0, NULL, 0 }, out = in;
		out.format = 'NONE';
		sc = NULL;
		CHECK(SoundConverterOpen(&in, &out, &sc) == 0);
		CHECK(SoundConverterSetInfo(sc, siDecompressionParams, NULL) == -231);
		CHECK(SoundConverterSetInfo(sc, siDecompressionParams, zero) == -231);
		SoundConverterClose(sc);
	}
}

// Fill buffer: the routine is asked for data until the output is full or it has none
static short g_data[100];
static SoundComponentData g_chunk;
static int g_calls, g_limit;

static Boolean supply(SoundComponentDataPtr* data, void* refCon)
{
	CHECK(refCon == (void*) 0x1234);
	g_calls++;
	if (g_calls > g_limit)
	{
		*data = NULL;
		return false;
	}
	memset(&g_chunk, 0, sizeof(g_chunk));
	g_chunk.format = 'sowt';
	g_chunk.numChannels = 1;
	g_chunk.sampleSize = 16;
	g_chunk.sampleRate = 0xAC440000;
	g_chunk.sampleCount = 10;
	g_chunk.buffer = (Byte*) &g_data[(g_calls - 1) * 10];
	*data = &g_chunk;
	return true;
}

static void test_fill_buffer(void)
{
	for (int i = 0; i < 100; i++)
		g_data[i] = (short) (i + 1);
	SoundComponentData in = describe("sowt", 1, 16, 0xAC440000), out = describe("twos", 1, 16, 0xAC440000);
	struct { int limit; unsigned long size; unsigned long bytes, frames, flags; } rows[] = {
		{ 2, 40, 40, 20, 0 },                  // exactly full
		{ 2, 10, 10, 5, kSoundConverterHasLeftOverData }, // data left over
		{ 2, 200, 40, 20, kSoundConverterDidntFillBuffer }, // the source ran out
		{ 0, 40, 0, 0, kSoundConverterDidntFillBuffer },
	};
	for (unsigned i = 0; i < 4; i++)
	{
		SoundConverter sc;
		CHECK(SoundConverterOpen(&in, &out, &sc) == 0);
		unsigned char buf[400];
		memset(buf, 0xEE, sizeof(buf));
		unsigned long bytes = 99, frames = 99, flags = 99;
		g_calls = 0;
		g_limit = rows[i].limit;
		OSErr e = SoundConverterFillBuffer(sc, supply, (void*) 0x1234, buf, rows[i].size, &bytes, &frames, &flags);
		CHECK(e == 0);
		if (bytes != rows[i].bytes || frames != rows[i].frames || flags != rows[i].flags)
			printf("fill row %u: %lu %lu %lu\n", i, bytes, frames, flags);
		CHECK(bytes == rows[i].bytes);
		CHECK(frames == rows[i].frames);
		CHECK(flags == rows[i].flags);
		for (unsigned long k = 0; k < frames && k < 5; k++)
			CHECK(buf[2 * k] == 0 && buf[2 * k + 1] == k + 1); // 'twos' is big endian
		SoundConverterClose(sc);
	}
}

static void test_open_errors(void)
{
	SoundComponentData good = describe("sowt", 1, 16, 0xAC440000);
	SoundComponentData bad = describe("zzzz", 1, 16, 0xAC440000);
	SoundConverter sc = (SoundConverter) 0x77;
	CHECK(SoundConverterOpen(&good, &bad, &sc) == -223);
	CHECK(sc == (SoundConverter) 0x77);
	CHECK(SoundConverterOpen(&bad, &good, &sc) == -223);
	CHECK(sc == (SoundConverter) 0x77);

	// converting without BeginConversion works, and BeginConversion can be repeated
	CHECK(SoundConverterOpen(&good, &good, &sc) == 0);
	unsigned char out[64];
	unsigned long f = 0, b = 0;
	CHECK(SoundConverterConvertBuffer(sc, kS16, 8, out, &f, &b) == 0 && f == 8 && b == 16);
	CHECK(SoundConverterEndConversion(sc, out, &f, &b) == 0);
	CHECK(SoundConverterBeginConversion(sc) == 0);
	CHECK(SoundConverterBeginConversion(sc) == 0);
	CHECK(SoundConverterConvertBuffer(sc, kS16, 0, out, &f, &b) == 0 && f == 0 && b == 0);
	SoundConverterClose(sc);
}

int main(void)
{
	test_conversions();
	test_rate_conversion();
	test_info();
	test_fill_buffer();
	test_open_errors();
	if (g_failures)
	{
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
