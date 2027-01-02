// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <stdio.h>

static void test_profile_draft(void)
{
	ColorSyncMutableProfileRef p = ColorSyncProfileCreateMutable();
	assert(p);
	CFErrorRef error = NULL;
	assert(!ColorSyncProfileCopyData(p, &error) && !error);
	assert(!ColorSyncProfileCopyHeader(p));
	const ColorSyncMD5 digest = ColorSyncProfileGetMD5(p);
	const uint8_t zero[16] = {0};
	assert(!memcmp(zero, digest.digest, sizeof zero));

	uint8_t tag[12] = "curv";
	putTag(p, CFSTR("kTRC"), tag, sizeof tag);
	assert(ColorSyncProfileContainsTag(p, CFSTR("kTRC")));
	assert(!ColorSyncProfileCopyData(p, &error) && !error);
	assert(!ColorSyncProfileCopyHeader(p));

	ColorSyncProfileRef gray = ColorSyncProfileCreateWithName(kColorSyncGenericGrayProfile);
	assert(gray);
	CFDataRef header = ColorSyncProfileCopyHeader(gray);
	assert(header && CFDataGetLength(header) == 128);
	uint32_t signature;
	memcpy(&signature, CFDataGetBytePtr(header)+36, sizeof signature);
	assert(signature == 0x61637370);
	ColorSyncProfileSetHeader(p, header);
	CFDataRef readback = ColorSyncProfileCopyHeader(p);
	assert(readback && CFEqual(readback, header));
	CFDataRef data = ColorSyncProfileCopyData(p, &error);
	assert(data && !error && !memcmp(CFDataGetBytePtr(data)+36, "acsp", 4));
	CFRelease(data);
	CFRelease(readback);
	CFRelease(header);
	CFRelease(gray);
	CFRelease(p);
}

static void test_profile_open_errors(void)
{
	uint8_t bytes[156] = {0};
	for (unsigned i = 0; i < 5; i++)
	{
		memset(bytes, 0, sizeof bytes);
		size_t length = i == 0 ? 0 : i == 1 ? 16 : sizeof bytes;
		be32(bytes, sizeof bytes);
		be32(bytes+8, 0x04300000);
		memcpy(bytes+12, "mntrRGB XYZ ", 12);
		if (i >= 3)
			memcpy(bytes+36, "acsp", 4);
		if (i == 3)
			be32(bytes+128, UINT32_MAX);
		if (i == 4)
		{
			be32(bytes+128, 1);
			memcpy(bytes+132, "wtpt", 4);
			be32(bytes+136, 0xfffffffcu);
			be32(bytes+140, 20);
		}
		CFDataRef input = CFDataCreate(NULL, bytes, (CFIndex)length);
		CFErrorRef error = NULL;
		assert(!ColorSyncProfileCreate(input, &error) && !error);
		CFRelease(input);
	}
}

static void powerCurve(ColorSyncMutableProfileRef p, double g)
{
	uint8_t tag[16] = "para";
	fixed(tag+12, g);
	putTag(p, kColorSyncSigRedTRCTag, tag, sizeof tag);
	putTag(p, kColorSyncSigGreenTRCTag, tag, sizeof tag);
	putTag(p, kColorSyncSigBlueTRCTag, tag, sizeof tag);
}

static void test_profile_gamma(void)
{
	const CFStringRef names[] = { kColorSyncSRGBProfile, kColorSyncDisplayP3Profile,
		kColorSyncAdobeRGB1998Profile, kColorSyncITUR2020Profile, kColorSyncGenericRGBProfile,
		kColorSyncGenericGrayProfile, kColorSyncGenericGrayGamma22Profile, kColorSyncDCIP3Profile, kColorSyncROMMRGBProfile };
	const bool wide[] = {false, true, true, true, false, false, false, true, true};
	const double gamma[] = { 2.2, 2.2, 563/256., 1.9, 1.8, 1.8, 2.2, 2.6, 1.8 };
	CFErrorRef error = NULL;
	for (unsigned i = 0; i < sizeof names/sizeof names[0]; i++)
	{
		ColorSyncProfileRef src = ColorSyncProfileCreateWithName(names[i]);
		assert(src && ColorSyncProfileIsWideGamut(src) == wide[i]);
		assert(!ColorSyncProfileIsHLGBased(src) && !ColorSyncProfileIsPQBased(src));
		assert(fabs(ColorSyncProfileEstimateGamma(src, &error) - gamma[i]) < .00002 && !error);
		CFRelease(src);
	}
	assert(fabs(ColorSyncProfileEstimateGammaWithDisplayID(INT32_MAX, &error) - 2.2) < .000001 && !error);
	ColorSyncProfileRef rgb = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	ColorSyncMutableProfileRef hdr = ColorSyncProfileCreateMutableCopy(rgb);
	CFRelease(rgb);
	uint8_t coding[] = {'c','i','c','p',0,0,0,0,9,16,0,1};
	putTag(hdr, CFSTR("cicp"), coding, sizeof coding);
	assert(ColorSyncProfileIsPQBased(hdr) && !ColorSyncProfileIsHLGBased(hdr));
	coding[9] = 18;
	putTag(hdr, CFSTR("cicp"), coding, sizeof coding);
	assert(!ColorSyncProfileIsPQBased(hdr) && ColorSyncProfileIsHLGBased(hdr));
	putTag(hdr, CFSTR("cicp"), coding, sizeof coding - 1);
	assert(!ColorSyncProfileIsPQBased(hdr) && !ColorSyncProfileIsHLGBased(hdr));
	CFRelease(hdr);
}

static bool checkModule(ColorSyncCMMRef module, void* context)
{
	unsigned* count = context;
	(*count)++;
	CFStringRef id = ColorSyncCMMCopyCMMIdentifier(module);
	CFStringRef name = ColorSyncCMMCopyLocalizedName(module);
	assert(id && CFEqual(id, CFSTR("com.apple.cmm")));
	assert(name && CFEqual(name, CFSTR("Apple CMM")));
	CFBundleRef bundle = ColorSyncCMMGetBundle(module);
	assert(!bundle && !ColorSyncCMMCreate(bundle));
	CFRelease(id);
	CFRelease(name);
	return false;
}

static void test_pixels(ColorSyncTransformRef id)
{
	assert(kColorSync32BitFloat == 7 && kColorSync10BitInteger == 8);
	const float in[] = {-.25f,.2f,1.25f, .875f,.5f,.125f};
	float out[6] = {0};
	assert(ColorSyncTransformConvert(id, 2, 1, out, kColorSync32BitFloat, 0, sizeof out,
		in, 6, 0, sizeof in, NULL));
	for (unsigned c = 0; c < 6; c++)
		assert(fabs(out[c]-in[c]) < .000001);

	const uint8_t src[] = {16,80,224,127, 147,24,64,255};
	uint8_t padded[24];
	memset(padded, 0xa5, sizeof padded);
	assert(ColorSyncTransformConvert(id, 0, 1, padded+2, kColorSync8BitInteger, kColorSyncAlphaLast, 12,
		src, kColorSync8BitInteger, kColorSyncAlphaLast, sizeof src, NULL));
	for (unsigned i = 0; i < sizeof padded; i++)
		assert(padded[i] == 0xa5);
	assert(ColorSyncTransformConvert(id, 2, 1, padded+2, kColorSync8BitInteger, kColorSyncAlphaPremultipliedLast, 12,
		src, kColorSync8BitInteger, kColorSyncAlphaLast, sizeof src, NULL));
	const uint8_t expected[] = {7,39,111,127,147,24,64,255,0,0,0,0};
	assert(!memcmp(padded+2, expected, sizeof expected));
	assert(padded[1] == 0xa5 && padded[14] == 0xa5);

	for (unsigned which = 0; which < 2; which++)
	{
		ColorSyncDataLayout layout = which ? kColorSyncAlphaNoneSkipFirst : kColorSyncAlphaNoneSkipLast;
		memset(padded, 0xa5, sizeof padded);
		assert(ColorSyncTransformConvert(id, 2, 1, padded+2, kColorSync10BitInteger,
			layout | kColorSyncByteOrder32Big, 12, src, kColorSync8BitInteger, kColorSyncAlphaLast, sizeof src, NULL));
		uint32_t red = 64, green = 321, blue = 899;
		uint32_t packed = red << 20 | green << 10 | blue;
		uint8_t first[4];
		be32(first,packed);
		assert(!memcmp(padded+2, first, sizeof first));
		assert(padded[1] == 0xa5 && padded[10] == 0xa5 && padded[14] == 0xa5);
	}
	memset(padded, 0xa5, sizeof padded);
	assert(!ColorSyncTransformConvert(id, 2, 1, padded, kColorSync10BitInteger, kColorSyncAlphaLast,
		12, src, kColorSync8BitInteger, kColorSyncAlphaLast, sizeof src, NULL));
	assert(!ColorSyncTransformConvert(id, 2, 1, padded, kColorSync32BitInteger, kColorSyncAlphaNone,
		sizeof padded, src, kColorSync8BitInteger, kColorSyncAlphaLast, sizeof src, NULL));
	assert(!ColorSyncTransformConvert(id, 1, 1, padded, kColorSync1BitGamut, 0,
		sizeof padded, src, kColorSync8BitInteger, kColorSyncAlphaLast, sizeof src, NULL));
	for (unsigned i = 0; i < sizeof padded; i++)
		assert(padded[i] == 0xa5);
}

static void test_fragments(ColorSyncProfileRef linear, ColorSyncProfileRef gamma)
{
	CFArrayRef seq = profileSequence(linear, gamma, kColorSyncRenderingIntentRelative);
	CFMutableArrayRef input = CFArrayCreateMutableCopy(NULL, 0, seq);
	ColorSyncTransformRef t = ColorSyncTransformCreate(input, NULL);
	assert(t);
	CFArrayRemoveAllValues(input);
	CFRelease(input);
	CFArrayRef borrowed = ColorSyncTransformGetProfileSequence(t);
	assert(borrowed && CFEqual(borrowed, seq));

	CFDictionaryRef options = CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFArrayRef fragment = ColorSyncCreateCodeFragment(seq, options);
	assert(fragment && CFGetTypeID(fragment) == CFArrayGetTypeID() && CFArrayGetCount(fragment) == 3);
	CFDictionaryRef first = CFArrayGetValueAtIndex(fragment, 0);
	assert(CFEqual(CFDictionaryGetValue(first, kColorSyncTransformCodeFragmentType),
		kColorSyncTransformParametricConversionData));
	CFArrayRef parameters = CFDictionaryGetValue(first, kColorSyncConversionParamCurve0);
	assert(parameters && CFArrayGetCount(parameters) == 7);
	double exponent = 0;
	assert(CFNumberGetValue(CFArrayGetValueAtIndex(parameters, 0), kCFNumberDoubleType, &exponent));
	assert(fabs(exponent - 1/2.2) < 1e-5);
	CFDataRef digest = CFDictionaryGetValue(first, kColorSyncTransformCodeFragmentMD5);
	assert(digest && CFDataGetLength(digest) == 16);
	CFRelease(options);
	CFRelease(fragment);
	CFTypeRef sampled = ColorSyncTransformCopyProperty(t,kColorSyncTransformSimplifiedConversionData,NULL);
	assert(sampled && CFGetTypeID(sampled) == CFArrayGetTypeID());
	first = CFArrayGetValueAtIndex(sampled,0);
	CFDataRef values = CFDictionaryGetValue(first,kColorSyncConversion3DLut);
	assert(values && CFDataGetLength(values) == 17*17*17*3*2);
	CFRelease(t);
	assert(CFArrayGetCount(sampled) == 1);
	CFRelease(sampled);
	CFArrayRef identity = profileSequence(linear, linear, kColorSyncRenderingIntentRelative);
	ColorSyncTransformRef id = ColorSyncTransformCreate(identity, NULL);
	assert(id && !ColorSyncTransformCopyProperty(id, kColorSyncTransformSimplifiedConversionData, NULL));
	CFRelease(id);
	CFDictionaryRef empty = CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFArrayRef grid = ColorSyncCreateCodeFragment(identity, empty);
	assert(grid && CFArrayGetCount(grid) == 1);
	CFDictionaryRef gridInfo = CFArrayGetValueAtIndex(grid, 0);
	CFDataRef gridData = CFDictionaryGetValue(gridInfo, kColorSyncConversion3DLut);
	assert(gridData && CFDataGetLength(gridData) == 2*2*2*3*2);
	CFRelease(grid);
	CFRelease(empty);
	CFRelease(identity);
	CFRelease(seq);
}

int main(void)
{
	assert(ColorSyncAPIVersion() == 0x1b000000);
	test_profile_draft();
	test_profile_open_errors();
	test_profile_gamma();
	unsigned count = 0;
	ColorSyncIterateInstalledCMMs(checkModule, &count);
	assert(count == 1);
	ColorSyncProfileRef rgb = ColorSyncProfileCreateWithName(kColorSyncSRGBProfile);
	ColorSyncMutableProfileRef linear = ColorSyncProfileCreateMutableCopy(rgb);
	ColorSyncMutableProfileRef gamma = ColorSyncProfileCreateMutableCopy(rgb);
	CFRelease(rgb);
	powerCurve(linear, 1);
	powerCurve(gamma, 2.2);
	ColorSyncTransformRef id = makeTransform(linear, linear, 1);
	assert(id);
	test_pixels(id);
	CFRelease(id);
	test_fragments(linear, gamma);
	CFRelease(linear);
	CFRelease(gamma);
	puts("macOS observations for profile, CMM, pixels and fragments passed");
	return 0;
}
