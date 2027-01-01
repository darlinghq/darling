// Copyright (C) 2027 Lubos Dolezel
#include "ColorSyncFixtures.h"
#include <limits.h>
#include <stdio.h>
#include <time.h>
#include <sys/resource.h>

static void profileEditing(ColorSyncProfileRef rgb)
{
	ColorSyncMutableProfileRef p = ColorSyncProfileCreateMutable();
	assert(p);
	assert(!ColorSyncProfileCopyData(p, NULL));
	assert(!ColorSyncProfileVerify(p, NULL, NULL));
	CFDataRef header = ColorSyncProfileCopyHeader(rgb);
	assert(header && CFDataGetLength(header) == 128);
	ColorSyncProfileSetHeader(p, header);
	CFRelease(header);
	CFDataRef original = ColorSyncProfileCopyData(p, NULL);
	assert(original && CFDataGetLength(original) == 132);
	CFArrayRef keys = ColorSyncProfileCopyTagSignatures(rgb);
	for (CFIndex i = 0; i < CFArrayGetCount(keys); i++)
	{
		CFStringRef key = CFArrayGetValueAtIndex(keys, i);
		CFDataRef tag = ColorSyncProfileCopyTag(rgb, key);
		assert(tag);
		ColorSyncProfileSetTag(p, key, tag);
		CFDataRef readback = ColorSyncProfileCopyTag(p, key);
		assert(readback && CFEqual(tag, readback));
		CFRelease(readback);
		CFRelease(tag);
	}
	assert(ColorSyncProfileVerify(p, NULL, NULL));
	ColorSyncMD5 digest = ColorSyncProfileGetMD5(p);
	CFDataRef edited = ColorSyncProfileCopyData(p, NULL);
	assert(!memcmp(CFDataGetBytePtr(edited)+84, digest.digest, 16));
	uint8_t legacy[100] = {0};
	memcpy(legacy, "desc", 4);
	be32(legacy+8, 7);
	memcpy(legacy+12, "Legacy", 7);
	putTag(p, kColorSyncSigProfileDescriptionTag, legacy, sizeof legacy);
	CFStringRef description = ColorSyncProfileCopyDescriptionString(p);
	assert(description && CFEqual(description, CFSTR("Legacy")));
	CFRelease(description);
	ColorSyncProfileRemoveTag(p, kColorSyncSigProfileDescriptionTag);
	assert(!ColorSyncProfileContainsTag(p, kColorSyncSigProfileDescriptionTag));
	assert(!ColorSyncProfileCopyTag(p, kColorSyncSigProfileDescriptionTag));
	assert(ColorSyncProfileContainsTag(rgb, kColorSyncSigProfileDescriptionTag));
	assert(!memcmp(CFDataGetBytePtr(edited)+84, digest.digest, 16));
	assert(CFDataGetLength(original) == 132);
	assert(ColorSyncProfileCopyTag(p, (CFStringRef)kCFBooleanTrue) == NULL);
	CFRelease(edited);
	CFRelease(original);
	CFRelease(keys);
	CFRelease(p);
}

static void vcgt(ColorSyncProfileRef rgb)
{
	ColorSyncMutableProfileRef p = ColorSyncProfileCreateMutableCopy(rgb);
	uint8_t bytes[48] = {0};
	memcpy(bytes, "vcgt", 4);
	be32(bytes+8, 1);
	for (unsigned c = 0; c < 3; c++)
	{
		fixed(bytes+12+12*c, 1+c);
		fixed(bytes+16+12*c, .125*c);
		fixed(bytes+20+12*c, 1);
	}
	putTag(p, CFSTR("vcgt"), bytes, sizeof bytes);
	float min[3], max[3], gamma[3];
	assert(ColorSyncProfileGetDisplayTransferFormulaFromVCGT(p, min, max, gamma,
		min+1, max+1, gamma+1, min+2, max+2, gamma+2));
	size_t n = 999;
	assert(!ColorSyncProfileCreateDisplayTransferTablesFromVCGT(p, &n) && n == 0);
	for (unsigned c = 0; c < 3; c++)
		assert(min[c] == .125*c && max[c] == 1 && gamma[c] == 1+c);
	memset(bytes+8, 0, sizeof bytes-8);
	be16(bytes+12, 1);
	be16(bytes+14, 3);
	be16(bytes+16, 2);
	be16(bytes+20, 0x8000);
	be16(bytes+22, 0xffff);
	putTag(p, CFSTR("vcgt"), bytes, 24);
	assert(!ColorSyncProfileCreateDisplayTransferTablesFromVCGT(p, &n) && n == 0);

	be16(bytes+14, 15);
	for (unsigned j = 0; j < 15; j++)
		be16(bytes+18+2*j, 65535*j/14);
	putTag(p, CFSTR("vcgt"), bytes, sizeof bytes);
	CFDataRef result = ColorSyncProfileCreateDisplayTransferTablesFromVCGT(p, &n);
	assert(result && n == 15 && CFDataGetLength(result) == 45*sizeof(float));
	const uint8_t* output = CFDataGetBytePtr(result);
	assert(!memcmp(output, output+15*sizeof(float), 15*sizeof(float)));
	float endpoints[2];
	memcpy(endpoints, output, sizeof(float));
	memcpy(endpoints+1, output+14*sizeof(float), sizeof(float));
	assert(endpoints[0] == 0 && endpoints[1] == 1);
	CFRelease(result);
	putTag(p, CFSTR("vcgt"), bytes, 20);
	assert(!ColorSyncProfileCreateDisplayTransferTablesFromVCGT(p, &n));
	CFRelease(p);
}

static void roundTrip(ColorSyncProfileRef rgb, ColorSyncProfileRef p3)
{
	ColorSyncTransformRef forward = makeTransform(rgb, p3, 1), reverse = makeTransform(p3, rgb, 1);
	assert(forward && reverse);
	float source[17][3], converted[17][3], back[17][3];
	for (unsigned i = 0; i < 17; i++)
		for (unsigned c = 0; c < 3; c++)
			source[i][c] = (.1f+(float)((i*(c+1))%17)/20);
	assert(ColorSyncTransformConvert(forward, 17, 1, converted, kColorSync32BitFloat, 0, sizeof converted,
		source, kColorSync32BitFloat, 0, sizeof source, NULL));
	assert(ColorSyncTransformConvert(reverse, 17, 1, back, kColorSync32BitFloat, 0, sizeof back,
		converted, kColorSync32BitFloat, 0, sizeof converted, NULL));
	for (unsigned i = 0; i < 17; i++)
		for (unsigned c = 0; c < 3; c++)
			assert(fabs(back[i][c] - source[i][c]) < .000005);
	CFStringRef key = CFStringCreateWithCString(NULL, "ExampleProperty", kCFStringEncodingUTF8);
	CFTypeRef value = CFDataCreate(NULL, (const uint8_t*)"12345", 5);
	ColorSyncTransformSetProperty(forward, key, value);
	CFTypeRef copy = ColorSyncTransformCopyProperty(forward, key, NULL);
	ColorSyncTransformSetProperty(forward, key, NULL);
	assert(!ColorSyncTransformCopyProperty(forward, key, NULL));
	CFRelease(forward);
	CFRelease(value);
	assert(CFDataGetLength(copy) == 5);
	CFRelease(copy);
	CFRelease(key);
	CFRelease(reverse);

	CFArrayRef seq = profileSequence(rgb, p3, kColorSyncRenderingIntentRelative);
	ColorSyncProfileRef link = ColorSyncProfileCreateLink(seq, NULL);
	CFRelease(seq);
	assert(link && ColorSyncProfileVerify(link, NULL, NULL));
	const void* profileKey = kColorSyncProfile;
	CFDictionaryRef node = CFDictionaryCreate(NULL, &profileKey, (const void**)&link, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	const void* entry = node;
	seq = CFArrayCreate(NULL, &entry, 1, &kCFTypeArrayCallBacks);
	ColorSyncTransformRef transform = ColorSyncTransformCreate(seq, NULL);
	assert(transform);
	CFRelease(seq);
	CFRelease(node);
	CFRelease(link);
	assert(ColorSyncTransformConvert(transform, 17, 1, back, kColorSync32BitFloat, 0, sizeof back,
		source, kColorSync32BitFloat, 0, sizeof source, NULL));
	for (unsigned i = 0; i < 17; i++)
		for (unsigned c = 0; c < 3; c++)
			assert(fabs(back[i][c] - converted[i][c]) < .0009);
	CFRelease(transform);
}

static bool cmmCallback(ColorSyncCMMRef cmm, void* context)
{
	unsigned* count = context;
	(*count)++;
	assert(CFGetTypeID(cmm) == ColorSyncCMMGetTypeID());
	assert(!ColorSyncCMMGetBundle(cmm));
	CFStringRef id = ColorSyncCMMCopyCMMIdentifier(cmm);
	CFStringRef name = ColorSyncCMMCopyLocalizedName(cmm);
	assert(id && name);
	CFRelease(id);
	CFRelease(name);
	return true;
}

static bool deviceCallback(CFDictionaryRef profileInfo, void* context)
{
	unsigned* count = context;
	(*count)++;
	assert(CFDictionaryContainsKey(profileInfo, kColorSyncDeviceProfileURL));
	assert(CFDictionaryContainsKey(profileInfo, kColorSyncDeviceProfileID));
	return false;
}

static void devices(void)
{
	unsigned count = 0;
	ColorSyncIterateInstalledCMMs(cmmCallback, &count);
	assert(count == 1);
	CFUUIDRef id = CFUUIDCreateFromString(NULL, CFSTR("da0d19c7-cecb-43c6-b3ab-7477dc2fff34"));
	const void* profileID = CFSTR("Default");
	CFURLRef url = CFURLCreateWithString(NULL, CFSTR("file:///ColorSync-test-never-opened.icc"), NULL);
	const void* value = url;
	CFDictionaryRef map = CFDictionaryCreate(NULL, &profileID, &value, 1, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	const void* keys[] = { kColorSyncFactoryProfiles, kColorSyncDeviceDefaultProfileID };
	const void* vals[] = { map, profileID };
	CFDictionaryRef info = CFDictionaryCreate(NULL, keys, vals, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	assert(ColorSyncRegisterDevice(kColorSyncPrinterDeviceClass, id, info));
	assert(!ColorSyncRegisterDevice(kColorSyncPrinterDeviceClass, id, info));
	assert(ColorSyncDeviceSetCustomProfiles(kColorSyncPrinterDeviceClass, id, map));
	CFDictionaryRef copy = ColorSyncDeviceCopyDeviceInfo(kColorSyncPrinterDeviceClass, id);
	assert(copy && CFDictionaryContainsKey(copy, kColorSyncCustomProfiles));
	count = 0;
	ColorSyncIterateDeviceProfiles(deviceCallback, &count);
	assert(count == 1);
	assert(ColorSyncUnregisterDevice(kColorSyncPrinterDeviceClass, id));
	assert(!ColorSyncDeviceCopyDeviceInfo(kColorSyncPrinterDeviceClass, id));
	assert(CFDictionaryContainsKey(copy, kColorSyncCustomProfiles));
	CFRelease(copy);
	CFRelease(info);
	CFRelease(map);
	CFRelease(url);
	CFRelease(id);
}

static uint32_t rng = 27;

static uint32_t random32(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng;
}

static void fuzz(ColorSyncProfileRef p[PROFILE_COUNT], unsigned count)
{
	static const unsigned seeds[] = { SRGB, GRAY18, CMYK, AB };
	CFDataRef originals[sizeof seeds/sizeof seeds[0]];
	for (unsigned i = 0; i < sizeof seeds/sizeof seeds[0]; i++)
		originals[i] = ColorSyncProfileCopyData(p[seeds[i]], NULL);
	unsigned opened = 0, verified = 0, converted = 0;
	for (unsigned i = 0; i < count; i++)
	{
		unsigned which = random32() % (sizeof seeds/sizeof seeds[0]);
		CFDataRef seed = originals[which];
		size_t length = CFDataGetLength(seed);
		uint8_t work[4096];
		assert(length <= sizeof work);
		memcpy(work, CFDataGetBytePtr(seed), length);
		switch (i%8)
		{
		case 0: length = random32()%length; break;
		case 1: be32(work + 136, UINT32_MAX - (random32()&63)); break;
		case 2: memcpy(work + 148, work + 136, 4); work[151] ^= 4; break;
		case 3: be32(work + 128, random32()); break;
		case 4: be32(work + 140, random32()); break;
		case 5: work[random32()%length] ^= (uint8_t)random32(); break;
		case 6:
			for (unsigned j = 0; j < 5; j++)
				work[random32()%length] ^= (uint8_t)random32();
			break;
		default:
			// A repeated profile reference is data, never a graph edge to follow recursively.
			break;
		}
		CFDataRef data = CFDataCreate(NULL, work, (CFIndex)length);
		ColorSyncProfileRef probe = ColorSyncProfileCreate(data, NULL);
		CFRelease(data);
		opened += probe != NULL;
		verified += ColorSyncProfileVerify(probe, NULL, NULL);
		ColorSyncTransformRef t = makeTransform(probe, i%8 == 7 ? probe : p[SRGB], 1);
		if (t)
		{
			float input[4*3*2] = { .25, .75, .5, 1 }, output[4*3*2];
			converted += ColorSyncTransformConvert(t, 3, 2, output, kColorSync32BitFloat, 0, 4*3*sizeof(float),
				input, kColorSync32BitFloat, 0, 4*3*sizeof(float), NULL);
			CFRelease(t);
		}
		if (probe)
			CFRelease(probe);
	}
	for (unsigned i = 0; i < sizeof seeds/sizeof seeds[0]; i++)
		CFRelease(originals[i]);
	printf("%u mutations, %u opened, %u verified, %u converted\n", count, opened, verified, converted);
}

int main(int argc, char** argv)
{
	ColorSyncProfileRef p[PROFILE_COUNT];
	profiles(p);
	profileEditing(p[SRGB]);
	vcgt(p[SRGB]);
	roundTrip(p[SRGB], p[P3]);
	devices();
	fuzz(p, argc == 2 ? (unsigned)strtoul(argv[1], NULL, 10) : 2000);
	for (unsigned i = 0; i < PROFILE_COUNT; i++)
		CFRelease(p[i]);
	struct rusage usage;
	if (!getrusage(RUSAGE_SELF, &usage))
	{
#ifdef __APPLE__
		long peak = usage.ru_maxrss/1024;
#else
		long peak = usage.ru_maxrss;
#endif
		printf("Peak RSS: %ld KiB\n", peak);
		assert(peak < 256*1024);
	}
	puts("Profile editing, VCGT, round trips, link, properties and device registry passed");
	return 0;
}
