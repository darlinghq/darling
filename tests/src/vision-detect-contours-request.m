// CFLAGS: -framework Foundation -framework Vision -framework CoreGraphics
// Copyright (C) 2026 Lubos Dolezel
//
// VNDetectContoursRequest has the documented defaults and is copied with its settings. Darling has no Vision
// models, so performing it fails and its handler gets the error. Prints PASS, or FAIL lines with a non-zero exit
// status.
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#import <CoreGraphics/CoreGraphics.h>
#include <stdio.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		__block int handlerCalls = 0;
		__block NSError *handlerError = nil;
		VNDetectContoursRequest *request = [[[VNDetectContoursRequest alloc] initWithCompletionHandler: ^(VNRequest *r, NSError *error) {
			handlerCalls++;
			handlerError = [error retain];
		}] autorelease];
		CHECK(request.contrastAdjustment == 2.0f);
		CHECK([request.contrastPivot isEqual: @0.5]);
		CHECK(request.detectsDarkOnLight);
		CHECK(request.maximumImageDimension == 512);
		CHECK([request isKindOfClass: [VNImageBasedRequest class]]);

		request.contrastAdjustment = 1.5f;
		request.detectsDarkOnLight = NO;
		request.maximumImageDimension = 256;
		request.contrastPivot = nil;
		VNDetectContoursRequest *copy = [[request copy] autorelease];
		CHECK(copy.contrastAdjustment == 1.5f);
		CHECK(!copy.detectsDarkOnLight);
		CHECK(copy.maximumImageDimension == 256);
		CHECK(copy.contrastPivot == nil);

		CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
		CGContextRef context = CGBitmapContextCreate(NULL, 8, 8, 8, 32, space, kCGImageAlphaPremultipliedLast);
		CGImageRef image = CGBitmapContextCreateImage(context);
		VNImageRequestHandler *handler = [[[VNImageRequestHandler alloc] initWithCGImage: image options: @{}] autorelease];
		NSError *error = nil;
		CHECK(![handler performRequests: @[ request ] error: &error]);
		CHECK([error.domain isEqualToString: VNErrorDomain]);
		CHECK(handlerCalls == 1);
		CHECK(handlerError != nil);
		CHECK(request.results == nil);
		CGImageRelease(image);
		CGContextRelease(context);
		CGColorSpaceRelease(space);

		CHECK([VNHumanObservation isSubclassOfClass: [VNDetectedObjectObservation class]]);
		CHECK([VNContoursObservation isSubclassOfClass: [VNObservation class]]);
		[handlerError release];
	}
	if (failures)
		return 1;
	printf("PASS\n");
	return 0;
}
