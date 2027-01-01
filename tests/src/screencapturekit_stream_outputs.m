// Copyright (C) 2026 Lubos Dolezel
//
// The outputs of an SCStream: a screen and an audio output are accepted, other
// types are refused with an SCStreamError, and a stream with them starts and
// stops. Darling delivers no audio samples. Needs a display.
#import <CoreVideo/CoreVideo.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <dispatch/dispatch.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

@interface Output : NSObject <SCStreamOutput> {
@public
	int screen, audio;
}
@end

@implementation Output
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	if (type == SCStreamOutputTypeScreen) {
		if (CVPixelBufferGetIOSurface(CMSampleBufferGetImageBuffer(sample)) != NULL)
			__atomic_add_fetch(&screen, 1, __ATOMIC_RELAXED);
	} else
		__atomic_add_fetch(&audio, 1, __ATOMIC_RELAXED);
}
@end

static long wait10(dispatch_semaphore_t sem)
{
	return dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
}

static OSType pixelFormat = kCVPixelFormatType_32BGRA;

static void run(SCContentFilter *filter, BOOL addScreen, BOOL addAudio)
{
	SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];
	config.width = 320;
	config.height = 240;
	config.capturesAudio = addAudio;
	config.pixelFormat = pixelFormat;
	SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
	Output *output = [[Output alloc] init];
	NSError *error = nil;

	if (addScreen)
		CHECK([stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:&error]);
	if (addAudio) {
		error = nil;
		CHECK([stream addStreamOutput:output type:SCStreamOutputTypeAudio sampleHandlerQueue:nil error:&error]);
		CHECK(error == nil);
	}

	error = nil;
	CHECK(![stream addStreamOutput:output type:(SCStreamOutputType)99 sampleHandlerQueue:nil error:&error]);
	CHECK([[error domain] isEqualToString:SCStreamErrorDomain]);
	CHECK(![stream addStreamOutput:output type:(SCStreamOutputType)99 sampleHandlerQueue:nil error:NULL]);

	// The error of a failing call is autoreleased: the only reference left
	// after the pool is the one taken here.
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	error = nil;
	[stream addStreamOutput:output type:(SCStreamOutputType)99 sampleHandlerQueue:nil error:&error];
	[error retain];
	[pool drain];
	CHECK([error retainCount] == 1);
	[error release];

	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSError *startError = nil;
	[stream startCaptureWithCompletionHandler:^(NSError *e) {
		startError = [e retain];
		dispatch_semaphore_signal(sem);
	}];
	CHECK(wait10(sem) == 0);
	// Both filters of this test ask for the whole display.
	if (CGPreflightScreenCaptureAccess())
		CHECK(startError == nil);
	if (startError != nil) {
		CHECK([[startError domain] isEqualToString:SCStreamErrorDomain]);
		printf("note: capture did not start (%ld)\n", (long)[startError code]);
	} else {
		usleep(2000000);
		[stream stopCaptureWithCompletionHandler:^(NSError *e) {
			CHECK(e == nil);
			dispatch_semaphore_signal(sem);
		}];
		CHECK(wait10(sem) == 0);
	}
	printf("screen=%d audio=%d: %d screen and %d audio samples\n", addScreen, addAudio, output->screen, output->audio);
	CHECK(addScreen || output->screen == 0);
	CHECK(output->audio == 0);
	if (addScreen && startError == nil)
		CHECK(output->screen > 0);

	error = nil;
	if (addAudio) {
		CHECK([stream removeStreamOutput:output type:SCStreamOutputTypeAudio error:&error]);
		CHECK(![stream removeStreamOutput:output type:SCStreamOutputTypeAudio error:&error]);
		CHECK(error != nil);
	}

	[startError release];
	[stream release];
	[output release];
	[config release];
	dispatch_release(sem);
}

int main(void)
{
	@autoreleasepool {
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block SCShareableContent *content = nil;
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *c, NSError *e) {
			content = [c retain];
			if (e != nil)
				printf("no content: %ld\n", (long)[e code]);
			dispatch_semaphore_signal(sem);
		}];
		CHECK(wait10(sem) == 0);
		CHECK([content.displays count] > 0);
		if ([content.displays count] > 0) {
			SCContentFilter *filter = [[SCContentFilter alloc]
				initWithDisplay:[content.displays objectAtIndex:0] excludingWindows:[NSArray array]];
			run(filter, YES, NO);
			run(filter, NO, YES);
			run(filter, YES, YES);
			[filter release];
			// Leaving out no application at all.
			filter = [[SCContentFilter alloc] initWithDisplay:[content.displays objectAtIndex:0]
				excludingApplications:[NSArray array] exceptingWindows:[NSArray array]];
			run(filter, YES, NO);
			// 10 bits a channel, which capture of a wide-gamut display asks for.
			pixelFormat = kCVPixelFormatType_ARGB2101010LEPacked;
			run(filter, YES, NO);
			[filter release];
		}
		[content release];
		dispatch_release(sem);
	}

	if (failures)
		return 1;
	puts("OK");
	return 0;
}
