// CFLAGS: -DDARLING=1 -framework Foundation -framework CoreImage -framework CoreGraphics -framework ImageIO
// Copyright (C) 2026 Darling developers
//
// Documented: imageWithContentsOfURL: and initWithContentsOfURL: read the image in a file and give nil when they cannot;
// kCIImageApplyOrientationProperty (off by default) turns the image upright according to the file's orientation.
// Darling's behaviour only, not compared with macOS: nil for a nil URL, and an orientation tag that holds two values is
// ignored (a Mac may treat it differently).
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <ImageIO/ImageIO.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSURL *fileURL(NSString *name)
{
	return [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:
		[NSString stringWithFormat:@"ciimage-url-%d-%@", (int)getpid(), name]]];
}

// A 4x2 image file, the left half red and the right half blue.
static BOOL writeImage(NSURL *url, CFStringRef type)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(NULL, 4, 2, 8, 0, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGColorSpaceRelease(space);
	CGContextSetRGBFillColor(context, 1, 0, 0, 1);
	CGContextFillRect(context, CGRectMake(0, 0, 2, 2));
	CGContextSetRGBFillColor(context, 0, 0, 1, 1);
	CGContextFillRect(context, CGRectMake(2, 0, 2, 2));
	CGImageRef image = CGBitmapContextCreateImage(context);
	CGContextRelease(context);
	CGImageDestinationRef destination = CGImageDestinationCreateWithURL((CFURLRef)url, type, 1, NULL);
	BOOL written = NO;
	if (destination != NULL) {
		CGImageDestinationAddImage(destination, image, NULL);
		written = CGImageDestinationFinalize(destination);
		CFRelease(destination);
	}
	CGImageRelease(image);
	return written;
}

// A 4x2 gray TIFF with orientation 6, built by hand: the stored top row is light, the bottom row dark.
static NSData *orientedTIFF(void)
{
	static const uint8_t bytes[] = {
		'I', 'I', 42, 0, 8, 0, 0, 0,
		10, 0, // entries: tag, type (3 SHORT, 4 LONG), count, value
		0x00, 0x01, 3, 0, 1, 0, 0, 0, 4, 0, 0, 0,     // width
		0x01, 0x01, 3, 0, 1, 0, 0, 0, 2, 0, 0, 0,     // height
		0x02, 0x01, 3, 0, 1, 0, 0, 0, 8, 0, 0, 0,     // bits per sample
		0x03, 0x01, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,     // no compression
		0x06, 0x01, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,     // black is zero
		0x11, 0x01, 4, 0, 1, 0, 0, 0, 134, 0, 0, 0,   // strip offset
		0x12, 0x01, 3, 0, 1, 0, 0, 0, 6, 0, 0, 0,     // orientation
		0x15, 0x01, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0,     // samples per pixel
		0x16, 0x01, 3, 0, 1, 0, 0, 0, 2, 0, 0, 0,     // rows per strip
		0x17, 0x01, 4, 0, 1, 0, 0, 0, 8, 0, 0, 0,     // strip bytes
		0, 0, 0, 0,
		220, 220, 220, 220, 30, 30, 30, 30,
	};
	return [NSData dataWithBytes:bytes length:sizeof(bytes)];
}

// Writes a 4x2 JPEG with an EXIF segment after the start marker: orientation 6, stored `count` (1 or 2) times.
static BOOL writeOrientedJPEG(NSURL *url, uint8_t count)
{
	if (!writeImage(url, CFSTR("public.jpeg")))
		return NO;
	uint8_t exif[] = {
		0xFF, 0xE1, 0, 34, 'E', 'x', 'i', 'f', 0, 0,
		'I', 'I', 42, 0, 8, 0, 0, 0,
		1, 0, // one entry: orientation, SHORT, count, value
		0x12, 0x01, 3, 0, count, 0, 0, 0, 6, 0, count == 2 ? 6 : 0, 0,
		0, 0, 0, 0,
	};
	NSMutableData *data = [NSMutableData dataWithContentsOfURL:url];
	if ([data length] < 2)
		return NO;
	[data replaceBytesInRange:NSMakeRange(2, 0) withBytes:exif length:sizeof(exif)];
	return [data writeToURL:url atomically:NO];
}

// The RGB of a pixel of an image, x from the left and y from the top.
static void pixel(CIImage *image, int x, int y, int rgb[3])
{
	uint8_t data[4] = { 0, 0, 0, 0 };
	CGImageRef cg = image != nil ? [[CIContext contextWithOptions:nil] createCGImage:image fromRect:[image extent]] : NULL;
	if (cg != NULL) {
		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(data, 1, 1, 8, 4, space, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
		CGContextDrawImage(context, CGRectMake(-x, -(int)(CGImageGetHeight(cg) - 1 - y), CGImageGetWidth(cg), CGImageGetHeight(cg)), cg);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
		CGImageRelease(cg);
	}
	rgb[0] = data[0]; rgb[1] = data[1]; rgb[2] = data[2];
}

static BOOL hasSize(CIImage *image, int width, int height)
{
	return image != nil && CGRectEqualToRect([image extent], CGRectMake(0, 0, width, height));
}

int main(void)
{
	@autoreleasepool {
		NSURL *png = fileURL(@"image.png"), *tiff = fileURL(@"turned.tif");
		NSURL *text = fileURL(@"text.png"), *empty = fileURL(@"empty.png");
		CHECK(writeImage(png, CFSTR("public.png")));
		NSURL *jpeg = fileURL(@"turned.jpg"), *twice = fileURL(@"twice.jpg");
		CHECK(writeOrientedJPEG(jpeg, 1));
		CHECK(writeOrientedJPEG(twice, 2));
		CHECK([orientedTIFF() writeToURL:tiff atomically:NO]);
		CHECK([[@"not an image" dataUsingEncoding:NSUTF8StringEncoding] writeToURL:text atomically:NO]);
		CHECK([[NSData data] writeToURL:empty atomically:NO]);
		NSDictionary *upright = @{ kCIImageApplyOrientationProperty : @YES };

		CIImage *initialized = [[[CIImage alloc] initWithContentsOfURL:png] autorelease];
		CIImage *initializedWithOptions = [[[CIImage alloc] initWithContentsOfURL:png options:nil] autorelease];
		CIImage *images[] = { [CIImage imageWithContentsOfURL:png], [CIImage imageWithContentsOfURL:png options:upright],
			initialized, initializedWithOptions };
		for (int i = 0; i < 4; i++) {
			int rgb[3];
			CHECK(hasSize(images[i], 4, 2));
			pixel(images[i], 0, 0, rgb);
			CHECK((rgb[0] > 200 && rgb[2] < 60));
			pixel(images[i], 3, 0, rgb);
			CHECK((rgb[0] < 60 && rgb[2] > 200));
		}

		CHECK(hasSize([CIImage imageWithContentsOfURL:tiff], 4, 2));
		// Orientation 6: the stored top row is the right column of the upright picture.
		CIImage *turned = [CIImage imageWithContentsOfURL:tiff options:upright];
		CHECK(hasSize(turned, 2, 4));
		int left[3], right[3];
		pixel(turned, 0, 0, left);
		pixel(turned, 1, 0, right);
		CHECK((left[0] < 90 && right[0] > 160));

		CHECK(hasSize([CIImage imageWithContentsOfURL:jpeg], 4, 2));
		CHECK(hasSize([CIImage imageWithContentsOfURL:jpeg options:upright], 2, 4));

		CHECK([CIImage imageWithContentsOfURL:fileURL(@"missing.png")] == nil);
		CHECK([CIImage imageWithContentsOfURL:text] == nil);
		CHECK([CIImage imageWithContentsOfURL:empty] == nil);
		CHECK([[CIImage alloc] initWithContentsOfURL:text] == nil);

		// Darling only.
#ifdef DARLING
		CHECK(hasSize([CIImage imageWithContentsOfURL:twice options:upright], 4, 2));
		NSURL *none = nil;
		CHECK([CIImage imageWithContentsOfURL:none] == nil);
#endif

		for (NSURL *url in @[ png, tiff, jpeg, twice, text, empty ])
			[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
	}
	if (g_failures == 0)
		printf("OK\n");
	return g_failures != 0;
}
