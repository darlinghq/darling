// CFLAGS: -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation
// Copyright (C) 2026 Darling Developers
//
// AVAssetWriter with an AVAssetWriterInputPixelBufferAdaptor, from the documented contract: pixel buffers appended
// to a video input with H.264 (or HEVC) output settings end up in an MP4 / QuickTime file whose video track has the
// settings' size and the appended duration; the writer goes from Unknown to Writing to Completed; a file that exists
// already, and an unsupported file type, make the initializer fail with an error; cancelWriting removes the file.
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no host FFmpeg or no encoder).
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kWidth = 320, kHeight = 176, kFrames = 24, kFps = 24 };

static CVPixelBufferRef makeFrame(CVPixelBufferPoolRef pool, int index)
{
	CVPixelBufferRef buffer = NULL;
	if (CVPixelBufferPoolCreatePixelBuffer(NULL, pool, &buffer) != kCVReturnSuccess)
		return NULL;
	CVPixelBufferLockBaseAddress(buffer, 0);
	uint8_t *base = CVPixelBufferGetBaseAddress(buffer);
	size_t stride = CVPixelBufferGetBytesPerRow(buffer);
	for (int y = 0; y < kHeight; y++) {
		for (int x = 0; x < kWidth; x++) {
			uint8_t *p = base + y * stride + x * 4; // BGRA
			p[0] = (uint8_t)(x * 255 / kWidth);
			p[1] = (uint8_t)(y * 255 / kHeight);
			p[2] = (uint8_t)(index * 255 / kFrames);
			p[3] = 255;
		}
	}
	CVPixelBufferUnlockBaseAddress(buffer, 0);
	return buffer;
}

// Writes kFrames frames and returns the writer's final status; nil when the encoder is not available.
static AVAssetWriterStatus writeMovie(NSURL *url, AVFileType type, NSString *codec, NSError **error)
{
	AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:url fileType:type error:error];
	CHECK(writer != nil);
	if (writer == nil)
		return AVAssetWriterStatusFailed;
	CHECK(writer.status == AVAssetWriterStatusUnknown);
	NSDictionary *settings = @{
		AVVideoCodecKey: codec,
		AVVideoWidthKey: @(kWidth),
		AVVideoHeightKey: @(kHeight),
		AVVideoCompressionPropertiesKey: @{ AVVideoAverageBitRateKey: @(500000), AVVideoMaxKeyFrameIntervalKey: @(12) },
	};
	AVAssetWriterInput *input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
	AVAssetWriterInputPixelBufferAdaptor *adaptor = [AVAssetWriterInputPixelBufferAdaptor
		assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input
		sourcePixelBufferAttributes:@{ (id)kCVPixelBufferPixelFormatTypeKey: @(kCVPixelFormatType_32BGRA) }];
	CHECK([writer canAddInput:input]);
	[writer addInput:input];
	if (![writer startWriting]) {
		if (error != NULL)
			*error = writer.error;
		return writer.status;
	}
	CHECK(writer.status == AVAssetWriterStatusWriting);
	[writer startSessionAtSourceTime:kCMTimeZero];
	CHECK(adaptor.pixelBufferPool != NULL);

	dispatch_queue_t queue = dispatch_queue_create("writer-test", DISPATCH_QUEUE_SERIAL);
	dispatch_semaphore_t fed = dispatch_semaphore_create(0);
	__block int next = 0;
	[input requestMediaDataWhenReadyOnQueue:queue usingBlock:^{
		while (input.readyForMoreMediaData && next < kFrames) {
			CVPixelBufferRef frame = makeFrame(adaptor.pixelBufferPool, next);
			if (frame == NULL || ![adaptor appendPixelBuffer:frame withPresentationTime:CMTimeMake(next, kFps)]) {
				if (frame != NULL)
					CVPixelBufferRelease(frame);
				next = kFrames;
				break;
			}
			CVPixelBufferRelease(frame);
			next++;
		}
		if (next >= kFrames) {
			[input markAsFinished];
			dispatch_semaphore_signal(fed);
		}
	}];
	dispatch_semaphore_wait(fed, DISPATCH_TIME_FOREVER);
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	[writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
	dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
	if (error != NULL)
		*error = writer.error;
	return writer.status;
}

static void checkMovie(NSURL *url, CMVideoCodecType expected)
{
	CHECK([[NSFileManager defaultManager] fileExistsAtPath:[url path]]);
	AVURLAsset *asset = [AVURLAsset URLAssetWithURL:url options:nil];
	NSArray<AVAssetTrack *> *tracks = [asset tracksWithMediaType:AVMediaTypeVideo];
	CHECK(tracks.count == 1);
	if (tracks.count != 1)
		return;
	CGSize size = [tracks[0] naturalSize];
	CHECK((int)size.width == kWidth && (int)size.height == kHeight);
	double seconds = CMTimeGetSeconds(asset.duration);
	CHECK(seconds > 0.99 && seconds < 1.05); // all 24 frames, the last one included
	NSArray *descriptions = [tracks[0] formatDescriptions];
	CHECK(descriptions.count == 1);
	if (descriptions.count == 1)
		CHECK(CMFormatDescriptionGetMediaSubType((CMFormatDescriptionRef)descriptions[0]) == expected);
}

// Appends `count` frames with no duration, one every 1/kFps s from time zero, to a new MP4 file, and ends the session
// at `end` when it is valid. Returns the duration of the file in seconds, or -1 when the file was not written.
static double writeFewFrames(NSURL *url, int count, CMTime end)
{
	[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
	NSError *error = nil;
	AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:url fileType:AVFileTypeMPEG4 error:&error];
	AVAssetWriterInput *input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{
		AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(kWidth), AVVideoHeightKey: @(kHeight) }];
	AVAssetWriterInputPixelBufferAdaptor *adaptor = [AVAssetWriterInputPixelBufferAdaptor
		assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input sourcePixelBufferAttributes:nil];
	[writer addInput:input];
	if (![writer startWriting])
		return -1;
	[writer startSessionAtSourceTime:kCMTimeZero];
	for (int i = 0; i < count; i++) {
		CVPixelBufferRef frame = makeFrame(adaptor.pixelBufferPool, i);
		CHECK([adaptor appendPixelBuffer:frame withPresentationTime:CMTimeMake(i, kFps)]);
		CVPixelBufferRelease(frame);
	}
	if (CMTIME_IS_VALID(end))
		[writer endSessionAtSourceTime:end];
	[input markAsFinished];
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	[writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(done); }];
	dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
	CHECK(writer.status == AVAssetWriterStatusCompleted);
	double seconds = writer.status == AVAssetWriterStatusCompleted ? CMTimeGetSeconds([AVURLAsset URLAssetWithURL:url options:nil].duration) : -1;
	[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
	return seconds;
}

// A writer for a QuickTime movie with one video input that has no output settings.
static AVAssetWriter *plainWriter(NSURL *url)
{
	[[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
	AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:url fileType:AVFileTypeQuickTimeMovie error:NULL];
	[writer addInput:[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:nil]];
	return writer;
}

// Appends one sample to such a writer; returns the code of the writer's error, 0 if it has none.
static NSInteger errorForSample(NSURL *url, CMSampleBufferRef sample)
{
	AVAssetWriter *writer = plainWriter(url);
	AVAssetWriterInput *input = writer.inputs.firstObject;
	CHECK([writer startWriting]);
	[writer startSessionAtSourceTime:kCMTimeZero];
	CHECK(![input appendSampleBuffer:sample]);
	CHECK(writer.status == AVAssetWriterStatusFailed);
	CHECK([writer.error.domain isEqualToString:AVFoundationErrorDomain]);
	return writer.error.code;
}

// The codes Darling reports for a sample it cannot write. They need the host's FFmpeg, but no encoder.
static void checkErrorCodes(NSURL *url)
{
	CMSampleBufferRef sample = NULL;
	CHECK(CMSampleBufferCreate(NULL, NULL, true, NULL, NULL, NULL, 0, 0, NULL, 0, NULL, &sample) == noErr);
	CHECK(errorForSample(url, sample) == -11822); // AVErrorInvalidSourceMedia: no data
	if (sample != NULL)
		CFRelease(sample);

	CVPixelBufferRef image = NULL;
	CMVideoFormatDescriptionRef format = NULL;
	CMSampleTimingInfo timing = { CMTimeMake(1, kFps), kCMTimeZero, kCMTimeInvalid };
	sample = NULL;
	CHECK(CVPixelBufferCreate(NULL, kWidth, kHeight, kCVPixelFormatType_32BGRA, NULL, &image) == kCVReturnSuccess);
	CHECK(CMVideoFormatDescriptionCreateForImageBuffer(NULL, image, &format) == noErr);
	CHECK(CMSampleBufferCreateForImageBuffer(NULL, image, true, NULL, NULL, format, &timing, &sample) == noErr);
	CHECK(errorForSample(url, sample) == -11834); // AVErrorEncoderNotFound: an image, but no codec in the settings
	if (sample != NULL)
		CFRelease(sample);
	if (format != NULL)
		CFRelease(format);
	CVPixelBufferRelease(image);
}

int main(void)
{
	@autoreleasepool {
		NSString *dir = NSTemporaryDirectory();
		NSURL *mp4 = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-test.mp4"]];
		NSURL *mov = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-test.mov"]];
		for (NSURL *u in @[ mp4, mov ])
			[[NSFileManager defaultManager] removeItemAtURL:u error:NULL];

		NSURL *failed = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-error.mov"]];
		AVAssetWriter *probe = plainWriter(failed);
		if (![probe startWriting] && [probe.error.localizedDescription containsString:@"FFmpeg"]) {
			printf("SKIP: %s\n", probe.error.localizedDescription.UTF8String);
			return 77;
		}
		[probe cancelWriting];
		checkErrorCodes(failed);
		int codeFailures = g_failures; // a missing encoder must not hide these

		NSError *error = nil;
		AVAssetWriterStatus status = writeMovie(mp4, AVFileTypeMPEG4, AVVideoCodecTypeH264, &error);
		if (status == AVAssetWriterStatusFailed && error != nil && ([[error localizedDescription] containsString:@"encoder"] ||
			[[error localizedDescription] containsString:@"FFmpeg"])) {
			printf("SKIP: %s\n", [[error localizedDescription] UTF8String]);
			return codeFailures ? 1 : 77;
		}
		CHECK(status == AVAssetWriterStatusCompleted);
		if (status != AVAssetWriterStatusCompleted)
			printf("error: %s\n", [[error description] UTF8String]);
		checkMovie(mp4, kCMVideoCodecType_H264);

		status = writeMovie(mov, AVFileTypeQuickTimeMovie, AVVideoCodecTypeHEVC, &error);
		CHECK(status == AVAssetWriterStatusCompleted);
		checkMovie(mov, kCMVideoCodecType_HEVC);

		// The file exists now: a second writer for it is refused, as is a file type the writer cannot write.
		error = nil;
		CHECK([AVAssetWriter assetWriterWithURL:mp4 fileType:AVFileTypeMPEG4 error:&error] == nil);
		CHECK(error != nil);
		error = nil;
		NSURL *other = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-test.m4a"]];
		CHECK([AVAssetWriter assetWriterWithURL:other fileType:AVFileTypeAppleM4A error:&error] == nil);
		CHECK(error != nil);

		// One frame only: the writer still finishes, with that frame.
		NSURL *single = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-single.mp4"]];
		[[NSFileManager defaultManager] removeItemAtURL:single error:NULL];
		AVAssetWriter *oneWriter = [AVAssetWriter assetWriterWithURL:single fileType:AVFileTypeMPEG4 error:&error];
		AVAssetWriterInput *oneInput = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{
			AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(kWidth), AVVideoHeightKey: @(kHeight) }];
		AVAssetWriterInputPixelBufferAdaptor *oneAdaptor = [AVAssetWriterInputPixelBufferAdaptor
			assetWriterInputPixelBufferAdaptorWithAssetWriterInput:oneInput sourcePixelBufferAttributes:nil];
		[oneWriter addInput:oneInput];
		CHECK([oneWriter startWriting]);
		[oneWriter startSessionAtSourceTime:kCMTimeZero];
		CVPixelBufferRef frame = makeFrame(oneAdaptor.pixelBufferPool, 3);
		CHECK([oneAdaptor appendPixelBuffer:frame withPresentationTime:kCMTimeZero]);
		CVPixelBufferRelease(frame);
		[oneInput markAsFinished];
		dispatch_semaphore_t oneDone = dispatch_semaphore_create(0);
		[oneWriter finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(oneDone); }];
		dispatch_semaphore_wait(oneDone, DISPATCH_TIME_FOREVER);
		CHECK(oneWriter.status == AVAssetWriterStatusCompleted);
		CHECK([[[AVURLAsset URLAssetWithURL:single options:nil] tracksWithMediaType:AVMediaTypeVideo] count] == 1);
		[[NSFileManager defaultManager] removeItemAtURL:single error:NULL];

		// A frame without a duration: the only frame of a movie lasts the default (a movie of zero length otherwise), and
		// endSessionAtSourceTime: ends the last frame, one frame or many.
		NSURL *few = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-few.mp4"]];
		double seconds = writeFewFrames(few, 1, kCMTimeInvalid);
		CHECK(seconds > 0.02 && seconds < 0.05); // 1/30 s
		seconds = writeFewFrames(few, 1, CMTimeMake(2, 1));
		CHECK(seconds > 1.95 && seconds < 2.05);
		seconds = writeFewFrames(few, kFrames, CMTimeMake(3, 2));
		CHECK(seconds > 1.45 && seconds < 1.55);
		seconds = writeFewFrames(few, kFrames, kCMTimeInvalid);
		CHECK(seconds > 0.99 && seconds < 1.05); // without an end time the last frame has the step of the one before

		// cancelWriting leaves no file behind.
		NSURL *cancelled = [NSURL fileURLWithPath:[dir stringByAppendingPathComponent:@"asset-writer-cancel.mp4"]];
		[[NSFileManager defaultManager] removeItemAtURL:cancelled error:NULL];
		AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:cancelled fileType:AVFileTypeMPEG4 error:&error];
		[writer addInput:[AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:@{
			AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @(kWidth), AVVideoHeightKey: @(kHeight) }]];
		CHECK([writer startWriting]);
		[writer cancelWriting];
		CHECK(writer.status == AVAssetWriterStatusCancelled);
		CHECK(![[NSFileManager defaultManager] fileExistsAtPath:[cancelled path]]);

		for (NSURL *u in @[ mp4, mov ])
			[[NSFileManager defaultManager] removeItemAtURL:u error:NULL];
	}
	printf(g_failures ? "FAILED\n" : "OK\n");
	return g_failures ? 1 : 0;
}
