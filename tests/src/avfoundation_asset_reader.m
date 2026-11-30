// CFLAGS: -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation
// Copyright (C) 2026 Darling Developers
//
// AVAssetReader with AVAssetReaderTrackOutput, from the documented contract: a video output with a pixel format
// in its output settings delivers the decoded frames of the track in presentation order, as image buffers of that
// format with the right size and content; an output without settings delivers the compressed samples with a format
// description and sync information; copyNextSampleBuffer returns NULL at the end and the reader completes; a time
// range limits the samples; a composition of one piece of the file is read with its own times; a reader for a file that
// is not there fails. The movie is made with AVAssetWriter.
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no host encoder).
#import <AVFoundation/AVFoundation.h>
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

int main(void)
{
	@autoreleasepool {
		NSURL *url = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"asset-reader-test.mp4"]];
		[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
		if (!writeMovie(url)) {
			printf("SKIP: cannot write the test movie\n");
			return 77;
		}
		AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url options:nil];
		AVAssetTrack *track = [[asset tracksWithMediaType:AVMediaTypeVideo] firstObject];
		CHECK(track != nil);

		// Decoded frames.
		NSError *error = nil;
		AVAssetReader *reader = [AVAssetReader assetReaderWithAsset:asset error:&error];
		CHECK(reader != nil && reader.status == AVAssetReaderStatusUnknown);
		AVAssetReaderTrackOutput *output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track
			outputSettings:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
		CHECK([reader canAddOutput:output]);
		[reader addOutput:output];
		CHECK([reader startReading]);
		CHECK(reader.status == AVAssetReaderStatusReading);
		int frames = 0, badContent = 0;
		double last = -1;
		CMSampleBufferRef sample;
		while ((sample = [output copyNextSampleBuffer]) != NULL) {
			double seconds = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sample));
			CHECK(seconds > last);
			last = seconds;
			CVImageBufferRef image = CMSampleBufferGetImageBuffer(sample);
			CHECK(image != NULL && CVPixelBufferGetPixelFormatType(image) == kCVPixelFormatType_32BGRA);
			if (image != NULL) {
				CHECK(CVPixelBufferGetWidth(image) == kWidth && CVPixelBufferGetHeight(image) == kHeight);
				CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
				const uint8_t *p = (const uint8_t *)CVPixelBufferGetBaseAddress(image) +
					(kHeight / 2) * CVPixelBufferGetBytesPerRow(image) + (kWidth / 2) * 4;
				int expectedRed = frames * 10; // the encoder is lossy: allow for its error
				if (abs(p[2] - expectedRed) > 24)
					badContent++;
				CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
			}
			CFRelease(sample);
			frames++;
		}
		CHECK(frames == kFrames);
		CHECK(badContent == 0);
		CHECK(reader.status == AVAssetReaderStatusCompleted);

		// Compressed samples: no settings, so no decoding.
		reader = [AVAssetReader assetReaderWithAsset:asset error:&error];
		output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track outputSettings:nil];
		[reader addOutput:output];
		CHECK([reader startReading]);
		int samples = 0, keys = 0;
		while ((sample = [output copyNextSampleBuffer]) != NULL) {
			CMFormatDescriptionRef description = CMSampleBufferGetFormatDescription(sample);
			CHECK(description != NULL && CMFormatDescriptionGetMediaSubType(description) == kCMVideoCodecType_H264);
			CHECK(CMSampleBufferGetImageBuffer(sample) == NULL && CMSampleBufferGetDataBuffer(sample) != NULL && CMBlockBufferGetDataLength(CMSampleBufferGetDataBuffer(sample)) > 0);
			CFArrayRef attachments = CMSampleBufferGetSampleAttachmentsArray(sample, false);
			CFTypeRef notSync = attachments && CFArrayGetCount(attachments) ? CFDictionaryGetValue(CFArrayGetValueAtIndex(attachments, 0), kCMSampleAttachmentKey_NotSync) : NULL;
			if (notSync == NULL || !CFBooleanGetValue(notSync))
				keys++;
			CFRelease(sample);
			samples++;
		}
		CHECK(samples == kFrames);
		CHECK(keys >= 2 && keys < kFrames); // a key frame every 12 frames or so, and not every frame

		// A time range: the second half.
		reader = [AVAssetReader assetReaderWithAsset:asset error:&error];
		reader.timeRange = CMTimeRangeMake(CMTimeMake(kFrames / 2, kFps), CMTimeMake(kFrames / 2, kFps));
		output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:track
			outputSettings:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
		[reader addOutput:output];
		CHECK([reader startReading]);
		int inRange = 0;
		while ((sample = [output copyNextSampleBuffer]) != NULL) {
			CHECK(CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sample)) >= 0.5 - 1e-6);
			CFRelease(sample);
			inRange++;
		}
		CHECK(inRange == kFrames / 2);

		// A composition of one piece of the file: the frames from 0.25 s to 0.75 s, delivered at 0 s to 0.5 s.
		// An empty audio track comes first, so that the video track's ID in the composition differs from its ID in the file.
		AVMutableComposition *composition = [AVMutableComposition composition];
		[composition addMutableTrackWithMediaType:AVMediaTypeAudio preferredTrackID:kCMPersistentTrackID_Invalid];
		CHECK([composition insertTimeRange:CMTimeRangeMake(CMTimeMake(kFrames / 4, kFps), CMTimeMake(kFrames / 2, kFps)) ofAsset:asset
			atTime:kCMTimeZero error:&error]);
		AVAssetTrack *compositionTrack = [[composition tracksWithMediaType:AVMediaTypeVideo] firstObject];
		reader = [AVAssetReader assetReaderWithAsset:composition error:&error];
		CHECK(reader != nil && compositionTrack != nil);
		output = [AVAssetReaderTrackOutput assetReaderTrackOutputWithTrack:compositionTrack
			outputSettings:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
		CHECK([reader canAddOutput:output]);
		[reader addOutput:output];
		CHECK([reader startReading]);
		int piece = 0;
		while ((sample = [output copyNextSampleBuffer]) != NULL) {
			double seconds = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sample));
			CHECK(fabs(seconds - piece / (double)kFps) < 1e-3);
			CVImageBufferRef image = CMSampleBufferGetImageBuffer(sample);
			CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
			const uint8_t *p = (const uint8_t *)CVPixelBufferGetBaseAddress(image) +
				(kHeight / 2) * CVPixelBufferGetBytesPerRow(image) + (kWidth / 2) * 4;
			CHECK(abs(p[2] - (kFrames / 4 + piece) * 10) <= 24);
			CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
			CFRelease(sample);
			piece++;
		}
		CHECK(piece == kFrames / 2);

		// Not a readable file: the reader refuses to start.
		AVURLAsset *missing = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:@"/nonexistent/none.mp4"] options:nil];
		AVAssetReader *bad = [AVAssetReader assetReaderWithAsset:missing error:&error];
		CHECK(bad == nil || ![bad startReading]);

		[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
