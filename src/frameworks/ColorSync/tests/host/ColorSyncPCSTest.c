// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <stdio.h>

static ColorSyncTransformRef single(ColorSyncProfileRef profile, CFStringRef tag, CFStringRef intent)
{
	const void* keys[] = {kColorSyncProfile, kColorSyncRenderingIntent, kColorSyncTransformTag};
	const void* values[] = {profile, intent, tag};
	CFDictionaryRef dict = CFDictionaryCreate(NULL, keys, values, 3, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void* value = dict;
	CFArrayRef array = CFArrayCreate(NULL, &value, 1, &kCFTypeArrayCallBacks);
	ColorSyncTransformRef transform = ColorSyncTransformCreate(array, NULL);
	CFRelease(array);
	CFRelease(dict);
	return transform;
}

static size_t lut(uint8_t* bytes, bool lut8, unsigned in, unsigned out, const double* samples)
{
	unsigned values = lut8 ? 256 : 2;
	unsigned width = lut8 ? 1 : 2;
	memcpy(bytes, lut8 ? "mft1" : "mft2", 4);
	bytes[8] = in;
	bytes[9] = out;
	bytes[10] = 2;
	for (unsigned i = 0; i < 3; i++)
		fixed(bytes + 12 + i*16, 1);
	size_t at = lut8 ? 48 : 52;
	if (!lut8)
	{
		be16(bytes+48, values);
		be16(bytes+50, values);
	}
	for (unsigned c = 0; c < in; c++)
		for (unsigned i = 0; i < values; i++, at += width)
			if (lut8)
				bytes[at] = i;
			else
				be16(bytes+at, 65535*i);
	for (unsigned i = 0; i < (1u << in)*out; i++, at += width)
		if (lut8)
			bytes[at] = (uint8_t)round(255*samples[i]);
		else
			be16(bytes+at, (unsigned)round(65535*samples[i]));
	for (unsigned c = 0; c < out; c++)
		for (unsigned i = 0; i < values; i++, at += width)
			if (lut8)
				bytes[at] = i;
			else
				be16(bytes+at, 65535*i);
	return at;
}

static void labEncoding(unsigned version, bool lut8)
{
	ColorSyncMutableProfileRef p = newProfile("Lab ", "Lab ", version);
	double samples[24];
	for (unsigned i = 0; i < 24; i++)
		samples[i] = (i/3 & (4u >> (i%3))) != 0;
	uint8_t bytes[1664] = {0};
	putTag(p, kColorSyncSigAToB0Tag, bytes, lut(bytes, lut8, 3, 3, samples));
	putTag(p, kColorSyncSigBToA0Tag, bytes, lut(bytes, lut8, 3, 3, samples));
	ColorSyncTransformRef forward = single(p, kColorSyncTransformDeviceToPCS, kColorSyncRenderingIntentRelative);
	ColorSyncTransformRef reverse = single(p, kColorSyncTransformPCSToDevice, kColorSyncRenderingIntentRelative);
	assert(forward && reverse);
	float source[3][3] = { {.5,.47,.52}, {.8,.54,.48}, {.2,.46,.54} };
	float lab[3][3], back[3][3];
	assert(ColorSyncTransformConvert(forward, 3, 1, lab, kColorSync32BitFloat, 0, sizeof lab,
		source, kColorSync32BitFloat, 0, sizeof source, NULL));
	double factor = version == 2 && !lut8 ? 65535./65280 : 1;
	for (unsigned i = 0; i < 3; i++)
	{
		assert(fabs(lab[i][0] - 100*factor*source[i][0]) < .00001);
		for (unsigned c = 1; c < 3; c++)
			assert(fabs(lab[i][c] - (255*factor*source[i][c] - 128)) < .00001);
	}
	assert(ColorSyncTransformConvert(reverse, 3, 1, back, kColorSync32BitFloat, 0, sizeof back,
		lab, kColorSync32BitFloat, 0, sizeof lab, NULL));
	for (unsigned i = 0; i < 3; i++)
		for (unsigned j = 0; j < 3; j++)
			assert(fabs(back[i][j] - source[i][j]) < .000002);
	CFRelease(forward);
	CFRelease(reverse);
	CFRelease(p);
}

static void intentsAndGamut(void)
{
	ColorSyncMutableProfileRef p = newProfile("GRAY", "XYZ ", 4);
	uint8_t white[20] = "XYZ ";
	fixed(white+8, .9);
	fixed(white+12, .8);
	fixed(white+16, .7);
	putTag(p, kColorSyncSigMediaWhitePointTag, white, sizeof white);
	uint8_t bytes[1664] = {0};
	const CFStringRef intent[] = { kColorSyncRenderingIntentPerceptual, kColorSyncRenderingIntentRelative,
		kColorSyncRenderingIntentSaturation, kColorSyncRenderingIntentAbsolute, kColorSyncRenderingIntentUseProfileHeader };
	const CFStringRef tags[] = {kColorSyncSigAToB0Tag, kColorSyncSigAToB1Tag, kColorSyncSigAToB2Tag};
	for (unsigned i = 0; i < 3; i++)
	{
		double samples[] = {0, 0, 0, d50[0]/2, (i+1)/8., d50[2]/2};
		putTag(p, tags[i], bytes, lut(bytes, false, 1, 3, samples));
	}
	for (unsigned i = 0; i < 5; i++)
	{
		ColorSyncTransformRef transform = single(p, kColorSyncTransformDeviceToPCS, intent[i]);
		assert(transform);
		float source = 1, dst[3];
		assert(ColorSyncTransformConvert(transform, 1, 1, dst, kColorSync32BitFloat, 0, sizeof dst,
			&source, kColorSync32BitFloat, 0, sizeof source, NULL));
		const double expected[] = {.25, .50, .75, .40, .25};
		assert(fabs(dst[1] - expected[i]) < .00002);
		CFRelease(transform);
	}
	double gamut[8];
	for (unsigned i = 0; i < 8; i++)
		gamut[i] = i & 2 ? 1 : 0;
	putTag(p, kColorSyncSigGamutTag, bytes, lut(bytes, true, 3, 1, gamut));
	ColorSyncTransformRef check = single(p, kColorSyncTransformGamutCheck, kColorSyncRenderingIntentRelative);
	assert(check);
	float data[17][3];
	for (unsigned i = 0; i < 17; i++)
	{
		data[i][0] = .5;
		data[i][1] = i%2 ? 1.4 : .4;
		data[i][2] = .5;
	}
	uint8_t bits[] = { 0, 0, 0x7f, 0xb7 };
	assert(ColorSyncTransformConvert(check, 17, 1, bits, kColorSync1BitGamut, 0, sizeof bits,
		data, kColorSync32BitFloat, 0, sizeof data, NULL));
	assert(bits[0] == 0x55 && bits[1] == 0x55 && bits[2] == 0x7f && bits[3] == 0xb7);
	CFRelease(check);
	CFRelease(p);
}

static void bpc(void)
{
	ColorSyncMutableProfileRef dark = newProfile("GRAY", "XYZ ", 4);
	double samples[] = { .1*d50[0], .1, .1*d50[2], .5*d50[0], .5, .5*d50[2] };
	uint8_t bytes[128] = {0};
	putTag(dark, kColorSyncSigAToB0Tag, bytes, lut(bytes, false, 1, 3, samples));
	ColorSyncProfileRef gray = ColorSyncProfileCreateWithName(kColorSyncGenericGrayGamma22Profile);
	CFArrayRef seq = profileSequence(dark, gray, kColorSyncRenderingIntentRelative);
	const void* key = kColorSyncBlackPointCompensation, *val = kCFBooleanTrue;
	CFDictionaryRef options = CFDictionaryCreate(NULL, &key, &val, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	ColorSyncTransformRef plain = ColorSyncTransformCreate(seq, NULL);
	ColorSyncTransformRef compensated = ColorSyncTransformCreate(seq, options);
	assert(plain && compensated);
	float in[] = {0, .5, 1}, out[3];
	assert(ColorSyncTransformConvert(plain, 3, 1, out, kColorSync32BitFloat, 0, sizeof out,
		in, kColorSync32BitFloat, 0, sizeof in, NULL));
	assert(out[0] > .45 && out[0] < .49);
	assert(ColorSyncTransformConvert(compensated, 3, 1, out, kColorSync32BitFloat, 0, sizeof out,
		in, kColorSync32BitFloat, 0, sizeof in, NULL));
	assert(out[0] < .00001 && out[1] > .70 && out[2] > .9999);
	CFRelease(plain);
	CFRelease(compensated);
	CFRelease(options);
	CFRelease(seq);
	CFRelease(gray);
	CFRelease(dark);
}

int main(void)
{
	labEncoding(2, false);
	labEncoding(2, true);
	labEncoding(4, false);
	intentsAndGamut();
	bpc();
	puts("Lab v2/v4, lut8, intent selection, one-bit gamut and black-point compensation passed");
}
