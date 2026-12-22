// CFLAGS: -framework Accelerate
// Copyright (C) 2026 Darling developers
//
// Depth and layout conversions of vImage. Marker: VIMAGE_DEPTH_W03. The expected values are worked out
// from the formulae of the SDK's vImage Conversion.h, not taken from the implementation. What the header
// leaves open is asserted as guest probe G-XM35 reported it (testProbed and the lines that name it).
#include <Accelerate/Accelerate.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define OK(call) CHECK((call) == kvImageNoError)
// A one-row buffer over an array, w pixels wide.
#define ROW(a, w) { (a), 1, (w), sizeof(a) }
#define SAME(a, b) CHECK(memcmp((a), (b), sizeof(b)) == 0)

static void testEightAndFloat(void)
{
	// Two rows of three pixels with one byte or float of padding.
	uint8_t in[2][4] = { { 0, 255, 51, 9 }, { 255, 0, 51, 9 } };
	float out[2][4] = { { 7, 7, 7, 7 }, { 7, 7, 7, 7 } };
	vImage_Buffer src = { in, 2, 3, 4 }, dst = { out, 2, 3, sizeof(out[0]) };
	OK(vImageConvert_Planar8toPlanarF(&src, &dst, 1.0f, 0.0f, kvImageNoFlags));
	const float unit[2][4] = { { 0, 1, 0.2f, 7 }, { 1, 0, 0.2f, 7 } };
	SAME(out, unit);
	OK(vImageConvert_Planar8toPlanarF(&src, &dst, -1.0f, 1.0f, kvImageDoNotTile | kvImagePrintDiagnosticsToConsole));
	CHECK(out[0][0] == 1.0f && out[0][1] == -1.0f && out[0][3] == 7.0f);

	CHECK(vImageConvert_Planar8toPlanarF(&src, &dst, 1, 0, kvImageLeaveAlphaUnchanged) == kvImageUnknownFlagsBit);
	vImage_Buffer wide = { out, 2, 4, sizeof(out[0]) };
	CHECK(vImageConvert_Planar8toPlanarF(&src, &wide, 1, 0, kvImageNoFlags) == kvImageRoiLargerThanInputBuffer);

	// With min 0 and max 255 the scaled value is the input. PlanarFtoPlanar8 adds 0.5 and truncates, the
	// interleaving form rounds with lrintf (ties to even).
	float f[8] = { 0.5f, 1.5f, 2.5f, 2.25f, 254.5f, -1.0f, 999.0f, 3.0f };
	uint8_t b[8];
	vImage_Buffer fs = ROW(f, 8), bd = ROW(b, 8);
	OK(vImageConvert_PlanarFtoPlanar8(&fs, &bd, 255.0f, 0.0f, kvImageNoFlags));
	const uint8_t half_up[8] = { 1, 2, 3, 2, 255, 0, 255, 3 };
	SAME(b, half_up);
	OK(vImageConvert_PlanarFtoPlanar8_dithered(&fs, &bd, 255.0f, 0.0f, kvImageConvert_DitherNone, kvImageNoFlags));
	SAME(b, half_up);
	b[0] = 9;
	CHECK(vImageConvert_PlanarFtoPlanar8_dithered(&fs, &bd, 255.0f, 0.0f, kvImageConvert_DitherNone,
		kvImageGetTempBufferSize) == 0 && b[0] == 9);
	f[7] = NAN; // the interleaving forms document that NaN produces 0

	uint8_t argb[8][4];
	vImage_Buffer packed = ROW(argb, 8);
	const float maxes[4] = { 255, 0, 0.5f, 255 }, mins[4] = { 0, 255, 0.5f, 0 };
	OK(vImageConvert_PlanarFToARGB8888(&fs, &fs, &fs, &fs, &packed, maxes, mins, kvImageNoFlags));
	// alpha and blue: identity; red: inverted range (255 - v); green: constant lrintf(127.5) = 128
	const uint8_t even[8] = { 0, 2, 2, 2, 254, 0, 255, 0 };
	const uint8_t inverted[8] = { 254, 254, 252, 253, 0, 255, 0, 0 };
	for (int i = 0; i < 8; i++) {
		CHECK(argb[i][0] == even[i] && argb[i][1] == inverted[i] && argb[i][3] == even[i]);
		CHECK(argb[i][2] == (i == 7 ? 0 : 128));	// G-XM35: NaN gives 0 also when max == min
	}
	OK(vImageConvert_PlanarFToBGRX8888(&fs, &fs, &fs, 7, &packed, maxes, mins, kvImageNoFlags));
	CHECK(argb[2][0] == 2 && argb[2][3] == 7);
	OK(vImageConvert_PlanarFToXRGB8888(7, &fs, &fs, &fs, &packed, maxes, mins, kvImageNoFlags));
	CHECK(argb[2][0] == 7 && argb[2][3] == 2);
	CHECK(vImageConvert_PlanarFToXRGB8888(7, &fs, &fs, &fs, &packed, maxes, mins, kvImagePrintDiagnosticsToConsole)
		== kvImageUnknownFlagsBit);

	float quad[4] = { 1, 2, 3, 4 };
	uint8_t q[4];
	vImage_Buffer quadSrc = ROW(quad, 1), quadDst = ROW(q, 1);
	const float max255[4] = { 255, 255, 255, 255 }, zero[4] = { 0, 0, 0, 0 };
	const uint8_t reversed[4] = { 3, 2, 1, 0 }, expected[4] = { 4, 3, 2, 1 };
	OK(vImageConvert_ARGBFFFFtoARGB8888_dithered(&quadSrc, &quadDst, max255, zero, kvImageConvert_DitherNone,
		reversed, kvImageNoFlags));
	SAME(q, expected);

	float ties[4] = { 2.5f, 3.5f, -4.0f, 300.0f };
	uint8_t p[4][1];
	vImage_Buffer ts = ROW(ties, 1), pa = ROW(p[0], 1), pr = ROW(p[1], 1), pg = ROW(p[2], 1), pb = ROW(p[3], 1);
	OK(vImageConvert_ARGBFFFFtoPlanar8(&ts, &pa, &pr, &pg, &pb, max255, zero, kvImageNoFlags));
	CHECK(p[0][0] == 2 && p[1][0] == 4 && p[2][0] == 0 && p[3][0] == 255);

	uint8_t px[4] = { 255, 0, 51, 255 };
	float planes[4][1], inter[4];
	vImage_Buffer ps = ROW(px, 1), fa = ROW(planes[0], 1), fr = ROW(planes[1], 1), fg = ROW(planes[2], 1),
		fb = ROW(planes[3], 1), is = ROW(inter, 1);
	const float one[4] = { 1, 1, 1, 1 };
	OK(vImageConvert_ARGB8888toPlanarF(&ps, &fa, &fr, &fg, &fb, one, zero, kvImageNoFlags));
	CHECK(planes[0][0] == 1 && planes[1][0] == 0 && planes[2][0] == 0.2f && planes[3][0] == 1);
	vImage_Buffer ba = ROW(px, 1);
	OK(vImageConvert_Planar8ToARGBFFFF(&ba, &ba, &ba, &ba, &is, one, zero, kvImageNoFlags));
	CHECK(inter[0] == 1 && inter[3] == 1);
	OK(vImageConvert_Planar8ToXRGBFFFF(0.25f, &ba, &ba, &ba, &is, one, zero, kvImageNoFlags));
	CHECK(inter[0] == 0.25f && inter[1] == 1);
	OK(vImageConvert_Planar8ToBGRXFFFF(&ba, &ba, &ba, 0.25f, &is, one, zero, kvImageNoFlags));
	CHECK(inter[0] == 1 && inter[3] == 0.25f);
}

static void testSixteenBit(void)
{
	uint16_t u[5] = { 3, 0, 65535, 128, 129 };
	float f[5];
	vImage_Buffer us = ROW(u, 5), fd = ROW(f, 5);
	OK(vImageConvert_16UToF(&us, &fd, 1.0f, 2.0f, kvImageNoFlags));
	CHECK(f[0] == 7 && f[1] == 1 && f[2] == 131071);
	int16_t s[6] = { -3, -32768, 32767, -5, 0, 0 };
	vImage_Buffer ss = ROW(s, 5);
	OK(vImageConvert_16SToF(&ss, &fd, 1.0f, 2.0f, kvImageNoFlags));
	CHECK(f[0] == -5 && f[1] == -65535);
	OK(vImageConvert_FTo16S(&fd, &ss, 1.0f, 2.0f, kvImageNoFlags));
	CHECK(s[0] == -3 && s[1] == -32768 && s[2] == 32767 && s[3] == -5);

	float v[4] = { 0.5f, 1.25f, 70000.0f, -70000.0f };
	int16_t sv[4];
	uint16_t uv[4];
	vImage_Buffer vs = ROW(v, 4), sd = ROW(sv, 4), ud = ROW(uv, 4);
	OK(vImageConvert_FTo16S(&vs, &sd, 0, 1, kvImageNoFlags));
	const int16_t sexp[4] = { 0, 1, 32767, -32768 };
	SAME(sv, sexp);
	OK(vImageConvert_FTo16U(&vs, &ud, 0, 1, kvImageNoFlags));
	const uint16_t uexp[4] = { 0, 1, 65535, 0 };
	SAME(uv, uexp);

	uint8_t b[5] = { 0, 255, 1, 128, 2 };
	uint16_t w[5];
	vImage_Buffer bs = ROW(b, 5), wd = ROW(w, 5);
	OK(vImageConvert_Planar8To16U(&bs, &wd, kvImageNoFlags));
	const uint16_t wexp[5] = { 0, 65535, 257, 32896, 514 };
	SAME(w, wexp);
	uint8_t n[5];
	vImage_Buffer nd = ROW(n, 5);
	OK(vImageConvert_16UToPlanar8(&us, &nd, kvImageNoFlags));
	const uint8_t nexp[5] = { 0, 0, 255, 0, 1 };
	SAME(n, nexp);

	uint16_t argb[4] = { 65535, 129, 128, 0 };
	uint8_t out8[4];
	vImage_Buffer as = ROW(argb, 1), od = ROW(out8, 1);
	const uint8_t reversed[4] = { 3, 2, 1, 0 }, bad[4] = { 0, 4, 0, 0 };
	const Pixel_8888 bg = { 9, 8, 7, 6 };
	OK(vImageConvert_ARGB16UToARGB8888(&as, &od, reversed, 0x9, bg, kvImageNoFlags));
	const uint8_t selected[4] = { 9, 0, 1, 6 };
	SAME(out8, selected);
	CHECK(vImageConvert_ARGB16UToARGB8888(&as, &od, bad, 0, bg, kvImageNoFlags) == kvImageInvalidParameter);
	CHECK(vImageConvert_ARGB16UToARGB8888(&as, &od, reversed, 0, NULL, kvImageNoFlags) == kvImageNullPointerArgument);

	uint16_t rgb[3] = { 65535, 0, 129 };
	vImage_Buffer rs = ROW(rgb, 1);
	const uint8_t order[4] = { 0, 3, 2, 1 }, identity[4] = { 0, 1, 2, 3 };
	OK(vImageConvert_RGB16UToARGB8888(&rs, &od, order, 0, bg, kvImageNoFlags));
	const uint8_t opaque[4] = { 255, 1, 0, 255 };
	SAME(out8, opaque);

	uint8_t in8[4] = { 1, 255, 0, 128 };
	uint16_t out16[4] = { 0 };
	vImage_Buffer is = ROW(in8, 1), o16 = ROW(out16, 1);
	const Pixel_ARGB_16U bg16 = { 11, 12, 13, 14 };
	OK(vImageConvert_ARGB8888ToARGB16U(&is, &o16, identity, 0x2, bg16, kvImageNoFlags));
	const uint16_t wide[4] = { 257, 65535, 13, 32896 };
	SAME(out16, wide);
	OK(vImageConvert_ARGB8888ToRGB16U(&is, &o16, identity + 1, 0x4, bg16, kvImageNoFlags));
	CHECK(out16[0] == 11 && out16[1] == 0 && out16[2] == 32896);

	// (32768 * 65535 + 32767) / 65535 = 32768, (32768 * 2 + 32767) / 65535 = 1, (32768 + 32767) / 65535 = 1
	uint16_t c[3] = { 65535, 2, 1 }, a[1] = { 32768 }, four[4];
	vImage_Buffer cs = ROW(c, 1), al = ROW(a, 1), fourD = ROW(four, 1);
	OK(vImageConvert_RGB16UtoARGB16U(&cs, &al, 5, &fourD, true, kvImageNoFlags));
	const uint16_t pm[4] = { 32768, 32768, 1, 1 };
	SAME(four, pm);
	OK(vImageConvert_RGB16UtoBGRA16U(&cs, NULL, 5, &fourD, false, kvImageNoFlags));
	const uint16_t bgra[4] = { 1, 2, 65535, 5 };
	SAME(four, bgra);

	// 12-bit pairs are big endian.
	uint16_t pair[2] = { 65535, 0 }, back[2];
	uint8_t packed[3] = { 0, 0, 0 };
	vImage_Buffer pr = ROW(pair, 2), pk = ROW(packed, 2), bk = ROW(back, 2);
	OK(vImageConvert_16UTo12U(&pr, &pk, kvImageNoFlags));
	CHECK(packed[0] == 0xff && packed[1] == 0xf0 && packed[2] == 0x00);
	OK(vImageConvert_12UTo16U(&pk, &bk, kvImageNoFlags));
	SAME(back, pair);
	uint8_t mid[3] = { 0x80, 0x00, 0x00 };
	vImage_Buffer ms = ROW(mid, 2);
	OK(vImageConvert_12UTo16U(&ms, &bk, kvImageNoFlags));
	CHECK(back[0] == 32776 && back[1] == 0);
}

static void testHalfAndQ12(void)
{
	// In place, widening: each row has room for the halves.
	union { uint8_t b[2][8]; uint16_t h[2][4]; } m = { .b = { { 0, 255, 51, 0 }, { 255, 51, 0, 0 } } };
	vImage_Buffer ms = { &m, 2, 3, 8 }, md = { &m, 2, 3, 8 };
	OK(vImageConvert_Planar8toPlanar16F(&ms, &md, kvImageNoFlags));
	CHECK(m.h[0][0] == 0 && m.h[0][1] == 0x3c00 && m.h[0][2] == 0x3266);
	CHECK(m.h[1][0] == 0x3c00 && m.h[1][1] == 0x3266 && m.h[1][2] == 0);

	uint16_t h[5] = { 0x3800, 0x3c00, 0xbc00, 0x4000, 0x7e00 }, u[5];
	uint8_t b[5];
	vImage_Buffer hs = ROW(h, 5), bd = ROW(b, 5);
	uint16_t ends[2] = { 0x0000, 0x3c00 };
	vImage_Buffer es16 = ROW(ends, 2), ud16 = ROW(u, 2);
	OK(vImageConvert_16Fto16U(&es16, &ud16, kvImageNoFlags));
	CHECK(u[0] == 0 && u[1] == 65535);
	CHECK(vImageConvert_Planar16FtoPlanar8(&hs, &bd, kvImageLeaveAlphaUnchanged) == kvImageUnknownFlagsBit);
	b[0] = 9;
	CHECK(vImageConvert_Planar16FtoPlanar8(&hs, &bd, kvImageGetTempBufferSize) == 0 && b[0] == 9);
	OK(vImageConvert_Planar16FtoPlanar8(&hs, &bd, kvImageNoFlags));
	const uint8_t bexp[5] = { 128, 255, 0, 255, 0 };
	SAME(b, bexp);
	uint16_t fifth[2] = { 13107, 65535 }, hh[2];
	vImage_Buffer fs = ROW(fifth, 2), hd = ROW(hh, 2);
	OK(vImageConvert_16Uto16F(&fs, &hd, kvImageNoFlags));
	CHECK(hh[0] == 0x3266 && hh[1] == 0x3c00);

	uint8_t e[4] = { 0, 1, 128, 255 }, eb[4];
	int16_t q[4];
	vImage_Buffer es = ROW(e, 4), qd = ROW(q, 4), ebd = ROW(eb, 4);
	OK(vImageConvert_8to16Q12(&es, &qd, kvImageNoFlags));
	const int16_t qexp[4] = { 0, 16, 2056, 4096 };
	SAME(q, qexp);
	OK(vImageConvert_16Q12to8(&qd, &ebd, kvImageNoFlags));
	SAME(eb, e);
	int16_t edge[4] = { 4088, 4087, -5, 32767 };
	vImage_Buffer gs = ROW(edge, 4);
	OK(vImageConvert_16Q12to8(&gs, &ebd, kvImageNoFlags));
	const uint8_t clamped[4] = { 255, 254, 0, 255 };
	SAME(eb, clamped);

	int16_t r[4] = { 4096, -1, 2048, -2048 };
	uint16_t ru[4];
	float rf[4];
	vImage_Buffer rs = ROW(r, 4), rud = ROW(ru, 4), rfd = ROW(rf, 4);
	OK(vImageConvert_16Q12to16U(&rs, &rud, kvImageNoFlags));
	CHECK(ru[0] == 65535 && ru[1] == 0 && ru[2] == 32768 && ru[3] == 0);
	ru[2] = 32768;
	OK(vImageConvert_16Uto16Q12(&rud, &rs, kvImageNoFlags));
	CHECK(r[0] == 4096 && r[2] == 2048);
	r[3] = -2048;
	OK(vImageConvert_16Q12toF(&rs, &rfd, kvImageNoFlags));
	CHECK(rf[0] == 1.0f && rf[3] == -0.5f);
	CHECK(vImageConvert_16Q12toF(&rs, &rfd, kvImagePrintDiagnosticsToConsole) == kvImageUnknownFlagsBit);
	float g[4] = { 0.5f / 4096, 1.5f / 4096, 100.0f, -100.0f };
	vImage_Buffer gf = ROW(g, 4);
	OK(vImageConvert_Fto16Q12(&gf, &rs, kvImageNoFlags));
	CHECK(r[0] == 0 && r[1] == 2 && r[2] == 32767 && r[3] == -32768);

	int16_t t[4] = { 4096, 2048, -4096, 0 };
	uint16_t th[4];
	vImage_Buffer ts = ROW(t, 4), thd = ROW(th, 4);
	OK(vImageConvert_16Q12to16F(&ts, &thd, kvImageNoFlags));
	CHECK(th[0] == 0x3c00 && th[1] == 0x3800 && th[2] == 0xbc00 && th[3] == 0);

	uint8_t px[4] = { 255, 0, 128, 1 };
	int16_t p[4][1];
	uint16_t packed[4];
	vImage_Buffer ps = ROW(px, 1), a = ROW(p[0], 1), c1 = ROW(p[1], 1), c2 = ROW(p[2], 1), c3 = ROW(p[3], 1),
		kd = ROW(packed, 1);
	OK(vImageConvert_ARGB8888toPlanar16Q12(&ps, &a, &c1, &c2, &c3, kvImageNoFlags));
	CHECK(p[0][0] == 4096 && p[1][0] == 0 && p[2][0] == 2056 && p[3][0] == 16);
	OK(vImageConvert_Planar16Q12toARGB16F(&a, &c1, &c1, &a, &kd, kvImageNoFlags));
	CHECK(packed[0] == 0x3c00 && packed[1] == 0 && packed[3] == 0x3c00);
	OK(vImageConvert_Planar16Q12toRGB16F(&a, &c1, &a, &kd, kvImageNoFlags));
	CHECK(packed[0] == 0x3c00 && packed[1] == 0 && packed[2] == 0x3c00);
	uint8_t o[4] = { 0 };
	vImage_Buffer os = ROW(o, 1);
	OK(vImageConvert_Planar16Q12toARGB8888(&a, &c1, &c2, &c3, &os, kvImageNoFlags));
	SAME(o, px);
	OK(vImageConvert_Planar16Q12toRGB888(&c3, &c2, &a, &os, kvImageNoFlags));
	CHECK(o[0] == 1 && o[1] == 128 && o[2] == 255);
	OK(vImageConvert_RGB888toPlanar16Q12(&ps, &c1, &c2, &c3, kvImageNoFlags));
	CHECK(p[1][0] == 4096 && p[2][0] == 0 && p[3][0] == 2056);
}

static void testLayouts(void)
{
	float v[2][4] = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } };
	float a[2], r[2], g[2], b[2], inter[2][4];
	vImage_Buffer vs = ROW(v, 2), ad = ROW(a, 2), rd = ROW(r, 2), gd = ROW(g, 2), bd = ROW(b, 2), id = ROW(inter, 2);
	OK(vImageConvert_ARGBFFFFtoPlanarF(&vs, &ad, &rd, &gd, &bd, kvImageNoFlags));
	CHECK(a[1] == 5 && r[1] == 6 && g[1] == 7 && b[1] == 8);
	OK(vImageConvert_PlanarFtoARGBFFFF(&ad, &rd, &gd, &bd, &id, kvImageNoFlags));
	SAME(inter, v);
	OK(vImageConvert_XRGBFFFFToPlanarF(&vs, &rd, &gd, &bd, kvImageNoFlags));
	CHECK(r[0] == 2 && g[0] == 3 && b[0] == 4);
	OK(vImageConvert_BGRXFFFFToPlanarF(&vs, &bd, &gd, &rd, kvImageNoFlags));
	CHECK(b[0] == 1 && g[0] == 2 && r[0] == 3);
	OK(vImageConvert_PlanarFToXRGBFFFF(9, &rd, &gd, &bd, &id, kvImageNoFlags));
	CHECK(inter[0][0] == 9 && inter[0][1] == 3 && inter[0][3] == 1);
	OK(vImageConvert_PlanarFToBGRXFFFF(&bd, &gd, &rd, 9, &id, kvImageNoFlags));
	CHECK(inter[0][0] == 1 && inter[0][2] == 3 && inter[0][3] == 9);
	vImage_Buffer narrow = ROW(b, 1);
	CHECK(vImageConvert_BGRXFFFFToPlanarF(&vs, &narrow, &gd, &rd, kvImageNoFlags) == kvImageBufferSizeMismatch);

	float rgb[2][3];
	vImage_Buffer cd = ROW(rgb, 2);
	OK(vImageConvert_ARGBFFFFtoRGBFFF(&vs, &cd, kvImageNoFlags));
	CHECK(rgb[0][0] == 2 && rgb[1][2] == 8);
	OK(vImageConvert_RGBAFFFFtoRGBFFF(&vs, &cd, kvImageNoFlags));
	CHECK(rgb[0][0] == 1 && rgb[1][2] == 7);
	OK(vImageConvert_PlanarFtoRGBFFF(&ad, &rd, &gd, &cd, kvImageNoFlags));
	CHECK(rgb[1][0] == a[1] && rgb[1][2] == g[1]);
	OK(vImageConvert_RGBFFFtoPlanarF(&cd, &bd, &gd, &rd, kvImageNoFlags));
	CHECK(b[1] == rgb[1][0] && r[1] == rgb[1][2]);
	float inplace[2][4] = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } };
	vImage_Buffer ps = ROW(inplace, 2), pd = ROW(inplace, 2);
	OK(vImageConvert_BGRAFFFFtoRGBFFF(&ps, &pd, kvImageNoFlags));
	const float swapped[6] = { 3, 2, 1, 7, 6, 5 };
	SAME((float *)inplace, swapped);

	float c[1][3] = { { 2, 3, 4 } }, half[1] = { 0.5f }, four[1][4];
	vImage_Buffer cs = ROW(c, 1), hs = ROW(half, 1), fd = ROW(four, 1);
	OK(vImageConvert_RGBFFFtoARGBFFFF(&cs, &hs, 9, &fd, true, kvImageNoFlags));
	CHECK(four[0][0] == 0.5f && four[0][1] == 1 && four[0][3] == 2);
	OK(vImageConvert_RGBFFFtoRGBAFFFF(&cs, NULL, 2, &fd, false, kvImageNoFlags));
	CHECK(four[0][0] == 2 && four[0][3] == 2);
	OK(vImageConvert_RGBFFFtoBGRAFFFF(&cs, NULL, 2, &fd, true, kvImageNoFlags));
	CHECK(four[0][0] == 8 && four[0][2] == 4 && four[0][3] == 2);

	const void *channels[2] = { &v[0][0], &v[0][2] };
	const vImage_Buffer *dests[2] = { &ad, &rd };
	OK(vImageConvert_ChunkyToPlanarF(channels, dests, 2, sizeof(v[0]), 2, 1, sizeof(v), kvImageNoFlags));
	CHECK(a[0] == 1 && a[1] == 5 && r[0] == 3 && r[1] == 7);

	uint16_t w[4] = { 1, 2, 3, 4 }, pl[4][1], out[4], rgb16[3];
	vImage_Buffer ws = ROW(w, 1), p0 = ROW(pl[0], 1), p1 = ROW(pl[1], 1), p2 = ROW(pl[2], 1), p3 = ROW(pl[3], 1),
		od = ROW(out, 1), r3 = ROW(rgb16, 1);
	OK(vImageConvert_ARGB16UtoPlanar16U(&ws, &p0, &p1, &p2, &p3, kvImageNoFlags));
	OK(vImageConvert_Planar16UtoARGB16U(&p0, &p1, &p2, &p3, &od, kvImageNoFlags));
	SAME(out, w);
	OK(vImageConvert_ARGB16UtoRGB16U(&ws, &r3, kvImageNoFlags));
	CHECK(rgb16[0] == 2 && rgb16[2] == 4);
	OK(vImageConvert_RGB16UtoPlanar16U(&r3, &p0, &p1, &p2, kvImageNoFlags));
	OK(vImageConvert_Planar16UtoRGB16U(&p2, &p1, &p0, &r3, kvImageNoFlags));
	CHECK(rgb16[0] == 4 && rgb16[2] == 2);
	OK(vImageConvert_RGB16UtoRGBA16U(&r3, NULL, 7, &od, false, kvImageNoFlags));
	CHECK(out[0] == 4 && out[3] == 7);
	CHECK(vImageConvert_ARGB16UtoRGB16U(&ws, &r3, kvImagePrintDiagnosticsToConsole) == kvImageUnknownFlagsBit);
}

// One pixel into the start of a guarded destination. The header documents no values for these, so only the
// return code and the guard bytes are checked.
#define GUARDED(bytes, call) do { \
		memset(g, 0x5a, sizeof(g)); \
		OK(call); \
		for (size_t i = (bytes); i < sizeof(g); i++) CHECK(g[i] == 0x5a); \
	} while (0)

static void testReturnAndBounds(void)
{
	uint16_t in[4] = { 1, 2, 3, 4 };
	uint8_t g[16];
	const uint8_t identity[4] = { 0, 1, 2, 3 };
	vImage_Buffer s = ROW(in, 1), d = { g, 1, 1, sizeof(g) };
	GUARDED(6, vImageConvert_RGBA16UtoRGB16U(&s, &d, kvImageNoFlags));
	GUARDED(6, vImageConvert_BGRA16UtoRGB16U(&s, &d, kvImageNoFlags));
	GUARDED(1, vImageConvert_Planar16UtoPlanar8_dithered(&s, &d, kvImageConvert_DitherNone, kvImageNoFlags));
	GUARDED(3, vImageConvert_RGB16UtoRGB888_dithered(&s, &d, kvImageConvert_DitherNone, kvImageNoFlags));
	GUARDED(4, vImageConvert_ARGB16UtoARGB8888_dithered(&s, &d, kvImageConvert_DitherNone, identity,
		kvImageNoFlags));
}

// Rows taken from the results of guest probe G-XM35, except where noted.
static void testProbed(void)
{
	// 16Fto16Q12 rounds to the nearest with ties to even, saturates, and turns NaN into 0.
	uint16_t h[8] = { 0x0800, 0x0802, 0x1100, 0x9100, 0x3800, 0x7bff, 0xfc00, 0x7e00 };
	int16_t q[8];
	vImage_Buffer hs = ROW(h, 8), qd = ROW(q, 8);
	OK(vImageConvert_16Fto16Q12(&hs, &qd, kvImageNoFlags));
	const int16_t qexp[8] = { 0, 1, 2, -2, 2048, 32767, -32768, 0 };
	SAME(q, qexp);

	// 16Fto16U rounds the float product: 32800 here, where exact rounding would give 32799.
	uint16_t above[1] = { 0x3801 }, scaled[1] = { 0 };
	vImage_Buffer aboveSrc = ROW(above, 1), scaledDst = ROW(scaled, 1);
	OK(vImageConvert_16Fto16U(&aboveSrc, &scaledDst, kvImageNoFlags));
	CHECK(scaled[0] == 32800);

	uint16_t u[2] = { 65455, 65519 }, uh[2];
	vImage_Buffer us = ROW(u, 2), uhd = ROW(uh, 2);
	OK(vImageConvert_16Uto16F(&us, &uhd, kvImageNoFlags));
	CHECK(uh[0] == 0x3bfe && uh[1] == 0x3c00);

	float f[6] = { -0.5f, -1.5f, -2.5f, 2.5f, 3.5f, NAN };
	int16_t s[6];
	vImage_Buffer fs = ROW(f, 6), sd = ROW(s, 6);
	OK(vImageConvert_FTo16S(&fs, &sd, 0, 1, kvImagePrintDiagnosticsToConsole));
	const int16_t sexp[6] = { 0, -2, -2, 2, 4, 0 };
	SAME(s, sexp);
	CHECK(vImageConvert_FTo16S(&fs, &sd, 0, 0, kvImageNoFlags) == kvImageInvalidParameter);
	CHECK(vImageConvert_FTo16U(&fs, &sd, 0, 0, kvImageNoFlags) == kvImageInvalidParameter);
	SAME(s, sexp);

	// max == min: the planar forms refuse it, the four channel dithered form writes 0.
	float quad[4] = { 0.5f, 1.0f, 2.0f, -1.0f };
	uint8_t b[4] = { 9, 9, 9, 9 };
	vImage_Buffer qs = ROW(quad, 4), bd = ROW(b, 4), one = ROW(quad, 1), oneOut = ROW(b, 1);
	CHECK(vImageConvert_PlanarFtoPlanar8(&qs, &bd, 0.5f, 0.5f, kvImageNoFlags) == kvImageInvalidParameter);
	CHECK(vImageConvert_PlanarFtoPlanar8_dithered(&qs, &bd, 0.5f, 0.5f, kvImageConvert_DitherNone,
		kvImageNoFlags) == kvImageInvalidParameter);
	CHECK(b[0] == 9 && b[3] == 9);
	const float half[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
	const uint8_t zeros[4] = { 0, 0, 0, 0 };
	OK(vImageConvert_ARGBFFFFtoARGB8888_dithered(&one, &oneOut, half, half, kvImageConvert_DitherNone, NULL,
		kvImageNoFlags));
	SAME(b, zeros);
	// Our choice (identity), not a probe row: a NULL permuteMap keeps the channels in place.
	const float max255[4] = { 255, 255, 255, 255 }, zero[4] = { 0, 0, 0, 0 };
	float px[4] = { 1, 2, 3, 4 };
	vImage_Buffer ps = ROW(px, 1);
	OK(vImageConvert_ARGBFFFFtoARGB8888_dithered(&ps, &oneOut, max255, zero, kvImageConvert_DitherNone, NULL,
		kvImageNoFlags));
	const uint8_t inPlace[4] = { 1, 2, 3, 4 };
	SAME(b, inPlace);

	// A dither value outside the enum wins over everything; then the size, then the flags, then the temp size query.
	vImage_Buffer wide = { b, 1, 8, 8 }, empty = { NULL, 0, 0, 0 };
	CHECK(vImageConvert_PlanarFtoPlanar8_dithered(&qs, &wide, 1, 0, 99, 0x40000000u) == kvImageInvalidParameter);
	CHECK(vImageConvert_PlanarFtoPlanar8_dithered(&qs, &bd, 1, 0, 99, kvImageGetTempBufferSize)
		== kvImageInvalidParameter);
	CHECK(vImageConvert_PlanarFtoPlanar8_dithered(&empty, &empty, 1, 0, 99, 0) == kvImageInvalidParameter);
	CHECK(vImageConvert_Planar8toPlanar16F(&bd, &wide, 0x40000000u) == kvImageRoiLargerThanInputBuffer);
	CHECK(vImageConvert_Planar8toPlanar16F(&bd, &wide, kvImageGetTempBufferSize) == kvImageRoiLargerThanInputBuffer);
	CHECK(vImageConvert_Planar8toPlanar16F(&bd, &bd, 0x40000000u | kvImageGetTempBufferSize)
		== kvImageUnknownFlagsBit);

	// The accepted flags differ between functions.
	uint16_t h16[4];
	float four[4];
	vImage_Buffer h16d = ROW(h16, 1), fd = ROW(four, 1), u1 = ROW(u, 1);
	CHECK(vImageConvert_16Fto16U(&u1, &h16d, kvImageGetTempBufferSize) == kvImageUnknownFlagsBit);
	CHECK(vImageConvert_16Uto16F(&u1, &h16d, kvImageGetTempBufferSize) == kvImageUnknownFlagsBit);
	OK(vImageConvert_16Fto16U(&u1, &h16d, kvImagePrintDiagnosticsToConsole));
	CHECK(vImageConvert_RGBFFFtoARGBFFFF(&ps, NULL, 1, &fd, false, kvImageGetTempBufferSize)
		== kvImageUnknownFlagsBit);
	CHECK(vImageConvert_ARGBFFFFtoPlanarF(&ps, &fd, &fd, &fd, &fd, kvImagePrintDiagnosticsToConsole)
		== kvImageUnknownFlagsBit);
	OK(vImageConvert_PlanarFtoARGBFFFF(&one, &one, &one, &one, &fd, 0x40000000u));

	// ARGB16UtoPlanar16U takes its width from the alpha plane.
	uint16_t argb[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }, plane[4][2] = { { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 } };
	vImage_Buffer as = ROW(argb, 2), a = ROW(plane[0], 1), r = ROW(plane[1], 2), g = ROW(plane[2], 2),
		bl = ROW(plane[3], 2);
	OK(vImageConvert_ARGB16UtoPlanar16U(&as, &a, &r, &g, &bl, kvImageNoFlags));
	CHECK(plane[0][0] == 1 && plane[1][0] == 2 && plane[3][0] == 4 && plane[1][1] == 0 && plane[3][1] == 0);
}

int main(void)
{
	testEightAndFloat();
	testSixteenBit();
	testHalfAndQ12();
	testLayouts();
	testReturnAndBounds();
	testProbed();
	printf("VIMAGE_DEPTH_W03 %s (%d failures)\n", g_failures ? "FAILED" : "PASSED", g_failures);
	return g_failures != 0;
}
