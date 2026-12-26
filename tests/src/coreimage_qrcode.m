// Copyright (C) 2026 Lubos Dolezel
//
/* CIQRCodeGenerator: its inputs, sizes and errors as observed on macOS 26.7.3.
 * With a directory as argument it also writes each code as a PGM file beside a
 * file with the message, for an independent decoder on the host
 * (tests/coreimage-qrcode.py). */
#import <CoreImage/CoreImage.h>
#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static const char *directory;

static CIImage *code(NSData *message, NSString *level)
{
	CIFilter *filter = [CIFilter filterWithName:@"CIQRCodeGenerator"];
	[filter setValue:message forKey:@"inputMessage"];
	if (level != nil)
		[filter setValue:level forKey:@"inputCorrectionLevel"];
	return filter.outputImage;
}

/* Pixels of the image that are neither black nor white. */
static int blended(CIImage *image)
{
	CGImageRef cg = [[CIContext contextWithOptions:nil] createCGImage:image fromRect:image.extent];
	size_t width = CGImageGetWidth(cg), height = CGImageGetHeight(cg);
	unsigned char *gray = calloc(width, height);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
	CGContextRef context = CGBitmapContextCreate(gray, width, height, 8, width, space, (CGBitmapInfo)kCGImageAlphaNone);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), cg);
	int count = 0;
	for (size_t i = 0; i < width * height; i++)
		count += gray[i] > 30 && gray[i] < 225;
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CGImageRelease(cg);
	free(gray);
	return count;
}

static void save(CIImage *image, NSData *message, int number)
{
	image = [image imageByApplyingTransform:CGAffineTransformMakeScale(4, 4)];
	CGImageRef cg = [[CIContext contextWithOptions:nil] createCGImage:image fromRect:image.extent];
	size_t width = CGImageGetWidth(cg), height = CGImageGetHeight(cg);
	unsigned char *gray = calloc(width, height);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceGray();
	CGContextRef context = CGBitmapContextCreate(gray, width, height, 8, width, space, (CGBitmapInfo)kCGImageAlphaNone);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), cg);
	FILE *file = fopen([[NSString stringWithFormat:@"%s/%d.pgm", directory, number] UTF8String], "wb");
	CHECK(file != NULL);
	fprintf(file, "P5\n%zu %zu\n255\n", width + 16, height + 16);
	/* two more light modules around the symbol's one, for the decoder */
	for (size_t y = 0; y < height + 16; y++)
		for (size_t x = 0; x < width + 16; x++)
			fputc(x >= 8 && x < width + 8 && y >= 8 && y < height + 8 ? gray[(y - 8) * width + x - 8] : 255, file);
	fclose(file);
	CHECK(([message writeToFile:[NSString stringWithFormat:@"%s/%d.msg", directory, number] atomically:NO]));
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	CGImageRelease(cg);
	free(gray);
}

static NSData *text(NSUInteger length, const char *alphabet)
{
	NSMutableData *data = [NSMutableData dataWithLength:length];
	for (NSUInteger i = 0; i < length; i++)
		((char *)data.mutableBytes)[i] = alphabet[(i * 7 + i / 11) % strlen(alphabet)];
	return data;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		directory = argc > 1 ? argv[1] : NULL;
		const char *mixed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789,+/=@";
		CIFilter *filter = [CIFilter filterWithName:@"CIQRCodeGenerator"];
		CHECK([filter isKindOfClass:[CIFilter class]]);
		CHECK([[filter valueForKey:@"inputCorrectionLevel"] isEqual:@"M"]);
		CHECK([filter valueForKey:@"inputMessage"] == nil && filter.outputImage == nil);
		CHECK([filter.inputKeys containsObject:@"inputMessage"] && [filter.inputKeys containsObject:@"inputCorrectionLevel"]);

		struct { NSUInteger length; const char *alphabet; NSString *level; CGFloat side; } sizes[] = {
			{ 0, "a", nil, 23 }, { 14, "a", nil, 23 }, { 17, "a", nil, 27 }, { 20, "1234567890", @"Q", 23 },
			{ 20, "1234567890", @"H", 27 }, { 271, "a", nil, 67 }, { 2331, "a", nil, 179 },
		};
		for (int i = 0; i < 7; i++) {
			CIImage *image = code(text(sizes[i].length, sizes[i].alphabet), sizes[i].level);
			CHECK(CGRectEqualToRect(image.extent, CGRectMake(0, 0, sizes[i].side, sizes[i].side)));
		}
		CHECK(code(text(2332, "a"), nil) == nil);

		int number = 0;
		for (NSString *level in @[@"L", @"M", @"Q", @"H"]) {
			for (NSNumber *length in @[@1, @40, @200, @237, @300, @1200]) {
				NSData *message = text(length.unsignedIntegerValue, mixed);
				CIImage *image = code(message, level);
				CHECK(image != nil);
				if (directory)
					save(image, message, number++);
			}
		}
		/* every byte value */
		unsigned char bytes[256];
		for (int i = 0; i < 256; i++)
			bytes[i] = i;
		NSData *binary = [NSData dataWithBytes:bytes length:sizeof bytes];
		CHECK(code(binary, @"M") != nil);
		if (directory)
			save(code(binary, @"M"), binary, number++);
		if (directory) {
			NSData *longest = text(2953, mixed);
			save(code(longest, @"L"), longest, number++);
		}

		CIImage *small = code(text(2, "a"), nil);
		CGAffineTransform scale = CGAffineTransformMakeScale(10, 10);
		CHECK(CGRectEqualToRect([small imageByApplyingTransform:scale].extent, CGRectMake(0, 0, 230, 230)));
		CHECK(CGRectEqualToRect([small imageByApplyingTransform:CGAffineTransformMakeTranslation(5, -3)].extent,
		                        CGRectMake(5, -3, 23, 23)));
		/* The generator's image stays sharp at a scale that is not whole. */
		CHECK(blended([small imageByApplyingTransform:CGAffineTransformMakeScale(7.76, 7.76)]) == 0);
		CHECK(blended([[small imageBySamplingLinear] imageByApplyingTransform:CGAffineTransformMakeScale(7.76, 7.76)]) > 0);
		CIFilter *given = [CIFilter filterWithName:@"CIQRCodeGenerator"
		                       withInputParameters:@{@"inputMessage": text(1, "x"), @"inputCorrectionLevel": @"H"}];
		CHECK(CGRectEqualToRect(given.outputImage.extent, CGRectMake(0, 0, 23, 23)));

		__block BOOL made = NO;
		dispatch_sync(dispatch_queue_create("qr", NULL), ^{
			CIImage *image = [code(binary, @"M") imageByApplyingTransform:scale];
			CGImageRef cg = [[CIContext contextWithOptions:nil] createCGImage:image fromRect:image.extent];
			made = cg != NULL;
			CGImageRelease(cg);
		});
		CHECK(made);

		for (id bad in @[@"l", @"X", @""]) {
			BOOL raised = NO;
			@try {
				(void)code(text(1, "a"), bad);
			} @catch (NSException *e) {
				raised = [e.name isEqualToString:@"CIQRCodeGenerator"];
			}
			CHECK(raised);
		}
		printf("PASS\n");
	}
	return 0;
}
