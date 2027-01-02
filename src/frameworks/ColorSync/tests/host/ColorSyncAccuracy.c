// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <stdio.h>

enum { PIXELS = 4096 };

static double decode(unsigned id, double x)
{
	if (id == AB)
		return x;
	if (id == ADOBE || id == GRAY18 || id == GRAY22)
		return pow(x, id == ADOBE ? 563/256. : quant(id == GRAY18 ? 1.8 : 2.2, 65536));
	double a = quant(1/1.055, 65536), b = quant(.055/1.055, 65536);
	double cutoff = quant(.04045, 65536), slope = quant(1/12.92, 65536);
	return x < cutoff ? slope*x : pow(a*x+b, quant(2.4, 65536));
}

static double encode(unsigned id, double x)
{
	if (id == AB)
		return clip(x);
	if (id == ADOBE || id == GRAY18 || id == GRAY22)
		return pow(clip(x), 1/(id == ADOBE ? 563/256. : quant(id == GRAY18 ? 1.8 : 2.2, 65536)));
	double a = quant(1/1.055, 65536), b = quant(.055/1.055, 65536);
	double cutoff = quant(.04045, 65536), slope = quant(1/12.92, 65536);
	return clip(x < decode(id, cutoff) ? x/slope : (pow(x, 1/quant(2.4, 65536))-b)/a);
}

static void cmykXYZ(const double in[4], double xyz[3])
{
	double matrix[3][3];
	matrixFor(SRGB, matrix);
	for (unsigned r = 0; r < 3; r++)
	{
		double value = 0;
		// Interpolate the quantization error at the eight color corners separately
		// from the ideal CMY response. The key plate contributes zero reflectance.
		for (unsigned cell = 0; cell < 8; cell++)
		{
			double corner = 0, weight = 1;
			for (unsigned c = 0; c < 3; c++)
			{
				bool ink = (cell & (4 >> c)) != 0;
				corner += ink ? 0 : matrix[r][c];
				weight *= ink ? in[c] : 1 - in[c];
			}
			value += quant(corner, 32768)*weight;
		}
		xyz[r] = value*(1 - in[3]);
	}
}

static void reference(unsigned src, unsigned dst, unsigned intent, const double input[4], double output[4])
{
	double xyz[3], m[3][3], inv[3][3], rgb[3];
	if (src == CMYK)
		cmykXYZ(input, xyz);
	else if (channels[src] == 1)
		for (unsigned i = 0; i < 3; i++)
			xyz[i] = decode(src, input[0])*d50[i];
	else
	{
		matrixFor(src == AB ? SRGB : src, m);
		for (unsigned i = 0; i < 3; i++)
		{
			rgb[i] = decode(src, input[i]);
			if (src == AB)
				for (unsigned r = 0; r < 3; r++)
					m[r][i] = quant(m[r][i]*32768./65535, 65536)*65535./32768;
		}
		times(m, rgb, xyz);
	}
	// Every fixture has the same media white, so absolute rescaling cancels.
	(void)intent;
	if (channels[dst] == 1)
		output[0] = encode(dst, xyz[1]);
	else
	{
		matrixFor(dst == AB || dst == CMYK ? SRGB : dst, m);
		inverse(m, inv);
		if (dst == AB || dst == CMYK)
			for (unsigned r = 0; r < 3; r++)
				for (unsigned c = 0; c < 3; c++)
					inv[r][c] = quant(inv[r][c]*65535./32768, 65536)*32768./65535;
		times(inv, xyz, rgb);
		for (unsigned c = 0; c < 3; c++)
			output[c] = dst == CMYK ? 1 - clip(rgb[c]) : encode(dst, rgb[c]);
		if (dst == CMYK)
			output[3] = 0;
	}
}

static uint32_t randomState = 7121;

static uint32_t next(void)
{
	randomState = 1664525u*randomState + 1013904223u;
	return randomState >> 8;
}

static unsigned maximum(unsigned a, unsigned b) { return a > b ? a : b; }

int main(void)
{
	ColorSyncProfileRef p[PROFILE_COUNT];
	profiles(p);
	printf("Source | Destination | 8-bit codes | 16-bit codes | Float absolute\n");
	printf("--- | --- | ---: | ---: | ---:\n");
	// The error table uses bounded device coordinates at every depth.
	const void* rangeKey = kColorSyncConvertUseExtendedRange, *rangeValue = kCFBooleanFalse;
	CFDictionaryRef bounded = CFDictionaryCreate(NULL, &rangeKey, &rangeValue, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	unsigned tests = 0, failures = 0;
	for (unsigned s = 0; s < PROFILE_COUNT; s++)
		for (unsigned d = 0; d < PROFILE_COUNT; d++)
		{
			unsigned n = channels[s], m = channels[d], max8 = 0, max16 = 0;
			double maxFloat = 0;
			for (unsigned intent = 0; intent < 4; intent++)
			{
				ColorSyncTransformRef transform = makeTransform(p[s], p[d], intent);
				assert(transform);
				uint8_t in8[PIXELS*4], out8[PIXELS*4];
				uint16_t in16[PIXELS*4], out16[PIXELS*4];
				float inF[PIXELS*4], outF[PIXELS*4];
				for (unsigned i = 0; i < PIXELS; i++)
					for (unsigned c = 0; c < n; c++)
					{
						float x = next()/16777215.f;
						if (i < 2)
							x = (float)i;
						else if (i < 66)
							x = (i-2)/63.f;
						if (s == CMYK && i >= 2 && i < 66 && c == 3)
							x = 0;
						inF[n*i+c] = x;
						in8[n*i+c] = (uint8_t)round(x*255.);
						in16[n*i+c] = (uint16_t)round(x*65535.);
					}
				assert(ColorSyncTransformConvert(transform, PIXELS, 1, out8, kColorSync8BitInteger, 0,
					PIXELS*m, in8, kColorSync8BitInteger, 0, PIXELS*n, NULL));
				assert(ColorSyncTransformConvert(transform, PIXELS, 1, out16, kColorSync16BitInteger, 0,
					2*PIXELS*m, in16, kColorSync16BitInteger, 0, 2*PIXELS*n, NULL));
				assert(ColorSyncTransformConvert(transform, PIXELS, 1, outF, kColorSync32BitFloat, 0,
					4*PIXELS*m, inF, kColorSync32BitFloat, 0, 4*PIXELS*n, bounded));
				for (unsigned i = 0; i < PIXELS; i++)
				{
					double x[4], expected[4];
					for (unsigned c = 0; c < n; c++)
						x[c] = in8[n*i+c]/255.;
					reference(s, d, intent, x, expected);
					for (unsigned c = 0; c < m; c++)
						max8 = maximum(max8, abs((int)round(255*expected[c]) - out8[m*i+c]));
					for (unsigned c = 0; c < n; c++)
						x[c] = in16[n*i+c]/65535.;
					reference(s, d, intent, x, expected);
					for (unsigned c = 0; c < m; c++)
						max16 = maximum(max16, abs((int)round(65535*expected[c]) - out16[m*i+c]));
					for (unsigned c = 0; c < n; c++)
						x[c] = inF[n*i+c];
					reference(s, d, intent, x, expected);
					for (unsigned c = 0; c < m; c++)
						maxFloat = fmax(maxFloat, fabs(expected[c] - outF[m*i+c]));
					if (intent == 1 && i >= 2 && i < 66 && (i > 2 || d != CMYK) && m > 1)
					{
						assert(fabs(outF[m*i] - outF[m*i+1]) < .001);
						assert(fabs(outF[m*i] - outF[m*i+2]) < .001);
					}
				}
				if (intent == 1 && d != CMYK)
					for (unsigned c = 0; c < m; c++)
						assert(outF[(s == CMYK ? 2 : 1)*m+c] > .9998);
				CFRelease(transform);
				tests += PIXELS;
			}
			printf("%s | %s | %u | %u | %.8g\n", names[s], names[d], max8, max16, maxFloat);
			failures += max8 > 1 || max16 > 8 || maxFloat > .0005;
		}
	CFRelease(bounded);
	for (unsigned i = 0; i < PROFILE_COUNT; i++)
		CFRelease(p[i]);
	printf("\n%u colors per output depth, %u pair failures\n", tests, failures);
	return failures != 0;
}
