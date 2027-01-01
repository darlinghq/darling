/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Video format descriptions made of HEVC parameter sets. The sets were written for this test from the syntax tables of
// ITU-T H.265 (7.3.2.1 to 7.3.2.3, 7.3.3, 7.3.4, 7.3.7, E.2.1 and E.2.2); the record is the one of ISO/IEC 14496-15. The
// status codes, the order of the sets and the extensions were observed on macOS 26.7.3, where the test passes.
// Build: clang -framework CoreMedia -framework CoreFoundation. Prints PASS; the exit code is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VPS "40010c01ffff01400000030090000003000003005d95c090"
#define SPS "42010101400000030090000003000003005da0050201e16595e49126b2"
#define PPS "4401c0718112"
#define PPS_1 "4401501c604480"
#define SPS_1 "42010101400000030090000003000003005d48014080785965792449ac80"
#define VPS_1 "40011c01ffff01400000030090000003000003005d95c090"
#define VPS_MAIN_10 "40011c01ffff02200000030090000003000003005d95c090"
#define SPS_SMALL "42010101400000030090000003000003005d48028203c5965792449ac8"
#define SPS_1080 "42010302200000030090000003000003005d0000a003c0801107cad96572bc922566b9ad7780b7091009b610000003001000000303c93c0c9311adef708c7102463881231c40918e20491531c40918e204a853410082"
#define SPS_422 "42010104080000030090000003000003005db0050201e1a642b965792449ac80"
#define SPS_444 "42010104080000030090000003000003005d9000a0403c34c85cb2bc9224d640"
#define SPS_MONOCHROME "42010104080000030090000003000003005dc014080786990b965792449ac8"
#define SPS_SCALING "42010101400000030090000003000003005da0050201e16595e4912ed34d34d34d34569a69a69a69a2b4d34d34d34d15a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a68ad34d34d34d34d34d34d34d34d34d34d34d34d34d34d34d34569a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a28869a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a28869a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a28869a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a28869a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a75ffe0020001e01404e6820104"
#define SPS_PCM "42010101400000030090000003000003005da0050201e16595e4912777b64018140fffe0020001e01404e6820104"
#define SPS_PICTURE_SETS "42010101400000030090000003000003005da0050201e16595e49126235af69977ff800800078050139a080410"
#define SPS_LAYERS "42010701400000030090000003000003005dfc0001600000030090000003000003003c01600000030090000003000003003c01600000030090000003000003003ca0050201e16595cae572bc9224d7ff800800078080000003008000001e49e064988d6f7b8463881231c40918e2048c710248a98e2048c71024118e2048c7102463881231c40922a63881231c40950139a08041"
#define SPS_FIELDS "42010101400000030090000003000003005da0050201e16595e49126b82080"
#define SPS_NOTHING_LEFT "42010101400000030090000003000003005da1226db7965792449ac8"
#define SPS_17_BIT "42010101400000030090000003000003005da0050201e10a965792449ac8"
#define SPS_65_PICTURE_SETS "42010101400000030090000003000003005da0050201e16595e491260212e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972e5cb972ec80"
#define SPS_17_PICTURES "42010101400000030090000003000003005da0050201e16595e49126412ffffffffec8"
#define SPS_LAYER_1 "42090101400000030090000003000003005d48014080785965792449ac80"
#define MASTERING_DISPLAY "4e0189180102030405060708090a0b0c0d0e0f10111213141516171880"
#define LIGHT_LEVEL "4e01900403e8019080"

static int failures;

static void check(Boolean ok, const char *what)
{
	if (!ok) {
		failures++;
		printf("FAIL: %s\n", what);
	}
}

struct set { uint8_t *bytes; size_t size; };

// Each set has an allocation of its own size, so that a memory checker sees a read past its end.
static struct set setFrom(const char *hex)
{
	struct set set = { NULL, strlen(hex) / 2 };
	set.bytes = malloc(set.size ? set.size : 1);
	for (size_t i = 0; i < set.size; i++) {
		unsigned byte;
		sscanf(hex + 2 * i, "%2x", &byte);
		set.bytes[i] = byte;
	}
	return set;
}

static CFDictionaryRef extensions;	// for the next descriptions
static CMFormatDescriptionRef const untouched = (CMFormatDescriptionRef)0x10;

static OSStatus create(const char *const *hex, size_t count, int nalLength, CMFormatDescriptionRef *out)
{
	const uint8_t **pointers = calloc(count, sizeof(*pointers));
	size_t *sizes = calloc(count, sizeof(*sizes));
	for (size_t i = 0; i < count; i++) {
		struct set set = setFrom(hex[i]);
		pointers[i] = set.bytes;
		sizes[i] = set.size;
	}
	*out = untouched;
	OSStatus status = CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, count, pointers, sizes, nalLength,
		extensions, out);
	for (size_t i = 0; i < count; i++)
		free((void *)pointers[i]);
	free(pointers);
	free(sizes);
	return status;
}
#define SETS(...) (const char *const[]){ __VA_ARGS__ }, sizeof((const char *const[]){ __VA_ARGS__ }) / sizeof(char *)

static CMFormatDescriptionRef made(const char *what, const char *const *hex, size_t count, int nalLength)
{
	CMFormatDescriptionRef desc;
	OSStatus status = create(hex, count, nalLength, &desc);
	check(status == noErr && desc != untouched && desc != NULL, what);
	return status == noErr && desc != untouched ? desc : NULL;
}

static void refused(const char *what, OSStatus expected, const char *const *hex, size_t count, int nalLength)
{
	CMFormatDescriptionRef desc;
	OSStatus status = create(hex, count, nalLength, &desc);
	if (status != expected)
		printf("status %d, expected %d\n", (int)status, (int)expected);
	check(status == expected && desc == untouched, what);
}

static void checkSize(const char *what, const char *sps, int width, int height)
{
	CMFormatDescriptionRef desc = made(what, SETS(VPS, sps, PPS), 4);
	CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(desc);
	if (size.width != width || size.height != height)
		printf("%dx%d, expected %dx%d\n", size.width, size.height, width, height);
	check(size.width == width && size.height == height, what);
	if (desc != NULL)
		CFRelease(desc);
}

static void checkRecord(const char *what, CMFormatDescriptionRef desc, const char *expected)
{
	CFDictionaryRef atoms = desc ? CMFormatDescriptionGetExtension(desc,
		kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms) : NULL;
	CFDataRef record = atoms ? CFDictionaryGetValue(atoms, CFSTR("hvcC")) : NULL;
	struct set wanted = setFrom(expected);
	check(record != NULL && CFDataGetLength(record) == (CFIndex)wanted.size
		&& memcmp(CFDataGetBytePtr(record), wanted.bytes, wanted.size) == 0, what);
	free(wanted.bytes);
}

static Boolean hasExtension(CMFormatDescriptionRef desc, CFStringRef key, CFTypeRef value)
{
	CFTypeRef found = desc ? CMFormatDescriptionGetExtension(desc, key) : NULL;
	return value == NULL ? found == NULL : found != NULL && CFEqual(found, value);
}

static Boolean hasNumber(CFTypeRef number, int expected)
{
	int value = -1;
	return number != NULL && CFNumberGetValue(number, kCFNumberIntType, &value) && value == expected;
}

// version, profile, compatibility, constraints and level of the sets above
#define PROFILE "01" "01" "40000000" "900000000000" "5d"
#define ARRAYS_BEFORE_SPS "a000010018" VPS
#define PPS_ARRAY "a200010006" PPS

static void test_record(void)
{
	static const char *const lengths[] = { NULL, "0c", "0d", NULL, "0f" };
	for (int length = 1; length <= 4; length++) {
		if (lengths[length] == NULL)
			continue;
		CMFormatDescriptionRef desc = made("a description", SETS(VPS, SPS, PPS), length);
		check(CMFormatDescriptionGetMediaType(desc) == kCMMediaType_Video
			&& CMFormatDescriptionGetMediaSubType(desc) == kCMVideoCodecType_HEVC, "the types");
		char record[400];
		snprintf(record, sizeof(record), PROFILE "f000fcfdf8f80000%s03" ARRAYS_BEFORE_SPS "a10001001d" SPS PPS_ARRAY,
			lengths[length]);
		checkRecord("the record", desc, record);
		static const uint8_t headers[] = { 0x40, 0x42, 0x44 };
		for (size_t i = 0; i < 3; i++) {
			const uint8_t *set = NULL;
			size_t size = 0, count = 0;
			int nalLength = 0;
			check(desc != NULL
				&& CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(desc, i, &set, &size, &count, &nalLength) == noErr
				&& set[0] == headers[i] && count == 3 && nalLength == length, "the sets can be read back");
		}
		if (desc != NULL)
			CFRelease(desc);
	}

	CMFormatDescriptionRef desc = made("4:2:2 with 10 bits", SETS(VPS, SPS_422, PPS), 4);
	checkRecord("the record of 4:2:2 with 10 bits", desc,
		PROFILE "f000fcfefaf800000f03" ARRAYS_BEFORE_SPS "a100010020" SPS_422 PPS_ARRAY);
	if (desc != NULL)
		CFRelease(desc);

	desc = made("the profile of the video parameter set", SETS(VPS_MAIN_10, SPS, PPS), 4);
	checkRecord("the record of another profile", desc,
		"010220000000900000000000" "5d" "f000fcfdf8f800000f03" "a000010018" VPS_MAIN_10 "a10001001d" SPS PPS_ARRAY);
	if (desc != NULL)
		CFRelease(desc);
}

// The segmentation comes at the end of a sequence parameter set, so that all of the set before it has to be read.
static void test_segmentation(void)
{
	static const char *const sets[] = { SPS_SCALING, SPS_PCM, SPS_PICTURE_SETS, SPS_LAYERS };
	for (int i = 0; i < 4; i++) {
		CMFormatDescriptionRef desc = made("a set with optional parts", SETS(VPS, sets[i], PPS), 4);
		CFDictionaryRef atoms = desc ? CMFormatDescriptionGetExtension(desc,
			kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms) : NULL;
		CFDataRef record = atoms ? CFDictionaryGetValue(atoms, CFSTR("hvcC")) : NULL;
		check(record != NULL && CFDataGetBytePtr(record)[13] == 0xf0 && CFDataGetBytePtr(record)[14] == 77,
			"the spatial segmentation");
		if (desc != NULL)
			CFRelease(desc);
	}
}

static void test_several_sets(void)
{
	// QUIRK: the sets are kept in the order of their types and ids
	CMFormatDescriptionRef desc = made("sets in any order", SETS(LIGHT_LEVEL, PPS_1, SPS_1, VPS_1, PPS, SPS, VPS), 4);
	checkRecord("the order of the sets", desc, PROFILE "f000fcfdf8f800000f04" "a000020018" VPS "0018" VPS_1
		"a10002001d" SPS "001e" SPS_1 "a200020006" PPS "0007" PPS_1 "a700010009" LIGHT_LEVEL);
	const uint8_t *set = NULL;
	size_t size = 0, count = 0;
	check(desc != NULL && CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(desc, 6, &set, &size, &count, NULL) == noErr
		&& count == 7 && size == strlen(LIGHT_LEVEL) / 2 && set[0] == 0x4e, "the last set");
	check(desc != NULL && CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(desc, 7, &set, &size, &count, NULL)
		== kCMFormatDescriptionBridgeError_InvalidParameter && set == NULL && size == 0 && count == 7,
		"no set after the last one");
	if (desc != NULL)
		CFRelease(desc);

	// QUIRK: a set that comes twice is kept once
	desc = made("repeated sets", SETS(VPS, SPS, PPS, VPS, SPS, PPS), 4);
	check(desc != NULL && CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(desc, 0, NULL, NULL, &count, NULL) == noErr
		&& count == 3, "the number of repeated sets");
	if (desc != NULL)
		CFRelease(desc);

	desc = made("a set of another layer", SETS(VPS, SPS, SPS_LAYER_1, PPS), 4);
	check(desc != NULL && CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(desc, 0, NULL, NULL, &count, NULL) == noErr
		&& count == 4, "the number of sets with another layer");
	if (desc != NULL)
		CFRelease(desc);
}

static void test_dimensions(void)
{
	checkSize("640x480", SPS, 640, 480);
	checkSize("cropped to 1920x1080", SPS_1080, 1920, 1080);
	checkSize("cropped 4:2:2", SPS_422, 634, 473);
	checkSize("cropped 4:4:4", SPS_444, 637, 473);
	checkSize("cropped monochrome", SPS_MONOCHROME, 637, 473);
}

static CFTypeRef extension(CMFormatDescriptionRef desc, CFStringRef key)
{
	return desc ? CMFormatDescriptionGetExtension(desc, key) : NULL;
}

static void test_quirk_extensions(void)
{
	CMFormatDescriptionRef desc = made("without usability information", SETS(VPS, SPS, PPS), 4);
	check(hasNumber(extension(desc, kCMFormatDescriptionExtension_FieldCount), 1), "one field in a frame");
	check(hasNumber(extension(desc, kCMFormatDescriptionExtension_BitsPerComponent), 8), "8 bits");
	check(hasExtension(desc, kCMFormatDescriptionExtension_FullRangeVideo, kCFBooleanFalse), "the default range");
	check(hasExtension(desc, kCMFormatDescriptionExtension_ChromaLocationTopField,
		kCMFormatDescriptionChromaLocation_Left), "the default chroma location");
	check(desc != NULL && hasExtension(desc, kCMFormatDescriptionExtension_ColorPrimaries, NULL)
		&& hasExtension(desc, kCMFormatDescriptionExtension_PixelAspectRatio, NULL), "nothing else is known");
	if (desc != NULL)
		CFRelease(desc);

	desc = made("with usability information", SETS(VPS, SPS_1080, PPS, MASTERING_DISPLAY, LIGHT_LEVEL), 4);
	check(hasNumber(extension(desc, kCMFormatDescriptionExtension_BitsPerComponent), 10), "10 bits");
	check(hasExtension(desc, kCMFormatDescriptionExtension_FullRangeVideo, kCFBooleanTrue), "the full range");
	check(hasExtension(desc, kCMFormatDescriptionExtension_ColorPrimaries, kCMFormatDescriptionColorPrimaries_ITU_R_2020)
		&& hasExtension(desc, kCMFormatDescriptionExtension_TransferFunction,
			kCMFormatDescriptionTransferFunction_SMPTE_ST_2084_PQ)
		&& hasExtension(desc, kCMFormatDescriptionExtension_YCbCrMatrix, kCMFormatDescriptionYCbCrMatrix_ITU_R_2020),
		"the colors");
	check(hasExtension(desc, kCMFormatDescriptionExtension_ChromaLocationTopField,
		kCMFormatDescriptionChromaLocation_TopLeft), "the chroma location");
	static const uint8_t light[] = { 0x03, 0xe8, 0x01, 0x90 };
	uint8_t display[24];
	for (int i = 0; i < 24; i++)
		display[i] = i + 1;
	CFDataRef lightData = CFDataCreate(NULL, light, 4), displayData = CFDataCreate(NULL, display, 24);
	check(hasExtension(desc, kCMFormatDescriptionExtension_ContentLightLevelInfo, lightData), "the light level");
	check(hasExtension(desc, kCMFormatDescriptionExtension_MasteringDisplayColorVolume, displayData), "the display");
	CFRelease(lightData);
	CFRelease(displayData);
	if (desc != NULL)
		CFRelease(desc);

	desc = made("field pictures", SETS(VPS, SPS_FIELDS, PPS), 4);
	check(desc != NULL && hasExtension(desc, kCMFormatDescriptionExtension_FieldCount, NULL),
		"no field count for field pictures");
	if (desc != NULL)
		CFRelease(desc);

	// those of the caller replace the ones of the sets, and the primaries also the other colors
	const void *keys[] = { kCMFormatDescriptionExtension_ColorPrimaries, CFSTR("Other") };
	const void *values[] = { kCMFormatDescriptionColorPrimaries_P3_D65, CFSTR("value") };
	extensions = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	desc = made("with extensions", SETS(VPS, SPS_1080, PPS), 4);
	check(hasExtension(desc, keys[0], values[0]) && hasExtension(desc, keys[1], values[1]), "the caller's extensions");
	check(desc != NULL && hasExtension(desc, kCMFormatDescriptionExtension_TransferFunction, NULL)
		&& hasExtension(desc, kCMFormatDescriptionExtension_YCbCrMatrix, NULL), "no colors that do not belong together");
	check(hasExtension(desc, kCMFormatDescriptionExtension_FullRangeVideo, kCFBooleanTrue), "the others stay");
	if (desc != NULL)
		CFRelease(desc);
	CFRelease(extensions);
	extensions = NULL;
}

static void test_arguments(void)
{
	struct set vps = setFrom(VPS), sps = setFrom(SPS), pps = setFrom(PPS);
	const uint8_t *pointers[] = { vps.bytes, sps.bytes, pps.bytes }, *missing[] = { vps.bytes, sps.bytes, NULL };
	size_t sizes[] = { vps.size, sps.size, pps.size };
	CMFormatDescriptionRef desc = untouched;
	const OSStatus invalid = kCMFormatDescriptionBridgeError_InvalidParameter;

	check(CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, 3, pointers, sizes, 4, NULL, NULL)
		== kCMFormatDescriptionError_InvalidParameter, "no place for the result");
	check(CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, 0, pointers, sizes, 4, NULL, &desc)
		== kCMFormatDescriptionError_InvalidParameter, "no sets");
	check(CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, 3, NULL, sizes, 4, NULL, &desc) == invalid,
		"no pointers");
	check(CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, 3, pointers, NULL, 4, NULL, &desc) == invalid,
		"no sizes");
	check(CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, 3, missing, sizes, 4, NULL, &desc) == invalid,
		"a NULL set");
	const int lengths[] = { -1, 0, 3, 5, 8 };
	for (int i = 0; i < 5; i++)
		check(CMVideoFormatDescriptionCreateFromHEVCParameterSets(NULL, 3, pointers, sizes, lengths[i], NULL, &desc)
			== invalid, "a wrong NAL unit header length");
	check(desc == untouched, "an error leaves the result alone");
	free(vps.bytes);
	free(sps.bytes);
	free(pps.bytes);
}

static void test_broken_sets(void)
{
	const OSStatus invalid = kCMFormatDescriptionBridgeError_InvalidParameter;
	const OSStatus broken = kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription;
	refused("no sequence parameter set", kCMFormatDescriptionError_InvalidParameter, SETS(VPS, PPS), 4);
	refused("an empty set", invalid, SETS(VPS, SPS, ""), 4);
	refused("another NAL unit", invalid, SETS(VPS, SPS, PPS, "260105010080"), 4);
	refused("start codes", invalid, SETS("00000001" VPS, "00000001" SPS, "00000001" PPS), 4);
	refused("different sizes", invalid, SETS(VPS, SPS, SPS_SMALL, PPS), 4);
	refused("different profiles", invalid, SETS(VPS, VPS_MAIN_10, SPS, PPS), 4);
	refused("a picture without pixels", kCMFormatDescriptionError_InvalidParameter, SETS(VPS, SPS_NOTHING_LEFT, PPS), 4);
	refused("17 bits", broken, SETS(VPS, SPS_17_BIT, PPS), 4);
	refused("65 picture sets", broken, SETS(VPS, SPS_65_PICTURE_SETS, PPS), 4);
	refused("17 pictures in a set", broken, SETS(VPS, SPS_17_PICTURES, PPS), 4);
	refused("a message that is cut short", broken, SETS(VPS, SPS, PPS, "4e018918010203"), 4);

	char cut[sizeof(SPS_1080)];
	for (size_t size = 1; size < strlen(VPS) / 2 - 3; size++) {
		snprintf(cut, sizeof(cut), "%.*s", (int)size * 2, VPS);
		refused("a video parameter set that is cut short", broken, SETS(cut, SPS, PPS), 4);
	}
	// macOS does without the last fields of the usability information
	for (size_t size = 1; size < strlen(SPS_1080) / 2 - 3; size++) {
		snprintf(cut, sizeof(cut), "%.*s", (int)size * 2, SPS_1080);
		refused("a sequence parameter set that is cut short", broken, SETS(VPS, cut, PPS), 4);
	}
}

static void test_reading_records(void)
{
	static const struct { const char *record; OSStatus status; } records[] = {
		{ PROFILE "f000fcfdf8f800000f01" PPS_ARRAY, noErr },
		{ PROFILE "f000fcfdf8f800000f00", kCMFormatDescriptionBridgeError_InvalidParameter },
		{ PROFILE "f000fcfdf8f800000f", kCMFormatDescriptionBridgeError_InvalidParameter },
		{ PROFILE "f000fcfdf8f800000f01" "a200010007" PPS, kCMFormatDescriptionBridgeError_InvalidParameter },
		{ "", kCMFormatDescriptionBridgeError_InvalidParameter },
	};
	for (size_t i = 0; i < sizeof(records) / sizeof(*records); i++) {
		struct set bytes = setFrom(records[i].record);
		CFDataRef record = CFDataCreate(NULL, bytes.bytes, bytes.size);
		CFStringRef name = CFSTR("hvcC"), key = kCMFormatDescriptionExtension_SampleDescriptionExtensionAtoms;
		CFDictionaryRef atoms = CFDictionaryCreate(NULL, (const void **)&name, (const void **)&record, 1,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CFDictionaryRef dict = CFDictionaryCreate(NULL, (const void **)&key, (const void **)&atoms, 1,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		CMFormatDescriptionRef desc = NULL;
		CMVideoFormatDescriptionCreate(NULL, kCMVideoCodecType_HEVC, 640, 480, dict, &desc);
		const uint8_t *set;
		size_t size;
		check(CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(desc, 0, &set, &size, NULL, NULL) == records[i].status,
			"the status for a record");
		CFRelease(desc);
		CFRelease(dict);
		CFRelease(atoms);
		CFRelease(record);
		free(bytes.bytes);
	}
	check(CMVideoFormatDescriptionGetHEVCParameterSetAtIndex(NULL, 0, NULL, NULL, NULL, NULL)
		== kCMFormatDescriptionError_InvalidParameter, "no description");
}

int main(void)
{
	test_record();
	test_segmentation();
	test_several_sets();
	test_dimensions();
	test_quirk_extensions();
	test_arguments();
	test_broken_sets();
	test_reading_records();
	printf(failures == 0 ? "PASS\n" : "FAILED: %d\n", failures);
	return failures;
}
