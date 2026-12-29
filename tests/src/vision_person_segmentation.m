/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * VNGeneratePersonSegmentationRequest: the defaults are those of macOS 26.7.3 and of the
 * documentation. Performing on an empty picture still produces an observation.
 */

#import <Vision/Vision.h>
#import <CoreGraphics/CoreGraphics.h>
#include <stdio.h>

static int failures;

static void check(BOOL condition, const char *what)
{
	if (!condition)
	{
		printf("FAIL: %s\n", what);
		failures++;
	}
}

int main(void)
{
	@autoreleasepool
	{
		__block NSError *handlerError = nil;
		__block int calls = 0;
		VNGeneratePersonSegmentationRequest *request = [[VNGeneratePersonSegmentationRequest alloc]
			initWithCompletionHandler: ^(VNRequest *r, NSError *error) {
				calls++;
				handlerError = [error retain];
			}];
		check([request isKindOfClass: [VNStatefulRequest class]], "a stateful request");
		check([request isKindOfClass: [VNImageBasedRequest class]], "an image based request");
		check(request.qualityLevel == VNGeneratePersonSegmentationRequestQualityLevelAccurate, "accurate by default");
		check(request.outputPixelFormat == kCVPixelFormatType_OneComponent8, "8 bit mask by default");
		check(request.revision == VNGeneratePersonSegmentationRequestRevision1, "revision 1");
		check(request.minimumLatencyFrameCount == 1, "one frame is enough");
		check(request.frameAnalysisSpacing.value == 0 && request.frameAnalysisSpacing.timescale == 1, "no spacing");
		check([request supportedOutputPixelFormatsAndReturnError: NULL].count == 3, "three mask formats");

		request.qualityLevel = VNGeneratePersonSegmentationRequestQualityLevelBalanced;
		request.outputPixelFormat = kCVPixelFormatType_OneComponent32Float;
		VNGeneratePersonSegmentationRequest *copy = [request copy];
		check(copy.qualityLevel == VNGeneratePersonSegmentationRequestQualityLevelBalanced
			&& copy.outputPixelFormat == kCVPixelFormatType_OneComponent32Float, "a copy keeps the settings");
		[copy release];

		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(NULL, 16, 16, 8, 0, space, kCGImageAlphaPremultipliedLast);
		CGImageRef image = CGBitmapContextCreateImage(context);
		VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithCGImage: image options: @{}];
		NSError *error = nil;
		check([handler performRequests: @[ request ] error: &error], "performing succeeds");
		check(error == nil && calls == 1 && handlerError == nil, "the handler completes successfully");
		check(request.results.count == 1, "one observation");
		[handlerError release];
		[handler release];
		CGImageRelease(image);
		CGContextRelease(context);
		CGColorSpaceRelease(space);
		[request release];
	}
	printf("%s\n", failures == 0 ? "PASS" : "FAILED");
	return failures != 0;
}
