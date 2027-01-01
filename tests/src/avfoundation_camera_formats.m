// Copyright (C) 2026 Lubos Dolezel
//
// The formats of a camera say how large its pictures are and how many a second it delivers, and a device keeps the
// format and the frame durations a program sets: durations outside of the format's ranges raise, kCMTimeInvalid and a
// new format bring back the defaults. Prints PASS or FAIL lines.
//
// avfoundation_camera_formats [--camera]
//   --camera  also record from the default camera, at the full and at a reduced frame rate. Without it, as ctest runs the test,
//             no camera is looked for.
#import <AVFoundation/AVFoundation.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

@interface AVCaptureDeviceFormat (Construction)
+ (AVCaptureDeviceFormat *)darling_formatWithWidth:(uint32_t)width height:(uint32_t)height framerate:(uint32_t)framerate;
@end

@interface Recorder : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
{
@public
	volatile int frames;
	double first, last, width;
}
@end

@implementation Recorder
- (void)captureOutput:(AVCaptureOutput *)output didOutputSampleBuffer:(CMSampleBufferRef)sample fromConnection:(AVCaptureConnection *)connection
{
	last = CMTimeGetSeconds(CMSampleBufferGetPresentationTimeStamp(sample));
	if (!frames++)
		first = last;
	width = CMVideoFormatDescriptionGetDimensions(CMSampleBufferGetFormatDescription(sample)).width;
}
@end

static void checkFormat(AVCaptureDeviceFormat *format)
{
	CMFormatDescriptionRef description = format.formatDescription;
	CHECK(description != NULL);
	if (!description)
		return;
	CHECK(CMFormatDescriptionGetMediaType(description) == kCMMediaType_Video);
	CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(description);
	CHECK(size.width > 0 && size.height > 0);
	CHECK(format.videoSupportedFrameRateRanges.count > 0);
	for (AVFrameRateRange *range in format.videoSupportedFrameRateRanges)
	{
		CHECK(range.minFrameRate > 0 && range.minFrameRate <= range.maxFrameRate);
		CHECK(fabs(CMTimeGetSeconds(range.minFrameDuration) * range.maxFrameRate - 1) < 1e-6);
		CHECK(fabs(CMTimeGetSeconds(range.maxFrameDuration) * range.minFrameRate - 1) < 1e-6);
	}
}

static BOOL refuses(AVCaptureDevice *device, CMTime duration, NSString *name)
{
	@try
	{
		device.activeVideoMinFrameDuration = duration;
	}
	@catch (NSException *exception)
	{
		return [exception.name isEqualToString: name];
	}
	return NO;
}

static double measuredRate(AVCaptureDevice *device, AVCaptureDeviceFormat *format, CMTime minimum)
{
	Recorder *recorder = [[Recorder new] autorelease];
	AVCaptureSession *session = [[AVCaptureSession new] autorelease];
	AVCaptureVideoDataOutput *output = [[AVCaptureVideoDataOutput new] autorelease];
	dispatch_queue_t queue = dispatch_queue_create("frames", NULL);
	[output setSampleBufferDelegate: recorder queue: queue];
	[session addInput: [AVCaptureDeviceInput deviceInputWithDevice: device error: NULL]];
	[session addOutput: output];
	CHECK([device lockForConfiguration: NULL]);
	device.activeFormat = format;
	device.activeVideoMinFrameDuration = minimum;
	[device unlockForConfiguration];
	[session startRunning];
	[NSThread sleepForTimeInterval: 3];
	[session stopRunning];
	CHECK(device.activeFormat == format);
	CHECK(CMTimeCompare(device.activeVideoMinFrameDuration, minimum) == 0);
	dispatch_sync(queue, ^{});
	dispatch_release(queue);
	const double rate = recorder->frames > 1 ? (recorder->frames - 1) / (recorder->last - recorder->first) : 0;
	printf("%d frames, %.2f per second, %g wide\n", recorder->frames, rate, recorder->width);
	CHECK(recorder->width == CMVideoFormatDescriptionGetDimensions(format.formatDescription).width);
	return rate;
}

int main(int argc, char **argv)
{
	@autoreleasepool
	{
		AVCaptureDeviceFormat *format = [AVCaptureDeviceFormat darling_formatWithWidth: 1280 height: 720 framerate: 30];
		checkFormat(format);
		CMVideoDimensions size = CMVideoFormatDescriptionGetDimensions(format.formatDescription);
		CHECK(size.width == 1280 && size.height == 720);
		CHECK(((AVFrameRateRange *)format.videoSupportedFrameRateRanges.firstObject).maxFrameRate == 30);

		const BOOL useCamera = argc > 1 && !strcmp(argv[1], "--camera");
		AVCaptureDevice *device = nil;
		if (useCamera)
		{
			dispatch_semaphore_t answered = dispatch_semaphore_create(0);
			[AVCaptureDevice requestAccessForMediaType: AVMediaTypeVideo completionHandler: ^(BOOL granted) { dispatch_semaphore_signal(answered); }];
			dispatch_semaphore_wait(answered, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
			device = [AVCaptureDevice defaultDeviceWithMediaType: AVMediaTypeVideo];
		}
		if (!device)
			printf("no camera: only the format is tested\n");
		else
		{
			CHECK(device.formats.count > 0);
			for (AVCaptureDeviceFormat *each in device.formats)
				checkFormat(each);
			AVFrameRateRange *range = device.activeFormat.videoSupportedFrameRateRanges.firstObject;
			CHECK(CMTimeCompare(device.activeVideoMinFrameDuration, range.minFrameDuration) == 0);
			CHECK(CMTimeCompare(device.activeVideoMaxFrameDuration, range.maxFrameDuration) == 0);
			// The setters need the configuration lock.
			CHECK(refuses(device, CMTimeMake(1, 15), NSGenericException));
			CHECK([device lockForConfiguration: NULL]);
			CHECK(refuses(device, CMTimeMake(1, 100000), NSInvalidArgumentException));
			CHECK(refuses(device, CMTimeMake(1000, 1), NSInvalidArgumentException));
			device.activeVideoMinFrameDuration = CMTimeMake(1, 15);
			CHECK(CMTimeCompare(device.activeVideoMinFrameDuration, CMTimeMake(1, 15)) == 0);
			device.activeVideoMinFrameDuration = kCMTimeInvalid;
			CHECK(CMTimeCompare(device.activeVideoMinFrameDuration, range.minFrameDuration) == 0);
			[device unlockForConfiguration];

			AVCaptureDeviceFormat *smallest = device.formats.firstObject;
			const double full = measuredRate(device, smallest, range.minFrameDuration), reduced = measuredRate(device, smallest, CMTimeMake(1, 12));
			CHECK(full > 12);
			CHECK(reduced > 11 && reduced < 13);
			if (device.formats.count > 1)
			{
				CHECK([device lockForConfiguration: NULL]);
				device.activeFormat = device.formats.lastObject;
				CHECK(CMTimeCompare(device.activeVideoMinFrameDuration, range.minFrameDuration) == 0);
				[device unlockForConfiguration];
			}
		}
	}
	if (!g_failures)
		printf("PASS\n");
	return g_failures != 0;
}
