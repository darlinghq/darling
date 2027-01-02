// Copyright (C) 2027 Lubos Dolezel
#ifndef _COLOR_SYNC_TEST_FIXTURES_H_
#define _COLOR_SYNC_TEST_FIXTURES_H_

#include <ColorSync/ColorSync.h>
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { SRGB, P3, ADOBE, GRAY18, GRAY22, CMYK, AB, PROFILE_COUNT };
static const char* const names[] = { "sRGB", "P3", "Adobe", "Gray18", "Gray22", "CMYK-mft2", "RGB-mAB" };
static const unsigned channels[] = { 3, 3, 3, 1, 1, 4, 3 };

// IEC 61966-2-1, CSS Color 4 Display P3 and Adobe RGB (1998) primaries, respectively.
// These are the s15Fixed16 codes obtained from the published xy coordinates,
// D65 white and the ICC.1:2010 D50/Bradford equations.
static const int32_t matrixCodes[3][3][3] = {
	{{28576,25239,9375},{14581,46983,3972},{912,6361,46787}},
	{{33759,19135,10296},{15807,45367,4363},{-69,2745,51385}},
	{{39960,13453,9777},{20389,41004,4143},{1276,3989,48795}}
};
static const double d50[3] = { .9642, 1, .8249 };

static inline double clip(double x) { return fmin(1, fmax(0, x)); }

static inline void be16(uint8_t* b, unsigned value)
{
	b[0] = value >> 8;
	b[1] = value;
}

static inline void be32(uint8_t* b, uint32_t value)
{
	be16(b, value >> 16);
	be16(b+2, value);
}

static inline void fixed(uint8_t* b, double x)
{
	be32(b, (uint32_t)(int32_t)round(x * 65536));
}

static inline double quant(double x, double n)
{
	return round(x*n)/n;
}

static void matrixFor(unsigned id, double m[3][3])
{
	for (unsigned r = 0; r < 3; r++)
		for (unsigned c = 0; c < 3; c++)
			m[r][c] = matrixCodes[id][r][c]/65536.;
}

static void times(const double a[3][3], const double x[3], double y[3])
{
	for (unsigned r = 0; r < 3; r++)
	{
		y[r] = 0;
		for (unsigned c = 0; c < 3; c++)
			y[r] += a[r][c]*x[c];
	}
}

// Gauss-Jordan reference inverse.
static void inverse(const double a[3][3], double inv[3][3])
{
	double augmented[3][6] = {0};
	for (unsigned r = 0; r < 3; r++)
	{
		memcpy(augmented[r], a[r], 3*sizeof(double));
		augmented[r][3+r] = 1;
	}
	for (unsigned c = 0; c < 3; c++)
	{
		double divisor = augmented[c][c];
		assert(fabs(divisor) > 1e-5);
		for (unsigned i = 0; i < 6; i++)
			augmented[c][i] /= divisor;
		for (unsigned r = 0; r < 3; r++)
			if (r != c)
			{
				double factor = augmented[r][c];
				for (unsigned i = 0; i < 6; i++)
					augmented[r][i] -= factor*augmented[c][i];
			}
	}
	for (unsigned r = 0; r < 3; r++)
		memcpy(inv[r], augmented[r]+3, 3*sizeof(double));
}

static inline void putTag(ColorSyncMutableProfileRef p, CFStringRef signature, uint8_t* bytes, size_t length)
{
	CFDataRef tag = CFDataCreate(NULL, bytes, (CFIndex)length);
	assert(tag);
	ColorSyncProfileSetTag(p, signature, tag);
	CFRelease(tag);
}

static ColorSyncMutableProfileRef newProfile(const char* signature, const char* pcs, unsigned major)
{
	ColorSyncProfileRef rgb = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	assert(rgb);
	ColorSyncMutableProfileRef profile = ColorSyncProfileCreateMutableCopy(rgb);
	CFRelease(rgb);
	assert(profile);
	const CFStringRef remove[] = { CFSTR("chad"), CFSTR("rXYZ"), CFSTR("gXYZ"), CFSTR("bXYZ"),
		CFSTR("rTRC"), CFSTR("gTRC"), CFSTR("bTRC") };
	for (unsigned i = 0; i < sizeof remove / sizeof remove[0]; i++)
		ColorSyncProfileRemoveTag(profile, remove[i]);
	CFDataRef original = ColorSyncProfileCopyHeader(profile);
	CFMutableDataRef edited = CFDataCreateMutableCopy(NULL, 128, original);
	CFRelease(original);
	const uint32_t version = (major << 24) | 0x00400000;
	const uint32_t klass = 0x70727472;
	uint32_t colorSpace = 0, pcsSpace = 0;
	for (unsigned i = 0; i < 4; i++)
	{
		colorSpace = (colorSpace << 8) | (uint8_t)signature[i];
		pcsSpace = (pcsSpace << 8) | (uint8_t)pcs[i];
	}
	uint8_t* header = CFDataGetMutableBytePtr(edited);
	memcpy(header+8, &version, 4);
	memcpy(header+12, &klass, 4);
	memcpy(header+16, &colorSpace, 4);
	memcpy(header+20, &pcsSpace, 4);
	ColorSyncProfileSetHeader(profile, edited);
	CFRelease(edited);
	return profile;
}

static ColorSyncProfileRef cmykProfile(void)
{
	ColorSyncMutableProfileRef profile = newProfile("CMYK", "XYZ ", 4);
	double m[3][3], inv[3][3];
	matrixFor(SRGB, m);
	inverse(m, inv);
	for (unsigned reverse = 0; reverse < 2; reverse++)
	{
		unsigned in = reverse ? 3 : 4, out = reverse ? 4 : 3;
		uint8_t tag[204] = {0};
		memcpy(tag, "mft2", 4);
		tag[8] = in;
		tag[9] = out;
		tag[10] = 2;
		for (unsigned r = 0; r < 3; r++)
			for (unsigned c = 0; c < 3; c++)
				fixed(tag+12+4*(r*3+c), reverse ? inv[r][c]*65535./32768 : r == c);
		be16(tag+48, 2);
		be16(tag+50, 2);
		size_t at = 52;
		for (unsigned c = 0; c < in; c++, at += 4)
			be16(tag+at+2, 65535);
		for (unsigned cell = 0; cell < (1u << in); cell++)
		{
			if (!reverse)
			{
				// Unit CMYK cube with ideal subtractive channels and a shared key plate.
				double rgb[3] = {0}, xyz[3];
				if (!(cell & 1))
					for (unsigned c = 0; c < 3; c++)
						rgb[c] = !(cell & (8 >> c));
				times(m, rgb, xyz);
				for (unsigned c = 0; c < 3; c++, at += 2)
					be16(tag+at, (unsigned)round(32768*xyz[c]));
			}
			else
			{
				for (unsigned c = 0; c < 4; c++, at += 2)
					be16(tag+at, c < 3 && !(cell & (4 >> c)) ? 65535 : 0);
			}
		}
		for (unsigned c = 0; c < out; c++, at += 4)
			be16(tag+at+2, 65535);
		putTag(profile, reverse ? kColorSyncSigBToA0Tag : kColorSyncSigAToB0Tag, tag, at);
	}
	return profile;
}

static inline void identities(uint8_t* data, unsigned n)
{
	for (unsigned i = 0; i < n; i++)
		memcpy(data + 12*i, "curv", 4);
}

static ColorSyncProfileRef abProfile(void)
{
	ColorSyncMutableProfileRef profile = newProfile("RGB ", "XYZ ", 4);
	double m[3][3], inv[3][3];
	matrixFor(SRGB, m);
	inverse(m, inv);
	for (unsigned reverse = 0; reverse < 2; reverse++)
	{
		uint8_t tag[256] = {0};
		memcpy(tag, reverse ? "mBA " : "mAB ", 4);
		tag[8] = tag[9] = 3;
		be32(tag+12, 32);
		be32(tag+16, 68);
		be32(tag+20, 116);
		be32(tag+24, 152);
		be32(tag+28, 220);
		identities(tag+32, 3);
		identities(tag+116, 3);
		identities(tag+220, 3);
		for (unsigned r = 0; r < 3; r++)
			for (unsigned c = 0; c < 3; c++)
				fixed(tag+68+4*(r*3+c), reverse ? inv[r][c]*65535./32768 : m[r][c]*32768./65535);
		tag[152] = tag[153] = tag[154] = 2;
		tag[168] = 2;
		for (unsigned cell = 0; cell < 8; cell++)
			for (unsigned c = 0; c < 3; c++)
				be16(tag+172+2*(3*cell+c), cell & (4 >> c) ? 65535 : 0);
		putTag(profile, reverse ? kColorSyncSigBToA0Tag : kColorSyncSigAToB0Tag, tag, sizeof tag);
	}
	return profile;
}

static inline void profiles(ColorSyncProfileRef p[PROFILE_COUNT])
{
	p[SRGB] = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	p[P3] = ColorSyncProfileCreateWithName(kColorSyncDisplayP3Profile);
	p[ADOBE] = ColorSyncProfileCreateWithName(kColorSyncAdobeRGB1998Profile);
	p[GRAY18] = ColorSyncProfileCreateWithName(kColorSyncGenericGrayProfile);
	p[GRAY22] = ColorSyncProfileCreateWithName(kColorSyncGenericGrayGamma22Profile);
	p[CMYK] = cmykProfile();
	p[AB] = abProfile();
	for (unsigned i = 0; i < PROFILE_COUNT; i++)
		assert(p[i] && ColorSyncProfileVerify(p[i], NULL, NULL));
}

static CFArrayRef profileSequence(ColorSyncProfileRef a, ColorSyncProfileRef b, CFStringRef intent)
{
	const void* keys[] = {kColorSyncProfile, kColorSyncRenderingIntent, kColorSyncTransformTag};
	const void* values[] = {a ? (CFTypeRef)a : kCFNull, intent, kColorSyncTransformDeviceToPCS};
	CFDictionaryRef forward = CFDictionaryCreate(NULL, keys, values, 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	values[0] = b ? (CFTypeRef)b : kCFNull;
	values[2] = kColorSyncTransformPCSToDevice;
	CFDictionaryRef reverse = CFDictionaryCreate(NULL, keys, values, 3,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void* entries[] = {forward, reverse};
	CFArrayRef sequence = CFArrayCreate(NULL, entries, 2, &kCFTypeArrayCallBacks);
	CFRelease(forward);
	CFRelease(reverse);
	return sequence;
}

static inline ColorSyncTransformRef makeTransform(ColorSyncProfileRef a, ColorSyncProfileRef b, unsigned intent)
{
	const CFStringRef intents[] = { kColorSyncRenderingIntentPerceptual, kColorSyncRenderingIntentRelative,
		kColorSyncRenderingIntentSaturation, kColorSyncRenderingIntentAbsolute };
	CFArrayRef seq = profileSequence(a, b, intents[intent]);
	ColorSyncTransformRef t = ColorSyncTransformCreate(seq, NULL);
	CFRelease(seq);
	return t;
}

#endif
