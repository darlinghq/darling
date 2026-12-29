/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <ColorSyncLegacy/CMApplication.h>
#include <math.h>

static UInt16 channel(double value)
{
	return (UInt16) round(fmax(0, fmin(65535, value)));
}

static const CMXYZColor kD50 = {31595, 32768, 27030};

static double labCurve(double value)
{
	const double delta = 6.0 / 29.0;
	return value > delta * delta * delta ? cbrt(value) : value / (3 * delta * delta) + 4.0 / 29.0;
}

static double labInverse(double value)
{
	const double delta = 6.0 / 29.0;
	return value > delta ? value * value * value : 3 * delta * delta * (value - 4.0 / 29.0);
}

CMError CMConvertXYZToLab(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count)
{
	if (!white)
		white = &kD50;
	if ((!src || !dst) && count)
		return paramErr;
	if (!white->X || !white->Y || !white->Z)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		double x = labCurve((double) src[i].XYZ.X / white->X);
		double y = labCurve((double) src[i].XYZ.Y / white->Y);
		double z = labCurve((double) src[i].XYZ.Z / white->Z);
		dst[i].Lab = (CMLabColor) { channel((116 * y - 16) * 655.35),
			channel((500 * (x - y) + 128) * 257), channel((200 * (y - z) + 128) * 257) };
	}
	return noErr;
}

CMError CMConvertLabToXYZ(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count)
{
	if (!white)
		white = &kD50;
	if ((!src || !dst) && count)
		return paramErr;
	if (!white->X || !white->Y || !white->Z)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CMLabColor a = src[i].Lab;
		double y = (a.L / 655.35 + 16) / 116;
		double x = y + (a.a / 257.0 - 128) / 500;
		double z = y - (a.b / 257.0 - 128) / 200;
		dst[i].XYZ = (CMXYZColor) { channel(white->X * labInverse(x)),
			channel(white->Y * labInverse(y)), channel(white->Z * labInverse(z)) };
	}
	return noErr;
}

static void uv(CMXYZColor xyz, double *u, double *v)
{
	double sum = xyz.X + 15.0 * xyz.Y + 3.0 * xyz.Z;
	*u = sum ? 4.0 * xyz.X / sum : 0;
	*v = sum ? 9.0 * xyz.Y / sum : 0;
}

CMError CMConvertXYZToLuv(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count)
{
	if (!white)
		white = &kD50;
	if (((!src || !dst) && count) || !white->Y)
		return paramErr;
	double wu, wv;
	uv(*white, &wu, &wv);
	// GUESS: word encoding maps the conventional L*u*v* ranges onto unsigned words.
	for (UInt32 i = 0; i < count; i++) {
		double u, v;
		uv(src[i].XYZ, &u, &v);
		double l = 116 * labCurve((double) src[i].XYZ.Y / white->Y) - 16;
		dst[i].Luv = (CMLuvColor) { channel(l * 655.35),
			channel((13 * l * (u - wu) + 134) * 65535 / 354),
			channel((13 * l * (v - wv) + 140) * 65535 / 262) };
	}
	return noErr;
}

CMError CMConvertLuvToXYZ(const CMColor *src, const CMXYZColor *white, CMColor *dst, UInt32 count)
{
	if (!white)
		white = &kD50;
	if (((!src || !dst) && count) || !white->Y)
		return paramErr;
	double wu, wv;
	uv(*white, &wu, &wv);
	for (UInt32 i = 0; i < count; i++) {
		CMLuvColor in = src[i].Luv;
		double l = in.L / 655.35;
		double u = l ? wu + (in.u * 354.0 / 65535 - 134) / (13 * l) : 0;
		double v = l ? wv + (in.v * 262.0 / 65535 - 140) / (13 * l) : 0;
		double y = white->Y * labInverse((l + 16) / 116);
		dst[i].XYZ = (CMXYZColor) { channel(v > 0 ? 9 * y * u / (4 * v) : 0),
			channel(y), channel(v > 0 ? y * (12 - 3 * u - 20 * v) / (4 * v) : 0) };
	}
	return noErr;
}

CMError CMConvertXYZToYxy(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CMXYZColor in = src[i].XYZ;
		double sum = in.X + (double) in.Y + in.Z;
		dst[i].Yxy = (CMYxyColor) { in.Y, channel(sum ? 65535.0 * in.X / sum : 0),
			channel(sum ? 65535.0 * in.Y / sum : 0) };
	}
	return noErr;
}

CMError CMConvertYxyToXYZ(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CMYxyColor in = src[i].Yxy;
		double factor = in.y ? (double) in.capY / in.y : 0;
		dst[i].XYZ = (CMXYZColor) { channel(factor * in.x), in.capY,
			channel(factor * (65535 - in.x - in.y)) };
	}
	return noErr;
}

static void hueRange(CMRGBColor rgb, double *hue, double *high, double *low)
{
	*high = fmax(rgb.red, fmax(rgb.green, rgb.blue));
	*low = fmin(rgb.red, fmin(rgb.green, rgb.blue));
	double delta = *high - *low;
	*hue = 0;
	if (!delta)
		return;
	if (*high == rgb.red)
		*hue = (rgb.green - (double) rgb.blue) / delta;
	else if (*high == rgb.green)
		*hue = 2 + (rgb.blue - (double) rgb.red) / delta;
	else
		*hue = 4 + (rgb.red - (double) rgb.green) / delta;
	if (*hue < 0)
		*hue += 6;
}

static CMRGBColor fromHue(double hue, double chroma, double low)
{
	double h = fmod(hue * 6 / 65535, 6);
	double x = chroma * (1 - fabs(fmod(h, 2) - 1));
	UInt16 hi = channel(low + chroma), middle = channel(low + x), lo = channel(low);
	switch ((int) h) {
		case 0: return (CMRGBColor) { hi, middle, lo };
		case 1: return (CMRGBColor) { middle, hi, lo };
		case 2: return (CMRGBColor) { lo, hi, middle };
		case 3: return (CMRGBColor) { lo, middle, hi };
		case 4: return (CMRGBColor) { middle, lo, hi };
		default: return (CMRGBColor) { hi, lo, middle };
	}
}

CMError CMConvertRGBToHLS(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		double hue, high, low;
		hueRange(src[i].rgb, &hue, &high, &low);
		double range = 65535 - fabs(high + low - 65535);
		dst[i].hls = (CMHLSColor) { channel(hue * 65535 / 6),
			channel((high + low) / 2), channel(range ? (high - low) * 65535 / range : 0) };
	}
	return noErr;
}

CMError CMConvertHLSToRGB(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CMHLSColor in = src[i].hls;
		double chroma = (65535 - fabs(2.0 * in.lightness - 65535)) * in.saturation / 65535;
		dst[i].rgb = fromHue(in.hue, chroma, in.lightness - chroma / 2);
	}
	return noErr;
}

CMError CMConvertRGBToHSV(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		double hue, high, low;
		hueRange(src[i].rgb, &hue, &high, &low);
		dst[i].hsv = (CMHSVColor) { channel(hue * 65535 / 6),
			channel(high ? (high - low) * 65535 / high : 0), channel(high) };
	}
	return noErr;
}

CMError CMConvertHSVToRGB(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CMHSVColor in = src[i].hsv;
		double chroma = in.value * (double) in.saturation / 65535;
		dst[i].rgb = fromHue(in.hue, chroma, in.value - chroma);
	}
	return noErr;
}

CMError CMConvertRGBToGray(const CMColor *src, CMColor *dst, UInt32 count)
{
	if ((!src || !dst) && count)
		return paramErr;
	for (UInt32 i = 0; i < count; i++) {
		CMRGBColor color = src[i].rgb;
		dst[i].gray.gray = channel(0.299 * color.red + 0.587 * color.green + 0.114 * color.blue);
	}
	return noErr;
}

static double dot(const double row[3], const double vector[3])
{
	return row[0] * vector[0] + row[1] * vector[1] + row[2] * vector[2];
}

CMError CMConvertXYZToXYZ(const CMColor *src, const CMXYZColor *srcIlluminant, CMColor *dst,
		const CMXYZColor *dstIlluminant, CMChromaticAdaptation method, UInt32 count)
{
	static const double matrices[3][2][3][3] = {
		{{{1,0,0},{0,1,0},{0,0,1}}, {{1,0,0},{0,1,0},{0,0,1}}},
		{{{0.40024,0.7076,-0.08081},{-0.2263,1.16532,0.0457},{0,0,0.91822}},
		 {{1.8599364,-1.1293816,0.2198974},{0.3611914,0.6388125,-0.0000064},{0,0,1.0890636}}},
		{{{0.8951,0.2664,-0.1614},{-0.7502,1.7135,0.0367},{0.0389,-0.0685,1.0296}},
		 {{0.9869929,-0.1470543,0.1599627},{0.4323053,0.5183603,0.0492912},{-0.0085287,0.0400428,0.9684867}}}
	};
	if ((!src || !dst) && count)
		return paramErr;
	if (method > cmBradfordChromaticAdaptation)
		return paramErr;
	if (!srcIlluminant)
		srcIlluminant = &kD50;
	if (!dstIlluminant)
		dstIlluminant = &kD50;
	// GUESS: the default adaptation is Bradford.
	if (method == cmUseDefaultChromaticAdaptation)
		method = cmBradfordChromaticAdaptation;
	const double (*forward)[3] = matrices[method - 1][0];
	const double (*inverse)[3] = matrices[method - 1][1];
	double source[] = {srcIlluminant->X, srcIlluminant->Y, srcIlluminant->Z};
	double target[] = {dstIlluminant->X, dstIlluminant->Y, dstIlluminant->Z};
	double ratio[3];
	for (unsigned j = 0; j < 3; j++) {
		double value = dot(forward[j], source);
		if (value == 0)
			return paramErr;
		ratio[j] = dot(forward[j], target) / value;
	}
	for (UInt32 i = 0; i < count; i++) {
		double xyz[] = {src[i].XYZ.X, src[i].XYZ.Y, src[i].XYZ.Z};
		double adapted[3];
		for (unsigned j = 0; j < 3; j++)
			adapted[j] = dot(forward[j], xyz) * ratio[j];
		dst[i].XYZ = (CMXYZColor) { channel(dot(inverse[0], adapted)), channel(dot(inverse[1], adapted)),
			channel(dot(inverse[2], adapted)) };
	}
	return noErr;
}
#endif
