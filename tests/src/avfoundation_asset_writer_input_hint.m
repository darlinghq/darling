// CFLAGS: -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework Foundation
// Copyright (C) 2026 Darling contributors
//
// The source format hint and the media data location of AVAssetWriterInput: the hint is kept and gives the size of the
// movie when the output settings do not, and the location can be set until writing starts.
// Prints OK, or the failures with a non-zero exit status. Exit status 77 means SKIP (no host FFmpeg or no encoder).
#import <AVFoundation/AVFoundation.h>
#import <CoreMedia/CoreMedia.h>
#import <CoreVideo/CoreVideo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

@interface AVAssetWriterInput (HintTestDeclaration)
+ (instancetype)assetWriterInputWithMediaType:(NSString *)type outputSettings:(NSDictionary *)settings sourceFormatHint:(CMFormatDescriptionRef)hint;
- (instancetype)initWithMediaType:(NSString *)type outputSettings:(NSDictionary *)settings sourceFormatHint:(CMFormatDescriptionRef)hint;
- (CMFormatDescriptionRef)sourceFormatHint;
- (NSString *)mediaDataLocation;
- (void)setMediaDataLocation:(NSString *)location;
@end

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

enum { kWidth = 320, kHeight = 176 };

static void quirk_hint_of_another_media_type_raises(CMFormatDescriptionRef video)
{
	NSString *raised = nil;
	@try {
		[[AVAssetWriterInput alloc] initWithMediaType:AVMediaTypeAudio outputSettings:nil sourceFormatHint:video];
	} @catch (NSException *e) {
		raised = e.name;
	}
	CHECK([raised isEqualToString:NSInvalidArgumentException]);
}

// Writes a movie whose size is only in the hint. Returns 77 when there is no encoder.
static int writeMovie(CMFormatDescriptionRef hint)
{
	const char *tmp = getenv("TMPDIR");
	NSString *path = [NSString stringWithFormat:@"%s/avfoundation_asset_writer_input_hint.mov", tmp != NULL ? tmp : "/tmp"];
	unlink([path fileSystemRepresentation]);
	AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:[NSURL fileURLWithPath:path] fileType:AVFileTypeQuickTimeMovie error:NULL];
	AVAssetWriterInput *input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo
		outputSettings:@{ AVVideoCodecKey: AVVideoCodecTypeH264 } sourceFormatHint:hint];
	AVAssetWriterInputPixelBufferAdaptor *adaptor = [AVAssetWriterInputPixelBufferAdaptor
		assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input sourcePixelBufferAttributes:nil];
	[writer addInput:input];
	[input setMediaDataLocation:AVAssetWriterInputMediaDataLocationBeforeMainMediaDataNotInterleaved];
	if (![writer startWriting])
		return 77;
	NSString *raised = nil;
	@try {
		[input setMediaDataLocation:AVAssetWriterInputMediaDataLocationInterleavedWithMainMediaData];
	} @catch (NSException *e) {
		raised = e.name;
	}
	CHECK([raised isEqualToString:NSInternalInconsistencyException]);
	CHECK([[input mediaDataLocation] isEqualToString:AVAssetWriterInputMediaDataLocationBeforeMainMediaDataNotInterleaved]);

	[writer startSessionAtSourceTime:kCMTimeZero];
	CVPixelBufferRef pixels = NULL;
	CVPixelBufferCreate(NULL, kWidth, kHeight, kCVPixelFormatType_32BGRA, NULL, &pixels);
	CVPixelBufferLockBaseAddress(pixels, 0);
	memset(CVPixelBufferGetBaseAddress(pixels), 0x80, CVPixelBufferGetBytesPerRow(pixels) * kHeight);
	CVPixelBufferUnlockBaseAddress(pixels, 0);
	for (int i = 0; i < 10; i++) {
		for (int wait = 0; wait < 2000 && !input.readyForMoreMediaData; wait++)
			usleep(1000);
		if (![adaptor appendPixelBuffer:pixels withPresentationTime:CMTimeMake(i, 10)]) {
			printf("SKIP: %s\n", [[writer.error localizedDescription] UTF8String]);
			return writer.error.code == -11834 /* AVErrorEncoderNotFound */ ? 77 : 1;
		}
	}
	CVPixelBufferRelease(pixels);
	[input markAsFinished];
	dispatch_semaphore_t finished = dispatch_semaphore_create(0);
	[writer finishWritingWithCompletionHandler:^{ dispatch_semaphore_signal(finished); }];
	dispatch_semaphore_wait(finished, DISPATCH_TIME_FOREVER);
	dispatch_release(finished);
	CHECK(writer.status == AVAssetWriterStatusCompleted);
	AVAssetTrack *track = [[[AVURLAsset URLAssetWithURL:writer.outputURL options:nil] tracksWithMediaType:AVMediaTypeVideo] firstObject];
	CHECK(track.naturalSize.width == kWidth && track.naturalSize.height == kHeight);
	unlink([path fileSystemRepresentation]);
	return 0;
}

// The hint does not complete a size of which the settings give one side. macOS raises when the input is made; here the
// frames are refused.
static void check_one_side_is_not_completed(CMFormatDescriptionRef hint, NSString *side)
{
	const char *tmp = getenv("TMPDIR");
	NSString *path = [NSString stringWithFormat:@"%s/avfoundation_asset_writer_input_hint_side.mov", tmp != NULL ? tmp : "/tmp"];
	unlink([path fileSystemRepresentation]);
	BOOL accepted = NO;
	@try {
		AVAssetWriterInput *input = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo
			outputSettings:@{ AVVideoCodecKey: AVVideoCodecTypeH264, side: @64 } sourceFormatHint:hint];
		AVAssetWriterInputPixelBufferAdaptor *adaptor = [AVAssetWriterInputPixelBufferAdaptor
			assetWriterInputPixelBufferAdaptorWithAssetWriterInput:input sourcePixelBufferAttributes:nil];
		AVAssetWriter *writer = [AVAssetWriter assetWriterWithURL:[NSURL fileURLWithPath:path] fileType:AVFileTypeQuickTimeMovie error:NULL];
		[writer addInput:input];
		[writer startWriting];
		[writer startSessionAtSourceTime:kCMTimeZero];
		CVPixelBufferRef pixels = NULL;
		CVPixelBufferCreate(NULL, kWidth, kHeight, kCVPixelFormatType_32BGRA, NULL, &pixels);
		accepted = [adaptor appendPixelBuffer:pixels withPresentationTime:kCMTimeZero];
		CVPixelBufferRelease(pixels);
		[writer cancelWriting];
	} @catch (NSException *e) {
		CHECK([e.name isEqualToString:NSInvalidArgumentException]);
	}
	CHECK(!accepted);
	unlink([path fileSystemRepresentation]);
}

int main(void)
{
	@autoreleasepool {
		if (![AVAssetWriterInput instancesRespondToSelector:@selector(initWithMediaType:outputSettings:sourceFormatHint:)]) {
			printf("FAIL AVAssetWriterInput has no initWithMediaType:outputSettings:sourceFormatHint:\n");
			return 1;
		}
		CMVideoFormatDescriptionRef hint = NULL;
		CMVideoFormatDescriptionCreate(NULL, kCVPixelFormatType_32BGRA, kWidth, kHeight, NULL, &hint);
		NSDictionary *settings = @{ AVVideoCodecKey: AVVideoCodecTypeH264, AVVideoWidthKey: @64, AVVideoHeightKey: @64 };

		AVAssetWriterInput *plain = [AVAssetWriterInput assetWriterInputWithMediaType:AVMediaTypeVideo outputSettings:settings];
		CHECK([plain sourceFormatHint] == NULL);
		CHECK([[plain mediaDataLocation] isEqualToString:AVAssetWriterInputMediaDataLocationInterleavedWithMainMediaData]);
		AVAssetWriterInput *input = [[AVAssetWriterInput alloc] initWithMediaType:AVMediaTypeVideo outputSettings:settings sourceFormatHint:hint];
		CHECK([input sourceFormatHint] == hint);
		CHECK([[input outputSettings] isEqual:settings]);
		[input release];
		quirk_hint_of_another_media_type_raises(hint);
		check_one_side_is_not_completed(hint, AVVideoWidthKey);
		check_one_side_is_not_completed(hint, AVVideoHeightKey);

		int status = writeMovie(hint);
		CFRelease(hint);
		if (g_failures == 0 && status != 0) {
			printf("SKIP: the movie could not be written\n");
			return status;
		}
	}
	printf(g_failures ? "%d failures\n" : "OK\n", g_failures);
	return g_failures != 0;
}
