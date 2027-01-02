// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <stdio.h>

enum { WIDTH = 17, HEIGHT = 3, GUARDED = 768 };

typedef struct {
	ColorSyncDataDepth depth;
	unsigned size;
	ColorSyncDataLayout endian;
	bool little, floating;
} Format;

static bool nativeLittle(void)
{
	uint16_t value = 1;
	uint8_t byte;
	memcpy(&byte, &value, 1);
	return byte == 1;
}

static void writeWord(uint8_t* address, uint32_t word, unsigned n, bool little)
{
	for (unsigned i = 0; i < n; i++)
		address[i] = word >> (little ? 8*i : 8*(n-1-i));
}

static uint32_t readWord(const uint8_t* address, unsigned n, bool little)
{
	uint32_t word = 0;
	for (unsigned i = 0; i < n; i++)
		word += (uint32_t)address[i] << (little ? 8*i : 8*(n-1-i));
	return word;
}

static unsigned colorFirst(unsigned alpha)
{
	return alpha == 2 || alpha == 4 || alpha == 6;
}

static unsigned hasAlpha(unsigned alpha)
{
	return alpha >= 1 && alpha <= 4;
}

static unsigned stride(Format fmt, unsigned alpha)
{
	return fmt.depth == kColorSync10BitInteger ? 4 : fmt.size*(3 + (alpha != 0));
}

static double maxCode(unsigned count)
{
	return count == 1 ? 255. : count == 2 ? 65535. : 4294967295.;
}

static uint16_t halfCode(double value)
{
	if (!value)
		return 0;
	if (value < 0x1p-14)
		return (uint16_t)nearbyint(value*16777216);
	int exponent = (int)floor(log2(value));
	double fraction = ldexp(value, -exponent) - 1;
	return (uint16_t)((exponent + 15)*1024 + nearbyint(fraction*1024));
}

static void writeChannel(uint8_t* p, Format fmt, double value)
{
	uint32_t word;
	if (!fmt.floating)
		word = (uint32_t)round(clip(value)*maxCode(fmt.size));
	else if (fmt.size == 2)
		word = halfCode(value);
	else
	{
		float f = value;
		memcpy(&word, &f, 4);
	}
	writeWord(p, word, fmt.size, fmt.little);
}

static double readChannel(const uint8_t* p, Format fmt)
{
	uint32_t word = readWord(p, fmt.size, fmt.little);
	if (!fmt.floating)
		return word/maxCode(fmt.size);
	if (fmt.size == 2)
	{
		unsigned e = word/1024, mantissa = word%1024;
		return e ? ldexp(1 + mantissa/1024., (int)e - 15) : ldexp(mantissa, -24);
	}
	float f;
	memcpy(&f, &word, 4);
	return f;
}

static bool supported(Format fmt, unsigned alpha)
{
	if ((fmt.size == 1 || fmt.depth == kColorSync32BitFloat) && fmt.endian)
		return false;
	return fmt.depth != kColorSync32BitInteger && (fmt.depth != kColorSync10BitInteger || alpha == 5 || alpha == 6);
}

static bool zeroPadding(Format fmt)
{
	return fmt.depth == kColorSync8BitInteger || fmt.depth == kColorSync16BitInteger ||
		fmt.depth == kColorSync16BitFloat;
}

static void encodePixel(uint8_t* p, Format fmt, unsigned alpha, const float x[3], double a)
{
	unsigned first = colorFirst(alpha);
	const double multiplier = alpha == 1 || alpha == 2 ? a : 1;
	if (fmt.depth == kColorSync10BitInteger)
	{
		uint32_t word = 0;
		for (unsigned c = 0; c < 3; c++)
			word |= (uint32_t)round(clip(x[c])*1023) << (20-10*c);
		writeWord(p, word, 4, fmt.little);
		return;
	}
	for (unsigned c = 0; c < 3; c++)
	{
		uint8_t* sample = p + (first+c)*fmt.size;
		if (fmt.depth == kColorSync8BitInteger && (alpha == 1 || alpha == 2))
			*sample = (uint8_t)floor(clip(x[c]*multiplier)*255 + 1e-12);
		else
			writeChannel(sample, fmt, x[c]*multiplier);
	}
	if (hasAlpha(alpha))
		writeChannel(p + (first ? 0 : 3*fmt.size), fmt, a);
	if (alpha >= 5 && zeroPadding(fmt))
		memset(p + (first ? 0 : 3*fmt.size), 0, fmt.size);
}

static void decodePixel(const uint8_t* p, Format fmt, unsigned alpha, float x[3], double* opacity)
{
	unsigned first = colorFirst(alpha);
	*opacity = 1;
	if (fmt.depth == kColorSync10BitInteger)
	{
		uint32_t word = readWord(p, 4, fmt.little);
		for (unsigned c = 0; c < 3; c++)
			x[c] = ((word >> (20-10*c)) & 1023)/1023.f;
	}
	else
	{
		for (unsigned c = 0; c < 3; c++)
			x[c] = (float)readChannel(p + (first+c)*fmt.size, fmt);
		if (hasAlpha(alpha))
			*opacity = readChannel(p + (first ? 0 : 3*fmt.size), fmt);
	}
	if (alpha == 1 || alpha == 2)
		for (unsigned c = 0; c < 3; c++)
			x[c] = *opacity ? (float)(x[c]/ *opacity) : 0;
}

static void guards(const uint8_t buf[HEIGHT*GUARDED + 22], size_t used, bool cleared)
{
	for (size_t i = 0; i < 11; i++)
	{
		assert(buf[i] == 0xa5);
		assert(buf[11 + HEIGHT*GUARDED + i] == 0xa5);
	}
	for (unsigned y = 0; y < HEIGHT; y++)
		for (size_t j = used; j < GUARDED; j++)
			assert(buf[11+y*GUARDED+j] == (cleared ? 0 : 0xa5));
}

int main(void)
{
	ColorSyncProfileRef s = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	ColorSyncProfileRef d = ColorSyncProfileCreateWithName(kColorSyncDisplayP3Profile);
	ColorSyncTransformRef t = makeTransform(s, d, 1);
	assert(t);
	Format formats[18];
	unsigned count = 0;
	const ColorSyncDataDepth depths[] = {kColorSync8BitInteger, kColorSync16BitInteger,
		kColorSync16BitFloat, kColorSync32BitInteger, kColorSync32BitFloat, kColorSync10BitInteger};
	const unsigned sizes[] = { 1, 2, 2, 4, 4, 4 };
	for (unsigned i = 0; i < sizeof sizes/sizeof sizes[0]; i++)
	{
		unsigned n = sizes[i];
		const ColorSyncDataLayout little = n == 2 ? kColorSyncByteOrder16Little : kColorSyncByteOrder32Little;
		const ColorSyncDataLayout big = n == 2 ? kColorSyncByteOrder16Big : kColorSyncByteOrder32Big;
		const bool floating = i == 2 || i == 4;
		formats[count++] = (Format){depths[i],n,0,nativeLittle(),floating};
		if (n > 1 || i == 0)
		{
			formats[count++] = (Format){depths[i],n,little,true,floating};
			formats[count++] = (Format){depths[i],n,big,false,floating};
		}
	}
	unsigned total = 0, rejected = 0;
	for (unsigned i = 0; i < count; i++)
		for (unsigned alpha = 0; alpha <= 6; alpha++)
		{
			Format a = formats[i];
			uint8_t in[HEIGHT*GUARDED+22];
			float clean[HEIGHT][WIDTH][3], reference[HEIGHT][WIDTH][3];
			double opacity[HEIGHT][WIDTH];
			memset(in, 0xa5, sizeof in);
			for (unsigned row = 0; row < HEIGHT; row++)
				for (unsigned x = 0; x < WIDTH; x++)
				{
					float p[3];
					for (unsigned c = 0; c < 3; c++)
						p[c] = ((x*(c+3)+row+c)%17)/16.f;
					uint8_t* pixel = in+row*GUARDED+11+x*stride(a, alpha);
					encodePixel(pixel, a, alpha, p, (x%5)/4.);
					decodePixel(pixel, a, alpha, clean[row][x], &opacity[row][x]);
				}
			assert(ColorSyncTransformConvert(t, WIDTH, HEIGHT, reference, kColorSync32BitFloat, 0,
				sizeof reference[0], clean, kColorSync32BitFloat, 0, sizeof clean[0], NULL));
			for (unsigned j = 0; j < count; j++)
				for (unsigned beta = 0; beta <= 6; beta++)
				{
					Format b = formats[j];
					uint8_t out[HEIGHT*GUARDED+22], expected[HEIGHT*GUARDED+22];
					memset(out, 0xa5, sizeof out);
					memset(expected, 0xa5, sizeof expected);
					bool ok = ColorSyncTransformConvert(t, WIDTH, HEIGHT, out+11, b.depth, b.endian|beta,
						GUARDED, in+11, a.depth, a.endian|alpha, GUARDED, NULL);
					if (!supported(a, alpha) || !supported(b, beta))
					{
						assert(!ok && !memcmp(out, expected, sizeof out));
						rejected++;
						continue;
					}
					assert(ok);
					guards(out, WIDTH*stride(b, beta), zeroPadding(b));
					for (unsigned row = 0; row < HEIGHT; row++)
						for (unsigned x = 0; x < WIDTH; x++)
						{
							uint8_t* exp = expected+row*GUARDED+11+x*stride(b,beta);
							encodePixel(exp, b, beta, reference[row][x], opacity[row][x]);
							uint8_t* got = out+row*GUARDED+11+x*stride(b,beta);
							if (beta == 5 || beta == 6)
							{
								if (b.depth != kColorSync10BitInteger)
									assert(!memcmp(exp+(colorFirst(beta) ? 0 : 3*b.size),
										got+(colorFirst(beta) ? 0 : 3*b.size), b.size));
								else
									assert(((readWord(exp,4,b.little) ^ readWord(got,4,b.little)) &
										(3u << (colorFirst(beta) ? 30 : 0))) == 0);
							}
							float rgbE[3], rgbG[3];
							double alphaE, alphaG;
							decodePixel(exp, b, beta, rgbE, &alphaE);
							decodePixel(got, b, beta, rgbG, &alphaG);
							assert(fabs(alphaE-alphaG) < 1e-6);
							double tolerance = b.floating ? b.size == 2 ? .0005 : .000002 :
								b.depth == kColorSync10BitInteger ? 1.01/1023 : 1.01/maxCode(b.size) + 1e-7;
							if ((beta == 1 || beta == 2) && alphaE > 0)
								tolerance /= alphaE;
							for (unsigned c = 0; c < 3; c++)
								assert(fabs(rgbE[c] - rgbG[c]) <= tolerance);
						}
					total++;
				}
			guards(in, WIDTH*stride(a,alpha), false);
		}

	uint8_t original[HEIGHT*GUARDED+22], same[HEIGHT*GUARDED+22], expected[HEIGHT*GUARDED+22];
	memset(original, 0xa5, sizeof original);
	memset(expected, 0xa5, sizeof expected);
	for (unsigned y = 0; y < HEIGHT; y++)
		for (unsigned i = 0; i < WIDTH*4; i++)
			original[y*GUARDED+11+i] = (uint8_t)(i+y);
	memcpy(same, original, sizeof same);
	assert(ColorSyncTransformConvert(t, WIDTH, HEIGHT, expected+11, kColorSync16BitInteger, kColorSyncAlphaFirst,
		GUARDED, original+11, kColorSync8BitInteger, kColorSyncAlphaLast, GUARDED, NULL));
	assert(ColorSyncTransformConvert(t, WIDTH, HEIGHT, same+11, kColorSync16BitInteger, kColorSyncAlphaFirst,
		GUARDED, same+11, kColorSync8BitInteger, kColorSyncAlphaLast, GUARDED, NULL));
	assert(!memcmp(same, expected, sizeof same));
	memcpy(same, original, sizeof same);
	assert(!ColorSyncTransformConvert(t, WIDTH, HEIGHT, same+11, kColorSync16BitInteger,
		kColorSyncByteOrder32Big, GUARDED, same+11, kColorSync8BitInteger, 0, GUARDED, NULL));
	assert(!ColorSyncTransformConvert(t, WIDTH, HEIGHT, same+11, kColorSync16BitInteger,
		0, 0, same+11, kColorSync8BitInteger, 0, GUARDED, NULL));
	assert(!ColorSyncTransformConvert(t, WIDTH, HEIGHT, same+11, kColorSync1BitGamut,
		0, GUARDED, same+11, kColorSync8BitInteger, 0, GUARDED, NULL));
	assert(!memcmp(same, original, sizeof same));
	CFRelease(t);
	CFRelease(s);
	CFRelease(d);
	printf("%u valid and %u rejected format pairs, guards and in-place expansion passed\n", total, rejected);
	return 0;
}
