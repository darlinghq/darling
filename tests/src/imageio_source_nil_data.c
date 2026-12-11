// Copyright (C) 2026 Lubos Dolezel
//
// No data, no source and no provider: CGImageSourceCreateWithData(NULL, ...) and CGDataProviderCreateWithCFData(NULL)
// return NULL. Observed on macOS 10.14.4 (x86_64) with the same inputs. A caller that has no data for an image (an
// unset preference, a missing resource) gets NULL back and treats the image as absent. With data the source is made as
// before.
#ifdef __ppc__
// the ppc build of the tests reads CoreFoundation's headers only
#include <CoreFoundation/CoreFoundation.h>
typedef struct CGImageSource *CGImageSourceRef;
typedef struct CGDataProvider *CGDataProviderRef;
extern CGImageSourceRef CGImageSourceCreateWithData(CFDataRef data, CFDictionaryRef options);
extern CGDataProviderRef CGDataProviderCreateWithCFData(CFDataRef data);
extern size_t CGImageSourceGetCount(CGImageSourceRef source);
#else
#include <ImageIO/ImageIO.h>
#endif
#include <stdio.h>

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

int main(void)
{
	static const unsigned char png[] = {
		0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
		0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f, 0x15, 0xc4,
		0x89, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0x60, 0x00, 0x00, 0x02,
		0x00, 0x00, 0x01, 0xe2, 0x21, 0xbc, 0x33, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae,
		0x42, 0x60, 0x82
	};

	expect("an image source without data is NULL", CGImageSourceCreateWithData(NULL, NULL) == NULL);
	expect("a data provider without data is NULL", CGDataProviderCreateWithCFData(NULL) == NULL);

	CFDataRef empty = CFDataCreate(NULL, NULL, 0);
	CGImageSourceRef emptySource = CGImageSourceCreateWithData(empty, NULL);
	expect("an image source of empty data has no image", emptySource == NULL || CGImageSourceGetCount(emptySource) == 0);
	if (emptySource)
		CFRelease(emptySource);
	CFRelease(empty);

	CFDataRef data = CFDataCreate(NULL, png, sizeof png);
	CGImageSourceRef source = CGImageSourceCreateWithData(data, NULL);
	expect("an image source of PNG data is made", source != NULL);
	expect("it has one image", source != NULL && CGImageSourceGetCount(source) == 1);
	if (source)
		CFRelease(source);
	CFRelease(data);

	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
