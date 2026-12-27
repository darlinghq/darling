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

// Video format descriptions made of H.264 parameter sets. The sets were written for this test from the syntax tables of
// ITU-T H.264 (7.3.2.1.1, 7.3.2.2 and E.1.1); the record is the one of ISO/IEC 14496-15. The status codes, the order of the
// sets and the extensions were observed on macOS 26.7.3, where the test passes.
// Build: clang -framework CoreMedia -framework CoreFoundation. Prints PASS; the exit code is the number of failed checks.

#include <CoreMedia/CoreMedia.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SPS "6742001eed01407b20"
#define PPS "68ce3880"
#define PPS_1 "68538e20"
#define SPS_1 "6742001e5b40501ec8"
#define SPS_SMALL "6742001e5b40a0ac80"
#define SPS_1080 "67640028acda01e0089f97016e0202034a0000030002000003007908"
#define SPS_WIDE_PIXELS "674d001eed016824e52fff80080007b505060602"
#define SPS_FIELDS "6764001eacda01e0113f68"
#define SPS_422_10 "677a001eb6cda0280f74c854"
#define SPS_444 "67f4001e919b40501ee990a8"
#define SPS_SCALING "6764001eadb4d34d34d34d108969a69a69a69a69a69a69a69a69a69a69a69a69a69a69a69a847680a03d90"
#define SPS_COUNT_1 "6742001ed0e42262901407b2"
#define SPS_MAIN "674d401f5b40501ec8"
#define SPS_CONSTRAINED "6742c01eed01407b20"
#define SPS_ID_32 "6742001e043b40501ec8"
#define SPS_NOTHING_LEFT "6742001eed3e5294a8"
#define SPS_CHROMA_4 "67f4001e973680a03d90"
#define SPS_15_BIT "67f4001ea1020da0280f64"
#define SPS_100 "6764001eacda0280f640"
#define SPS_110_10 "676e001e49b3680a03d9"
#define SPS_EXTENSION "6d90"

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
	OSStatus status = CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, count, pointers, sizes, nalLength, out);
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
	CMFormatDescriptionRef desc = made(what, SETS(sps, PPS), 4);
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
	CFDataRef record = atoms ? CFDictionaryGetValue(atoms, CFSTR("avcC")) : NULL;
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

static void test_record(void)
{
	static const char *const records[] = { NULL, "0142001efce10009" SPS "010004" PPS,
		"0142001efde10009" SPS "010004" PPS, NULL, "0142001effe10009" SPS "010004" PPS };
	for (int length = 1; length <= 4; length++) {
		if (records[length] == NULL)
			continue;
		CMFormatDescriptionRef desc = made("a description", SETS(SPS, PPS), length);
		check(CMFormatDescriptionGetMediaType(desc) == kCMMediaType_Video
			&& CMFormatDescriptionGetMediaSubType(desc) == kCMVideoCodecType_H264, "the types");
		checkRecord("the record", desc, records[length]);
		const uint8_t *set = NULL;
		size_t size = 0, count = 0;
		int nalLength = 0;
		check(desc != NULL
			&& CMVideoFormatDescriptionGetH264ParameterSetAtIndex(desc, 1, &set, &size, &count, &nalLength) == noErr
			&& size == strlen(PPS) / 2 && set[0] == 0x68 && count == 2 && nalLength == length, "the sets can be read back");
		if (desc != NULL)
			CFRelease(desc);
	}

	// the high profiles add the chroma format, the bit depths and the extensions of the sequence parameter sets
	CMFormatDescriptionRef desc = made("4:2:2 with 10 bits", SETS(SPS_422_10, PPS), 4);
	checkRecord("the record of 4:2:2 with 10 bits", desc, "017a001effe1000c" SPS_422_10 "010004" PPS "fefafa00");
	if (desc != NULL)
		CFRelease(desc);
	desc = made("an extension of a sequence parameter set", SETS(SPS_100, PPS, SPS_EXTENSION), 4);
	checkRecord("the record with an extension", desc, "0164001effe1000a" SPS_100 "010004" PPS "fdf8f8010002" SPS_EXTENSION);
	const uint8_t *set = NULL;
	size_t size = 0, count = 0;
	check(desc != NULL && CMVideoFormatDescriptionGetH264ParameterSetAtIndex(desc, 2, &set, &size, &count, NULL) == noErr
		&& size == 2 && set[0] == 0x6d && count == 3, "the extension can be read back");
	if (desc != NULL)
		CFRelease(desc);
}

static void test_several_sets(void)
{
	// QUIRK: the sets are kept in the order of their ids; the profile and the level are the highest ones, and the
	// constraints those that all sets have
	CMFormatDescriptionRef desc = made("sets in any order", SETS(PPS_1, SPS_MAIN, PPS, SPS_CONSTRAINED), 4);
	checkRecord("the order of the sets", desc,
		"014d401fffe20009" SPS_CONSTRAINED "0009" SPS_MAIN "020004" PPS "0004" PPS_1);
	if (desc != NULL)
		CFRelease(desc);

	const char *many[257] = { SPS };
	for (int i = 1; i < 257; i++)
		many[i] = PPS;
	desc = made("255 picture parameter sets", many, 256, 4);
	const uint8_t *set = NULL;
	size_t size = 0, count = 0;
	check(desc != NULL && CMVideoFormatDescriptionGetH264ParameterSetAtIndex(desc, 255, &set, &size, &count, NULL) == noErr
		&& count == 256 && size == strlen(PPS) / 2 && set[0] == 0x68, "the last of 256 sets");
	if (desc != NULL)
		CFRelease(desc);
	refused("256 picture parameter sets", kCMFormatDescriptionBridgeError_InvalidParameter, many, 257, 4);
	for (int i = 0; i < 32; i++)
		many[i] = SPS;
	refused("32 sequence parameter sets", kCMFormatDescriptionBridgeError_InvalidParameter, many, 33, 4);
}

static void test_dimensions(void)
{
	checkSize("640x480", SPS, 640, 480);
	checkSize("cropped to 1920x1080", SPS_1080, 1920, 1080);
	checkSize("field pictures", SPS_FIELDS, 1920, 1080);
	checkSize("cropped 4:2:2", SPS_422_10, 634, 473);
	checkSize("cropped 4:4:4", SPS_444, 637, 473);
	checkSize("scaling lists", SPS_SCALING, 640, 480);
	checkSize("picture order count type 1", SPS_COUNT_1, 640, 480);
}

static void test_quirk_extensions(void)
{
	CMFormatDescriptionRef desc = made("without usability information", SETS(SPS, PPS), 4);
	check(hasNumber(desc ? CMFormatDescriptionGetExtension(desc, kCMFormatDescriptionExtension_FieldCount) : NULL, 1),
		"one field in a frame");
	check(hasExtension(desc, kCMFormatDescriptionExtension_ChromaLocationTopField, kCMFormatDescriptionChromaLocation_Left)
		&& hasExtension(desc, kCMFormatDescriptionExtension_ChromaLocationBottomField,
			kCMFormatDescriptionChromaLocation_Left),
		"the default chroma location");
	check(desc != NULL && hasExtension(desc, kCMFormatDescriptionExtension_FullRangeVideo, NULL)
		&& hasExtension(desc, kCMFormatDescriptionExtension_ColorPrimaries, NULL)
		&& hasExtension(desc, kCMFormatDescriptionExtension_PixelAspectRatio, NULL), "nothing else is known");
	if (desc != NULL)
		CFRelease(desc);

	desc = made("with usability information", SETS(SPS_1080, PPS), 4);
	check(hasExtension(desc, kCMFormatDescriptionExtension_FullRangeVideo, kCFBooleanTrue), "the full range");
	check(hasExtension(desc, kCMFormatDescriptionExtension_ColorPrimaries, kCMFormatDescriptionColorPrimaries_ITU_R_709_2)
		&& hasExtension(desc, kCMFormatDescriptionExtension_TransferFunction,
			kCMFormatDescriptionTransferFunction_ITU_R_709_2)
		&& hasExtension(desc, kCMFormatDescriptionExtension_YCbCrMatrix, kCMFormatDescriptionYCbCrMatrix_ITU_R_709_2),
		"the colors");
	check(hasExtension(desc, kCMFormatDescriptionExtension_ChromaLocationTopField, kCMFormatDescriptionChromaLocation_Center),
		"the chroma location");
	if (desc != NULL)
		CFRelease(desc);

	desc = made("with wide pixels", SETS(SPS_WIDE_PIXELS, PPS), 4);
	CFDictionaryRef aspect = desc == NULL ? NULL
		: CMFormatDescriptionGetExtension(desc, kCMFormatDescriptionExtension_PixelAspectRatio);
	check(aspect != NULL
		&& hasNumber(CFDictionaryGetValue(aspect, kCMFormatDescriptionKey_PixelAspectRatioHorizontalSpacing), 16)
		&& hasNumber(CFDictionaryGetValue(aspect, kCMFormatDescriptionKey_PixelAspectRatioVerticalSpacing), 15),
		"the pixel aspect ratio");
	check(hasExtension(desc, kCMFormatDescriptionExtension_FullRangeVideo, kCFBooleanFalse), "the video range");
	if (desc != NULL)
		CFRelease(desc);

	desc = made("field pictures", SETS(SPS_FIELDS, PPS), 4);
	check(desc != NULL && hasExtension(desc, kCMFormatDescriptionExtension_FieldCount, NULL),
		"no field count for field pictures");
	if (desc != NULL)
		CFRelease(desc);
}

static void test_arguments(void)
{
	struct set sps = setFrom(SPS), pps = setFrom(PPS);
	const uint8_t *pointers[] = { sps.bytes, pps.bytes }, *missing[] = { sps.bytes, NULL };
	size_t sizes[] = { sps.size, pps.size };
	CMFormatDescriptionRef desc = untouched;
	const OSStatus invalid = kCMFormatDescriptionBridgeError_InvalidParameter;

	check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, pointers, sizes, 4, NULL)
		== kCMFormatDescriptionError_InvalidParameter, "no place for the result");
	check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, NULL, sizes, 4, &desc) == invalid, "no pointers");
	check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, pointers, NULL, 4, &desc) == invalid, "no sizes");
	check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, missing, sizes, 4, &desc) == invalid, "a NULL set");
	check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 0, pointers, sizes, 4, &desc) == invalid, "no sets");
	check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 1, pointers, sizes, 4, &desc) == invalid, "one set");
	const int lengths[] = { -1, 0, 3, 5, 8 };
	for (int i = 0; i < 5; i++)
		check(CMVideoFormatDescriptionCreateFromH264ParameterSets(NULL, 2, pointers, sizes, lengths[i], &desc) == invalid,
			"a wrong NAL unit header length");
	check(desc == untouched, "an error leaves the result alone");
	free(sps.bytes);
	free(pps.bytes);
}

static void test_broken_sets(void)
{
	const OSStatus invalid = kCMFormatDescriptionBridgeError_InvalidParameter;
	refused("no picture parameter set", invalid, SETS(SPS, SPS_1), 4);
	refused("no sequence parameter set", invalid, SETS(PPS, PPS_1), 4);
	refused("an empty set", invalid, SETS(SPS, ""), 4);
	refused("another NAL unit", invalid, SETS(SPS, PPS, "658880"), 4);
	refused("start codes", invalid, SETS("00000001" SPS, "00000001" PPS), 4);
	refused("the forbidden bit", invalid, SETS("e742001eed01407b20", PPS), 4);
	refused("a reference id of 0", invalid, SETS("0742001eed01407b20", PPS), 4);
	refused("different bit depths", invalid, SETS(SPS_100, SPS_110_10, PPS), 4);
	refused("different sizes", kCMFormatDescriptionError_InvalidParameter, SETS(SPS, SPS_SMALL, PPS), 4);
	refused("an id above 31", kCMFormatDescriptionError_InvalidParameter, SETS(SPS_ID_32, PPS), 4);
	refused("a picture without pixels", kCMFormatDescriptionError_InvalidParameter, SETS(SPS_NOTHING_LEFT, PPS), 4);
	refused("an unknown chroma format", kCMFormatDescriptionError_InvalidParameter, SETS(SPS_CHROMA_4, PPS), 4);
	refused("15 bits", kCMFormatDescriptionError_InvalidParameter, SETS(SPS_15_BIT, PPS), 4);
	refused("a picture parameter set without its id", kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription,
		SETS(SPS, "68"), 4);

	// the last byte holds only the end of the set
	char cut[sizeof(SPS_1080)];
	for (size_t size = 1; size < strlen(SPS_1080) / 2 - 1; size++) {
		snprintf(cut, sizeof(cut), "%.*s", (int)size * 2, SPS_1080);
		refused("a set that is cut short", size <= 4 ? kCMFormatDescriptionBridgeError_InvalidSerializedSampleDescription
			: kCMFormatDescriptionError_InvalidParameter, SETS(cut, PPS), 4);
	}
}

int main(void)
{
	test_record();
	test_several_sets();
	test_dimensions();
	test_quirk_extensions();
	test_arguments();
	test_broken_sets();
	printf(failures == 0 ? "PASS\n" : "FAILED: %d\n", failures);
	return failures;
}
