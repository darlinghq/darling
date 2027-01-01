// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): CopyBits and the other calls that take a BitMap accept the portBits field of a color
// port, and a BitMap of the program's own that has a pixel map handle in baseAddr and the two high bits of rowBytes set; both
// mean the pixel map that the handle names. Contract: Inside Macintosh: Imaging With QuickDraw, CGrafPort (portPixMap and
// portVersion hold the handle and the 0xC000 flag in the place of the baseAddr and rowBytes of a BitMap) and CopyBits.
// i386 and ppc only. Build: guest-cc.sh -a i386 -t 10.9 -o t qd_copybits_port_bits.c -framework Carbon -Wl,-sdk_version,10.5
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %d: %s (depth %d)\n", __LINE__, #c, depth); failures++; } } while (0)

#ifdef __LP64__
int main(void) { printf("PASS qd_copybits_port_bits (no 64-bit API)\n"); return 0; }
#else

static int depth;
// The portBits field of a port record: the device number (2 bytes) comes first
#define PORT_BITS(g) ((const BitMap *) ((const char *) (g) + 2))
static const RGBColor kRed = { 0xFFFF, 0, 0 }, kBlue = { 0, 0, 0xFFFF }, kWhite = { 0xFFFF, 0xFFFF, 0xFFFF };

static GWorldPtr mk(int w, int h)
{
	GWorldPtr g = NULL;
	Rect r = { 0, 0, (short) h, (short) w };
	if (NewGWorld(&g, (short) depth, &r, NULL, NULL, 0) != noErr || !g) { printf("FAIL: NewGWorld(%d)\n", depth); exit(2); }
	LockPixels(GetGWorldPixMap(g));
	return g;
}

static void fill(GWorldPtr g, const Rect *r, const RGBColor *c)
{
	CGrafPtr port; GDHandle dev;
	GetGWorld(&port, &dev);
	SetGWorld(g, NULL);
	RGBForeColor(c);
	PaintRect(r);
	SetGWorld(port, dev);
}

static int is(GWorldPtr g, int x, int y, const RGBColor *c)
{
	CGrafPtr port; GDHandle dev;
	RGBColor got;
	GetGWorld(&port, &dev);
	SetGWorld(g, NULL);
	GetCPixel((short) x, (short) y, &got);
	SetGWorld(port, dev);
	return abs((int) got.red - c->red) < 0x2000 && abs((int) got.green - c->green) < 0x2000 && abs((int) got.blue - c->blue) < 0x2000;
}

// A source with a red left half and a blue right half, and a white destination
static void make_pair(GWorldPtr *src, GWorldPtr *dst)
{
	*src = mk(20, 10);
	*dst = mk(20, 10);
	fill(*src, &(Rect) { 0, 0, 10, 10 }, &kRed);
	fill(*src, &(Rect) { 0, 10, 10, 20 }, &kBlue);
	fill(*dst, &(Rect) { 0, 0, 10, 20 }, &kWhite);
}

static void check_copied(GWorldPtr dst)
{
	CHECK(is(dst, 2, 2, &kRed));
	CHECK(is(dst, 17, 7, &kBlue));
}

static void test_port_bits_of_both(void)
{
	GWorldPtr src, dst;
	Rect r = { 0, 0, 10, 20 };
	make_pair(&src, &dst);
	CGrafPtr port; GDHandle dev;
	GetGWorld(&port, &dev);
	SetGWorld(dst, NULL);
	CopyBits(PORT_BITS(src), PORT_BITS(dst), &r, &r, srcCopy, NULL);
	SetGWorld(port, dev);
	CHECK(QDError() == noErr);
	check_copied(dst);
	DisposeGWorld(src);
	DisposeGWorld(dst);
}

// The program's own BitMap: the handle of the pixel map in baseAddr and rowBytes with the two high bits set. Only the two high
// bits count (quirk_only_the_two_high_bits_count), so a rowBytes that is all ones (a color component, say) names the handle too.
static void test_own_bitmap_with_handle(void)
{
	static const unsigned short flags[] = { 0xC000, 0xFFFF, 0xC001 };
	for (unsigned i = 0; i < sizeof(flags) / sizeof(flags[0]); i++) {
		GWorldPtr src, dst;
		Rect r = { 0, 0, 10, 20 };
		BitMap bm;
		memset(&bm, 0, sizeof(bm));
		make_pair(&src, &dst);
		bm.baseAddr = (Ptr) GetGWorldPixMap(src);
		bm.rowBytes = (short) flags[i];
		CGrafPtr port; GDHandle dev;
		GetGWorld(&port, &dev);
		SetGWorld(dst, NULL);
		CopyBits(&bm, GetPortBitMapForCopyBits(dst), &r, &r, srcCopy, NULL);
		SetGWorld(port, dev);
		CHECK(QDError() == noErr);
		check_copied(dst);
		DisposeGWorld(src);
		DisposeGWorld(dst);
	}
}

// A pixel map handle that is not a port's: the BitMap names the pixel map the program made
static void test_own_pixmap_handle(void)
{
	GWorldPtr dst = mk(20, 10);
	Rect r = { 0, 0, 10, 20 };
	PixMapHandle pm = NewPixMap();
	enum { kW = 20, kH = 10 };
	unsigned char *pixels = calloc(kW * kH, 4);

	if (!pm || !pixels) { printf("FAIL: NewPixMap\n"); exit(2); }
	for (int i = 0; i < kW * kH; i++) { pixels[4 * i + 1] = 0xFF; pixels[4 * i + 2] = 0; pixels[4 * i + 3] = 0; }  // red
	(*pm)->baseAddr = (Ptr) pixels;
	(*pm)->rowBytes = (short) (0x8000 | (kW * 4));
	(*pm)->bounds = r;
	(*pm)->pmVersion = 0;
	(*pm)->packType = 0;
	(*pm)->hRes = (*pm)->vRes = 72 << 16;
	(*pm)->pixelType = 16;
	(*pm)->pixelSize = 32;
	(*pm)->cmpCount = 3;
	(*pm)->cmpSize = 8;
	BitMap bm;
	memset(&bm, 0, sizeof(bm));
	bm.baseAddr = (Ptr) pm;
	bm.rowBytes = (short) 0xC000;
	fill(dst, &r, &kWhite);
	CGrafPtr port; GDHandle dev;
	GetGWorld(&port, &dev);
	SetGWorld(dst, NULL);
	CopyBits(&bm, GetPortBitMapForCopyBits(dst), &r, &r, srcCopy, NULL);
	SetGWorld(port, dev);
	CHECK(QDError() == noErr);
	CHECK(is(dst, 5, 5, &kRed));
	DisposePixMap(pm);
	free(pixels);
	DisposeGWorld(dst);
}

// CopyBits into a copy of the record of the current port's pixel map is one into the port: its clipping region applies. When another port is
// current, no clipping region does.
static void quirk_copy_of_the_pixel_map(void)
{
	for (int other = 0; other < 2; other++) {
		GWorldPtr src, dst, third = mk(20, 10);
		Rect r = { 0, 0, 10, 20 }, left = { 0, 0, 10, 10 };
		CGrafPtr port; GDHandle dev;
		make_pair(&src, &dst);
		fill(src, &r, &kRed);
		PixMap copy = **GetGWorldPixMap(dst);
		GetGWorld(&port, &dev);
		SetGWorld(dst, NULL);
		ClipRect(&left);
		SetGWorld(other ? third : dst, NULL);
		CopyBits(GetPortBitMapForCopyBits(src), (const BitMap *) &copy, &r, &r, srcCopy, NULL);
		SetGWorld(dst, NULL);
		ClipRect(&r);
		SetGWorld(port, dev);
		CHECK(is(dst, 5, 5, &kRed));
		CHECK(is(dst, 15, 5, other ? &kRed : &kWhite));
		DisposeGWorld(src);
		DisposeGWorld(dst);
		DisposeGWorld(third);
	}
}

// The portBits of a color port holds the handle of the pixel map it draws into. When that is a map the program made, the copy is
// still one into the current port, clipped to its clipping region (Imaging With QuickDraw, "CopyBits").
static void test_handle_of_a_map_of_the_program(void)
{
	for (int other = 0; other < 2; other++) {
		GWorldPtr src, dst, third = mk(20, 10);
		Rect r = { 0, 0, 10, 20 }, left = { 0, 0, 10, 10 };
		CGrafPtr port; GDHandle dev;
		BitMap bits;
		make_pair(&src, &dst);
		fill(src, &r, &kRed);
		PixMapHandle own = NewPixMap();
		CTabHandle table = (*own)->pmTable;
		**own = **GetGWorldPixMap(dst);
		memset(&bits, 0, sizeof(bits));
		bits.baseAddr = (Ptr) own;
		bits.rowBytes = (short) 0xC000;
		GetGWorld(&port, &dev);
		SetGWorld(dst, NULL);
		ClipRect(&left);
		SetGWorld(other ? third : dst, NULL);
		CopyBits(GetPortBitMapForCopyBits(src), &bits, &r, &r, srcCopy, NULL);
		SetGWorld(dst, NULL);
		ClipRect(&r);
		SetGWorld(port, dev);
		CHECK(is(dst, 5, 5, &kRed));
		CHECK(is(dst, 15, 5, other ? &kRed : &kWhite));
		(*own)->pmTable = table;
		DisposePixMap(own);
		DisposeGWorld(src);
		DisposeGWorld(dst);
		DisposeGWorld(third);
	}
}

// A handle that names nothing is an error, not a crash
static void test_empty_handle(void)
{
	GWorldPtr dst = mk(20, 10);
	Rect r = { 0, 0, 10, 20 };
	PixMapHandle pm = NewPixMap();
	BitMap bm;

	memset(&bm, 0, sizeof(bm));
	bm.baseAddr = (Ptr) pm;
	bm.rowBytes = (short) 0xC000;
	DisposeHandle((Handle) (*pm)->pmTable);
	(*pm)->pmTable = NULL;
	(*pm)->baseAddr = NULL;
	CGrafPtr port; GDHandle dev;
	GetGWorld(&port, &dev);
	SetGWorld(dst, NULL);
	CopyBits(&bm, GetPortBitMapForCopyBits(dst), &r, &r, srcCopy, NULL);
	SetGWorld(port, dev);
	CHECK(QDError() != noErr);
	DisposePixMap(pm);
	DisposeGWorld(dst);
}

int main(void)
{
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	setvbuf(stdout, NULL, _IONBF, 0);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	static const int depths[] = { 8, 32 };
	for (unsigned i = 0; i < sizeof(depths) / sizeof(depths[0]); i++) {
		depth = depths[i];
		test_port_bits_of_both();
		test_own_bitmap_with_handle();
		test_own_pixmap_handle();
		test_empty_handle();
		quirk_copy_of_the_pixel_map();
		test_handle_of_a_map_of_the_program();
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
#endif
