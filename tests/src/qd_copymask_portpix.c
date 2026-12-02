// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): CopyBits between bit maps and pixel maps of the caller (1-bit BitMaps, which
// take the foreground and background colors, and 2-bit and 8-bit pixel maps with color tables), CopyMask (copies where
// the mask has black pixels), CopyDeepMask (the mask darkness is the weight of the source, the region limits the
// copy), StdBits, SetPortPix (the port draws into the pixel map, and GetPortPixMap returns it) and the port accessors
// SetPortOpColor, SetPortTextMode, GetPortPenVisibility, IsValidPort, IsPortClipRegionEmpty,
// IsPortVisibleRegionEmpty and SectRegionWithPortClipRegion/VisibleRegion. The expected pixels were observed on
// macOS 10.14.4 (i386), which the behaviors marked QUIRK in QD source come from. Reference: Inside Macintosh, Imaging
// With QuickDraw; QuickDraw Reference (Carbon).
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_copymask_portpix (no 64-bit API)\n");
	return 0;
}
#else

void CopyMask(const BitMap *, const BitMap *, const BitMap *, const Rect *, const Rect *, const Rect *);
void CopyDeepMask(const BitMap *, const BitMap *, const BitMap *, const Rect *, const Rect *, const Rect *, short, RgnHandle);
void StdBits(const BitMap *, const Rect *, const Rect *, short, RgnHandle);
void SetPortPix(PixMapHandle);
short GetPortPenVisibility(CGrafPtr);
void SetPortOpColor(CGrafPtr, const RGBColor *);
void SetPortTextMode(CGrafPtr, short);
Boolean IsValidPort(CGrafPtr);
Boolean IsPortClipRegionEmpty(CGrafPtr);
Boolean IsPortVisibleRegionEmpty(CGrafPtr);
void SectRegionWithPortClipRegion(CGrafPtr, RgnHandle);
void SectRegionWithPortVisibleRegion(CGrafPtr, RgnHandle);

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#define CHECK_PIXEL(actual, expected) do { unsigned long a_ = (actual), e_ = (expected); if (a_ != e_) { printf("FAIL line %d: pixel %08lx, expected %08lx\n", __LINE__, a_, e_); g_failures++; } } while (0)

static unsigned char *base_of(GWorldPtr g) { return (unsigned char *) GetPixBaseAddr(GetGWorldPixMap(g)); }
static long rb_of(GWorldPtr g) { return GetPixRowBytes(GetGWorldPixMap(g)); }
static void put(GWorldPtr g, int x, int y, int r, int gg, int b)
{
	unsigned char *p = base_of(g) + y * rb_of(g) + x * 4;
	p[0] = 255; p[1] = (unsigned char) r; p[2] = (unsigned char) gg; p[3] = (unsigned char) b;
}
static void fill(GWorldPtr g, int r, int gg, int b)
{
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++)
			put(g, x, y, r, gg, b);
}
static unsigned long get(GWorldPtr g, int x, int y)
{
	unsigned char *p = base_of(g) + y * rb_of(g) + x * 4;
	return (unsigned long) p[0] << 24 | (unsigned long) p[1] << 16 | (unsigned long) p[2] << 8 | p[3];
}
static unsigned long argb(int r, int g, int b) { return 0xff000000UL | (unsigned long) r << 16 | (unsigned long) g << 8 | (unsigned long) b; }
static GWorldPtr make_world(void)
{
	GWorldPtr g = NULL;
	Rect r = { 0, 0, 4, 4 };
	CHECK(NewGWorld(&g, 32, &r, NULL, NULL, 0) == noErr);
	LockPixels(GetGWorldPixMap(g));
	return g;
}
static const BitMap *bits_of(GWorldPtr g) { return GetPortBitMapForCopyBits(g); }

// What a world must hold where the source pixel (x, y) of the test image was copied: red 10 + 40x, green 20 + 40y, blue 200
static unsigned long src_pixel(int x, int y) { return argb(10 + 40 * x, 20 + 40 * y, 200); }

static CTabHandle make_ctab(int n, const unsigned short (*rgb)[3])
{
	CTabHandle t = (CTabHandle) NewHandle(8 + 8 * n);
	(**t).ctSeed = 1234;
	(**t).ctFlags = 0;
	(**t).ctSize = (short) (n - 1);
	for (int i = 0; i < n; i++) {
		(**t).ctTable[i].value = (short) i;
		(**t).ctTable[i].rgb.red = rgb[i][0];
		(**t).ctTable[i].rgb.green = rgb[i][1];
		(**t).ctTable[i].rgb.blue = rgb[i][2];
	}
	return t;
}

static void set_pixmap(PixMap *pm, void *addr, int rowBytes, int depth, CTabHandle ct)
{
	memset(pm, 0, sizeof(*pm));
	pm->baseAddr = addr;
	pm->rowBytes = (short) (rowBytes | 0x8000);
	SetRect(&pm->bounds, 0, 0, 4, 4);
	pm->hRes = pm->vRes = 0x480000;
	pm->pixelSize = (short) depth;
	pm->cmpCount = 1;
	pm->cmpSize = (short) depth;
	pm->pmTable = ct;
}

int main(void)
{
	setbuf(stdout, NULL);
	GWorldPtr src = make_world(), dst = make_world();
	Rect all = { 0, 0, 4, 4 };
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++)
			put(src, x, y, 10 + x * 40, 20 + y * 40, 200);
	CGrafPtr savedPort;
	GDHandle savedDevice;
	GetGWorld(&savedPort, &savedDevice);
	SetGWorld(dst, NULL);

	// CopyMask: the source pixels where the mask bits are set (rows 1010, 0101, 1111, 0000)
	unsigned char maskBits[8] = { 0xA0, 0, 0x50, 0, 0xF0, 0, 0x00, 0 };
	BitMap mask;
	mask.baseAddr = (Ptr) maskBits;
	mask.rowBytes = 2;
	mask.bounds = all;
	fill(dst, 1, 2, 3);
	CopyMask(bits_of(src), &mask, bits_of(dst), &all, &all, &all);
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++) {
			int set = (maskBits[y * 2] >> (7 - x)) & 1;
			CHECK(get(dst, x, y) == (set ? src_pixel(x, y) : argb(1, 2, 3)));
		}

	// CopyBits from a plain one-bit BitMap: the one bits take the foreground color, the others the background color
	unsigned char oneBits[8] = { 0xA0, 0, 0x50, 0, 0xF0, 0, 0x00, 0 };
	BitMap one;
	one.baseAddr = (Ptr) oneBits;
	one.rowBytes = 2;
	one.bounds = all;
	RGBColor red = { 0xffff, 0, 0 }, blue = { 0, 0, 0xffff }, black = { 0, 0, 0 }, white = { 0xffff, 0xffff, 0xffff };
	RGBForeColor(&red);
	RGBBackColor(&blue);
	fill(dst, 1, 2, 3);
	CopyBits(&one, bits_of(dst), &all, &all, srcCopy, NULL);
	CHECK(QDError() == noErr);
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++)
			CHECK(get(dst, x, y) == (((oneBits[y * 2] >> (7 - x)) & 1) ? argb(255, 0, 0) : argb(0, 0, 255)));
	RGBForeColor(&black);
	RGBBackColor(&white);
	CopyBits(&one, bits_of(dst), &all, &all, srcCopy, NULL);
	CHECK(get(dst, 0, 0) == argb(0, 0, 0) && get(dst, 1, 0) == argb(255, 255, 255));

	// CopyBits from pixel maps of the caller with a color table: 8 bits per pixel and 2 bits per pixel
	static const unsigned short colors[4][3] = { { 0xffff, 0, 0 }, { 0, 0xffff, 0 }, { 0, 0, 0xffff }, { 0x8080, 0x8080, 0x8080 } };
	static const unsigned long expect[4] = { 0xffff0000UL, 0xff00ff00UL, 0xff0000ffUL, 0xff808080UL };
	unsigned char eight[16];
	for (int i = 0; i < 16; i++)
		eight[i] = (unsigned char) (i & 3);
	PixMap pm8;
	set_pixmap(&pm8, eight, 4, 8, make_ctab(4, colors));
	fill(dst, 1, 2, 3);
	CopyBits((const BitMap *) &pm8, bits_of(dst), &all, &all, srcCopy, NULL);
	for (int y = 0; y < 4; y++)
		for (int x = 0; x < 4; x++)
			CHECK(get(dst, x, y) == expect[x]);
	unsigned char two[8] = { 0x1B, 0, 0xE4, 0, 0x00, 0, 0xFF, 0 };
	PixMap pm2;
	set_pixmap(&pm2, two, 2, 2, make_ctab(4, colors));
	CopyBits((const BitMap *) &pm2, bits_of(dst), &all, &all, srcCopy, NULL);
	CHECK(get(dst, 0, 0) == expect[0] && get(dst, 3, 0) == expect[3]);
	CHECK(get(dst, 0, 1) == expect[3] && get(dst, 3, 1) == expect[0]);
	CHECK(get(dst, 2, 2) == expect[0] && get(dst, 2, 3) == expect[3]);

	// CopyBits into a plain one-bit BitMap: a black pixel is a one bit
	{
		unsigned char out[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
		BitMap target;
		target.baseAddr = (Ptr) out;
		target.rowBytes = 2;
		target.bounds = all;
		for (int y = 0; y < 4; y++)
			for (int x = 0; x < 4; x++)
				put(src, x, y, (x & 1) ? 255 : 0, (x & 1) ? 255 : 0, (x & 1) ? 255 : 0);
		RGBForeColor(&black);
		RGBBackColor(&white);
		CopyBits(bits_of(src), &target, &all, &all, srcCopy, NULL);
		CHECK(out[0] == 0xA0 && out[2] == 0xA0 && out[4] == 0xA0 && out[6] == 0xA0);
		for (int y = 0; y < 4; y++)
			for (int x = 0; x < 4; x++)
				put(src, x, y, 10 + x * 40, 20 + y * 40, 200);
	}

	// CopyDeepMask: a mask of 8 bits per pixel with a gray ramp color table (index 0 white, 255 black, the table
	// of resource 40) weighs the source pixel by its darkness: 0 leaves the destination, 255 copies the source
	unsigned char gray[16];
	for (int i = 0; i < 16; i++)
		gray[i] = (unsigned char) ((i & 3) * 0x55);
	PixMap pmg;
	set_pixmap(&pmg, gray, 4, 8, GetCTable(40));
	fill(dst, 100, 100, 100);
	CopyDeepMask(bits_of(src), (const BitMap *) &pmg, bits_of(dst), &all, &all, &all, srcCopy, NULL);
	CHECK(get(dst, 0, 0) == argb(100, 100, 100));
	CHECK_PIXEL(get(dst, 1, 0), 0xff534985UL);
	CHECK_PIXEL(get(dst, 2, 3), 0xff5d7ea6UL);
	CHECK_PIXEL(get(dst, 3, 2), 0xff8264c8UL);
	// with a mask of one bit it is CopyMask; the region limits it, in destination coordinates
	fill(dst, 100, 100, 100);
	CopyDeepMask(bits_of(src), &mask, bits_of(dst), &all, &all, &all, srcCopy, NULL);
	CHECK(get(dst, 0, 0) == src_pixel(0, 0) && get(dst, 1, 0) == argb(100, 100, 100) && get(dst, 2, 2) == src_pixel(2, 2));
	{
		RgnHandle rgn = NewRgn();
		Rect inner = { 1, 1, 3, 3 };
		RectRgn(rgn, &inner);
		fill(dst, 100, 100, 100);
		CopyDeepMask(bits_of(src), &mask, bits_of(dst), &all, &all, &all, srcCopy, rgn);
		CHECK(get(dst, 0, 0) == argb(100, 100, 100));
		CHECK(get(dst, 1, 1) == src_pixel(1, 1));
		CHECK(get(dst, 2, 2) == src_pixel(2, 2));
		CHECK(get(dst, 3, 3) == argb(100, 100, 100));
		DisposeRgn(rgn);
	}

	// StdBits copies into the current port like CopyBits
	fill(dst, 1, 2, 3);
	StdBits(bits_of(src), &all, &all, srcCopy, NULL);
	CHECK(get(dst, 1, 1) == src_pixel(1, 1));

	// SetPortPix: the port draws into the memory of the pixel map, whose handle GetPortPixMap returns, and its rectangle stays
	{
		GWorldPtr g = make_world();
		unsigned char own[64];
		memset(own, 0, sizeof(own));
		PixMapHandle pm = NewPixMap();
		PixMapPtr p = *pm;
		p->baseAddr = (Ptr) own;
		p->rowBytes = (short) (16 | 0x8000);
		SetRect(&p->bounds, 0, 0, 4, 4);
		p->pixelSize = 32;
		p->cmpCount = 3;
		p->cmpSize = 8;
		p->pixelType = 16;
		p->hRes = p->vRes = 0x480000;
		SetGWorld(g, NULL);
		SetPortPix(pm);
		CHECK(GetPortPixMap(g) == pm);
		CHECK(GetPixBaseAddr(GetPortPixMap(g)) == (Ptr) own);
		RGBForeColor(&red);
		PaintRect(&all);
		CHECK(own[0] == 0xff && own[1] == 0xff && own[2] == 0 && own[3] == 0);
		Rect moved = { 10, 20, 14, 24 }, bounds;
		p->bounds = moved;
		SetPortPix(pm);
		GetPortBounds(g, &bounds);
		CHECK(bounds.top == 0 && bounds.left == 0 && bounds.bottom == 4 && bounds.right == 4);
		SetGWorld(dst, NULL);
		DisposeGWorld(g);
	}

	// The port accessors
	{
		RGBColor op = { 0x1111, 0x2222, 0x3333 }, got;
		CHECK(IsValidPort(dst));
		SetPortOpColor(dst, &op);
		GetPortOpColor(dst, &got);
		CHECK(got.red == 0x1111 && got.green == 0x2222 && got.blue == 0x3333);
		SetPortTextMode(dst, srcXor);
		CHECK(GetPortTextMode(dst) == srcXor);
		CHECK(GetPortPenVisibility(dst) == 0);
		HidePen();
		CHECK(GetPortPenVisibility(dst) == -1);
		ShowPen();
		CHECK(GetPortPenVisibility(dst) == 0);
		CHECK(!IsPortClipRegionEmpty(dst));
		CHECK(!IsPortVisibleRegionEmpty(dst));
		RgnHandle rgn = NewRgn();
		Rect big = { 0, 0, 100, 100 }, clip = { 1, 1, 3, 3 }, probe;
		RectRgn(rgn, &big);
		ClipRect(&clip);
		SectRegionWithPortClipRegion(dst, rgn);
		GetRegionBounds(rgn, &probe);
		CHECK(probe.top == 1 && probe.left == 1 && probe.bottom == 3 && probe.right == 3);
		Rect none = { 2, 2, 2, 2 };
		ClipRect(&none);
		CHECK(IsPortClipRegionEmpty(dst));
		RectRgn(rgn, &big);
		SectRegionWithPortVisibleRegion(dst, rgn);
		GetRegionBounds(rgn, &probe);
		CHECK(probe.top == 0 && probe.left == 0 && probe.bottom == 4 && probe.right == 4);
		DisposeRgn(rgn);
	}

	SetGWorld(savedPort, savedDevice);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS qd_copymask_portpix\n");
	return 0;
}

#endif
