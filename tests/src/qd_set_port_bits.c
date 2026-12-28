// Copyright (C) 2026 Lubos Dolezel
//
// SetPortBits makes a GrafPort that the program opened draw into the program's bit image (Inside Macintosh: Imaging With QuickDraw,
// "SetPortBits"): the usual way to make a mask for CopyMask. The screen's pixels are not drawn into, and CopyMask with the mask made
// this way copies where the mask is black only. 32-bit only.
#include <QD/QD.h>
#include <CarbonCore/MacMemory.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASSED (GrafPort bit images: 32-bit only)\n");
	return 0;
}
#else

void OpenPort(GrafPtr);
void ClosePort(GrafPtr);
void SetPort(GrafPtr);
void SetPortBits(const BitMap *);
void SetGWorld(CGrafPtr, GDHandle);
void EraseRect(const Rect *);
void PaintRect(const Rect *);
void GetCPixel(short, short, RGBColor *);
const BitMap *GetPortBitMapForCopyBits(CGrafPtr);
void CopyMask(const BitMap *, const BitMap *, const BitMap *, const Rect *, const Rect *, const Rect *);

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s\n", __LINE__, #c); g_failures++; } } while (0)
enum { W = 64, H = 32, ROW = 8 };

static int bit(const unsigned char bits[H][ROW], int x, int y) { return (bits[y][x / 8] >> (7 - x % 8)) & 1; }

static int inside(const Rect *r, int x, int y) { return x >= r->left && x < r->right && y >= r->top && y < r->bottom; }

int main(void)
{
	static unsigned char mask[H][ROW];
	static long long record[128]; // room for a GrafPort
	Rect all, spot;
	SetRect(&all, 0, 0, W, H);
	SetRect(&spot, 16, 8, 40, 24);

	GWorldPtr source = NULL, target = NULL;
	CHECK(NewGWorld(&source, 32, &all, NULL, NULL, 0) == noErr);
	CHECK(NewGWorld(&target, 32, &all, NULL, NULL, 0) == noErr);
	if (!source || !target)
		return 1;
	SetGWorld(source, NULL);
	PaintRect(&all); // black everywhere
	SetGWorld(target, NULL);
	EraseRect(&all); // white everywhere

	memset(mask, 0xAA, sizeof(mask));
	BitMap bits = { (Ptr) mask, ROW, all };
	OpenPort((GrafPtr) record);
	SetPortBits(&bits);
	EraseRect(&all);
	PaintRect(&spot);
	int wrong = 0;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			wrong += bit(mask, x, y) != inside(&spot, x, y);
	CHECK(wrong == 0);

	SetGWorld(target, NULL);
	CopyMask(GetPortBitMapForCopyBits(source), &bits, GetPortBitMapForCopyBits(target), &all, &all, &all);
	wrong = 0;
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			RGBColor c;
			GetCPixel(x, y, &c);
			wrong += (c.red == 0 && c.green == 0 && c.blue == 0) != inside(&spot, x, y);
		}
	CHECK(wrong == 0);

	ClosePort((GrafPtr) record);
	DisposeGWorld(source);
	DisposeGWorld(target);
	if (g_failures)
		return 1;
	printf("PASSED (qd_set_port_bits)\n");
	return 0;
}
#endif
