// Copyright (C) 2026 Lubos Dolezel
//
// A picture records CopyBits into the bits of its port from any bit image (Inside Macintosh: Imaging With QuickDraw,
// "StdBits"): from a BitMap in the program's memory, and when source and destination are a BitMap record of the program
// that names the port's own bits, which is how a program turns what it has in a bitmap into a picture. A copy into some
// other bitmap is not recorded. 32-bit only.
#include <QD/QD.h>
#include <CarbonCore/MacMemory.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (QuickDraw pictures: 32-bit only)\n");
	return 0;
}
#else

void DrawPicture(PicHandle, const Rect *);
void SetGWorld(CGrafPtr, GDHandle);
void EraseRect(const Rect *);
void GetCPixel(short, short, RGBColor *);
const BitMap *GetPortBitMapForCopyBits(CGrafPtr);
void CopyBits(const BitMap *, const BitMap *, const Rect *, const Rect *, short, RgnHandle);
short QDError(void);

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); g_failures++; } } while (0)
enum { W = 64, H = 32, ROW = 8 };

static int source_bit(int x, int y) { return (x / 4 + y / 4) % 2 || x == y; }

static GWorldPtr world(void)
{
	Rect r; SetRect(&r, 0, 0, W, H);
	GWorldPtr g = NULL;
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) return NULL;
	SetGWorld(g, NULL);
	EraseRect(&r);
	return g;
}

// The number of pixels of the current port that differ from the source image (or from white).
static int differences(int white)
{
	int bad = 0;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			RGBColor c;
			GetCPixel(x, y, &c);
			int black = c.red == 0 && c.green == 0 && c.blue == 0;
			bad += black != (!white && source_bit(x, y));
		}
	return bad;
}

static void replay(PicHandle pic, int white)
{
	Rect r; SetRect(&r, 0, 0, W, H);
	GWorldPtr view = world();
	CHECK(view != NULL);
	if (!view) return;
	DrawPicture(pic, &r);
	CHECK(QDError() == noErr);
	CHECK(differences(white) == 0);
	DisposeGWorld(view);
}

int main(void)
{
	static unsigned char bits[H][ROW], other[H][ROW];
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			if (source_bit(x, y)) bits[y][x / 8] |= 0x80 >> (x % 8);
	Rect r; SetRect(&r, 0, 0, W, H);
	BitMap source = {(Ptr) bits, ROW, r}, elsewhere = {(Ptr) other, ROW, r};
	GWorldPtr port = world();
	CHECK(port != NULL);
	if (!port) return 1;

	// a BitMap into the port
	PicHandle pic = OpenPicture(&r);
	CopyBits(&source, GetPortBitMapForCopyBits(port), &r, &r, srcCopy, NULL);
	ClosePicture();
	CHECK(pic != NULL && QDError() == noErr);
	replay(pic, 0);
	KillPicture(pic);

	// a BitMap into another BitMap is not part of the picture
	SetGWorld(port, NULL);
	EraseRect(&r);
	pic = OpenPicture(&r);
	CopyBits(&source, &elsewhere, &r, &r, srcCopy, NULL);
	ClosePicture();
	CHECK(pic != NULL && QDError() == noErr);
	replay(pic, 1);
	KillPicture(pic);

	// the port's own bits, named by a BitMap record of the program that the port does not know
	GWorldPtr mono = NULL;
	CHECK(NewGWorld(&mono, 1, &r, NULL, NULL, 0) == noErr);
	if (mono) {
		SetGWorld(mono, NULL);
		EraseRect(&r);
		PixMapHandle pix = GetGWorldPixMap(mono);
		BitMap own = {(*pix)->baseAddr, (short) ((*pix)->rowBytes & 0x3FFF), (*pix)->bounds};
		CopyBits(&source, &own, &r, &r, srcCopy, NULL);
		pic = OpenPicture(&r);
		CopyBits(&own, &own, &r, &r, srcCopy, NULL);
		ClosePicture();
		CHECK(pic != NULL && QDError() == noErr);
		replay(pic, 0);
		KillPicture(pic);
		DisposeGWorld(mono);
	}
	DisposeGWorld(port);
	printf(g_failures ? "FAILED %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}

#endif
