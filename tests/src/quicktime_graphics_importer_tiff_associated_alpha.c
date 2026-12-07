// Copyright (C) 2026 Lubos Dolezel
//
// QuickTime graphics importers (32-bit only, as in macOS): a TIFF file with associated or unspecified alpha (ExtraSamples 1 or 0) drawn
// into a 32-bit ARGB world made over caller memory (QTNewGWorldFromPtr) leaves the colour channels as they are in
// the file, that is already multiplied by the alpha channel. A TIFF file with unassociated alpha (ExtraSamples 2)
// leaves them straight, like the other image files (see quicktime_graphics_importer_straight_alpha). The files are
// 8x4 images, the left half opaque red; the expected bytes are those observed on macOS 10.14.4 (a QUIRK in
// QTGraphicsImporter.c).
#include <QuickTime/QuickTime.h>
#include <stdio.h>
#include <string.h>

#ifdef __LP64__
int main(void)
{
	printf("PASS quicktime_graphics_importer_tiff_associated_alpha (no 64-bit API)\n");
	return 0;
}
#else

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

// right half (78, 39, 20) with alpha 100, associated
static const unsigned char kTiffAssociated[] = { 77,77,0,42,0,0,0,8,0,11,1,0,0,3,0,0,0,1,0,8,0,0,1,1,0,3,0,0,0,1,0,4,0,0,1,2,0,3,0,0,0,4,0,0,0,146,1,3,0,3,0,0,0,1,0,1,0,0,1,6,0,3,0,0,0,1,0,2,0,0,1,17,0,4,0,0,0,1,0,0,0,154,1,21,0,3,0,0,0,1,0,4,0,0,1,22,0,3,0,0,0,1,0,4,0,0,1,23,0,4,0,0,0,1,0,0,0,128,1,28,0,3,0,0,0,1,0,1,0,0,1,82,0,3,0,0,0,1,0,1,0,0,0,0,0,0,0,8,0,8,0,8,0,8,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100 };
// right half (78, 39, 20) with alpha 100, alpha unspecified
static const unsigned char kTiffUnspecified[] = { 77,77,0,42,0,0,0,8,0,11,1,0,0,3,0,0,0,1,0,8,0,0,1,1,0,3,0,0,0,1,0,4,0,0,1,2,0,3,0,0,0,4,0,0,0,146,1,3,0,3,0,0,0,1,0,1,0,0,1,6,0,3,0,0,0,1,0,2,0,0,1,17,0,4,0,0,0,1,0,0,0,154,1,21,0,3,0,0,0,1,0,4,0,0,1,22,0,3,0,0,0,1,0,4,0,0,1,23,0,4,0,0,0,1,0,0,0,128,1,28,0,3,0,0,0,1,0,1,0,0,1,82,0,3,0,0,0,1,0,0,0,0,0,0,0,0,0,8,0,8,0,8,0,8,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,78,39,20,100,78,39,20,100,78,39,20,100,78,39,20,100 };
// right half (0, 0, 255) with alpha 128, unassociated
static const unsigned char kTiffUnassociated[] = { 77,77,0,42,0,0,0,8,0,11,1,0,0,3,0,0,0,1,0,8,0,0,1,1,0,3,0,0,0,1,0,4,0,0,1,2,0,3,0,0,0,4,0,0,0,146,1,3,0,3,0,0,0,1,0,1,0,0,1,6,0,3,0,0,0,1,0,2,0,0,1,17,0,4,0,0,0,1,0,0,0,154,1,21,0,3,0,0,0,1,0,4,0,0,1,22,0,3,0,0,0,1,0,4,0,0,1,23,0,4,0,0,0,1,0,0,0,128,1,28,0,3,0,0,0,1,0,1,0,0,1,82,0,3,0,0,0,1,0,2,0,0,0,0,0,0,0,8,0,8,0,8,0,8,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,0,0,255,128,0,0,255,128,0,0,255,128,0,0,255,128,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,0,0,255,128,0,0,255,128,0,0,255,128,0,0,255,128,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,0,0,255,128,0,0,255,128,0,0,255,128,0,0,255,128,255,0,0,255,255,0,0,255,255,0,0,255,255,0,0,255,0,0,255,128,0,0,255,128,0,0,255,128,0,0,255,128 };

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
	static const unsigned char red[4] = { 0xff, 0xff, 0x00, 0x00 };
	static const unsigned char associated[4] = { 0x64, 0x4e, 0x27, 0x14 };
	static const unsigned char unassociated[4] = { 0x80, 0x00, 0x00, 0xff };
	run("tiff associated alpha", kTiffAssociated, sizeof kTiffAssociated, red, associated);
	run("tiff unspecified alpha", kTiffUnspecified, sizeof kTiffUnspecified, red, associated);
	run("tiff unassociated alpha", kTiffUnassociated, sizeof kTiffUnassociated, red, unassociated);
	if (g_failures) {
		printf("%d failures\n", g_failures);
		return 1;
	}
	printf("PASS quicktime_graphics_importer_tiff_associated_alpha\n");
	return 0;
}

#endif
