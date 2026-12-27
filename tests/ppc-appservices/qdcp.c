/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Ports in the program's own storage (OpenPort, OpenCPort, InitPort, InitCPort, ClosePort, CloseCPort): the program's GrafPort or
 * CGrafPort record names the port to SetPort, GetPort, the drawing calls and CopyBits, and the fields the program may read are in
 * the record. Contract: Inside Macintosh: Imaging With QuickDraw, chapters 2 and 4 (the GrafPort and CGrafPort records,
 * OpenPort, OpenCPort, InitPort, ClosePort, CloseCPort). Built for ppc as ppc_qdcp (build.sh) and for the i386 guest with guest-cc;
 * prints a line for each check and a PASS line at the end.
 */
#include <QD/QD.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

static void expect(int ok, const char* format, ...)
{
	va_list args;
	va_start(args, format);
	printf("%s: ", ok ? "ok" : "FAIL");
	vprintf(format, args);
	printf("\n");
	va_end(args);
	if (!ok)
		g_failures++;
}

// the program's storage of a port: the 108 bytes of the record, in memory that is not zeroed
struct Storage {
	unsigned char bytes[160];
};

static unsigned short get16(const unsigned char* p) { unsigned short v; memcpy(&v, p, 2); return v; }
static short gets16(const unsigned char* p) { short v; memcpy(&v, p, 2); return v; }
static void put16(unsigned char* p, short v) { memcpy(p, &v, 2); }

// whether the first pixel of the rectangle's origin differs from a pixel outside it: the rectangle was painted
static int pixel_differs(PixMapHandle pm, short h1, short v1, short h2, short v2)
{
	char* base = GetPixBaseAddr(pm);
	long rowBytes = GetPixRowBytes(pm) & 0x3FFF;
	int bytes = (GetPixDepth(pm) + 7) / 8;
	Rect b;

	GetPixBounds(pm, &b);
	if (base == NULL || bytes < 1)
		return -1;
	return memcmp(base + (long)(v1 - b.top) * rowBytes + (long)(h1 - b.left) * bytes,
		base + (long)(v2 - b.top) * rowBytes + (long)(h2 - b.left) * bytes, bytes) != 0;
}

static void color_port(void)
{
	struct Storage storage;
	CGrafPtr cp = (CGrafPtr) storage.bytes;
	unsigned char* rec = storage.bytes;
	GrafPtr cur = NULL;
	Rect port, r = { 20, 30, 60, 90 };
	RGBColor black = { 0, 0, 0 }, white = { 0xFFFF, 0xFFFF, 0xFFFF };
	Point pen;
	PixMapHandle pm;
	GWorldPtr world = NULL;
	Rect wr = { 0, 0, 100, 120 };

	memset(&storage, 0xA5, sizeof storage);
	OpenCPort(cp);
	GetPort(&cur);
	expect(cur == (GrafPtr) cp, "OpenCPort makes the port in the program's storage current: GetPort gives its address");
	expect((get16(rec + 6) & 0xC000) == 0xC000, "the record of OpenCPort is a CGrafPort (portVersion %04x)", get16(rec + 6));
	memcpy(&port, rec + 16, sizeof port);
	expect(port.right > port.left && port.bottom > port.top && port.left == 0 && port.top == 0,
		"portRect of the record is a rectangle at the origin (%d,%d,%d,%d)", port.top, port.left, port.bottom, port.right);
	{
		Rect pb;
		GetPortBounds(cp, &pb);
		expect(EqualRect(&pb, &port), "GetPortBounds of the record's address is the record's portRect");
	}
	pm = GetPortPixMap(cp);
	{
		PixMapHandle inRecord;
		memcpy(&inRecord, rec + 2, sizeof inRecord);
		expect(pm != NULL && *pm != NULL && inRecord == pm, "portPixMap of the record is the port's pixel map handle");
	}

	// drawing with the record as the port, then copying its pixels to an offscreen world
	expect(NewGWorld(&world, 32, &wr, NULL, NULL, 0) == noErr, "NewGWorld");
	RGBBackColor(&white);
	RGBForeColor(&white);
	PaintRect(&port);
	RGBForeColor(&black);
	PaintRect(&r);
	pm = GetPortPixMap(cp);
	expect(pixel_differs(pm, 40, 50, 100, 70) == 1, "PaintRect into the current port changes the pixels inside the rectangle");
	expect(pixel_differs(pm, 40, 50, 100, 70) != -1, "the port has pixels");

	// the pen: MoveTo moves the port's pen and the record shows it once the port is named again
	MoveTo(11, 22);
	GetPen(&pen);
	expect(pen.h == 11 && pen.v == 22, "GetPen after MoveTo (%d,%d)", pen.h, pen.v);
	GetPort(&cur);
	expect(gets16(rec + 48) == 22 && gets16(rec + 50) == 11, "pnLoc in the record after GetPort: v %d h %d", gets16(rec + 48), gets16(rec + 50));

	// a field written into the record is the port's
	put16(rec + 48, 5);
	put16(rec + 50, 6);
	GetPen(&pen);
	expect(pen.v == 5 && pen.h == 6, "pnLoc written into the record is the port's pen (%d,%d)", pen.h, pen.v);
	put16(rec + 74, 24);
	TextSize(24);
	expect(GetPortTextSize(cp) == 24, "txSize through the record's address");
	put16(rec + 74, 18);
	expect(GetPortTextSize(cp) == 18, "txSize written into the record is the port's");

	// another port, and back
	SetPort((GrafPtr) world);
	GetPort(&cur);
	expect(cur == (GrafPtr) world, "SetPort to a world");
	SetPort((GrafPtr) cp);
	GetPort(&cur);
	expect(cur == (GrafPtr) cp, "SetPort to the program's record, GetPort gives the record");

	// the port as the source of CopyBits: its pixel map names the port
	{
		PixMapHandle wp = GetPortPixMap(world);
		Rect src = { 0, 0, 100, 120 };
		SetPort((GrafPtr) world);
		RGBForeColor(&white);
		PaintRect(&wr);
		SetPort((GrafPtr) cp);
		CopyBits((BitMap*) *GetPortPixMap(cp), (BitMap*) *wp, &src, &wr, srcCopy, NULL);
		expect(pixel_differs(wp, 40, 50, 100, 70) == 1, "CopyBits from the program's port (its pixel map) carries what was painted");
	}

	// InitPort and InitCPort
	InitCPort(cp);
	GetPen(&pen);
	expect(pen.h == 0 && pen.v == 0, "InitCPort puts the pen at the origin");
	expect(GetPortTextSize(cp) == 0, "InitCPort resets txSize");
	GetPort(&cur);
	expect(cur == (GrafPtr) cp, "InitCPort leaves the port current");
	// the kind must match
	ClosePort((GrafPtr) cp);
	GetPort(&cur);
	expect(cur == (GrafPtr) cp, "ClosePort of a CGrafPort does nothing");

	CloseCPort(cp);
	GetPort(&cur);
	expect(cur != (GrafPtr) cp, "CloseCPort: the port is not current any more");
	MoveTo(1, 1); // with no port, nothing happens
	DisposeGWorld(world);
	// OpenCPort again in the same storage, and NULL
	OpenCPort(cp);
	GetPort(&cur);
	expect(cur == (GrafPtr) cp, "OpenCPort in the storage again");
	CloseCPort(cp);
	OpenCPort(NULL);
	CloseCPort(NULL);
	InitCPort(NULL);
	expect(1, "NULL records do not crash");
}

static void gray_port(void)
{
	struct Storage storage;
	GrafPtr gp = (GrafPtr) storage.bytes;
	unsigned char* rec = storage.bytes;
	GrafPtr cur = NULL;
	Rect port, r = { 10, 10, 30, 40 };

	memset(&storage, 0x5A, sizeof storage);
	OpenPort(gp);
	GetPort(&cur);
	expect(cur == gp, "OpenPort makes the port current");
	expect((get16(rec + 6) & 0x8000) == 0, "portBits.rowBytes of an OpenPort record has the high bit clear (%04x)", get16(rec + 6));
	memcpy(&port, rec + 16, sizeof port);
	expect(port.right > port.left && port.bottom > port.top, "portRect is a rectangle (%d,%d,%d,%d)", port.top, port.left, port.bottom, port.right);
	{
		Rect bounds;
		memcpy(&bounds, rec + 8, sizeof bounds);
		expect(EqualRect(&bounds, &port), "portBits.bounds is the port rectangle at the origin");
	}
	{
		GWorldPtr world = NULL;
		Rect wr = { 0, 0, 100, 120 };
		RGBColor white = { 0xFFFF, 0xFFFF, 0xFFFF }, black = { 0, 0, 0 };

		RGBBackColor(&white);
		RGBForeColor(&white);
		PaintRect(&port);
		RGBForeColor(&black);
		PaintRect(&r);
		expect(NewGWorld(&world, 0, &wr, NULL, NULL, 0) == noErr, "NewGWorld");
		SetPort((GrafPtr) world);
		RGBForeColor(&white);
		PaintRect(&wr);
		SetPort(gp);
		// the portBits of the GrafPort record, at offset 2, name the port as the source of CopyBits
		CopyBits((BitMap*) (rec + 2), (BitMap*) *GetPortPixMap(world), &r, &r, srcCopy, NULL);
		expect(pixel_differs(GetPortPixMap(world), 20, 20, 60, 60) == 1,
			"CopyBits from the portBits at offset 2 of an OpenPort record carries what was painted at the depth of the screen");
		DisposeGWorld(world);
	}
	EraseRect(&r);
	expect(1, "drawing into the port");
	InitPort(gp);
	GetPort(&cur);
	expect(cur == gp, "InitPort keeps the port current");
	CloseCPort((CGrafPtr) gp);
	GetPort(&cur);
	expect(cur == gp, "CloseCPort of a GrafPort does nothing");
	ClosePort(gp);
	GetPort(&cur);
	expect(cur != gp, "ClosePort takes the port down");
}

// A program that writes the base address, row size and bounds into the BitMap of its GrafPort record (offset 2, what SetPortBits does)
// makes a BitMap of its own of the port: CopyMask with that BitMap as the mask copies where the program's bits are set (the upper half
// here), also after a call that brings the record up to date (SetPort, GetPort).
static void bits_mask(void)
{
	struct Storage storage;
	GrafPtr gp = (GrafPtr) storage.bytes;
	unsigned char* rec = storage.bytes;
	static unsigned char bits[32 * 4];
	GWorldPtr src = NULL, dst = NULL;
	Rect wr = { 0, 0, 32, 32 };
	RGBColor white = { 0xFFFF, 0xFFFF, 0xFFFF }, black = { 0, 0, 0 };
	Ptr base = (Ptr) bits;
	short rowBytes = 4;
	GrafPtr cur = NULL;

	memset(&storage, 0x5A, sizeof storage);
	memset(bits, 0xFF, 16 * 4);
	memset(bits + 16 * 4, 0, 16 * 4);
	OpenPort(gp);
	memcpy(rec + 2, &base, sizeof base);
	memcpy(rec + 6, &rowBytes, sizeof rowBytes);
	memcpy(rec + 8, &wr, sizeof wr);
	expect(NewGWorld(&src, 0, &wr, NULL, NULL, 0) == noErr, "NewGWorld (source)");
	expect(NewGWorld(&dst, 0, &wr, NULL, NULL, 0) == noErr, "NewGWorld (destination)");
	SetPort((GrafPtr) src);
	RGBForeColor(&black);
	PaintRect(&wr);
	SetPort((GrafPtr) dst);
	RGBForeColor(&white);
	PaintRect(&wr);
	CopyMask((BitMap*) *GetPortPixMap(src), (BitMap*) (rec + 2), (BitMap*) *GetPortPixMap(dst), &wr, &wr, &wr);
	expect(pixel_differs(GetPortPixMap(dst), 5, 5, 5, 20) == 1, "CopyMask with the BitMap written into the GrafPort record copies where its bits are set");
	expect(pixel_differs(GetPortPixMap(dst), 5, 5, 25, 20) == 1 && pixel_differs(GetPortPixMap(dst), 5, 20, 25, 20) == 0,
		"and not where they are clear");
	SetPort(gp);
	GetPort(&cur);
	expect(cur == gp, "SetPort names the record");
	{
		Ptr shown;
		memcpy(&shown, rec + 2, sizeof shown);
		expect(shown == base, "the record keeps the BitMap that the program wrote after the record was brought up to date");
	}
	SetPort((GrafPtr) dst);
	RGBForeColor(&white);
	PaintRect(&wr);
	CopyMask((BitMap*) *GetPortPixMap(src), (BitMap*) (rec + 2), (BitMap*) *GetPortPixMap(dst), &wr, &wr, &wr);
	expect(pixel_differs(GetPortPixMap(dst), 5, 5, 5, 20) == 1, "the BitMap still masks after SetPort");
	DisposeGWorld(src);
	DisposeGWorld(dst);
	ClosePort(gp);
}

// A program that stores a pixel map of its own in the portPixMap field of its CGrafPort record (the offset 2 of Inside Macintosh's record) draws
// into that map's pixels: the port keeps the handle (GetPortPixMap gives it) and takes the map's base address, row size and depth at the
// next call that names the port, also when the program fills them in after it stored the handle.
static void own_pixmap(void)
{
	struct Storage storage;
	CGrafPtr cp = (CGrafPtr) storage.bytes;
	unsigned char* rec = storage.bytes;
	static unsigned char buffer[16 * 64];
	Rect area = { 0, 0, 16, 16 };
	RGBColor black = { 0, 0, 0 };
	PixMapHandle own;
	GrafPtr cur = NULL;

	memset(&storage, 0xA5, sizeof storage);
	memset(buffer, 0xFF, sizeof buffer);
	OpenCPort(cp);
	own = NewPixMap();
	expect(own != NULL, "NewPixMap");
	if (own == NULL)
		return;
	memcpy(rec + 2, &own, sizeof own);
	(*own)->baseAddr = (Ptr) buffer;
	(*own)->rowBytes = (short) (0x8000 | 64);
	(*own)->bounds = area;
	(*own)->pixelSize = 32;
	(*own)->cmpCount = 3;
	(*own)->cmpSize = 8;
	memcpy(rec + 16, &area, sizeof area);
	SetPort((GrafPtr) cp);
	RGBForeColor(&black);
	PaintRect(&area);
	expect(buffer[0] != 0xFF || buffer[1] != 0xFF || buffer[2] != 0xFF, "the port draws into the pixel map stored in portPixMap (%02x %02x %02x %02x)",
		buffer[0], buffer[1], buffer[2], buffer[3]);
	expect(buffer[15 * 64 + 60] != 0xFF || buffer[15 * 64 + 61] != 0xFF, "up to the last pixel of the map");
	expect(GetPortPixMap(cp) == own, "GetPortPixMap gives the program's handle");
	{
		PixMapHandle stored;
		memcpy(&stored, rec + 2, sizeof stored);
		expect(stored == own, "the record still holds the program's handle after the calls");
	}
	GetPort(&cur);
	expect(cur == (GrafPtr) cp, "the port is still the one in the program's storage");
	CloseCPort(cp);
	DisposePixMap(own);
}

// The other way to give the port pixels of the program's own: it edits the port's pixel map in place, through the handle GetPortPixMap gives,
// to name a buffer of its own (base address, row size, bounds, depth). The port draws into it from the next call that names the port.
static void edited_pixmap(void)
{
	struct Storage storage;
	CGrafPtr cp = (CGrafPtr) storage.bytes;
	unsigned char* rec = storage.bytes;
	static unsigned char buffer[16 * 64];
	Rect area = { 0, 0, 16, 16 };
	RGBColor black = { 0, 0, 0 };
	PixMapHandle pm;

	memset(&storage, 0xA5, sizeof storage);
	memset(buffer, 0xFF, sizeof buffer);
	OpenCPort(cp);
	pm = GetPortPixMap(cp);
	(*pm)->baseAddr = (Ptr) buffer;
	(*pm)->rowBytes = (short) (0x8000 | 64);
	(*pm)->bounds = area;
	(*pm)->pixelSize = 32;
	(*pm)->cmpCount = 3;
	(*pm)->cmpSize = 8;
	memcpy(rec + 16, &area, sizeof area);
	SetPort((GrafPtr) cp);
	RGBForeColor(&black);
	PaintRect(&area);
	expect(buffer[0] != 0xFF || buffer[1] != 0xFF || buffer[2] != 0xFF, "a port whose own pixel map was edited draws into the buffer it names (%02x %02x %02x %02x)",
		buffer[0], buffer[1], buffer[2], buffer[3]);
	expect(GetPortPixMap(cp) == pm, "GetPortPixMap still gives the same handle");
	CloseCPort(cp);
}

// Bringing the record up to date writes the fields the port changed and leaves the other bytes of the record alone: a program may
// use the memory of a record it no longer needs (a record in a stack frame that has returned) for something else, and QuickDraw
// writes a field of the record only when a call changes it (Imaging With QuickDraw, chapter 2: the routines change the fields
// of the current port's record as they run).
static void unchanged_bytes(void)
{
	struct Storage storage;
	GrafPtr gp = (GrafPtr) storage.bytes;
	unsigned char* rec = storage.bytes;
	GWorldPtr world = NULL;
	Rect wr = { 0, 0, 16, 16 };
	int kept = 1;

	memset(&storage, 0x5A, sizeof storage);
	OpenPort(gp);
	// bytes the port does not change from now on: the background pattern (offset 32), picSave and rgnSave (92..99)
	memset(rec + 32, 0xA5, 8);
	memset(rec + 92, 0xC3, 8);
	MoveTo(5, 7);
	// a BitMap the port does not take (no base address, no rows): the port keeps its pixels, and the bytes stay as the program left them
	memset(rec + 2, 0, 14);
	expect(NewGWorld(&world, 0, &wr, NULL, NULL, 0) == noErr, "NewGWorld");
	SetPort((GrafPtr) world);
	for (int i = 0; i < 8; i++)
		kept = kept && rec[32 + i] == 0xA5 && rec[92 + i] == 0xC3;
	for (int i = 2; i < 16; i++)
		kept = kept && rec[i] == 0;
	expect(kept, "SetPort leaves the bytes of a record that the port did not change as the program left them");
	expect(gets16(rec + 48) == 7 && gets16(rec + 50) == 5, "the pen location the port changed is in the record (%d,%d)",
		gets16(rec + 48), gets16(rec + 50));
	{
		GrafPtr cur = NULL;
		GetPort(&cur);
	}
	kept = 1;
	for (int i = 0; i < 8; i++)
		kept = kept && rec[32 + i] == 0xA5 && rec[92 + i] == 0xC3;
	for (int i = 2; i < 16; i++)
		kept = kept && rec[i] == 0;
	expect(kept, "GetPort leaves them as well");
	DisposeGWorld(world);
	SetPort(gp);
	ClosePort(gp);
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	color_port();
	own_pixmap();
	edited_pixmap();
	gray_port();
	bits_mask();
	unchanged_bytes();
	if (g_failures) {
		printf("FAIL: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
