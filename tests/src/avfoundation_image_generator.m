// CFLAGS: -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework CoreGraphics -framework Foundation
// Copyright (C) 2026 Darling Developers
//
// AVAssetImageGenerator, from the documented contract: the image at a time is the frame shown then (the last frame
// at or before it), with that frame's presentation time as the actual time; a time past the end gives the last frame;
// maximumSize limits the image keeping the aspect ratio; the asynchronous form calls the handler once per requested
// time with the requested time and a successful result. The movie is made with AVAssetWriter.
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no host encoder).
#import <AVFoundation/AVFoundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kWidth = 320, kHeight = 176, kFrames = 24, kFps = 24 };

static BOOL writeMovie(NSURL *url)
{
	AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:url fileType:AVFileTypeMPEG4 error:NULL];
	AVAssetWriterInput *input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{
		AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(kWidth), AVVideoHeightKey: @(kHeight),
		AVVideoCompressionPropertiesKey: @{ AVVideoAverageBitRateKey: @(2000000), AVVideoMaxKeyFrameIntervalKey: @(12) } }];
	AVAssetWriterInputPixelBufferAdaptor *adaptor = [AVAssetWriterInputPixelBufferAdaptor
		assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input
		sourcePixelBufferAttributes:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
	[writer addInput:input];
	if (![writer startWriting])
		return NO;
	[writer startSessionAtSourceTime:kCMTimeZero];
	for (int n = 0; n < kFrames; n++) {
		CVPixelBufferRef buffer = NULL;
		CVPixelBufferPoolCreatePixelBuffer(NULL, adaptor.pixelBufferPool, &buffer);
		CVPixelBufferLockBaseAddress(buffer, 0);
		uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
		size_t stride = CVPixelBufferGetBytesPerRow(buffer);
		for (int y = 0; y < kHeight; y++)
			for (int x = 0; x < kWidth; x++) {
				uint8_t *p = base + y * stride + x * 4; // BGRA: the frame number is in the red channel
				p[0] = 128; p[1] = 128; p[2] = (uint8_t)(n * 10); p[3] = 255;
			}
		CVPixelBufferUnlockBaseAddress(buffer, 0);
		BOOL ok = [adaptor appendPixelBuffer:buffer withPresentationTime:CMTimeMake(n, kFps)];
		CVPixelBufferRelease(buffer);
		if (!ok)
			return NO;
	}
	[input markAsFinished];
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	[writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
	dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
	return writer.status == AVAssetWriterStatusCompleted;
}

// The red component of the middle pixel.
static int middleRed(CGImageRef image)
{
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	uint8_t data[4] = { 0, 0, 0, 0 };
	CGContextRef context = CGBitmapContextCreate(data, 1, 1, 8, 4, space, kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(-(int)(CGImageGetWidth(image) / 2), -(int)(CGImageGetHeight(image) / 2),
		CGImageGetWidth(image), CGImageGetHeight(image)), image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	return data[0];
}

int main(void)
{
	@autoreleasepool {
		NSURL *url = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"image-generator-test.mp4"]];
		[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
		if (!writeMovie(url)) {
			printf("SKIP: cannot write the test movie\n");
			return 77;
		}
		AVAssetImageGenerator *generator = [AVAssetImageGenerator assetImageGeneratorWithAsset:[AVURLAsset URLAssetWithURL:url options:nil]];
		CHECK(generator != nil);

		CMTime actual = kCMTimeInvalid;
		NSError *error = nil;
		CGImageRef image = [generator copyCGImageAtTime:CMTimeMake(12, kFps) actualTime:&actual error:&error];
		CHECK(image != NULL && CGImageGetWidth(image) == kWidth && CGImageGetHeight(image) == kHeight);
		CHECK(CMTimeCompare(actual, CMTimeMake(12, kFps)) == 0);
		if (image != NULL) {
			CHECK(abs(middleRed(image) - 120) <= 24); // the encoder is lossy
			CGImageRelease(image);
		}

		// Between two frames, just after a keyframe: that keyframe (the default tolerances are infinite).
		image = [generator copyCGImageAtTime:CMTimeMake(25, kFps * 2) actualTime:&actual error:&error];
		CHECK(image != NULL && CMTimeCompare(actual, CMTimeMake(12, kFps)) == 0);
		CGImageRelease(image);

		// Past the end with the default (infinite) tolerances: the last keyframe (observed on macOS 26.7.3).
		image = [generator copyCGImageAtTime:CMTimeMake(100, 1) actualTime:&actual error:&error];
		CHECK(image != NULL && CMTimeCompare(actual, CMTimeMake(12, kFps)) == 0);
		CGImageRelease(image);

		generator.maximumSize = CGSizeMake(80, 80);
		image = [generator copyCGImageAtTime:kCMTimeZero actualTime:NULL error:&error];
		CHECK(image != NULL && CGImageGetWidth(image) == 80 && CGImageGetHeight(image) == 44);
		CGImageRelease(image);
		generator.maximumSize = CGSizeZero;

		// Asynchronous: one call per time, in order, each succeeding.
		NSMutableArray *got = [NSMutableArray array];
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		NSArray *times = @[ [NSValue valueWithCMTime:CMTimeMake(0, kFps)], [NSValue valueWithCMTime:CMTimeMake(6, kFps)],
			[NSValue valueWithCMTime:CMTimeMake(18, kFps)] ];
		[generator generateCGImagesAsynchronouslyForTimes:times completionHandler:^(CMTime requested, CGImageRef img, CMTime act,
			AVAssetImageGeneratorResult result, NSError *err) {
			@synchronized(got) {
				[got addObject:@{ @"seconds": @(CMTimeGetSeconds(requested)), @"ok": @(result == AVAssetImageGeneratorSucceeded && img != NULL) }];
				if ([got count] == 3)
					dispatch_semaphore_signal(done);
			}
		}];
		dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
		CHECK([got count] == 3);
		for (NSUInteger i = 0; i < [got count] && i < 3; i++)
			CHECK([got[i][@"ok"] boolValue] && fabs([got[i][@"seconds"] doubleValue] - CMTimeGetSeconds([times[i] CMTimeValue])) < 1e-6);

		// No video: an error, no image.
		AVAssetImageGenerator *bad = [AVAssetImageGenerator assetImageGeneratorWithAsset:[AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@"/nonexistent/none.mp4"] options:nil]];
		error = nil;
		CHECK([bad copyCGImageAtTime:kCMTimeZero actualTime:NULL error:&error] == NULL && error != nil);

		[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
