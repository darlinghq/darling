// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager sound headers (32-bit only, as macOS): GetCompressionName, GetCompressionInfo,
// SetupSndHeader and ParseSndHeader on a sound resource, SetupAIFFHeader and ParseAIFFHeader on a file.
// The expected bytes and values were observed on macOS 10.14.4 (i386), vd-upstream/mac-probes/rl1207-host6/sound/sp3.c
// and sp4.c; none of the calls needs a sound device. Build for i386 (x86_64 only prints that the test does not apply).
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager header calls are 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const struct SndCase { short ch; unsigned rate; short ss; const char* fmt; unsigned long nb; short hlen; const char* hex; const char* pfmt; short pch, pss; unsigned prate; long pcount; unsigned long pnf, poff; } kSndCases[] = {
	{ 1, 0x56ee8ba3, 8, "NONE", 1000, 42, "010001000500800000000100518000001400000000000000e8030000a38bee560000000000000000003c", "raw ", 1, 8, 0x56ee8ba3, 1000, 1000, 42 },
	{ 1, 0x56ee8ba3, 8, "raw ", 1000, 84, "01000100050080000000010051800000140000000000000001000000a38bee560000000000000000fe3ce8030000400daddd1746000000000000000020776172000000000000000000000000ffff000000000800", "raw ", 1, 8, 0x56ee8ba3, 1000, 1000, 84 },
	{ 2, 0xac440000, 16, "twos", 4000, 84, "010001000500c0000000010051800000140000000000000002000000000044ac0000000000000000fe3ce8030000400eac4400000000000000000000736f7774000000000000000000000000ffff000000001000", "twos", 2, 16, 0xac440000, 1000, 1000, 84 },
	{ 2, 0xac440000, 16, "NONE", 4000, 84, "010001000500c0000000010051800000140000000000000002000000000044ac0000000000000000ff3ce8030000400eac4400000000000000000000000000000000000010000000000000000000000000000000", "twos", 2, 16, 0xac440000, 1000, 1000, 84 },
	{ 1, 0xac440000, 16, "sowt", 2000, 84, "01000100050080000000010051800000140000000000000001000000000044ac0000000000000000fe40e8030000400eac440000000000000000000074776f73000000000000000000000000ffff000000001000", "sowt", 1, 16, 0xac440000, 1000, 1000, 84 },
	{ 1, 0x56ee8ba3, 8, "MAC3", 100, 84, "01000100050080030000010051800000140000000000000001000000a38bee560000000000000000fe3c32000000400daddd1746000000000000000000000000000000000000000000000000030010000b000800", "MAC3", 1, 8, 0x56ee8ba3, 300, 50, 84 },
	{ 1, 0x56ee8ba3, 8, "ulaw", 100, 84, "01000100050080000000010051800000140000000000000001000000a38bee560000000000000000fe3c64000000400daddd1746000000000000000077616c75000000000000000000000000ffff000000001000", "ulaw", 1, 16, 0x56ee8ba3, 100, 100, 84 },
	{ 1, 0x56ee8ba3, 16, "ima4", 68, 84, "01000100050080000000010051800000140000000000000001000000a38bee560000000000000000fe3c02000000400daddd1746000000000000000034616d69000000000000000000000000ffff000000001000", "ima4", 1, 16, 0x56ee8ba3, 128, 2, 84 },
	{ 2, 0xac440000, 16, "fl32", 8000, 84, "010001000500c0000000010051800000140000000000000002000000000044ac0000000000000000fe3ce8030000400eac440000000000000000000032336c66000000000000000000000000ffff000000001000", "fl32", 2, 16, 0xac440000, 1000, 1000, 84 },
	{ 3, 0x2b7745d1, 8, "NONE", 10, 84, "01000100050080000000010051800000140000000000000003000000d145772b0000000000000000ff3c03000000400caddd17440000000000000000000000000000000008000000000000000000000000000000", "raw ", 3, 8, 0x2b7745d1, 3, 3, 84 },
	{ 1, 0x00000000, 8, "NONE", 10, 42, "0100010005008000000001005180000014000000000000000a000000000000000000000000000000003c", "raw ", 1, 8, 0x00000000, 10, 10, 42 },
	{ 1, 0x56ee8ba3, 12, "NONE", 10, 84, "01000100050080000000010051800000140000000000000001000000a38bee560000000000000000ff3c06000000400daddd1746000000000000000000000000000000000c000000000000000000000000000000", "twos", 1, 12, 0x56ee8ba3, 6, 6, 84 },
};
static const struct AifCase { short ch; unsigned rate; short ss; const char* fmt; unsigned long nb, nf; int len; const char* hex; const char* pfmt; short pch, pss; unsigned prate; long pcount; unsigned long pnf, poff; } kAifCases[] = {
	{ 1, 0x56ee8ba3, 8, "NONE", 1000, 1000, 54, "464f524d0000041641494646434f4d4d000000120001000003e80008400daddd17460000000053534e44000003f00000000000000000", "twos", 1, 8, 0x56ee8ba3, 1000, 1000, 54 },
	{ 2, 0xac440000, 16, "twos", 4000, 1000, 72, "464f524d00000fe0414946434656455200000004a2805140434f4d4d000000180002000003e80010400eac4400000000000074776f73012053534e4400000fa80000000000000000", "twos", 2, 16, 0xac440000, 1000, 1000, 72 },
	{ 2, 0xac440000, 16, "NONE", 4000, 1000, 54, "464f524d00000fce41494646434f4d4d000000120002000003e80010400eac4400000000000053534e4400000fa80000000000000000", "twos", 2, 16, 0xac440000, 1000, 1000, 54 },
	{ 1, 0x56ee8ba3, 16, "sowt", 2000, 1000, 72, "464f524d00000810414946434656455200000004a2805140434f4d4d000000180001000003e80010400daddd174600000000736f7774012053534e44000007d80000000000000000", "sowt", 1, 16, 0x56ee8ba3, 1000, 1000, 72 },
	{ 1, 0x56ee8ba3, 8, "raw ", 100, 100, 72, "464f524d000000a4414946434656455200000004a2805140434f4d4d000000180001000000640008400daddd17460000000072617720012053534e440000006c0000000000000000", "raw ", 1, 8, 0x56ee8ba3, 100, 100, 72 },
	{ 1, 0x56ee8ba3, 8, "ulaw", 100, 100, 78, "464f524d000000aa414946434656455200000004a2805140434f4d4d0000001e0001000000640010400daddd174600000000756c617707756e6b6e6f776e53534e440000006c0000000000000000", "ulaw", 1, 16, 0x56ee8ba3, 100, 100, 78 },
	{ 1, 0x56ee8ba3, 16, "ima4", 68, 64, 78, "464f524d0000008a414946434656455200000004a2805140434f4d4d0000001e0001000000020010400daddd174600000000696d613407756e6b6e6f776e53534e440000004c0000000000000000", "ima4", 1, 16, 0x56ee8ba3, 128, 2, 78 },
	{ 2, 0xac440000, 32, "fl32", 8000, 1000, 72, "464f524d00001f80414946434656455200000004a2805140434f4d4d000000180002000003e80020400eac44000000000000666c3332012053534e4400001f480000000000000000", "fl32", 2, 32, 0xac440000, 1000, 1000, 72 },
	{ 1, 0x56ee8ba3, 24, "in24", 300, 100, 72, "464f524d0000016c414946434656455200000004a2805140434f4d4d000000180001000000640018400daddd174600000000696e3234012053534e44000001340000000000000000", "in24", 1, 24, 0x56ee8ba3, 100, 100, 72 },
};


static OSType four(const char* s)
{
	return ((OSType) (unsigned char) s[0] << 24) | ((OSType) (unsigned char) s[1] << 16) | ((OSType) (unsigned char) s[2] << 8) | (unsigned char) s[3];
}

static void toHex(const unsigned char* p, long n, char* out)
{
	for (long i = 0; i < n; i++)
		sprintf(out + 2 * i, "%02x", p[i]);
	out[2 * n] = 0;
}

static void test_compression_names(void)
{
	static const struct { const char* fmt; OSErr err; const char* name; } rows[] = {
		{ "raw ", 0, "" }, { "twos", 0, "16-bit Big Endian" }, { "sowt", 0, "16-bit Little Endian" },
		{ "fl32", 0, "32-bit Floating Point" }, { "fl64", 0, "64-bit Floating Point" },
		{ "in24", 0, "24-bit Integer" }, { "in32", 0, "32-bit Integer" }, { "MAC3", 0, "MACE 3:1" },
		{ "MAC6", 0, "MACE 6:1" }, { "ima4", 0, "IMA 4:1" }, { "ulaw", 0, "\xB5Law 2:1" },
		{ "alaw", 0, "ALaw 2:1" }, { "QDMC", 0, "QDesign Music 1 Decoder" }, { "QDM2", 0, "QDesign Music 2" },
		{ ".mp3", 0, "MPEG Layer-3 Audio" }, { "mp4a", 0, "MPEG-4 Audio" }, { "dvca", 0, "DV" },
		{ "NONE", -223, "" }, { "23ni", -223, "" }, { "cdx4", -223, "" }, { "zzzz", -223, "" },
	};
	for (unsigned i = 0; i < sizeof(rows) / sizeof(rows[0]); i++)
	{
		Str255 name;
		memset(name, 0xCC, sizeof(name));
		OSErr e = GetCompressionName(four(rows[i].fmt), name);
		if (e != rows[i].err)
			printf("name %s: error %d\n", rows[i].fmt, e);
		CHECK(e == rows[i].err);
		if (e == 0)
		{
			CHECK(name[0] == strlen(rows[i].name));
			CHECK(memcmp(name + 1, rows[i].name, name[0]) == 0);
		}
	}
}

static void test_compression_info(void)
{
	static const struct { short id; const char* fmt; short ch, ss; OSErr err; const char* ofmt; short oid; unsigned short spp, bpp, bpf, bps; } rows[] = {
		// quirk_compression_info_not_compressed: only 8-bit and 16-bit PCM can be described without an ID
		{ 0, "NONE", 2, 16, 0, "sowt", -1, 1, 2, 4, 2 },
		{ 0, "twos", 2, 16, 0, "twos", -1, 1, 2, 4, 2 },
		{ 0, "raw ", 1, 8, 0, "raw ", 0, 1, 1, 1, 1 },
		{ 0, "raw ", 1, 16, 0, "twos", -1, 1, 2, 2, 2 },
		{ 0, "sowt", 1, 16, 0, "sowt", -1, 1, 2, 2, 2 },
		{ 0, "fl32", 2, 32, 0, "sowt", -1, 1, 2, 4, 2 },
		{ 0, "in24", 2, 24, 0, "sowt", -1, 1, 2, 4, 2 },
		{ 0, "ulaw", 1, 8, 0, "raw ", 0, 1, 1, 1, 1 },
		{ 0, "ima4", 2, 16, 0, "sowt", -1, 1, 2, 4, 2 },
		{ 0, "twos", 1, 8, 0, "raw ", 0, 1, 1, 1, 1 },
		{ 0, "NONE", 1, 12, 0, "sowt", -1, 1, 2, 2, 2 },
		// MACE
		{ 3, "", 1, 8, 0, "MAC3", 3, 6, 2, 2, 1 },
		{ 4, "", 1, 8, 0, "MAC6", 4, 6, 1, 1, 1 },
		{ 1, "", 1, 8, -223, "", 0, 0, 0, 0, 0 },
		{ 2, "", 1, 8, -223, "", 0, 0, 0, 0, 0 },
		{ 9, "", 1, 8, -223, "", 0, 0, 0, 0, 0 },
		// fixed compression; quirk_compression_info_fixed: bytesPerSample is 2 for every format that is not 8-bit
		{ -1, "ulaw", 1, 8, 0, "ulaw", -1, 1, 1, 1, 2 },
		{ -1, "ima4", 1, 16, 0, "ima4", -1, 64, 34, 34, 2 },
		{ -2, "ima4", 1, 16, 0, "ima4", -1, 64, 34, 34, 2 },
		{ -1, "ima4", 2, 16, 0, "ima4", -1, 64, 34, 68, 2 },
		{ -1, "fl32", 1, 32, 0, "fl32", -1, 1, 4, 4, 2 },
		{ -1, "fl32", 2, 32, 0, "fl32", -1, 1, 4, 8, 2 },
		{ -1, "fl64", 1, 64, 0, "fl64", -1, 1, 8, 8, 2 },
		{ -1, "in24", 1, 24, 0, "in24", -1, 1, 3, 3, 2 },
		{ -1, "in32", 2, 32, 0, "in32", -1, 1, 4, 8, 2 },
		{ -1, "twos", 1, 16, 0, "twos", -1, 1, 2, 2, 2 },
		{ -1, "twos", 2, 8, 0, "twos", 0, 1, 1, 2, 1 },
		{ -1, "zzzz", 1, 16, -223, "", 0, 0, 0, 0, 0 },
	};
	for (unsigned i = 0; i < sizeof(rows) / sizeof(rows[0]); i++)
	{
		CompressionInfo c;
		memset(&c, 0xDD, sizeof(c));
		OSType f = rows[i].fmt[0] ? four(rows[i].fmt) : 0;
		OSErr e = GetCompressionInfo(rows[i].id, f, rows[i].ch, rows[i].ss, &c);
		if (e != rows[i].err)
			printf("info row %u: error %d\n", i, e);
		CHECK(e == rows[i].err);
		if (e != 0)
			continue;
		if (c.format != four(rows[i].ofmt) || c.compressionID != rows[i].oid || c.samplesPerPacket != rows[i].spp
			|| c.bytesPerPacket != rows[i].bpp || c.bytesPerFrame != rows[i].bpf || c.bytesPerSample != rows[i].bps)
			printf("info row %u differs\n", i);
		CHECK(c.format == four(rows[i].ofmt));
		CHECK(c.compressionID == rows[i].oid);
		CHECK(c.samplesPerPacket == rows[i].spp);
		CHECK(c.bytesPerPacket == rows[i].bpp);
		CHECK(c.bytesPerFrame == rows[i].bpf);
		CHECK(c.bytesPerSample == rows[i].bps);
	}
}

static void test_snd_headers(void)
{
	for (unsigned i = 0; i < sizeof(kSndCases) / sizeof(kSndCases[0]); i++)
	{
		const struct SndCase* c = &kSndCases[i];
		SndListHandle h = (SndListHandle) NewHandleClear(400);
		short len = -1;
		OSErr e = SetupSndHeader(h, c->ch, c->rate, c->ss, four(c->fmt), strcmp(c->fmt, "sowt") == 0 ? 64 : 60, c->nb, &len);
		CHECK(e == 0);
		CHECK(len == c->hlen);
		CHECK(GetHandleSize((Handle) h) == 400);
		char hex[200];
		toHex((unsigned char*) *h, len, hex);
		if (strcmp(hex, c->hex) != 0)
			printf("snd case %u (%s ch %d ss %d): header differs\n  got  %s\n  want %s\n", i, c->fmt, c->ch, c->ss, hex, c->hex);
		CHECK(strcmp(hex, c->hex) == 0);

		SoundComponentData d;
		memset(&d, 0xEE, sizeof(d));
		unsigned long frames = 0xEEEEEEEE, offset = 0xEEEEEEEE;
		e = ParseSndHeader(h, &d, &frames, &offset);
		if (e) printf("snd case %u: ParseSndHeader %d\n", i, e);
		CHECK(e == 0);
		CHECK(d.flags == 0);
		CHECK(d.format == four(c->pfmt));
		CHECK(d.numChannels == c->pch);
		CHECK(d.sampleSize == c->pss);
		CHECK(d.sampleRate == c->prate);
		CHECK(d.sampleCount == c->pcount);
		CHECK(d.buffer == NULL);
		CHECK(d.reserved == 0);
		CHECK(frames == c->pnf);
		CHECK(offset == c->poff);
		DisposeHandle((Handle) h);
	}

	// a handle that is too small is made large enough (macOS leaves the size unreliable)
	{
		SndListHandle h = (SndListHandle) NewHandleClear(10);
		short len = 0;
		CHECK(SetupSndHeader(h, 2, rate44khz, 16, 'NONE', 60, 100, &len) == 0);
		CHECK(len == 84);
		CHECK(GetHandleSize((Handle) h) >= len);
		DisposeHandle((Handle) h);
	}

	// header of a handle that is not a native format-1 resource
	{
		unsigned char be[] = { 0, 1, 0, 1, 0, 5, 0, 0, 0, 0x80, 0, 1, 0x80, 0x51, 0, 0, 0, 0, 0, 0x14,
			0, 0, 0, 0, 0, 0, 0, 4, 0x56, 0xEE, 0x8B, 0xA3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 60, 1, 2, 3, 4 };
		SndListHandle h = (SndListHandle) NewHandle(sizeof(be));
		memcpy(*h, be, sizeof(be));
		long off = -1;
		CHECK(GetSoundHeaderOffset(h, &off) == -206);
		SoundComponentData d;
		unsigned long frames, offset;
		CHECK(ParseSndHeader(h, &d, &frames, &offset) == -206);
		DisposeHandle((Handle) h);
	}
}

static OSErr openFile(const char* path, short* ref)
{
	unlink(path);
	close(open(path, O_CREAT | O_RDWR, 0644));
	FSRef fr;
	OSStatus s = FSPathMakeRef((const UInt8*) path, &fr, NULL);
	if (s)
		return s;
	HFSUniStr255 fork;
	FSGetDataForkName(&fork);
	return FSOpenFork(&fr, fork.length, fork.unicode, fsRdWrPerm, ref);
}

static void test_aiff_headers(void)
{
	char path[64];
	snprintf(path, sizeof(path), "smh_%d.aif", (int) getpid());
	for (unsigned i = 0; i < sizeof(kAifCases) / sizeof(kAifCases[0]); i++)
	{
		const struct AifCase* c = &kAifCases[i];
		short ref = 0;
		CHECK(openFile(path, &ref) == 0);
		OSErr e = SetupAIFFHeader(ref, c->ch, c->rate, c->ss, four(c->fmt), c->nb, c->nf);
		CHECK(e == 0);
		SInt64 pos = 0, size = 0;
		FSGetForkPosition(ref, &pos);
		FSGetForkSize(ref, &size);
		CHECK(pos == c->len);
		CHECK(size == c->len);

		unsigned char buf[256];
		ByteCount got = 0;
		FSReadFork(ref, fsFromStart, 0, sizeof(buf), buf, &got);
		FSSetForkPosition(ref, fsFromStart, 0); // the header is read from the current position
		char hex[600];
		toHex(buf, got, hex);
		if (strcmp(hex, c->hex) != 0)
			printf("aiff case %u (%s ch %d ss %d): file differs\n  got  %s\n  want %s\n", i, c->fmt, c->ch, c->ss, hex, c->hex);
		CHECK(strcmp(hex, c->hex) == 0);

		SoundComponentData d;
		memset(&d, 0xEE, sizeof(d));
		unsigned long frames = 0xEEEEEEEE, offset = 0xEEEEEEEE;
		e = ParseAIFFHeader(ref, &d, &frames, &offset);
		CHECK(e == 0);
		CHECK(d.flags == 0);
		CHECK(d.format == four(c->pfmt));
		CHECK(d.numChannels == c->pch);
		CHECK(d.sampleSize == c->pss);
		CHECK(d.sampleRate == c->prate);
		CHECK(d.sampleCount == c->pcount);
		CHECK(frames == c->pnf);
		CHECK(offset == c->poff);
		FSCloseFork(ref);
	}

	// files that are not AIFF
	{
		short ref;
		SoundComponentData d;
		unsigned long frames, offset;
		CHECK(openFile(path, &ref) == 0);
		CHECK(ParseAIFFHeader(ref, &d, &frames, &offset) == -208);
		FSWriteFork(ref, fsFromStart, 0, 16, "0123456789abcdef", NULL);
		FSSetForkPosition(ref, fsFromStart, 0);
		CHECK(ParseAIFFHeader(ref, &d, &frames, &offset) == -208);
		FSCloseFork(ref);
		CHECK(ParseAIFFHeader(0, &d, &frames, &offset) == -38);
	}
	unlink(path);
}

int main(void)
{
	test_compression_names();
	test_compression_info();
	test_snd_headers();
	test_aiff_headers();
	if (g_failures)
	{
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
