// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// vImage Horizontal/VerticalReflect and Rotate90 for every pixel type. The expected pixel arrangements are written out
// by hand from the SDK's vImage Geometry.h: horizontal reflection is left to right, vertical is upside down, rotation
// constants 0..3 turn counterclockwise by 0, 90, 180 and 270 degrees about the centre, and uncovered pixels take
// backColor. A pixel is identified by a number; all of its bytes derive from it, so any channel mix-up fails.
// What they leave open is checked against the results of guest probe G-XM30.
#include <Accelerate/Accelerate.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MARKER "vimage_rotate_reflect_7c1e"
#define PAD 32          // bytes after each row, which must stay untouched
#define UNTOUCHED 0x5A

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s line %d: %s\n", g_name, __LINE__, #cond); g_failures++; } } while (0)

static const char *g_name;

typedef vImage_Error (*Reflect)(const vImage_Buffer *, const vImage_Buffer *, vImage_Flags);
typedef vImage_Error (*Rotate)(const vImage_Buffer *, const vImage_Buffer *, uint8_t, const void *, vImage_Flags);

static vImage_Error rotate_Planar8(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	Pixel_8 color;
	memcpy(&color, back, sizeof(color));
	return vImageRotate90_Planar8(s, d, r, color, f);
}
static vImage_Error rotate_Planar16U(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	Pixel_16U color;
	memcpy(&color, back, sizeof(color));
	return vImageRotate90_Planar16U(s, d, r, color, f);
}
static vImage_Error rotate_PlanarF(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	Pixel_F color;
	memcpy(&color, back, sizeof(color));
	return vImageRotate90_PlanarF(s, d, r, color, f);
}
static vImage_Error rotate_Planar16F(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	Pixel_16F color;
	memcpy(&color, back, sizeof(color));
	return vImageRotate90_Planar16F(s, d, r, color, f);
}
static vImage_Error rotate_CbCr16F(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	return vImageRotate90_CbCr16F(s, d, r, (const uint16_t *)back, f);
}
static vImage_Error rotate_ARGB8888(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	return vImageRotate90_ARGB8888(s, d, r, (const uint8_t *)back, f);
}
static vImage_Error rotate_ARGB16U(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	return vImageRotate90_ARGB16U(s, d, r, (const uint16_t *)back, f);
}
static vImage_Error rotate_ARGB16S(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	return vImageRotate90_ARGB16S(s, d, r, (const int16_t *)back, f);
}
static vImage_Error rotate_ARGB16F(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	return vImageRotate90_ARGB16F(s, d, r, (const uint16_t *)back, f);
}
static vImage_Error rotate_ARGBFFFF(const vImage_Buffer *s, const vImage_Buffer *d, uint8_t r, const void *back, vImage_Flags f) {
	return vImageRotate90_ARGBFFFF(s, d, r, (const float *)back, f);
}

typedef struct {
	const char *name;
	size_t bpp;
	Reflect horizontal, vertical;
	Rotate rotate;
} Format;

static const Format formats[] = {
	{ "Planar8", 1, vImageHorizontalReflect_Planar8, vImageVerticalReflect_Planar8, rotate_Planar8 },
	{ "Planar16U", 2, vImageHorizontalReflect_Planar16U, vImageVerticalReflect_Planar16U, rotate_Planar16U },
	{ "PlanarF", 4, vImageHorizontalReflect_PlanarF, vImageVerticalReflect_PlanarF, rotate_PlanarF },
	{ "Planar16F", 2, vImageHorizontalReflect_Planar16F, vImageVerticalReflect_Planar16F, rotate_Planar16F },
	{ "CbCr16F", 4, vImageHorizontalReflect_CbCr16F, vImageVerticalReflect_CbCr16F, rotate_CbCr16F },
	{ "ARGB8888", 4, vImageHorizontalReflect_ARGB8888, vImageVerticalReflect_ARGB8888, rotate_ARGB8888 },
	{ "ARGB16U", 8, vImageHorizontalReflect_ARGB16U, vImageVerticalReflect_ARGB16U, rotate_ARGB16U },
	{ "ARGB16S", 8, vImageHorizontalReflect_ARGB16S, vImageVerticalReflect_ARGB16S, rotate_ARGB16S },
	{ "ARGB16F", 8, vImageHorizontalReflect_ARGB16F, vImageVerticalReflect_ARGB16F, rotate_ARGB16F },
	{ "ARGBFFFF", 16, vImageHorizontalReflect_ARGBFFFF, vImageVerticalReflect_ARGBFFFF, rotate_ARGBFFFF },
};

enum { HORIZONTAL = -2, VERTICAL = -1 };        // other operations are rotation constants

typedef struct {
	int op, sw, sh, dw, dh;
	uint8_t expected[16];   // source pixel numbers (1 = top left, row by row), 0 = backColor
} Case;

static const Case cases[] = {
	{ HORIZONTAL, 3, 2, 3, 2, { 3, 2, 1,  6, 5, 4 } },
	{ HORIZONTAL, 4, 3, 4, 3, { 4, 3, 2, 1,  8, 7, 6, 5,  12, 11, 10, 9 } },
	{ HORIZONTAL, 1, 1, 1, 1, { 1 } },
	{ VERTICAL, 3, 2, 3, 2, { 4, 5, 6,  1, 2, 3 } },
	{ VERTICAL, 4, 3, 4, 3, { 9, 10, 11, 12,  5, 6, 7, 8,  1, 2, 3, 4 } },
	{ VERTICAL, 1, 1, 1, 1, { 1 } },
	{ 0, 3, 2, 3, 2, { 1, 2, 3,  4, 5, 6 } },
	{ 1, 3, 2, 2, 3, { 3, 6,  2, 5,  1, 4 } },
	{ 2, 3, 2, 3, 2, { 6, 5, 4,  3, 2, 1 } },
	{ 3, 3, 2, 2, 3, { 4, 1,  5, 2,  6, 3 } },
	{ 1, 3, 3, 3, 3, { 3, 6, 9,  2, 5, 8,  1, 4, 7 } },
	{ 2, 3, 3, 3, 3, { 9, 8, 7,  6, 5, 4,  3, 2, 1 } },
	{ 3, 3, 3, 3, 3, { 7, 4, 1,  8, 5, 2,  9, 6, 3 } },
	{ 1, 4, 2, 2, 4, { 4, 8,  3, 7,  2, 6,  1, 5 } },
	{ 3, 4, 2, 2, 4, { 5, 1,  6, 2,  7, 3,  8, 4 } },
	// Parities that do not allow exact centring: the offset into the rotated image is rounded down (G-XM30).
	{ 1, 3, 3, 2, 2, { 3, 6,  2, 5 } },
	{ 1, 3, 3, 4, 2, { 0, 3, 6, 9,  0, 2, 5, 8 } },
	{ 2, 3, 3, 2, 2, { 9, 8,  6, 5 } },
	{ 3, 3, 3, 4, 2, { 0, 7, 4, 1,  0, 8, 5, 2 } },
	// Sizes differ with matching parity: background around the image, or the image cut off.
	{ 1, 4, 2, 4, 4, { 0, 4, 8, 0,  0, 3, 7, 0,  0, 2, 6, 0,  0, 1, 5, 0 } },
	{ 2, 3, 1, 5, 3, { 0, 0, 0, 0, 0,  0, 3, 2, 1, 0,  0, 0, 0, 0, 0 } },
	{ 0, 3, 3, 1, 1, { 5 } },
	{ 1, 3, 3, 1, 3, { 6, 5, 4 } },
};

static void fill_pixel(uint8_t *p, size_t bpp, int number) {
	for (size_t b = 0; b < bpp; b++)
		p[b] = (uint8_t)((number ? number * 16 : 0xE0) + b);
}

static void test_case(const Format *f, const Case *c) {
	static _Alignas(16) uint8_t src[2048], dest[2048], want[2048];
	uint8_t back[16];
	size_t srcRowBytes = c->sw * f->bpp + PAD, destRowBytes = c->dw * f->bpp + PAD;

	memset(src, UNTOUCHED, sizeof(src));
	memset(dest, UNTOUCHED, sizeof(dest));
	memset(want, UNTOUCHED, sizeof(want));
	for (int i = 0; i < c->sw * c->sh; i++)
		fill_pixel(src + (i / c->sw) * srcRowBytes + (i % c->sw) * f->bpp, f->bpp, i + 1);
	for (int i = 0; i < c->dw * c->dh; i++)
		fill_pixel(want + (i / c->dw) * destRowBytes + (i % c->dw) * f->bpp, f->bpp, c->expected[i]);
	fill_pixel(back, f->bpp, 0);

	vImage_Buffer s = { src, c->sh, c->sw, srcRowBytes }, d = { dest, c->dh, c->dw, destRowBytes };
	vImage_Error error = c->op == HORIZONTAL ? f->horizontal(&s, &d, kvImageNoFlags)
	                   : c->op == VERTICAL ? f->vertical(&s, &d, kvImageDoNotTile)
	                   : f->rotate(&s, &d, c->op, back, kvImageNoFlags);
	CHECK(error == kvImageNoError);
	if (memcmp(dest, want, sizeof(dest)) != 0) {
		printf("FAIL %s: op %d, %dx%d to %dx%d\n", f->name, c->op, c->sw, c->sh, c->dw, c->dh);
		g_failures++;
	}
}

static void test_errors(const Format *f) {
	static _Alignas(16) uint8_t a[256], b[256], before[256];
	uint8_t back[16] = { 0 };
	vImage_Buffer s = { a, 2, 2, 2 * f->bpp }, d = { b, 2, 2, 2 * f->bpp };
	const vImage_Buffer *volatile null = NULL;
	const Reflect reflects[] = { f->horizontal, f->vertical };

	for (int i = 0; i < 2; i++) {
		Reflect r = reflects[i];
		CHECK(r(null, &d, 0) == kvImageNullPointerArgument);
		CHECK(r(&s, null, 0) == kvImageNullPointerArgument);
	}
	// Horizontal ignores every flag bit. After the sizes, vertical refuses all but DoNotTile, unless GetTempBufferSize is set.
	memset(b, UNTOUCHED, sizeof(b));
	memset(before, UNTOUCHED, sizeof(before));
	CHECK(f->vertical(&s, &d, 0x2000u) == kvImageUnknownFlagsBit);
	CHECK(f->vertical(&s, &d, kvImageLeaveAlphaUnchanged) == kvImageUnknownFlagsBit);
	CHECK(f->vertical(&s, &d, kvImageGetTempBufferSize) == 0);
	CHECK(f->vertical(&s, &d, kvImageGetTempBufferSize | 0x2000u) == 0);
	CHECK(memcmp(b, before, sizeof(b)) == 0);
	vImage_Buffer larger = { b, 3, 3, 3 * f->bpp };
	CHECK(f->vertical(&s, &larger, 0x2000u) == kvImageRoiLargerThanInputBuffer);
	CHECK(f->vertical(&s, &larger, kvImageGetTempBufferSize) == kvImageRoiLargerThanInputBuffer);
	CHECK(f->horizontal(&s, &larger, 0x2000u) == kvImageRoiLargerThanInputBuffer);
	CHECK(f->horizontal(&s, &d, 0x2000u) == kvImageNoError);
	memset(b, UNTOUCHED, sizeof(b));
	CHECK(f->horizontal(&s, &d, kvImageGetTempBufferSize) == kvImageNoError && memcmp(b, before, sizeof(b)) != 0);
	// Short rowBytes is not an error.
	vImage_Buffer shortRows = { a, 2, 2, 2 * f->bpp - 1 };
	CHECK(f->horizontal(&shortRows, &d, 0) == kvImageNoError);
	CHECK(f->vertical(&shortRows, &d, 0) == kvImageNoError);
	CHECK(f->rotate(&shortRows, &d, 1, back, 0) == kvImageNoError);

	CHECK(f->rotate(null, &d, 0, back, 0) == kvImageNullPointerArgument);
	CHECK(f->rotate(&s, null, 0, back, 0) == kvImageNullPointerArgument);
	// Rotation ignores every flag bit: GetTempBufferSize still writes dest.
	CHECK(f->rotate(&s, &d, 1, back, 0x2000u) == kvImageNoError);
	memset(b, UNTOUCHED, sizeof(b));
	CHECK(f->rotate(&s, &d, 1, back, kvImageGetTempBufferSize) == 0 && memcmp(b, before, sizeof(b)) != 0);
	// NULL data is reported even when dest is empty, and before a bad rotation constant.
	vImage_Buffer noData = { NULL, 2, 2, 2 * f->bpp }, empty = { NULL, 0, 0, 0 };
	CHECK(f->rotate(&s, &empty, 0, back, 0) == kvImageNullPointerArgument);
	CHECK(f->rotate(&noData, &d, 4, back, 0) == kvImageNullPointerArgument);
}

int main(void) {
	for (size_t i = 0; i < sizeof(formats) / sizeof(formats[0]); i++) {
		g_name = formats[i].name;
		for (size_t j = 0; j < sizeof(cases) / sizeof(cases[0]); j++)
			test_case(&formats[i], &cases[j]);
		test_errors(&formats[i]);
	}
	// The rotation constants, and a NULL backColor array: accepted when src covers dest.
	g_name = "constants";
	CHECK(kRotate90DegreesCounterClockwise == 1 && kRotate90DegreesClockwise == 3);
	uint8_t pixel[4] = { 0 };
	vImage_Buffer one = { pixel, 1, 1, 4 };
	const uint8_t *volatile noColor = NULL;
	CHECK(vImageRotate90_ARGB8888(&one, &one, 0, noColor, 0) == kvImageNoError);
	uint8_t three[12] = { 0 };
	vImage_Buffer wider = { three, 1, 3, 12 };
	CHECK(vImageRotate90_ARGB8888(&one, &wider, 0, noColor, 0) == kvImageNullPointerArgument);
	// The two types not declared nonnull have a background of their own.
	uint16_t in16[4] = { 0x5555, 0x5555, 0x5555, 0x5555 }, out16[12];
	const uint16_t *volatile noColor16 = NULL;
	vImage_Buffer src16 = { in16, 1, 1, 8 }, cbcr = { out16, 1, 3, 12 }, argb = { out16, 1, 3, 24 };
	CHECK(vImageRotate90_CbCr16F(&src16, &cbcr, 0, noColor16, 0) == kvImageNoError);
	CHECK(out16[0] == 0x003c && out16[1] == 0x003c && out16[2] == 0x5555 && out16[4] == 0x003c);
	CHECK(vImageRotate90_ARGB16F(&src16, &argb, 0, noColor16, 0) == kvImageNoError);
	CHECK(out16[0] == 0x3c00 && out16[3] == 0x3c00 && out16[4] == 0x5555 && out16[8] == 0x3c00);

	if (g_failures) {
		printf(MARKER " FAIL (%d)\n", g_failures);
		return 1;
	}
	printf(MARKER " PASS\n");
	return 0;
}
