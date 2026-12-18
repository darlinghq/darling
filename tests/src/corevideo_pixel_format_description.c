// CFLAGS: -framework CoreFoundation -framework CoreVideo
#include <CoreFoundation/CoreFoundation.h>
#include <CoreVideo/CoreVideo.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int dictGetInt32(CFDictionaryRef dict, CFStringRef key, int32_t *out)
{
	CFTypeRef val = CFDictionaryGetValue(dict, key);
	if (val == NULL || CFGetTypeID(val) != CFNumberGetTypeID())
		return 0;
	return CFNumberGetValue((CFNumberRef)val, kCFNumberSInt32Type, out) ? 1 : 0;
}

static int arrayContainsFormat(CFArrayRef arr, OSType fmt)
{
	CFIndex count = CFArrayGetCount(arr);
	for (CFIndex i = 0; i < count; i++) {
		CFNumberRef num = (CFNumberRef)CFArrayGetValueAtIndex(arr, i);
		int32_t v = 0;
		if (num != NULL && CFGetTypeID(num) == CFNumberGetTypeID() &&
			CFNumberGetValue(num, kCFNumberSInt32Type, &v) &&
			(OSType)v == fmt) {
			return 1;
		}
	}
	return 0;
}

static void checkPlaneDict(CFDictionaryRef plane, int32_t bitsPerBlock, int32_t bitsPerComp,
	int32_t blockW, int32_t blockH, int32_t hSub, int32_t vSub)
{
	int32_t val = 0;
	CHECK(plane != NULL && CFGetTypeID(plane) == CFDictionaryGetTypeID());
	if (plane == NULL)
		return;
	CHECK(dictGetInt32(plane, kCVPixelFormatBitsPerBlock, &val) && val == bitsPerBlock);
	CHECK(dictGetInt32(plane, kCVPixelFormatBitsPerComponent, &val) && val == bitsPerComp);
	CHECK(dictGetInt32(plane, kCVPixelFormatBlockWidth, &val) && val == blockW);
	CHECK(dictGetInt32(plane, kCVPixelFormatBlockHeight, &val) && val == blockH);
	CHECK(dictGetInt32(plane, kCVPixelFormatHorizontalSubsampling, &val) && val == hSub);
	CHECK(dictGetInt32(plane, kCVPixelFormatVerticalSubsampling, &val) && val == vSub);
}

static void *countingAlloc(CFIndex allocSize, CFOptionFlags hint, void *info)
{
	(void)hint;
	(*(int *)info)++;
	return malloc((size_t)allocSize);
}

static void *countingRealloc(void *ptr, CFIndex newsize, CFOptionFlags hint, void *info)
{
	(void)hint;
	(void)info;
	return realloc(ptr, (size_t)newsize);
}

static void countingDealloc(void *ptr, void *info)
{
	(void)info;
	free(ptr);
}

int main(void)
{
	// Verify ArrayCreateWithAllPixelFormatTypes initializes the registry lazily on first call
	CFArrayRef initialTypes = CVPixelFormatDescriptionArrayCreateWithAllPixelFormatTypes(NULL);
	CHECK(initialTypes != NULL);
	if (initialTypes != NULL) {
		CHECK(CFArrayGetCount(initialTypes) >= 20);
		CHECK(arrayContainsFormat(initialTypes, kCVPixelFormatType_32BGRA));
		CHECK(arrayContainsFormat(initialTypes, kCVPixelFormatType_8Indexed));
		CHECK(arrayContainsFormat(initialTypes, kCVPixelFormatType_422YpCbCr8BiPlanarVideoRange));
		CHECK(arrayContainsFormat(initialTypes, kCVPixelFormatType_422YpCbCr8BiPlanarFullRange));
		CFRelease(initialTypes);
	}

	// Custom CFAllocatorRef path for both CreateWithPixelFormatType and ArrayCreateWithAllPixelFormatTypes
	int allocCount = 0;
	CFAllocatorContext ctx = { 0, &allocCount, NULL, NULL, NULL, countingAlloc, countingRealloc, countingDealloc, NULL };
	CFAllocatorRef customAlloc = CFAllocatorCreate(kCFAllocatorDefault, &ctx);
	CHECK(customAlloc != NULL);
	if (customAlloc != NULL) {
		CFDictionaryRef bgraCustom = CVPixelFormatDescriptionCreateWithPixelFormatType(customAlloc, kCVPixelFormatType_32BGRA);
		CHECK(bgraCustom != NULL && allocCount > 0);
		if (bgraCustom != NULL)
			CFRelease(bgraCustom);

		int beforeArrAllocs = allocCount;
		CFArrayRef arrCustom = CVPixelFormatDescriptionArrayCreateWithAllPixelFormatTypes(customAlloc);
		CHECK(arrCustom != NULL && allocCount > beforeArrAllocs);
		if (arrCustom != NULL)
			CFRelease(arrCustom);

		CFRelease(customAlloc);
	}

	// Built-in packed format: 32BGRA
	CFDictionaryRef bgra = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, kCVPixelFormatType_32BGRA);
	CHECK(bgra != NULL);
	if (bgra != NULL) {
		int32_t v = 0;
		CHECK(dictGetInt32(bgra, kCVPixelFormatConstant, &v) && (OSType)v == kCVPixelFormatType_32BGRA);
		CHECK(dictGetInt32(bgra, kCVPixelFormatBitsPerBlock, &v) && v == 32);
		CHECK(dictGetInt32(bgra, kCVPixelFormatBitsPerComponent, &v) && v == 8);
		CHECK(dictGetInt32(bgra, kCVPixelFormatBlockWidth, &v) && v == 1);
		CHECK(dictGetInt32(bgra, kCVPixelFormatBlockHeight, &v) && v == 1);
		CHECK(CFDictionaryGetValue(bgra, kCVPixelFormatContainsRGB) == kCFBooleanTrue);
		CHECK(CFDictionaryGetValue(bgra, kCVPixelFormatContainsAlpha) == kCFBooleanTrue);
		CFRelease(bgra);
	}

	// Built-in 8Indexed
	CFDictionaryRef idx8 = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, kCVPixelFormatType_8Indexed);
	CHECK(idx8 != NULL);
	if (idx8 != NULL) {
		int32_t v = 0;
		CHECK(dictGetInt32(idx8, kCVPixelFormatConstant, &v) && (OSType)v == kCVPixelFormatType_8Indexed);
		CHECK(dictGetInt32(idx8, kCVPixelFormatBitsPerBlock, &v) && v == 8);
		CHECK(dictGetInt32(idx8, kCVPixelFormatBitsPerComponent, &v) && v == 8);
		CHECK(dictGetInt32(idx8, kCVPixelFormatBlockWidth, &v) && v == 1);
		CHECK(dictGetInt32(idx8, kCVPixelFormatBlockHeight, &v) && v == 1);
		CHECK(CFDictionaryGetValue(idx8, kCVPixelFormatContainsRGB) == kCFBooleanFalse);
		CHECK(CFDictionaryGetValue(idx8, kCVPixelFormatContainsAlpha) == kCFBooleanFalse);
		CHECK(CFDictionaryGetValue(idx8, kCVPixelFormatContainsGrayscale) == kCFBooleanFalse);
		CHECK(CFDictionaryGetValue(idx8, kCVPixelFormatContainsYCbCr) == kCFBooleanFalse);
		CFRelease(idx8);
	}

	// Built-in planar format: 420YpCbCr8BiPlanarVideoRange
	CFDictionaryRef nv12 = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
	CHECK(nv12 != NULL);
	if (nv12 != NULL) {
		int32_t v = 0;
		CHECK(dictGetInt32(nv12, kCVPixelFormatConstant, &v) && (OSType)v == kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange);
		CHECK(CFDictionaryGetValue(nv12, kCVPixelFormatContainsYCbCr) == kCFBooleanTrue);
		CHECK(CFEqual(CFDictionaryGetValue(nv12, kCVPixelFormatComponentRange), kCVPixelFormatComponentRange_VideoRange));
		CFArrayRef planes = (CFArrayRef)CFDictionaryGetValue(nv12, kCVPixelFormatPlanes);
		CHECK(planes != NULL && CFGetTypeID(planes) == CFArrayGetTypeID());
		if (planes != NULL) {
			CHECK(CFArrayGetCount(planes) == 2);
			checkPlaneDict((CFDictionaryRef)CFArrayGetValueAtIndex(planes, 0), 8, 8, 1, 1, 1, 1);
			checkPlaneDict((CFDictionaryRef)CFArrayGetValueAtIndex(planes, 1), 16, 8, 1, 1, 2, 2);
		}
		CFRelease(nv12);
	}

	// Built-in 422 bi-planar formats (video and full range)
	const OSType bi422Formats[2] = {
		kCVPixelFormatType_422YpCbCr8BiPlanarVideoRange,
		kCVPixelFormatType_422YpCbCr8BiPlanarFullRange,
	};
	const CFStringRef bi422Ranges[2] = {
		kCVPixelFormatComponentRange_VideoRange,
		kCVPixelFormatComponentRange_FullRange,
	};
	for (int i = 0; i < 2; i++) {
		CFDictionaryRef d = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, bi422Formats[i]);
		CHECK(d != NULL);
		if (d != NULL) {
			CHECK(CFEqual(CFDictionaryGetValue(d, kCVPixelFormatComponentRange), bi422Ranges[i]));
			CFArrayRef planes = (CFArrayRef)CFDictionaryGetValue(d, kCVPixelFormatPlanes);
			CHECK(planes != NULL && CFArrayGetCount(planes) == 2);
			if (planes != NULL && CFArrayGetCount(planes) == 2) {
				checkPlaneDict((CFDictionaryRef)CFArrayGetValueAtIndex(planes, 0), 8, 8, 1, 1, 1, 1);
				checkPlaneDict((CFDictionaryRef)CFArrayGetValueAtIndex(planes, 1), 16, 8, 1, 1, 2, 1);
			}
			CFRelease(d);
		}
	}

	// Built-in grayscale
	CFDictionaryRef l8 = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, kCVPixelFormatType_OneComponent8);
	CHECK(l8 != NULL);
	if (l8 != NULL) {
		CHECK(CFDictionaryGetValue(l8, kCVPixelFormatContainsGrayscale) == kCFBooleanTrue);
		CFRelease(l8);
	}

	CHECK(CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, (OSType)0xDEADBEEF) == NULL);

	// NULL description registration must be a safe no-op
	const OSType customFmt = 'TEST';
	CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType(NULL, customFmt);
	CHECK(CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, customFmt) == NULL);

	// Register mutable dict, mutate caller dict after registration, verify copy isolation + enumeration + overwrite
	int32_t bits64 = 64, bits999 = 999, bits128 = 128;
	CFNumberRef num64 = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &bits64);
	CFNumberRef num999 = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &bits999);
	CFNumberRef num128 = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &bits128);

	CFMutableDictionaryRef mutDesc = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(mutDesc, kCVPixelFormatBitsPerBlock, num64);
	CFDictionarySetValue(mutDesc, kCVPixelFormatContainsRGB, kCFBooleanTrue);
	CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType(mutDesc, customFmt);

	// Mutate caller dictionary after registering
	CFDictionarySetValue(mutDesc, kCVPixelFormatBitsPerBlock, num999);
	CFDictionarySetValue(mutDesc, kCVPixelFormatContainsRGB, kCFBooleanFalse);
	CFRelease(mutDesc);

	CFDictionaryRef fetchedCustom = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, customFmt);
	CHECK(fetchedCustom != NULL);
	if (fetchedCustom != NULL) {
		int32_t fetchedBits = 0;
		CHECK(dictGetInt32(fetchedCustom, kCVPixelFormatBitsPerBlock, &fetchedBits) && fetchedBits == 64);
		CHECK(CFDictionaryGetValue(fetchedCustom, kCVPixelFormatContainsRGB) == kCFBooleanTrue);
		CFRelease(fetchedCustom);
	}

	CFArrayRef afterRegister = CVPixelFormatDescriptionArrayCreateWithAllPixelFormatTypes(kCFAllocatorDefault);
	CHECK(afterRegister != NULL && arrayContainsFormat(afterRegister, customFmt));
	if (afterRegister != NULL)
		CFRelease(afterRegister);

	// Overwrite existing format registration
	CFMutableDictionaryRef overwriteDesc = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFDictionarySetValue(overwriteDesc, kCVPixelFormatBitsPerBlock, num128);
	CFDictionarySetValue(overwriteDesc, kCVPixelFormatContainsAlpha, kCFBooleanTrue);
	CVPixelFormatDescriptionRegisterDescriptionWithPixelFormatType(overwriteDesc, customFmt);
	CFRelease(overwriteDesc);

	CFDictionaryRef fetchedOverwritten = CVPixelFormatDescriptionCreateWithPixelFormatType(kCFAllocatorDefault, customFmt);
	CHECK(fetchedOverwritten != NULL);
	if (fetchedOverwritten != NULL) {
		int32_t fetchedBits = 0;
		CHECK(dictGetInt32(fetchedOverwritten, kCVPixelFormatBitsPerBlock, &fetchedBits) && fetchedBits == 128);
		CHECK(CFDictionaryGetValue(fetchedOverwritten, kCVPixelFormatContainsAlpha) == kCFBooleanTrue);
		CFRelease(fetchedOverwritten);
	}

	CFRelease(num64);
	CFRelease(num999);
	CFRelease(num128);

	printf(g_failures ? "FAILED (%d)\n" : "OK\n", g_failures);
	return g_failures ? 1 : 0;
}
