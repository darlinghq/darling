// CFLAGS: -DDARLING=1 -framework ImageIO -framework CoreGraphics -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// CGImageDestinationCopyImageSource writes the file of an image source to a destination of the same type, byte for byte.
// The expected values were measured on macOS 26.
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

static void check(bool ok, int line, const char *what, CFStringRef type) {
	if (!ok) {
		char name[64] = "-";
		if (type != NULL)
			CFStringGetCString(type, name, sizeof(name), kCFStringEncodingUTF8);
		printf("FAIL line %d: %s (%s)\n", line, what, name);
		failures++;
	}
}
#define CHECK(cond, type) check((cond), __LINE__, #cond, (type))

static CGImageRef createImage(void) {
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 8, 4, 8, 0, space, kCGImageAlphaPremultipliedLast);
	CGContextSetRGBFillColor(context, 0, 1, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 4, 4));
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return image;
}

static CFDataRef createFile(CFStringRef type) {
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	CGImageRef image = createImage();
	CGImageDestinationRef destination = CGImageDestinationCreateWithData(data, type, 1, NULL);
	CGImageDestinationAddImage(destination, image, NULL);
	CHECK(CGImageDestinationFinalize(destination), type);
	CFRelease(destination);
	CGImageRelease(image);
	return data;
}

// A copy with these options that must fail with this error and write nothing.
static void checkFailure(int line, CFStringRef type, CGImageSourceRef source, CFDictionaryRef options, CFStringRef domain, CFIndex code) {
	CFMutableDataRef out = CFDataCreateMutable(NULL, 0);
	CGImageDestinationRef destination = CGImageDestinationCreateWithData(out, type, 1, NULL);
	CFErrorRef error = NULL;
	check(!CGImageDestinationCopyImageSource(destination, source, options, &error), line, "the copy fails", type);
	check(error != NULL && CFEqual(CFErrorGetDomain(error), domain) && CFErrorGetCode(error) == code, line, "the error", type);
	check(CFDataGetLength(out) == 0, line, "nothing is written", type);
	check(!CGImageDestinationCopyImageSource(destination, source, options, NULL), line, "the copy fails without an error pointer", type);
	if (error != NULL)
		CFRelease(error);
	CFRelease(destination);
	CFRelease(out);
}

static CFDictionaryRef options(CFStringRef key, CFTypeRef value) {
	return CFDictionaryCreate(NULL, (const void **) &key, &value, key != NULL ? 1 : 0, &kCFTypeDictionaryKeyCallBacks,
	                          &kCFTypeDictionaryValueCallBacks);
}

static void checkType(CFStringRef type, CFStringRef other) {
	CFDataRef file = createFile(type);
	CGImageSourceRef source = CGImageSourceCreateWithData(file, NULL);

	CFMutableDataRef out = CFDataCreateMutable(NULL, 0);
	CGImageDestinationRef destination = CGImageDestinationCreateWithData(out, type, 1, NULL);
	CFErrorRef error = NULL;
	CHECK(CGImageDestinationCopyImageSource(destination, source, NULL, &error), type);
	CHECK(error == NULL, type);
	CHECK(CFEqual(out, file), type);
	CHECK(!CGImageDestinationFinalize(destination), type);
	CFRelease(destination);
	CFRelease(out);

	checkFailure(__LINE__, other, source, NULL, kCFErrorDomainOSStatus, -50);
	checkFailure(__LINE__, type, NULL, NULL, kCFErrorDomainOSStatus, -50);
	CFDictionaryRef empty = options(NULL, NULL), unknown = options(CFSTR("nothing"), kCFBooleanTrue);
	checkFailure(__LINE__, type, source, empty, kCFErrorDomainCGImageMetadata, kCGImageMetadataErrorBadArgument);
	checkFailure(__LINE__, type, source, unknown, kCFErrorDomainCGImageMetadata, kCGImageMetadataErrorBadArgument);
	CFRelease(unknown);
	CFRelease(empty);
	CFRelease(source);
	CFRelease(file);
}

static void checkFile(void) {
	char path[] = "/tmp/imageio_copy_XXXXXX";
	int fd = mkstemp(path);
	CHECK(fd >= 0, NULL);
	close(fd);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *) path, sizeof(path) - 1, false);
	CFDataRef file = createFile(CFSTR("public.tiff"));

	// from data given in steps
	CGImageSourceRef source = CGImageSourceCreateIncremental(NULL);
	CGImageSourceUpdateData(source, file, true);
	CGImageDestinationRef destination = CGImageDestinationCreateWithURL(url, CFSTR("public.tiff"), 1, NULL);
	CHECK(CGImageDestinationCopyImageSource(destination, source, NULL, NULL), CFSTR("public.tiff"));
	CFRelease(destination);
	CFRelease(source);

	unsigned char bytes[4096];
	FILE *written = fopen(path, "rb");
	CHECK(written != NULL, NULL);
	size_t length = written != NULL ? fread(bytes, 1, sizeof(bytes), written) : 0;
	if (written != NULL)
		fclose(written);
	CFDataRef read = CFDataCreate(NULL, bytes, length);
	CHECK(CFEqual(read, file), CFSTR("public.tiff"));
	CFRelease(read);

	// from a file
	source = CGImageSourceCreateWithURL(url, NULL);
	CFMutableDataRef out = CFDataCreateMutable(NULL, 0);
	destination = CGImageDestinationCreateWithData(out, CFSTR("public.tiff"), 1, NULL);
	CHECK(CGImageDestinationCopyImageSource(destination, source, NULL, NULL), CFSTR("public.tiff"));
	CHECK(CFEqual(out, file), CFSTR("public.tiff"));
	CFRelease(destination);
	CFRelease(out);
	CFRelease(source);
	CFRelease(file);
	CFRelease(url);
	unlink(path);
}

int main(void) {
	const CFStringRef types[] = { CFSTR("public.png"), CFSTR("public.jpeg"), CFSTR("public.tiff"), CFSTR("com.compuserve.gif"),
	                              CFSTR("com.microsoft.bmp") };
	for (int i = 0; i < 5; i++)
		checkType(types[i], types[(i + 1) % 5]);
	checkFile();

#ifdef DARLING
	// Not as on macOS, which changes the metadata: here that is refused, and nothing is written.
	CFDataRef file = createFile(CFSTR("public.jpeg"));
	CGImageSourceRef source = CGImageSourceCreateWithData(file, NULL);
	const CFStringRef keys[] = { kCGImageDestinationMetadata, kCGImageDestinationMergeMetadata, kCGImageMetadataShouldExcludeXMP,
	                             kCGImageMetadataShouldExcludeGPS, kCGImageDestinationDateTime, kCGImageDestinationOrientation };
	for (int i = 0; i < 6; i++) {
		CFDictionaryRef change = options(keys[i], kCFBooleanTrue);
		checkFailure(__LINE__, CFSTR("public.jpeg"), source, change, kCFErrorDomainCGImageMetadata, kCGImageMetadataErrorUnsupportedFormat);
		CFRelease(change);
	}

	// Nor a second copy, or one after an image: macOS writes both.
	CFMutableDataRef out = CFDataCreateMutable(NULL, 0);
	CGImageDestinationRef destination = CGImageDestinationCreateWithData(out, CFSTR("public.jpeg"), 1, NULL);
	CHECK(CGImageDestinationCopyImageSource(destination, source, NULL, NULL), NULL);
	CHECK(!CGImageDestinationCopyImageSource(destination, source, NULL, NULL), NULL);
	CHECK(CFEqual(out, file), NULL);
	CFRelease(destination);
	CFDataSetLength(out, 0);
	destination = CGImageDestinationCreateWithData(out, CFSTR("public.jpeg"), 1, NULL);
	CGImageRef image = createImage();
	CGImageDestinationAddImage(destination, image, NULL);
	CHECK(!CGImageDestinationCopyImageSource(destination, source, NULL, NULL), NULL);
	CHECK(CGImageDestinationFinalize(destination), NULL);
	CGImageRelease(image);
	CFRelease(destination);
	CFRelease(out);
	CFRelease(source);
	CFRelease(file);
#endif

	printf(failures == 0 ? "PASS\n" : "FAILED %d\n", failures);
	return failures != 0;
}
