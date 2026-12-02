// Copyright (C) 2026 Lubos Dolezel
//
// QuickTime graphics importers (32-bit only, as in macOS): a file with an alpha channel drawn into a 32-bit ARGB
// world made over caller memory (QTNewGWorldFromPtr) leaves the colour channels as they are in the file next to the
// alpha channel (they are not multiplied by it) and replaces the previous memory content; opaque pixels are the same
// either way. The files are a 8x4 Photoshop file in RGB mode with and without an alpha channel, and a PNG file; the
// expected bytes are those observed on macOS 10.14.4 (a QUIRK in QTGraphicsImporter.c).
#include <QuickTime/QuickTime.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS quicktime_graphics_importer_straight_alpha (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static const unsigned char kPng[] = { 137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82,0,0,0,8,0,0,0,4,8,6,0,0,0,179,205,126,240,0,0,0,22,73,68,65,84,120,156,99,248,207,192,240,31,25,163,113,255,99,136,80,95,1,0,81,20,63,193,104,48,186,69,0,0,0,0,73,69,78,68,174,66,96,130 };
static const unsigned char kPsdRgb[] = { 56,66,80,83,0,1,0,0,0,0,0,0,0,3,0,0,0,4,0,0,0,8,0,8,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255 };
static const unsigned char kPsdRgba[] = { 56,66,80,83,0,1,0,0,0,0,0,0,0,4,0,0,0,4,0,0,0,8,0,8,0,3,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,0,0,0,0,255,255,255,255,255,255,255,255,128,128,128,128,255,255,255,255,128,128,128,128,255,255,255,255,128,128,128,128,255,255,255,255,128,128,128,128 };
static const unsigned char kPsdGray[] = { 56,66,80,83,0,1,0,0,0,0,0,0,0,1,0,0,0,4,0,0,0,8,0,8,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,200,200,200,200,50,50,50,50,200,200,200,200,50,50,50,50,200,200,200,200,50,50,50,50,200,200,200,200,50,50,50,50 };

// The file in a handle data reference: the handle of the data, and no name
static Handle make_ref(Handle data)
{
	Handle ref = NewHandle(4);
	memcpy(*ref, &data, 4);
	return ref;
}

// Draws the file into a world of 8x4 pixels over memory filled with 0x55 and checks the bytes of the four rows,
// each as the left half and the right half pixel
static void run(const char *tag, const unsigned char *bytes, size_t size, const unsigned char left[4], const unsigned char right[4])
{
	Handle data = NewHandle((long) size);
	memcpy(*data, bytes, size);
	Handle ref = make_ref(data);
	ComponentInstance importer = NULL;
	Rect natural;
	OSErr err = GetGraphicsImporterForDataRef(ref, 'hndl', &importer);
	if (err != noErr || !importer) {
		printf("FAIL %s: no importer (%d)\n", tag, err);
		g_failures++;
		return;
	}
	CHECK(GraphicsImportGetNaturalBounds(importer, &natural) == noErr);
	long width = natural.right - natural.left, height = natural.bottom - natural.top;
	CHECK(width == 8 && height == 4);
	long rowBytes = width * 4;
	Ptr memory = NewPtr(rowBytes * height);
	memset(memory, 0x55, (size_t) (rowBytes * height));
	GWorldPtr world = NULL;
	Rect bounds = natural;
	CHECK(QTNewGWorldFromPtr(&world, 32, &bounds, NULL, NULL, 0, memory, rowBytes) == noErr);
	CHECK(GraphicsImportSetGWorld(importer, world, NULL) == noErr);
	LockPixels(GetGWorldPixMap(world));
	CHECK(GraphicsImportDraw(importer) == noErr);
	UnlockPixels(GetGWorldPixMap(world));
	for (long y = 0; y < height; y++) {
		for (long x = 0; x < width; x++) {
			const unsigned char *want = x < width / 2 ? left : right;
			if (memcmp(memory + y * rowBytes + x * 4, want, 4) != 0) {
				printf("FAIL %s: pixel %ld,%ld is %02x%02x%02x%02x, expected %02x%02x%02x%02x\n", tag, x, y,
					(unsigned char) memory[y * rowBytes + x * 4], (unsigned char) memory[y * rowBytes + x * 4 + 1],
					(unsigned char) memory[y * rowBytes + x * 4 + 2], (unsigned char) memory[y * rowBytes + x * 4 + 3],
					want[0], want[1], want[2], want[3]);
				g_failures++;
				x = width;
				y = height;
			}
		}
	}
	CloseComponent(importer);
	DisposeGWorld(world);
	DisposePtr(memory);
	DisposeHandle(ref);
	DisposeHandle(data);
}

int main(void)
{
	setbuf(stdout, NULL);
	static const unsigned char red[4] = { 0xff, 0xff, 0x00, 0x00 }, blue[4] = { 0xff, 0x00, 0x00, 0xff };
	static const unsigned char halfBlue[4] = { 0x80, 0x00, 0x00, 0xff };
	run("photoshop rgb", kPsdRgb, sizeof kPsdRgb, red, blue);
	run("photoshop rgba", kPsdRgba, sizeof kPsdRgba, red, halfBlue);
	run("png", kPng, sizeof kPng, red, blue);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS quicktime_graphics_importer_straight_alpha\n");
	return 0;
}

#endif
