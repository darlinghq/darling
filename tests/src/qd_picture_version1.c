// Copyright (C) 2026 Lubos Dolezel
//
// Playback of a version 1 picture (32-bit only): the format of Inside Macintosh volume I, QuickDraw, "Pictures", whose opcodes
// are single bytes and whose operands are not padded to even offsets. The picture made here has the version opcode 0x11 0x01,
// a short comment, Clip, BkPat, PaintRect, an unpacked BitsRect (0x90), a PackBitsRect (0x98) of a BitMap with rows of 8 bytes,
// a long comment and the end opcode 0xFF; DrawPicture into a 32-bit world draws each of them where the picture says.
// The picture plays the same with a record heap installed that has room for blocks of the size of a port record only (CarbonCore's
// _MemorySetRecordHeap, the private interface through which the classic layer gives QuickDraw the heap of a 24-bit
// application): the bitmaps of the picture are not decoded in the application's heap.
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
void RGBForeColor(const RGBColor *); void RGBBackColor(const RGBColor *);
void EraseRect(const Rect *); void GetCPixel(short, short, RGBColor *);

struct MemoryRecordHeap {
	void *ctx;
	void *(*newPtr)(void *ctx, long size);
	void (*disposePtr)(void *ctx, void *p);
	void **(*newHandle)(void *ctx, long size);
	long (*setHandleSize)(void *ctx, void **h, long size);
	void (*disposeHandle)(void *ctx, void **h);
	int (*ownsPtr)(void *ctx, const void *p);
	int (*ownsHandle)(void *ctx, void **h);
	long (*handleSize)(void *ctx, void **h);
};
extern void _MemorySetRecordHeap(const struct MemoryRecordHeap *heap);
extern size_t _QDPortStorageSize(void);   // QuickDraw's port record (exported for the Window Manager)

static int g_failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_failures++; } } while (0)

static const unsigned char picture[] = {
	0x00, 0x00,                                     // picSize (set below)
	0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x40, // picFrame (0, 0, 16, 64)
	0x11, 0x01,                                     // version 1
	0xA0, 0x00, 0x82,                               // ShortComment 130
	0x01, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x40,   // Clip: the frame
	0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,               // BkPat: white
	0x31, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x08,               // PaintRect (0, 0, 8, 8)
	0x90, 0x00, 0x02,                               // BitsRect: rowBytes 2
	0x00, 0x00, 0x00, 0x10, 0x00, 0x04, 0x00, 0x20, // bounds (0, 16, 4, 32)
	0x00, 0x00, 0x00, 0x10, 0x00, 0x04, 0x00, 0x20, // srcRect
	0x00, 0x00, 0x00, 0x10, 0x00, 0x04, 0x00, 0x20, // dstRect
	0x00, 0x00,                                     // srcCopy
	0xFF, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0xFF, // four rows
	0x98, 0x00, 0x08,                               // PackBitsRect: rowBytes 8
	0x00, 0x08, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x40, // bounds (8, 0, 10, 64)
	0x00, 0x08, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x40, // srcRect
	0x00, 0x08, 0x00, 0x00, 0x00, 0x0A, 0x00, 0x40, // dstRect
	0x00, 0x00,                                     // srcCopy
	0x02, 0xF9, 0xFF,                               // row 8: 2 bytes, eight times 0xFF
	0x09, 0x07, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA,   // row 9: 9 bytes, eight literal 0xAA
	0xA1, 0x00, 0x64, 0x00, 0x03, 0x01, 0x02, 0x03, // LongComment 100, 3 bytes (an odd length: no padding follows)
	0xFF,                                           // the end
};

// A heap with room for small blocks only: pointers of up to the size of a port record, no handles
enum { kBlocks = 64 };
static void *g_blocks[kBlocks];
static int g_nblocks;

static void *small_new_ptr(void *ctx, long size)
{
	(void) ctx;
	if ((size_t) size > _QDPortStorageSize() || g_nblocks == kBlocks) return NULL;
	return g_blocks[g_nblocks++] = calloc(1, size ? (size_t) size : 1);
}
static int small_owns_ptr(void *ctx, const void *p)
{
	(void) ctx;
	for (int i = 0; i < g_nblocks; i++)
		if (g_blocks[i] == p) return 1;
	return 0;
}
static void small_dispose_ptr(void *ctx, void *p)
{
	(void) ctx;
	for (int i = 0; i < g_nblocks; i++)
		if (g_blocks[i] == p) { g_blocks[i] = g_blocks[--g_nblocks]; break; }
	free(p);
}
static void **no_new_handle(void *ctx, long size) { (void) ctx; (void) size; return NULL; }
static long no_set_size(void *ctx, void **h, long size) { (void) ctx; (void) h; (void) size; return 1; }
static void no_dispose_handle(void *ctx, void **h) { (void) ctx; (void) h; }
static int no_owns_handle(void *ctx, void **h) { (void) ctx; (void) h; return 0; }
static long no_handle_size(void *ctx, void **h) { (void) ctx; (void) h; return 0; }

static int black(short x, short y)
{
	RGBColor c;
	GetCPixel(x, y, &c);
	return c.red == 0 && c.green == 0 && c.blue == 0;
}

static int white(short x, short y)
{
	RGBColor c;
	GetCPixel(x, y, &c);
	return c.red == 0xFFFF && c.green == 0xFFFF && c.blue == 0xFFFF;
}

int main(void)
{
	Rect r; SetRect(&r, 0, 0, 64, 16);
	GWorldPtr g = NULL;
	CHECK(NewGWorld(&g, 32, &r, NULL, NULL, 0) == noErr && g);
	if (!g) return 1;
	SetGWorld(g, NULL);
	RGBColor whiteColor = {0xFFFF, 0xFFFF, 0xFFFF}, blackColor = {0, 0, 0};
	RGBBackColor(&whiteColor); RGBForeColor(&blackColor); EraseRect(&r);

	PicHandle pic = (PicHandle) NewHandle(sizeof(picture));
	CHECK(pic != NULL);
	if (!pic) return 1;
	memcpy(*pic, picture, sizeof(picture));
	(*(unsigned char **) pic)[0] = (unsigned char) (sizeof(picture) >> 8);
	(*(unsigned char **) pic)[1] = (unsigned char) sizeof(picture);
	CHECK(_QDPortStorageSize() < 64 * 2 * 4);   // the heap has no room for the PackBitsRect's image as 32-bit pixels
	for (int pass = 0; pass < 2; pass++) {
		struct MemoryRecordHeap small = {NULL, small_new_ptr, small_dispose_ptr, no_new_handle, no_set_size, no_dispose_handle,
			small_owns_ptr, no_owns_handle, no_handle_size};
		EraseRect(&r);
		if (pass == 1) _MemorySetRecordHeap(&small);
		DrawPicture(pic, &r);
		OSErr drawn = QDError();
		if (pass == 1) _MemorySetRecordHeap(NULL);
		printf("pass %d (%s)\n", pass, pass ? "a heap with room for port records only" : "no heap installed");
		CHECK(drawn == noErr);

		CHECK(black(0, 0) && black(7, 7) && white(8, 0) && white(0, 10));             // PaintRect (0, 0, 8, 8)
		CHECK(black(16, 0) && black(23, 1) && white(24, 0) && white(31, 1));          // BitsRect rows 0 and 1: 0xFF 0x00
		CHECK(white(16, 2) && white(23, 3) && black(24, 2) && black(31, 3));          // rows 2 and 3: 0x00 0xFF
		CHECK(black(0, 8) && black(33, 8) && black(63, 8));                           // PackBitsRect row 8: all black
		CHECK(black(0, 9) && white(1, 9) && black(62, 9) && white(63, 9));            // row 9: 0xAA
		CHECK(white(40, 4) && white(63, 15));                                         // nothing else
	}
	CHECK(g_nblocks == 0);   // what the heap gave is back

	DisposeHandle((Handle) pic);
	DisposeGWorld(g);
	printf(g_failures ? "FAILED: %d\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}

#endif
