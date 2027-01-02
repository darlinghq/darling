// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): pixel patterns. NewPixPat, MakeRGBPat, CopyPixPat, DisposePixPat, PenPixPat,
// BackPixPat, FillCRect, FillCRgn, FillCPoly, the pixel pattern accessors of a port and pixel patterns of the three types (bit
// pattern, pixel map, RGB color) drawn into a 32-bit offscreen world. The expected records and pixels were observed on
// macOS 10.14.4 (i386); the behaviors that the documentation does not state are marked QUIRK in the QD sources.
// Reference: Inside Macintosh: Imaging With QuickDraw ("Pixel Patterns"); QuickDraw Reference (Carbon).
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_pixel_patterns (no 64-bit API)\n");
	return 0;
}
#else

#pragma pack(push, 2)
typedef struct TPixPat { short patType; Handle patMap; Handle patData; Handle patXData; short patXValid; Handle patXMap; unsigned char pat1Data[8]; } TPixPat, **TPPH;
#pragma pack(pop)
TPPH NewPixPat_(void) __asm("_NewPixPat");
void DisposePixPat_(TPPH) __asm("_DisposePixPat");
void MakeRGBPat_(TPPH, const RGBColor *) __asm("_MakeRGBPat");
void CopyPixPat_(TPPH, TPPH) __asm("_CopyPixPat");
void PenPixPat_(TPPH) __asm("_PenPixPat");
void BackPixPat_(TPPH) __asm("_BackPixPat");
void FillCRect_(const Rect *, TPPH) __asm("_FillCRect");
void FillCPoly_(PolyHandle, TPPH) __asm("_FillCPoly");
void FillCRgn_(RgnHandle, TPPH) __asm("_FillCRgn");
TPPH GetPortPenPixPat_(CGrafPtr, TPPH) __asm("_GetPortPenPixPat");
TPPH GetPortBackPixPat_(CGrafPtr, TPPH) __asm("_GetPortBackPixPat");
TPPH GetPortFillPixPat_(CGrafPtr, TPPH) __asm("_GetPortFillPixPat");
void SetPortPenPixPat_(CGrafPtr, TPPH) __asm("_SetPortPenPixPat");
void SetPortBackPixPat_(CGrafPtr, TPPH) __asm("_SetPortBackPixPat");
void SetPortFillPixPat_(CGrafPtr, TPPH) __asm("_SetPortFillPixPat");
TPPH GetPixPat_(short) __asm("_GetPixPat");

static int g_failures;
static PixMap *pmap(TPPH h) { return *(PixMap **) (*h)->patMap; }
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static GWorldPtr g_world;
static long rb(GWorldPtr g) { return GetPixRowBytes(GetGWorldPixMap(g)); }
static unsigned char *base(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static void fill(GWorldPtr g, int n, int r, int gg, int b)
{
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++) {
			unsigned char *p = base(g) + y * rb(g) + x * 4;
			p[0] = 255; p[1] = (unsigned char) r; p[2] = (unsigned char) gg; p[3] = (unsigned char) b;
		}
}
static unsigned long px(GWorldPtr g, int x, int y)
{
	unsigned char *p = base(g) + y * rb(g) + x * 4;
	return (unsigned long) p[1] << 16 | (unsigned long) p[2] << 8 | p[3];
}
// every pixel of the n by n area equals v
static void all_equal(int line, const char *what, GWorldPtr g, int n, unsigned long v)
{
	for (int y = 0; y < n; y++)
		for (int x = 0; x < n; x++)
			if (px(g, x, y) != v) {
				printf("FAIL line %d: %s: pixel %d,%d is %06lx, expected %06lx\n", line, what, x, y, px(g, x, y), v);
				g_failures++;
				return;
			}
}
#define ALL(what, g, n, v) all_equal(__LINE__, what, g, n, v)
#define PIX(g, x, y, v) do { if (px(g, x, y) != (v)) { printf("FAIL line %d: pixel %d,%d is %06lx, expected %06lx\n", __LINE__, x, y, px(g, x, y), (unsigned long) (v)); g_failures++; } } while (0)

static GWorldPtr make_world(int n)
{
	GWorldPtr g; Rect r = {0, 0, (short) n, (short) n};
	if (NewGWorld(&g, 32, &r, NULL, NULL, 0) != noErr) { printf("FAIL: NewGWorld\n"); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static void test_records(void)
{
	TPPH pp = NewPixPat_();
	CHECK(pp != NULL);
	if (!pp) return;
	CHECK(GetHandleSize((Handle) pp) == 28);
	CHECK((*pp)->patType == 1);
	CHECK((*pp)->patMap != NULL && (*pp)->patData != NULL && (*pp)->patXData != NULL && (*pp)->patXMap != NULL);
	CHECK((*pp)->patXValid == -1);
	CHECK(GetHandleSize((*pp)->patData) == 8);
	static const unsigned char gray[8] = {0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa};
	CHECK(memcmp((*pp)->pat1Data, gray, 8) == 0);
	{ PixMap *m = pmap(pp);
	  CHECK(GetHandleSize((*pp)->patMap) == 50);
	  CHECK((m->rowBytes & 0xffff) == 0x8020 && m->bounds.bottom == 4 && m->bounds.right == 4 && m->pixelSize == 32 && m->cmpCount == 4 && m->cmpSize == 8);
	  CHECK(m->hRes == 0x480000 && m->pixelType == 16 && m->pixelFormat == 0x20);
	  CHECK(m->pmTable != NULL && (**m->pmTable).ctSize == 1); }
	// MakeRGBPat: an 8 by 8 two-bit pixel map with the color in entry 4 of a five entry table
	RGBColor c = {0x8000, 0x4000, 0xc000};
	MakeRGBPat_(pp, &c);
	CHECK((*pp)->patType == 2);
	{ PixMap *m = pmap(pp);
	  CHECK(GetHandleSize((*pp)->patMap) == 50);
	  CHECK((m->rowBytes & 0xffff) == 2 && m->bounds.top == 0 && m->bounds.left == 0 && m->bounds.bottom == 8 && m->bounds.right == 8);
	  CHECK(m->pixelSize == 2 && m->cmpCount == 1 && m->cmpSize == 2 && m->pixelType == 0);
	  CHECK(m->pmTable != NULL && (**m->pmTable).ctSize == 4);
	  if (m->pmTable) {
		  CTabHandle t = m->pmTable;
		  CHECK((**t).ctTable[0].rgb.red == 0xffff && (**t).ctTable[1].rgb.red == 0);
		  CHECK((**t).ctTable[4].rgb.red == 0x8000 && (**t).ctTable[4].rgb.green == 0x4000 && (**t).ctTable[4].rgb.blue == 0xc000);
	  } }
	CHECK(GetHandleSize((*pp)->patData) == 16);
	{ static const unsigned char dither[16] = {0xbb,0xbb,0x11,0x11,0xbb,0xbb,0x11,0x11,0xbb,0xbb,0x11,0x11,0xbb,0xbb,0x11,0x11};
	  CHECK(memcmp(*(*pp)->patData, dither, 16) == 0); }
	static const unsigned char alt[8] = {0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55};
	CHECK(memcmp((*pp)->pat1Data, alt, 8) == 0);
	// CopyPixPat copies the records into other handles
	TPPH cp = NewPixPat_();
	CopyPixPat_(pp, cp);
	CHECK((*cp)->patType == 2);
	CHECK((*cp)->patMap != (*pp)->patMap && (*cp)->patData != (*pp)->patData);
	{ CTabHandle t = pmap(cp)->pmTable; CHECK(t && (**t).ctTable[4].rgb.blue == 0xc000); }
	// NULL arguments are ignored
	MakeRGBPat_(NULL, &c); CopyPixPat_(NULL, cp); CopyPixPat_(cp, NULL); DisposePixPat_(NULL);
	CHECK(GetPixPat_(12345) == NULL);
	// QUIRK: a pixel pattern that is not there leaves ResError at noErr, also after a call that left resNotFound (see GetPixPat in QDPixPat.c);
	// observed on macOS 10.14.4 and 26.7.3. A resource lookup that does fail with resNotFound sets it first: a named resource that is not there.
	// test_quirk_get_pix_pat_missing_leaves_no_error
	{
		CHECK(GetNamedResource('ppat', "\pnot there") == NULL);
		CHECK(ResError() == resNotFound);
		CHECK(GetPixPat_(12345) == NULL);
		CHECK(ResError() == noErr);
	}
	DisposePixPat_(cp);
	DisposePixPat_(pp);
}

static void test_rgb_pen_modes(void)
{
	GWorldPtr g = make_world(4);
	SetGWorld(g, NULL);
	Rect r4 = {0, 0, 4, 4};
	TPPH pp = NewPixPat_();
	RGBColor c = {0x8000, 0x4000, 0xc000}, red = {0xffff, 0, 0}, blue = {0, 0, 0xffff};
	MakeRGBPat_(pp, &c);
	RGBForeColor(&red); RGBBackColor(&blue);
	// QUIRK: PenPixPat and BackPixPat keep the handle that is given (SetPortPenPixPat copies it); it must stay valid
	PenPixPat_(pp);
	fill(g, 4, 1, 2, 3); PaintRect(&r4); ALL("patCopy", g, 4, 0x8040c0);
	// QUIRK: the transfer modes work on inverted values (black is the set bit): patXor gives not(pattern xor destination)
	fill(g, 4, 1, 2, 3); PenMode(10); PaintRect(&r4); ALL("patXor", g, 4, 0x7ebd3c);
	fill(g, 4, 1, 2, 3); PenMode(11); PaintRect(&r4); ALL("patBic", g, 4, 0x7fbf3f);
	fill(g, 4, 1, 2, 3); PenMode(12); PaintRect(&r4); ALL("notPatCopy", g, 4, 0x7fbf3f);
	fill(g, 4, 1, 2, 3); PenMode(9); PaintRect(&r4); ALL("patOr", g, 4, 0x000000);
	fill(g, 4, 1, 2, 3); PenMode(0); PaintRect(&r4); ALL("srcCopy as patCopy", g, 4, 0x8040c0);
	PenMode(8);
	fill(g, 4, 1, 2, 3); FrameRect(&r4);
	PIX(g, 0, 0, 0x8040c0); PIX(g, 3, 2, 0x8040c0); PIX(g, 1, 1, 0x010203); PIX(g, 2, 2, 0x010203);
	fill(g, 4, 1, 2, 3); { RgnHandle rg = NewRgn(); Rect rr = {1, 1, 3, 3}; RectRgn(rg, &rr); PaintRgn(rg); DisposeRgn(rg); }
	PIX(g, 0, 0, 0x010203); PIX(g, 1, 1, 0x8040c0); PIX(g, 2, 2, 0x8040c0); PIX(g, 3, 3, 0x010203);
	// PenPat replaces the pixel pattern by a bit pattern, drawn in the foreground and background colors
	{ Pattern p; memset(&p, 0xAA, 8); p.pat[1] = p.pat[3] = p.pat[5] = p.pat[7] = 0x55; PenPat(&p);
	  fill(g, 4, 1, 2, 3); PaintRect(&r4); PIX(g, 0, 0, 0xff0000); PIX(g, 1, 0, 0x0000ff); PIX(g, 0, 1, 0x0000ff); PIX(g, 1, 1, 0xff0000); }
	// PenNormal brings back the black pattern
	PenNormal(); fill(g, 4, 1, 2, 3); PaintRect(&r4); ALL("PenNormal after PenPixPat", g, 4, 0xff0000);
	// BackPixPat and EraseRect
	BackPixPat_(pp);
	fill(g, 4, 1, 2, 3); EraseRect(&r4); ALL("BackPixPat", g, 4, 0x8040c0);
	{ Pattern w; memset(&w, 0, 8); BackPat(&w); fill(g, 4, 1, 2, 3); EraseRect(&r4); ALL("BackPat after BackPixPat", g, 4, 0x0000ff); }
	DisposePixPat_(pp);
	DisposeGWorld(g);
}

static void test_fill_and_port_accessors(void)
{
	GWorldPtr g = make_world(4);
	SetGWorld(g, NULL);
	PenNormal();
	Rect r4 = {0, 0, 4, 4};
	RGBColor green = {0, 0xffff, 0}, red = {0xffff, 0, 0};
	RGBForeColor(&red);
	TPPH gp = NewPixPat_();
	MakeRGBPat_(gp, &green);
	// the fill pixel pattern of a port that has not filled is a bit pattern (type 0)
	{ TPPH f = NewPixPat_(); CHECK(GetPortFillPixPat_(g, f) == f); CHECK((*f)->patType == 0); DisposePixPat_(f); }
	fill(g, 4, 1, 2, 3); FillCRect_(&r4, gp); ALL("FillCRect", g, 4, 0x00ff00);
	// QUIRK: FillCRect ignores the pen mode (it copies the pattern)
	fill(g, 4, 1, 2, 3); PenMode(10); FillCRect_(&r4, gp); ALL("FillCRect with patXor pen", g, 4, 0x00ff00); PenMode(8);
	{ Rect sub = {1, 1, 3, 3}; fill(g, 4, 1, 2, 3); FillCRect_(&sub, gp); PIX(g, 0, 0, 0x010203); PIX(g, 1, 1, 0x00ff00); PIX(g, 2, 2, 0x00ff00); PIX(g, 3, 3, 0x010203); }
	{ RgnHandle rg = NewRgn(); Rect rr = {1, 0, 3, 2}; RectRgn(rg, &rr); fill(g, 4, 1, 2, 3); FillCRgn_(rg, gp); DisposeRgn(rg);
	  PIX(g, 0, 0, 0x010203); PIX(g, 0, 1, 0x00ff00); PIX(g, 1, 2, 0x00ff00); PIX(g, 2, 1, 0x010203); }
	{ TPPH f = NewPixPat_(); GetPortFillPixPat_(g, f); CHECK((*f)->patType == 2); DisposePixPat_(f); }
	// FillCPoly fills a polygon with a pixel pattern and, like FillCRect, in pattern copy mode whatever the pen mode is; it keeps the pattern as the port's
	// fill pixel pattern. A polygon covers the pixels that the lines of its outline enclose, so a square of 4 points a side fills the 4x4 pixels.
	{ PolyHandle poly = OpenPoly(); MoveTo(0, 0); LineTo(4, 0); LineTo(4, 4); LineTo(0, 4); LineTo(0, 0); ClosePoly(); PenNormal();
	  fill(g, 4, 1, 2, 3); FillCPoly_(poly, gp); ALL("FillCPoly", g, 4, 0x00ff00);
	  fill(g, 4, 1, 2, 3); PenMode(10); FillCPoly_(poly, gp); ALL("FillCPoly with patXor pen", g, 4, 0x00ff00); PenMode(8);
	  { TPPH f = NewPixPat_(); GetPortFillPixPat_(g, f); CHECK((*f)->patType == 2); DisposePixPat_(f); }
	  fill(g, 4, 1, 2, 3); FillCPoly_(NULL, gp); FillCPoly_(poly, NULL); PIX(g, 0, 0, 0x010203); PIX(g, 3, 3, 0x010203);
	  KillPoly(poly); }
	// the accessors return the destination, or nothing without one
	CHECK(GetPortPenPixPat_(g, NULL) == NULL);
	{ TPPH d = NewPixPat_(); CHECK(GetPortPenPixPat_(g, d) == d);
	  // the pen of PenNormal is the all black bit pattern
	  CHECK((*d)->patType == 0); static const unsigned char black[8] = {0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff}; CHECK(memcmp((*d)->pat1Data, black, 8) == 0);
	  CHECK(GetHandleSize((*d)->patData) == 8 && memcmp(*(*d)->patData, black, 8) == 0);
	  { PixMap *m = pmap(d); CHECK((m->rowBytes & 0xffff) == 1 && m->bounds.right == 8 && m->pixelSize == 1); }
	  GetPortBackPixPat_(g, d); CHECK((*d)->patType == 0); static const unsigned char white[8] = {0}; CHECK(memcmp((*d)->pat1Data, white, 8) == 0);
	  DisposePixPat_(d); }
	// PenPat gives a pattern of type 0 that holds the bit pattern
	{ Pattern p; static const unsigned char bits[8] = {0xf0,0xf0,0xf0,0xf0,0x0f,0x0f,0x0f,0x0f}; memcpy(p.pat, bits, 8); PenPat(&p);
	  TPPH d = NewPixPat_(); GetPortPenPixPat_(g, d); CHECK((*d)->patType == 0 && memcmp((*d)->pat1Data, bits, 8) == 0 && memcmp(*(*d)->patData, bits, 8) == 0); DisposePixPat_(d); PenNormal(); }
	// SetPort*PixPat copy the pattern too
	{ TPPH sp = NewPixPat_(); RGBColor yel = {0xffff, 0xffff, 0}; MakeRGBPat_(sp, &yel); SetPortPenPixPat_(g, sp);
	  fill(g, 4, 1, 2, 3); PaintRect(&r4); ALL("SetPortPenPixPat", g, 4, 0xffff00);
	  MakeRGBPat_(sp, &green); fill(g, 4, 1, 2, 3); PaintRect(&r4); ALL("pen unaffected by changing the handle", g, 4, 0xffff00);
	  DisposePixPat_(sp); fill(g, 4, 1, 2, 3); PaintRect(&r4); ALL("pen after disposing the handle", g, 4, 0xffff00);
	  SetPortBackPixPat_(g, gp); fill(g, 4, 1, 2, 3); EraseRect(&r4); ALL("SetPortBackPixPat", g, 4, 0x00ff00);
	  TPPH f = NewPixPat_(); MakeRGBPat_(f, &red); SetPortFillPixPat_(g, f); TPPH d = NewPixPat_(); GetPortFillPixPat_(g, d); CHECK((*d)->patType == 2); DisposePixPat_(d); DisposePixPat_(f); }
	// NULL: nothing happens
	PenPixPat_(NULL); BackPixPat_(NULL); FillCRect_(&r4, NULL); FillCRgn_(NULL, gp); SetPortPenPixPat_(g, NULL);
	DisposePixPat_(gp);
	DisposeGWorld(g);
}

static void test_pixel_map_patterns(void)
{
	GWorldPtr g = make_world(8);
	SetGWorld(g, NULL);
	PenNormal();
	Rect r8 = {0, 0, 8, 8};
	RGBColor red = {0xffff, 0, 0}, blue = {0, 0, 0xffff};
	RGBForeColor(&red); RGBBackColor(&blue);
	// a bit pattern (type 0) is drawn from the data of the pixel map, in the foreground and background colors; the
	// pat1Data field is not what is drawn (QUIRK, probe pp2.c)
	{ TPPH h = NewPixPat_(); (*h)->patType = 0; memset((*h)->pat1Data, 0, 8); (*h)->pat1Data[0] = 0xff;
	  FillCRect_(&r8, h); ALL("type 0 draws patData (zeros)", g, 8, 0x0000ff);
	  SetHandleSize((*h)->patData, 8); unsigned char *d = (unsigned char *) *(*h)->patData; memset(d, 0, 8); d[0] = d[1] = d[2] = d[3] = 0xf0; d[4] = d[5] = d[6] = d[7] = 0x0f;
	  FillCRect_(&r8, h);
	  PIX(g, 0, 0, 0xff0000); PIX(g, 3, 3, 0xff0000); PIX(g, 4, 0, 0x0000ff); PIX(g, 0, 4, 0x0000ff); PIX(g, 4, 4, 0xff0000); PIX(g, 7, 7, 0xff0000);
	  DisposePixPat_(h); }
	// 2 by 2, 32 bits per pixel; the pattern is aligned to the port, not to the rectangle
	TPPH h = NewPixPat_();
	(*h)->patType = 1;
	{ PixMap *m = pmap(h); SetRect(&m->bounds, 0, 0, 2, 2); m->rowBytes = (short) (8 | 0x8000); m->pixelSize = 32; m->cmpCount = 3; m->cmpSize = 8; m->pixelType = 16; m->pixelFormat = 0x20;
	  SetHandleSize((*h)->patData, 16); unsigned char *d = (unsigned char *) *(*h)->patData; static const unsigned char px32[16] = {0xff,0x11,0x22,0x33, 0xff,0x44,0x55,0x66, 0xff,0x77,0x88,0x99, 0xff,0xaa,0xbb,0xcc}; memcpy(d, px32, 16); m->baseAddr = (Ptr) d; }
	fill(g, 8, 1, 2, 3);
	FillCRect_(&r8, h);
	PIX(g, 0, 0, 0x112233); PIX(g, 1, 0, 0x445566); PIX(g, 0, 1, 0x778899); PIX(g, 1, 1, 0xaabbcc); PIX(g, 2, 0, 0x112233); PIX(g, 5, 5, 0xaabbcc);
	{ Rect sub = {1, 3, 5, 7}; fill(g, 8, 1, 2, 3); FillCRect_(&sub, h);
	  PIX(g, 0, 0, 0x010203); PIX(g, 3, 1, 0xaabbcc); PIX(g, 4, 1, 0x778899); PIX(g, 3, 2, 0x445566); PIX(g, 4, 2, 0x112233); PIX(g, 7, 1, 0x010203); PIX(g, 3, 5, 0x010203); }
	// as the pen pattern, with the patXor mode on white: the pattern itself (the destination bits are inverted away)
	PenPixPat_(h);
	{ RGBColor w = {0xffff, 0xffff, 0xffff}; RGBBackColor(&w); }
	{ Rect r4 = {0, 0, 4, 4}; fill(g, 8, 1, 2, 3); EraseRect(&r8); PaintRect(&r4); PIX(g, 0, 0, 0x112233); PIX(g, 3, 3, 0xaabbcc);
	  PenMode(10); EraseRect(&r8); PaintRect(&r4); PIX(g, 0, 0, 0x112233); PIX(g, 1, 1, 0xaabbcc); PenMode(8); }
	PenNormal();
	DisposePixPat_(h);
	// 8 bits per pixel with a color table: the pixel values select the entries
	h = NewPixPat_();
	(*h)->patType = 1;
	{ PixMap *m = pmap(h); SetRect(&m->bounds, 0, 0, 2, 2); m->rowBytes = (short) (2 | 0x8000); m->pixelSize = 8; m->cmpCount = 1; m->cmpSize = 8; m->pixelType = 0; m->pixelFormat = 0;
	  SetHandleSize((*h)->patData, 4); unsigned char *d = (unsigned char *) *(*h)->patData; d[0] = 0; d[1] = 1; d[2] = 2; d[3] = 3; m->baseAddr = (Ptr) d;
	  CTabHandle t = (CTabHandle) NewHandle(8 + 8 * 4); (**t).ctSeed = 777; (**t).ctFlags = 0; (**t).ctSize = 3;
	  static const unsigned short cc[4][3] = {{0xffff,0,0},{0,0xffff,0},{0,0,0xffff},{0x8080,0x8080,0x8080}};
	  for (int i = 0; i < 4; i++) { (**t).ctTable[i].value = (short) i; (**t).ctTable[i].rgb.red = cc[i][0]; (**t).ctTable[i].rgb.green = cc[i][1]; (**t).ctTable[i].rgb.blue = cc[i][2]; }
	  DisposeHandle((Handle) m->pmTable); m->pmTable = t; }
	fill(g, 8, 1, 2, 3); FillCRect_(&r8, h);
	PIX(g, 0, 0, 0xff0000); PIX(g, 1, 0, 0x00ff00); PIX(g, 0, 1, 0x0000ff); PIX(g, 1, 1, 0x808080); PIX(g, 2, 2, 0xff0000);
	DisposePixPat_(h);
	// 1 bit per pixel: bit 1 is entry 1 (black) of the table
	h = NewPixPat_();
	(*h)->patType = 1;
	{ PixMap *m = pmap(h); SetRect(&m->bounds, 0, 0, 8, 8); m->rowBytes = (short) (1 | 0x8000); m->pixelSize = 1; m->cmpCount = 1; m->cmpSize = 1; m->pixelType = 0; m->pixelFormat = 0;
	  SetHandleSize((*h)->patData, 8); unsigned char *d = (unsigned char *) *(*h)->patData; memset(d, 0, 8); d[0] = 0xf0; m->baseAddr = (Ptr) d; }
	fill(g, 8, 1, 2, 3); FillCRect_(&r8, h);
	PIX(g, 0, 0, 0x000000); PIX(g, 3, 0, 0x000000); PIX(g, 4, 0, 0xffffff); PIX(g, 0, 1, 0xffffff);
	DisposePixPat_(h);
	DisposeGWorld(g);
}

int main(void)
{
	setbuf(stdout, NULL);
	CGrafPtr savedPort; GDHandle savedDev; GetGWorld(&savedPort, &savedDev);
	// the records NewPixPat makes were observed with an offscreen world as the current port
	GWorldPtr first = make_world(4);
	SetGWorld(first, NULL);
	test_records();
	test_rgb_pen_modes();
	test_fill_and_port_accessors();
	test_pixel_map_patterns();
	SetGWorld(savedPort, savedDev);
	if (g_failures) { printf("FAIL qd_pixel_patterns: %d failure(s)\n", g_failures); return 1; }
	printf("PASS qd_pixel_patterns\n");
	return 0;
}
#endif
