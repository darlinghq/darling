// Copyright (C) 2026 Lubos Dolezel
//
// QuickDraw (32-bit only, as in macOS): a pixel map stored in the portPixMap field of a color port that QuickDraw or the Window
// Manager made is what the port draws into, and the port's own handle stored back, or given to SetPortPix, gives it its own pixels
// again. Reference: Inside Macintosh: Imaging With QuickDraw, "The CGrafPort Record" (portPixMap) and "SetPortPix".
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS qd_port_pixmap_field (no 64-bit API)\n");
	return 0;
}
#else

static int failed;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failed = 1; } } while (0)

enum { WIDTH = 16, HEIGHT = 16 };

// portPixMap follows portDevice at the start of the record
static void store(CGrafPtr port, PixMapHandle pm) { memcpy((char *) port + 2, &pm, sizeof pm); }

static UInt32 other[WIDTH * HEIGHT];

// red, green and blue of the pixel at (2, 2); the bytes of a 32-bit pixel are alpha, red, green, blue, or blue, green, red,
// alpha in a BGRA map (the windows of a classic screen)
static OSType format;

static UInt32 rgb(const void *base, size_t rowBytes)
{
	const UInt8 *p = (const UInt8 *) base + 2 * rowBytes + 2 * 4;

	if (format == k32BGRAPixelFormat)
		return (UInt32) p[2] << 16 | (UInt32) p[1] << 8 | p[0];
	return (UInt32) p[1] << 16 | (UInt32) p[2] << 8 | p[3];
}

static UInt32 own_pixel(PixMapHandle pm) { return rgb((*pm)->baseAddr, (*pm)->rowBytes & 0x3FFF); }

static void check_port(CGrafPtr port)
{
	const Rect all = {0, 0, HEIGHT, WIDTH};
	const RGBColor red = {0xFFFF, 0, 0}, green = {0, 0xFFFF, 0}, blue = {0, 0, 0xFFFF};
	PixMapHandle own = GetPortPixMap(port);
	PixMapHandle offscreen = NewPixMap();

	CHECK((*own)->pixelSize == 32);
	format = (OSType) (*own)->pixelFormat;
	CopyPixMap(own, offscreen);
	(*offscreen)->baseAddr = (Ptr) other;
	(*offscreen)->rowBytes = (short) (0x8000 | (WIDTH * 4));
	(*offscreen)->bounds = all;

	SetPort(port);
	RGBForeColor(&red);
	PaintRect(&all);
	CHECK(own_pixel(own) == 0xFF0000);

	// the field
	memset(other, 0, sizeof other);
	store(port, offscreen);
	RGBForeColor(&green);
	PaintRect(&all);
	CHECK(rgb(other, WIDTH * 4) == 0x00FF00);
	store(port, own);
	CHECK(own_pixel(GetPortPixMap(port)) == 0xFF0000);
	RGBForeColor(&blue);
	PaintRect(&all);
	CHECK(own_pixel(GetPortPixMap(port)) == 0x0000FF);
	CHECK(rgb(other, WIDTH * 4) == 0x00FF00);

	// SetPortPix and back
	SetPortPix(offscreen);
	RGBForeColor(&red);
	PaintRect(&all);
	CHECK(rgb(other, WIDTH * 4) == 0xFF0000);
	SetPortPix(own);
	CHECK(GetPortPixMap(port) == own);
	CHECK(own_pixel(own) == 0x0000FF);
	RGBForeColor(&green);
	PaintRect(&all);
	CHECK(own_pixel(own) == 0x00FF00);
	CHECK(rgb(other, WIDTH * 4) == 0xFF0000);
	DisposePixMap(offscreen);
}

/* For the classic environment (not an Apple API): with a mask, a base address that leads, stripped, into the program's memory is
   stripped, even where something else is mapped at the address as it is */
extern void _QDSetClassicAddressMask(uint32_t mask, Boolean (*programOwns)(const void *));

static uint8_t *program_block;

static Boolean in_program_block(const void *address)
{
	return (const uint8_t *) address >= program_block && (const uint8_t *) address < program_block + 0x1000;
}

static void flagged_base(void)
{
	GWorldPtr world;
	CGrafPtr was;
	GDHandle device;
	Rect bounds = { 0, 0, HEIGHT, WIDTH };
	UInt8 *low = mmap((void *) 0x20000000, 0x1000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	UInt8 *high = mmap((void *) 0x60000000, 0x1000, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);

	CHECK(low == (void *) 0x20000000 && high == (void *) 0x60000000);
	if (low != (void *) 0x20000000 || high != (void *) 0x60000000 || NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr)
		return;
	program_block = low;
	memset(low, 0x80, 0x1000);
	memset(high, 0x80, 0x1000);
	PixMapHandle own = GetGWorldPixMap(world);
	PixMapHandle map = (PixMapHandle) NewHandleClear(sizeof(PixMap));
	**map = **own;
	(*map)->baseAddr = (Ptr) high;  /* 0x40000000 is the "flag byte": the program's memory is at low */
	(*map)->rowBytes = (short) (64 | 0x8000);
	_QDSetClassicAddressMask(0x3FFFFFFF, in_program_block);
	GetGWorld(&was, &device);
	SetGWorld(world, NULL);
	SetPortPix(map);
	PaintRect(&bounds);  /* black */
	CHECK(low[1] == 0 && low[2] == 0);
	CHECK(high[1] == 0x80 && high[2] == 0x80);
	SetPortPix(own);
	SetGWorld(was, device);
	_QDSetClassicAddressMask(0, NULL);
	DisposeHandle((Handle) map);
	DisposeGWorld(world);
	munmap(low, 0x1000);
	munmap(high, 0x1000);
}

int main(void)
{
	const Rect bounds = {0, 0, HEIGHT, WIDTH}, onScreen = {100, 100, 100 + HEIGHT, 100 + WIDTH};
	GWorldPtr world = NULL;

	CHECK(NewGWorld(&world, 32, &bounds, NULL, NULL, 0) == noErr);
	if (world != NULL) {
		LockPixels(GetGWorldPixMap(world));
		check_port(world);
		DisposeGWorld(world);
	}
	WindowPtr window = NewCWindow(NULL, &onScreen, "\p", true, plainDBox, (WindowPtr) -1, false, 0);
	CHECK(window != NULL);
	if (window != NULL && (*GetPortPixMap(GetWindowPort(window)))->pixelSize == 32) {
		check_port(GetWindowPort(window));
		DisposeWindow(window);
	}
	flagged_base();
	if (!failed)
		printf("OK\n");
	return failed;
}
#endif
