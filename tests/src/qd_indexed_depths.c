// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): offscreen worlds of 1, 2 and 4 bits per pixel are indexed pixel maps with a color
// table, and the drawing operations work on them as on the ports of 8 bits: patterns and the pen modes (the transfer modes of
// Imaging With QuickDraw, Table 3-1, including the not variants), CopyBits and its transfer modes, text, SetCPixel and
// GetCPixel. The pixels are packed with the leftmost one in the high bits of a byte (Imaging With QuickDraw, "Pixel Maps"),
// and at 1 bit one is black. Contract: Inside Macintosh: Imaging With QuickDraw, chapters 3 (patterns, pen modes), 4 (pixel
// maps, color tables) and 7 (CopyBits, transfer modes, offscreen graphics worlds).
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_indexed_depths.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s (depth %d)\n", __LINE__, #c, depth); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS qd_indexed_depths (no 64-bit API)\n"); return 0; }
#else

static int depth;
static unsigned black, white;

static GWorldPtr mk(int w, int h)
{
	GWorldPtr g = NULL;
	Rect r = {0, 0, (short) h, (short) w};
	if (NewGWorld(&g, (short) depth, &r, NULL, NULL, 0) != noErr || !g) { printf("FAIL: NewGWorld(%d)\n", depth); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

// The index stored for the pixel x, y: read from the bytes, so that the layout is pinned
static unsigned idx(GWorldPtr g, int x, int y)
{
	PixMapHandle pm = GetGWorldPixMap(g);
	const uint8_t *base = (const uint8_t *) GetPixBaseAddr(pm);
	long rb = GetPixRowBytes(pm);
	unsigned mask = (1u << depth) - 1;
	int shift = 8 - depth - ((x * depth) & 7);
	return (base[y * rb + (x * depth) / 8] >> shift) & mask;
}

static void setIdx(GWorldPtr g, int x, int y, unsigned v)
{
	PixMapHandle pm = GetGWorldPixMap(g);
	uint8_t *base = (uint8_t *) GetPixBaseAddr(pm);
	long rb = GetPixRowBytes(pm);
	unsigned mask = (1u << depth) - 1;
	int shift = 8 - depth - ((x * depth) & 7);
	uint8_t *b = &base[y * rb + (x * depth) / 8];
	*b = (uint8_t) ((*b & ~(mask << shift)) | ((v & mask) << shift));
}

static void use(GWorldPtr g) { SetGWorld(g, GetGWorldDevice(g)); }

static void fillIdx(GWorldPtr g, unsigned v)
{
	for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) setIdx(g, x, y, v);
}

// the entries of the world's table that are black and white
static void findBlackWhite(GWorldPtr g)
{
	CTabHandle t = (*GetGWorldPixMap(g))->pmTable;
	black = white = 0xFFFF;
	for (int i = 0; i <= (*t)->ctSize; i++) {
		RGBColor c = (*t)->ctTable[i].rgb;
		unsigned v = ((*t)->ctFlags & 0x8000) ? (unsigned) i : (unsigned) (*t)->ctTable[i].value;
		if (c.red == 0 && c.green == 0 && c.blue == 0) black = v;
		if (c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF) white = v;
	}
}

static void paintWith(GWorldPtr g, const Pattern *pat, short mode, const Rect *r)
{
	use(g);
	PenNormal();
	PenPat(pat);
	PenMode(mode);
	PaintRect(r);
	PenNormal();
}

static void testWorld(void)
{
	GWorldPtr g = mk(37, 16);
	PixMapPtr pm = *GetGWorldPixMap(g);
	CHECK(pm->pixelSize == depth);
	CHECK(pm->pixelType == 0 && pm->cmpCount == 1 && pm->cmpSize == depth);
	CHECK((long) (pm->rowBytes & 0x3FFF) >= (37 * depth + 7) / 8 && (pm->rowBytes & 0x3FFF) % 2 == 0);
	CHECK(GetPixDepth(GetGWorldPixMap(g)) == depth);
	CHECK(pm->pmTable && (*pm->pmTable)->ctSize + 1 == (depth == 1 ? 2 : depth == 2 ? 4 : 16));
	findBlackWhite(g);
	CHECK(black != 0xFFFF && white != 0xFFFF);
	if (depth == 1) CHECK(black == 1 && white == 0);

	// a new world is all index 0
	CHECK(idx(g, 0, 0) == 0 && idx(g, 36, 15) == 0);
	RGBColor c;
	use(g);
	GetCPixel(0, 0, &c);
	CHECK(c.red == (*pm->pmTable)->ctTable[0].rgb.red);

	// SetCPixel and GetCPixel go through the table, the bytes hold the index
	RGBColor k = {0, 0, 0}, w = {0xFFFF, 0xFFFF, 0xFFFF};
	SetCPixel(5, 3, &k);
	CHECK(idx(g, 5, 3) == black);
	CHECK(idx(g, 4, 3) == 0 && idx(g, 6, 3) == 0);
	GetCPixel(5, 3, &c);
	CHECK(c.red == 0 && c.green == 0 && c.blue == 0);
	SetCPixel(5, 3, &w);
	CHECK(idx(g, 5, 3) == white);
	DisposeGWorld(g);
}

static void testFill(void)
{
	GWorldPtr g = mk(37, 16);
	findBlackWhite(g);
	Pattern blk, wht;
	GetQDGlobalsBlack(&blk);
	GetQDGlobalsWhite(&wht);
	fillIdx(g, white);
	Rect r = {2, 3, 5, 9};      // 6 wide, 3 tall, crossing byte boundaries at every depth
	paintWith(g, &blk, patCopy, &r);
	int bad = 0;
	for (int y = 0; y < 16; y++)
		for (int x = 0; x < 16; x++) {
			Boolean in = y >= 2 && y < 5 && x >= 3 && x < 9;
			if (idx(g, x, y) != (in ? black : white)) bad++;
		}
	CHECK(bad == 0);

	// a gray pattern (alternating pixels) and the pen size
	Pattern gray;
	GetQDGlobalsGray(&gray);
	fillIdx(g, white);
	Rect big = {0, 0, 8, 8};
	paintWith(g, &gray, patCopy, &big);
	int nBlack = 0;
	for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) nBlack += idx(g, x, y) == black;
	CHECK(nBlack == 32);   // half the pixels of the 8 by 8 square
	CHECK(idx(g, 0, 0) != idx(g, 1, 0) && idx(g, 0, 0) != idx(g, 0, 1) && idx(g, 0, 0) == idx(g, 1, 1));

	// a frame and a line
	fillIdx(g, white);
	use(g);
	PenNormal();
	Rect fr = {1, 1, 6, 10};
	FrameRect(&fr);
	CHECK(idx(g, 1, 1) == black && idx(g, 9, 5) == black && idx(g, 5, 3) == white && idx(g, 10, 3) == white);
	MoveTo(0, 12);
	LineTo(12, 12);
	CHECK(idx(g, 0, 12) == black && idx(g, 11, 12) == black && idx(g, 5, 11) == white);

	// drawing outside the pixels changes nothing, and neither does the padding of a row
	fillIdx(g, white);
	Rect out = {10, 30, 30, 60};
	paintWith(g, &blk, patCopy, &out);
	CHECK(idx(g, 29, 12) == white && idx(g, 30, 12) == black && idx(g, 36, 15) == black);
	DisposeGWorld(g);
}

// Table 3-1 of Imaging With QuickDraw on black and white: the result for a destination of d and a pattern of p (1 is black)
static int expectPat(short mode, int d, int p)
{
	switch (mode) {
		case patCopy: return p;
		case patOr: return d | p;
		case patXor: return d ^ p;
		case patBic: return d & !p;
		case notPatCopy: return !p;
		case notPatOr: return d | !p;
		case notPatXor: return d ^ !p;
		case notPatBic: return d & p;
	}
	return -1;
}

static int expectSrc(short mode, int d, int s)
{
	switch (mode) {
		case srcCopy: return s;
		case srcOr: return d | s;
		case srcXor: return d ^ s;
		case srcBic: return d & !s;
		case notSrcCopy: return !s;
		case notSrcOr: return d | !s;
		case notSrcXor: return d ^ !s;
		case notSrcBic: return d & s;
	}
	return -1;
}

static void testModes(void)
{
	GWorldPtr g = mk(16, 16), src = mk(16, 16);
	findBlackWhite(g);
	Pattern pats[2];
	GetQDGlobalsWhite(&pats[0]);
	GetQDGlobalsBlack(&pats[1]);
	static const short pmodes[] = {patCopy, patOr, patXor, patBic, notPatCopy, notPatOr, notPatXor, notPatBic};
	Rect r = {0, 0, 4, 9};
	for (unsigned m = 0; m < 8; m++)
		for (int d = 0; d < 2; d++)
			for (int p = 0; p < 2; p++) {
				fillIdx(g, d ? black : white);
				paintWith(g, &pats[p], pmodes[m], &r);
				int got = idx(g, 4, 1) == black, edge = idx(g, 9, 1) == (d ? black : white);
				if (got != expectPat(pmodes[m], d, p) || !edge) {
					printf("FAIL: pen mode %d on %d with pattern %d gives %d\n", pmodes[m], d, p, got);
					failures++;
				}
			}
	static const short smodes[] = {srcCopy, srcOr, srcXor, srcBic, notSrcCopy, notSrcOr, notSrcXor, notSrcBic};
	Rect sr = {0, 0, 4, 9}, dr = {2, 3, 6, 12};
	for (unsigned m = 0; m < 8; m++)
		for (int d = 0; d < 2; d++)
			for (int s = 0; s < 2; s++) {
				fillIdx(g, d ? black : white);
				fillIdx(src, s ? black : white);
				use(g);
				CopyBits((BitMap *) *GetGWorldPixMap(src), (BitMap *) *GetGWorldPixMap(g), &sr, &dr, smodes[m], NULL);
				int got = idx(g, 7, 4) == black, edge = idx(g, 12, 4) == (d ? black : white);
				if (got != expectSrc(smodes[m], d, s) || !edge) {
					printf("FAIL: CopyBits mode %d of %d onto %d gives %d (depth %d)\n", smodes[m], s, d, got, depth);
					failures++;
				}
			}
	DisposeGWorld(g);
	DisposeGWorld(src);
}

static void testCopyBetweenDepths(void)
{
	// a 32-bit world's black and white copy to this depth as black and white, and back
	GWorldPtr g = mk(16, 16), big = NULL;
	Rect r = {0, 0, 16, 16};
	CHECK(NewGWorld(&big, 32, &r, NULL, NULL, 0) == noErr);
	LockPixels(GetGWorldPixMap(big));
	findBlackWhite(g);
	use(big);
	RGBColor k = {0, 0, 0}, w = {0xFFFF, 0xFFFF, 0xFFFF};
	for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) SetCPixel((short) x, (short) y, (x < 8) ? &k : &w);
	use(g);
	CopyBits((BitMap *) *GetGWorldPixMap(big), (BitMap *) *GetGWorldPixMap(g), &r, &r, srcCopy, NULL);
	CHECK(idx(g, 2, 2) == black && idx(g, 12, 2) == white);
	// and this depth back to 32 bits
	fillIdx(g, white);
	setIdx(g, 1, 1, black);
	use(big);
	CopyBits((BitMap *) *GetGWorldPixMap(g), (BitMap *) *GetGWorldPixMap(big), &r, &r, srcCopy, NULL);
	RGBColor c;
	GetCPixel(1, 1, &c);
	CHECK(c.red == 0 && c.green == 0 && c.blue == 0);
	GetCPixel(2, 1, &c);
	CHECK(c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF);
	DisposeGWorld(g);
	DisposeGWorld(big);
}

static void testText(void)
{
	GWorldPtr g = mk(64, 24);
	findBlackWhite(g);
	for (int y = 0; y < 24; y++) for (int x = 0; x < 64; x++) setIdx(g, x, y, white);
	use(g);
	PenNormal();
	TextFont(0);
	TextSize(12);
	MoveTo(4, 16);
	DrawString((ConstStr255Param) "\x02Hi");
	int n = 0;
	for (int y = 0; y < 24; y++) for (int x = 0; x < 64; x++) n += idx(g, x, y) == black;
	CHECK(n > 8);
	DisposeGWorld(g);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	CGrafPtr savedPort; GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	static const int depths[] = {1, 2, 4};
	for (unsigned i = 0; i < 3; i++) {
		depth = depths[i];
		testWorld();
		testFill();
		testModes();
		testCopyBetweenDepths();
		testText();
	}
	GWorldPtr bad = NULL;
	Rect r = {0, 0, 8, 8};
	depth = 3;
	CHECK(NewGWorld(&bad, 3, &r, NULL, NULL, 0) == cDepthErr && bad == NULL);
	SetGWorld(savedPort, savedDevice);
	if (failures) { printf("%d failure(s)\n", failures); return 1; }
	printf("PASS qd_indexed_depths\n");
	return 0;
}

#endif
