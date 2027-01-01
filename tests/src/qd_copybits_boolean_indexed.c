// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only): the Boolean source transfer modes of CopyBits between 8-bit indexed worlds with the default colors combine the pixel
// values bit by bit; a source with another color table has its colors translated first. So a sprite whose shape was cleared with srcBic and that is
// added with srcOr keeps its colors. The expected values were observed on Mac OS X 10.14.4 (i386); the behavior is marked QUIRK in the QD
// sources. Reference: Inside Macintosh: Imaging With QuickDraw (CopyBits, "Transfer Modes").
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("SKIP qd_copybits_boolean_indexed (no 64-bit API)\n");
	return 77;
}
#else

enum { kPairs = 6 };

static int failures;
static const Rect kBounds = { 0, 0, 1, kPairs };

static GWorldPtr world(CTabHandle table)
{
	GWorldPtr g;

	if (NewGWorld(&g, 8, &kBounds, table, NULL, 0) != noErr)
	{
		printf("FAIL: NewGWorld\n");
		exit(1);
	}
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static unsigned char* pixels(GWorldPtr g)
{
	return (unsigned char*) GetPixBaseAddr(GetGWorldPixMap(g));
}

static const unsigned char kSource[kPairs] = { 0, 255, 0x35, 0x35, 0x35, 0x9A }, kDestination[kPairs] = { 0x5C, 0x5C, 0, 255, 0x5C, 0x81 };

static void check(const char* what, GWorldPtr source, GWorldPtr destination, short mode, const unsigned char* expected)
{
	memcpy(pixels(source), kSource, kPairs);
	memcpy(pixels(destination), kDestination, kPairs);
	CopyBits(GetPortBitMapForCopyBits(source), GetPortBitMapForCopyBits(destination), &kBounds, &kBounds, mode, NULL);
	for (int i = 0; i < kPairs; i++)
		if (pixels(destination)[i] != expected[i])
		{
			printf("FAIL: %s, mode %d: %02x on %02x gives %02x, not %02x\n", what, mode, kSource[i], kDestination[i], pixels(destination)[i],
				expected[i]);
			failures++;
		}
}

int main(void)
{
	static const short modes[] = { srcOr, srcXor, srcBic, notSrcOr, notSrcXor, notSrcBic };
	static const unsigned char same[][kPairs] = {
		{ 0x5C, 0xFF, 0x35, 0xFF, 0x7D, 0x9B }, { 0x5C, 0xA3, 0x35, 0xCA, 0x69, 0x1B }, { 0x5C, 0x00, 0x00, 0xCA, 0x48, 0x01 },
		{ 0xFF, 0x5C, 0xCA, 0xFF, 0xDE, 0xE5 }, { 0xA3, 0x5C, 0xCA, 0x35, 0x96, 0xE4 }, { 0x00, 0x5C, 0x00, 0x35, 0x14, 0x80 },
	};
	// entry i of the source's table has the color of entry 255 - i, but for white and black
	static const unsigned char reversed[][kPairs] = {
		{ 0x5C, 0xFF, 0xCA, 0xFF, 0xDE, 0xE5 }, { 0x5C, 0xA3, 0xCA, 0x35, 0x96, 0xE4 }, { 0x5C, 0x00, 0x00, 0x35, 0x14, 0x80 },
		{ 0xFF, 0x5C, 0x35, 0xFF, 0x7D, 0x9B }, { 0xA3, 0x5C, 0x35, 0xCA, 0x69, 0x1B }, { 0x00, 0x5C, 0x00, 0xCA, 0x48, 0x01 },
	};
	CTabHandle table = GetCTable(8), other = GetCTable(8);

	for (int i = 1; i < 255; i++)
		(*other)->ctTable[i].rgb = (*table)->ctTable[255 - i].rgb;
	(*other)->ctSeed = GetCTSeed();

	GWorldPtr source = world(table), destination = world(table), turned = world(other);

	SetGWorld(destination, NULL);
	ForeColor(blackColor);
	BackColor(whiteColor);
	for (int i = 0; i < 6; i++)
	{
		check("one color table", source, destination, modes[i], same[i]);
		check("a source table in another order", turned, destination, modes[i], reversed[i]);
	}
	if (!failures)
		printf("PASS qd_copybits_boolean_indexed\n");
	return failures ? 1 : 0;
}
#endif
