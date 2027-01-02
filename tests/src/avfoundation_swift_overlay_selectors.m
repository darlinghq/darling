// CFLAGS: -framework Foundation -framework AVFoundation -framework CoreMedia -framework CoreVideo
// Copyright (C) 2026 Darling developers
//
// The three AVFoundation selectors the Swift AVFoundation overlay binds:
// +[NSValue valueWithCMTimeMapping:], -[NSValue CMTimeMappingValue] and
// -[AVCaptureVideoDataOutput availableVideoCVPixelFormatTypes].
// Prints OK, or the failures with a non-zero exit status.
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

static void expect(const char *name, BOOL ok)
{
	if (!ok) {
		printf("FAIL: %s\n", name);
		g_failures++;
	}
}

int main(void)
{
	@autoreleasepool {
		CMTimeMapping mapping = CMTimeMappingMake(
			CMTimeRangeMake(CMTimeMake(1, 600), CMTimeMake(2, 600)),
			CMTimeRangeMake(CMTimeMake(3, 44100), CMTimeMake(4, 44100)));
		NSValue *value = [NSValue valueWithCMTimeMapping:mapping];
		expect("valueWithCMTimeMapping: returns a value", value != nil);
		expect("objCType is CMTimeMapping", strcmp([value objCType], @encode(CMTimeMapping)) == 0);

		CMTimeMapping result = value.CMTimeMappingValue;
		expect("source start", CMTimeCompare(result.source.start, mapping.source.start) == 0);
		expect("source duration", CMTimeCompare(result.source.duration, mapping.source.duration) == 0);
		expect("target start", CMTimeCompare(result.target.start, mapping.target.start) == 0);
		expect("target duration", CMTimeCompare(result.target.duration, mapping.target.duration) == 0);

		AVCaptureVideoDataOutput *output = [[[AVCaptureVideoDataOutput alloc] init] autorelease];
		NSArray<NSNumber *> *formats = output.availableVideoCVPixelFormatTypes;
		NSSet *expected = [NSSet setWithArray:@[
			@(kCVPixelFormatType_32BGRA),
			@(kCVPixelFormatType_32RGBA),
			@(kCVPixelFormatType_32ARGB),
			@(kCVPixelFormatType_32ABGR),
			@(kCVPixelFormatType_24RGB),
			@(kCVPixelFormatType_24BGR),
			@(kCVPixelFormatType_420YpCbCr8BiPlanarVideoRange),
			@(kCVPixelFormatType_420YpCbCr8BiPlanarFullRange),
			@(kCVPixelFormatType_420YpCbCr8Planar),
		]];
		expect("nine pixel formats", formats.count == 9);
		expect("the pixel formats the converter writes", [[NSSet setWithArray:formats] isEqualToSet:expected]);
	}
	if (g_failures == 0)
		printf("OK\n");
	return g_failures ? 1 : 0;
}
