// CFLAGS: -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework CoreGraphics -framework Foundation
// Copyright (C) 2026 Darling Developers
//
// AVAssetImageGenerator, from the documented contract: copyCGImageAtTime:actualTime:error: and
// generateCGImagesAsynchronouslyForTimes:completionHandler: make an image of the first video track of a local file;
// with both tolerances zero the image is the frame shown at the requested time, with the default (infinite) tolerances
// the generator may use a keyframe, and a finite tolerance limits how far the frame may be; maximumSize scales the
// image down to fit, keeping its aspect ratio, and never up; a time outside the media is an error; times not yet
// generated are reported as cancelled after cancelAllCGImageGeneration. Which keyframe a loose tolerance picks, the
// documented "nearest within the tolerance, the earlier on a tie", is this implementation's choice: macOS has not
// been compared. A composition whose video track is one piece of the file is read like the file, in the composition's
// times and inside the piece only. The movie is made with AVAssetWriter; the frame number is in the red channel and the top half is bluer, which checks the orientation.
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no host encoder).
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#import <CoreGraphics/CoreGraphics.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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
				uint8_t *p = base + y * stride + x * 4; // BGRA: the frame number is in the red channel, blue is high in the top half
				p[0] = y < kHeight / 2 ? 220 : 40; p[1] = 128; p[2] = (uint8_t)(n * 10); p[3] = 255;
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


// The blue value at a place of an image, as a fraction of its size.
static int blueAt(CGImageRef image, double x, double y)
{
	CFDataRef data = CGDataProviderCopyData(CGImageGetDataProvider(image));
	size_t row = CGImageGetBytesPerRow(image);
	const uint8_t *p = CFDataGetBytePtr(data) + (size_t)(y * CGImageGetHeight(image)) * row + (size_t)(x * CGImageGetWidth(image)) * 4;
	int blue = p[0];
	CFRelease(data);
	return blue;
}

// The red value at the middle of an image.
static int redAtCenter(CGImageRef image)
{
	CFDataRef data = CGDataProviderCopyData(CGImageGetDataProvider(image));
	size_t row = CGImageGetBytesPerRow(image);
	const uint8_t *p = CFDataGetBytePtr(data) + (CGImageGetHeight(image) / 2) * row + (CGImageGetWidth(image) / 2) * 4;
	int red = p[2]; // BGRA
	CFRelease(data);
	return red;
}

// The presentation times of the keyframes of the file.
static NSArray *keyframeTimes(AVAsset *asset)
{
	AVAssetTrack *track = [[asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
	AVAssetReader *reader = [AVAssetReader assetReaderWithAsset:asset error:NULL];
	AVAssetReaderTrackOutput *output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:nil];
	[reader addOutput:output];
	[reader startReading];
	NSMutableArray *times = [NSMutableArray array];
	CMSampleBufferRef sample;
	while ((sample = [output copyNextSampleBuffer]) != NULL) {
		CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(sample, false);
		BOOL notSync = attachments != NULL && CFArrayGetCount(attachments) > 0 &&
			CFDictionaryGetValue(CFArrayGetValueAtIndex(attachments, 0), kCMSampleAttachmentKey_NotSync) == kCFBooleanTrue;
		if (!notSync)
			[times addObject:[NSValue valueWithCMTime:CMSampleBufferGetPresentationTimeStamp(sample)]];
		CFRelease(sample);
	}
	return times;
}

int main(void)
{
	@autoreleasepool {
		NSURL *url = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"asset-image-generator-test.mp4"]];
		[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
		if (!writeMovie(url)) {
			printf("SKIP: cannot write the test movie\n");
			return 77;
		}
		AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url options:nil];
		NSArray *keyframes = keyframeTimes(asset);
		CHECK([keyframes count] >= 1 && CMTimeCompare([keyframes[0] CMTimeValue], kCMTimeZero) == 0);

		AVAssetImageGenerator *generator = [AVAssetImageGenerator assetImageGeneratorWithAsset:asset];
		CHECK(generator.asset == asset);
		CHECK(CMTIME_IS_POSITIVE_INFINITY(generator.requestedTimeToleranceBefore));
		CHECK(CMTIME_IS_POSITIVE_INFINITY(generator.requestedTimeToleranceAfter));
		CHECK(generator.maximumSize.width == 0 && generator.maximumSize.height == 0);
		CHECK(!generator.appliesPreferredTrackTransform);

		// Exact: the frame shown at the time, with its own presentation time as the actual time.
		generator.requestedTimeToleranceBefore = kCMTimeZero;
		generator.requestedTimeToleranceAfter = kCMTimeZero;
		for (int n = 0; n < kFrames; n += 5) {
			CMTime actual = kCMTimeInvalid;
			NSError *error = nil;
			CGImageRef image = [generator copyCGImageAtTime:CMTimeMake(n, kFps) actualTime:&actual error:&error];
			CHECK(image != NULL && error == nil);
			if (image == NULL)
				continue;
			CHECK(CGImageGetWidth(image) == kWidth && CGImageGetHeight(image) == kHeight);
			CHECK(CMTimeCompare(actual, CMTimeMake(n, kFps)) == 0);
			CHECK(abs(redAtCenter(image) - n * 10) <= 12);
			CHECK(blueAt(image, 0.5, 0.25) > 150 && blueAt(image, 0.5, 0.75) < 110); // upright
			CGImageRelease(image);
		}
		// A time between two frames gives the frame shown then, the earlier one.
		{
			CMTime actual = kCMTimeInvalid;
			CGImageRef image = [generator copyCGImageAtTime:CMTimeMake(2 * 7 + 1, 2 * kFps) actualTime:&actual error:NULL];
			CHECK(image != NULL && CMTimeCompare(actual, CMTimeMake(7, kFps)) == 0);
			CGImageRelease(image);
		}

		// Loose: the default tolerances let the generator use a keyframe, the nearest one.
		generator.requestedTimeToleranceBefore = kCMTimePositiveInfinity;
		generator.requestedTimeToleranceAfter = kCMTimePositiveInfinity;
		for (int n = 1; n < kFrames; n += 3) {
			CMTime requested = CMTimeMake(n, kFps), actual = kCMTimeInvalid;
			CGImageRef image = [generator copyCGImageAtTime:requested actualTime:&actual error:NULL];
			CHECK(image != NULL);
			if (image == NULL)
				continue;
			CMTime best = kCMTimeInvalid;
			double bestDistance = 1e9;
			for (NSValue *value in keyframes) {
				double distance = fabs(CMTimeGetSeconds(CMTimeSubtract([value CMTimeValue], requested)));
				if (distance < bestDistance - 1e-9) {
					bestDistance = distance;
					best = [value CMTimeValue];
				}
			}
			CHECK(CMTimeCompare(actual, best) == 0);
			CHECK(abs(redAtCenter(image) - (int)lround(CMTimeGetSeconds(actual) * kFps) * 10) <= 12);
			CGImageRelease(image);
		}

		// A finite tolerance limits how far the frame may be: no keyframe within it gives the exact frame.
		generator.requestedTimeToleranceBefore = CMTimeMake(1, kFps);
		generator.requestedTimeToleranceAfter = CMTimeMake(1, kFps);
		for (int n = 1; n < kFrames; n++) {
			CMTime requested = CMTimeMake(n, kFps), actual = kCMTimeInvalid;
			CGImageRef image = [generator copyCGImageAtTime:requested actualTime:&actual error:NULL];
			CHECK(image != NULL);
			if (image == NULL)
				continue;
			CHECK(fabs(CMTimeGetSeconds(CMTimeSubtract(actual, requested))) <= 1.0 / kFps + 1e-9);
			CGImageRelease(image);
		}

		// maximumSize scales down, keeping the aspect ratio, and never up.
		generator.requestedTimeToleranceBefore = kCMTimeZero;
		generator.requestedTimeToleranceAfter = kCMTimeZero;
		generator.maximumSize = CGSizeMake(160, 160);
		CGImageRef scaled = [generator copyCGImageAtTime:CMTimeMake(10, kFps) actualTime:NULL error:NULL];
		CHECK(scaled != NULL && CGImageGetWidth(scaled) == 160 && CGImageGetHeight(scaled) == 88);
		if (scaled != NULL) {
			CHECK(abs(redAtCenter(scaled) - 100) <= 12);
			CHECK(blueAt(scaled, 0.5, 0.25) > 150 && blueAt(scaled, 0.5, 0.75) < 110); // still upright
			CGImageRelease(scaled);
		}
		generator.maximumSize = CGSizeMake(1000, 1000);
		CGImageRef same = [generator copyCGImageAtTime:CMTimeMake(10, kFps) actualTime:NULL error:NULL];
		CHECK(same != NULL && CGImageGetWidth(same) == kWidth && CGImageGetHeight(same) == kHeight);
		CGImageRelease(same);
		generator.maximumSize = CGSizeZero;

		// Outside the media (zero tolerances; observed on macOS 26.7.3): past the end is an error, the end itself
		// is the last frame, and a time before the start is the first frame.
		CMTime actual = CMTimeMake(1, 1);
		NSError *error = nil;
		CGImageRef none = [generator copyCGImageAtTime:CMTimeMake(10, 1) actualTime:&actual error:&error];
		CHECK(none == NULL && error != nil && !CMTIME_IS_VALID(actual));
		CHECK([[error domain] isEqualToString:AVFoundationErrorDomain] && [error code] == -11832);
		CGImageRef edge = [generator copyCGImageAtTime:CMTimeMake(kFrames, kFps) actualTime:&actual error:NULL];
		CHECK(edge != NULL && CMTimeCompare(actual, CMTimeMake(kFrames - 1, kFps)) == 0);
		CGImageRelease(edge);
		edge = [generator copyCGImageAtTime:CMTimeMake(-1, 1) actualTime:&actual error:NULL];
		CHECK(edge != NULL && CMTimeCompare(actual, kCMTimeZero) == 0);
		CGImageRelease(edge);
		// With the default (infinite) tolerances past the end is the last keyframe.
		generator.requestedTimeToleranceBefore = kCMTimePositiveInfinity;
		generator.requestedTimeToleranceAfter = kCMTimePositiveInfinity;
		edge = [generator copyCGImageAtTime:CMTimeMake(10, 1) actualTime:&actual error:NULL];
		CHECK(edge != NULL && CMTimeCompare(actual, CMTimeMake(12, kFps)) == 0);
		CGImageRelease(edge);
		generator.requestedTimeToleranceBefore = kCMTimeZero;
		generator.requestedTimeToleranceAfter = kCMTimeZero;
		error = nil;

		// Asynchronously: one callback per time, in order.
		NSArray *times = @[ [NSValue valueWithCMTime:CMTimeMake(0, kFps)], [NSValue valueWithCMTime:CMTimeMake(5, kFps)],
			[NSValue valueWithCMTime:CMTimeMake(10, kFps)], [NSValue valueWithCMTime:CMTimeMake(100, 1)] ];
		__block int calls = 0, succeeded = 0, failed = 0;
		__block BOOL inOrder = YES;
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		[generator generateCGImagesAsynchronouslyForTimes:times completionHandler:^(CMTime requestedTime, CGImageRef image, CMTime actualTime,
			AVAssetImageGeneratorResult result, NSError *err) {
			inOrder &= CMTimeCompare(requestedTime, [times[calls] CMTimeValue]) == 0;
			if (result == AVAssetImageGeneratorSucceeded) {
				succeeded++;
				inOrder &= image != NULL && CMTimeCompare(actualTime, requestedTime) == 0 && err == nil;
			} else if (result == AVAssetImageGeneratorFailed) {
				failed++;
				inOrder &= image == NULL && err != nil;
			}
			if (++calls == 4)
				dispatch_semaphore_signal(done);
		}];
		CHECK(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
		CHECK(calls == 4 && succeeded == 3 && failed == 1 && inOrder);

		// Cancelling from the first callback reports the rest as cancelled.
		__block int cancelledCalls = 0, firstResult = -1;
		__block int count = 0;
		dispatch_semaphore_t cancelDone = dispatch_semaphore_create(0);
		[generator generateCGImagesAsynchronouslyForTimes:times completionHandler:^(CMTime requestedTime, CGImageRef image, CMTime actualTime,
			AVAssetImageGeneratorResult result, NSError *err) {
			if (count == 0) {
				firstResult = (int)result;
				[generator cancelAllCGImageGeneration];
			} else if (result == AVAssetImageGeneratorCancelled && image == NULL) {
				cancelledCalls++;
			}
			if (++count == 4)
				dispatch_semaphore_signal(cancelDone);
		}];
		CHECK(dispatch_semaphore_wait(cancelDone, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
		CHECK(firstResult == AVAssetImageGeneratorSucceeded && cancelledCalls == 3);

		// A composition of the movie: the frames of the piece of the file, at the composition's times, and none outside it.
		AVAssetTrack *fileTrack = [[asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
		AVMutableComposition *whole = [AVMutableComposition composition];
		AVMutableCompositionTrack *wholeTrack = [whole addMutableTrackWithMediaType:AVMediaTypeVideo preferredTrackID:kCMPersistentTrackID_Invalid];
		CHECK([wholeTrack insertTimeRange:CMTimeRangeMake(kCMTimeZero, asset.duration) ofTrack:fileTrack atTime:kCMTimeZero error:NULL]);
		AVAssetImageGenerator *wholeGenerator = [AVAssetImageGenerator assetImageGeneratorWithAsset:whole];
		wholeGenerator.requestedTimeToleranceBefore = kCMTimeZero;
		wholeGenerator.requestedTimeToleranceAfter = kCMTimeZero;
		for (int n = 0; n < kFrames; n += 7) {
			CMTime actual = kCMTimeInvalid;
			NSError *wholeError = nil;
			CGImageRef image = [wholeGenerator copyCGImageAtTime:CMTimeMake(n, kFps) actualTime:&actual error:&wholeError];
			CHECK(image != NULL && wholeError == nil);
			if (image == NULL)
				continue;
			CHECK(CGImageGetWidth(image) == kWidth && CMTimeCompare(actual, CMTimeMake(n, kFps)) == 0);
			CHECK(abs(redAtCenter(image) - n * 10) <= 12);
			CGImageRelease(image);
		}

		// The file's frames 4 to 19 shown from 2 s on: the file's keyframe at 0 is before the piece, the one at 12 inside it.
		AVMutableComposition *piece = [AVMutableComposition composition];
		AVMutableCompositionTrack *pieceTrack = [piece addMutableTrackWithMediaType:AVMediaTypeVideo preferredTrackID:kCMPersistentTrackID_Invalid];
		CHECK([pieceTrack insertTimeRange:CMTimeRangeMake(CMTimeMake(4, kFps), CMTimeMake(16, kFps)) ofTrack:fileTrack
			atTime:CMTimeMake(2, 1) error:NULL]);
		AVAssetImageGenerator *pieceGenerator = [AVAssetImageGenerator assetImageGeneratorWithAsset:piece];
		pieceGenerator.requestedTimeToleranceBefore = kCMTimeZero;
		pieceGenerator.requestedTimeToleranceAfter = kCMTimeZero;
		for (int n = 4; n < 20; n += 5) { // the file's frame n is shown at 2 s + (n - 4) frames
			CMTime shown = CMTimeAdd(CMTimeMake(2, 1), CMTimeMake(n - 4, kFps)), actual = kCMTimeInvalid;
			CGImageRef image = [pieceGenerator copyCGImageAtTime:shown actualTime:&actual error:NULL];
			CHECK(image != NULL && CMTimeCompare(actual, shown) == 0);
			if (image != NULL) {
				CHECK(abs(redAtCenter(image) - n * 10) <= 12);
				CGImageRelease(image);
			}
		}
		// Black-box observation of macOS 26.7.3 and 27.0.1: a composition answers the time it is asked for, with the frame of
		// that time (the one at the end of the piece is the piece's last frame) and the requested time as the actual time.
		CMTime pieceEnd = CMTimeAdd(CMTimeMake(2, 1), CMTimeMake(16, kFps)), pieceActual = kCMTimeInvalid;
		CGImageRef last = [pieceGenerator copyCGImageAtTime:pieceEnd actualTime:&pieceActual error:NULL];
		CHECK(last != NULL && CMTimeCompare(pieceActual, pieceEnd) == 0);
		if (last != NULL) {
			CHECK(abs(redAtCenter(last) - 190) <= 12); // the file's frame 19, not 20
			CGImageRelease(last);
		}
		// Where the piece shows nothing (before it, after it) the image is black, at the track's size, and there is no error.
		const CMTime blackTimes[] = { kCMTimeZero, CMTimeMake(1, 1), CMTimeMake(9, 1) };
		for (size_t k = 0; k < sizeof(blackTimes) / sizeof(blackTimes[0]); k++) {
			NSError *blackError = nil;
			CMTime blackActual = kCMTimeInvalid;
			CGImageRef black = [pieceGenerator copyCGImageAtTime:blackTimes[k] actualTime:&blackActual error:&blackError];
			CHECK(black != NULL && blackError == nil && CMTimeCompare(blackActual, blackTimes[k]) == 0);
			if (black != NULL) {
				CHECK(CGImageGetWidth(black) == kWidth && CGImageGetHeight(black) == kHeight && redAtCenter(black) == 0);
				CGImageRelease(black);
			}
		}
		// Loose tolerances do not pick a keyframe for a composition: the frame of the time is made, at the time.
		pieceGenerator.requestedTimeToleranceBefore = kCMTimePositiveInfinity;
		pieceGenerator.requestedTimeToleranceAfter = kCMTimePositiveInfinity;
		CMTime looseTime = CMTimeAdd(CMTimeMake(2, 1), CMTimeMake(1, kFps));
		CGImageRef loose = [pieceGenerator copyCGImageAtTime:looseTime actualTime:&pieceActual error:NULL];
		CHECK(loose != NULL && CMTimeCompare(pieceActual, looseTime) == 0);
		if (loose != NULL) {
			CHECK(abs(redAtCenter(loose) - 50) <= 12); // the file's frame 5
			CGImageRelease(loose);
		}
		// The asynchronous path reports the composition's times.
		__block CMTime asyncActual = kCMTimeInvalid;
		__block int asyncResult = -1;
		dispatch_semaphore_t pieceDone = dispatch_semaphore_create(0);
		[pieceGenerator generateCGImagesAsynchronouslyForTimes:@[ [NSValue valueWithCMTime:CMTimeMake(2, 1)] ] completionHandler:^(CMTime requestedTime,
			CGImageRef image, CMTime actualTime, AVAssetImageGeneratorResult result, NSError *err) {
			asyncActual = actualTime;
			asyncResult = (int)result;
			dispatch_semaphore_signal(pieceDone);
		}];
		CHECK(dispatch_semaphore_wait(pieceDone, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
		CHECK(asyncResult == AVAssetImageGeneratorSucceeded && CMTIME_IS_VALID(asyncActual) && CMTimeGetSeconds(asyncActual) >= 2.0 - 1e-9);

		// Two pieces of the file are not one picture of the file: an error, not a wrong frame. (macOS makes the image; this is
		// a limit of this implementation, not a behaviour to rely on.)
		AVMutableComposition *two = [AVMutableComposition composition];
		AVMutableCompositionTrack *twoTrack = [two addMutableTrackWithMediaType:AVMediaTypeVideo preferredTrackID:kCMPersistentTrackID_Invalid];
		CHECK([twoTrack insertTimeRange:CMTimeRangeMake(kCMTimeZero, CMTimeMake(6, kFps)) ofTrack:fileTrack atTime:kCMTimeZero error:NULL]);
		CHECK([twoTrack insertTimeRange:CMTimeRangeMake(CMTimeMake(12, kFps), CMTimeMake(6, kFps)) ofTrack:fileTrack atTime:CMTimeMake(6, kFps) error:NULL]);
		NSError *twoError = nil;
		CGImageRef twoImage = [[AVAssetImageGenerator assetImageGeneratorWithAsset:two] copyCGImageAtTime:kCMTimeZero actualTime:NULL error:&twoError];
		CHECK(twoImage == NULL && [twoError code] == -11838);
	}
	if (g_failures) {
		printf("FAILED\n");
		return 1;
	}
	printf("OK\n");
	return 0;
}
