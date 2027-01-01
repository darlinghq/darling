// Copyright (C) 2026 Darling contributors
//
// A stream goes on with a new configuration while its output is still busy with a frame of the old one: the delegate
// gets no error, and frames of the new size follow. Needs a window system that lets the screen be read (77, skipped,
// without one).
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <CoreVideo/CoreVideo.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

static BOOL arrives(dispatch_semaphore_t sem)
{
	return dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0;
}

@interface Output : NSObject <SCStreamOutput, SCStreamDelegate> {
@public
	dispatch_semaphore_t busy, updated, resized, stopped;
	BOOL first, second;
}
@end

@implementation Output
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	if (!first) {
		first = YES;
		dispatch_semaphore_signal(busy);
		CHECK(arrives(updated));
	} else if (!second && CVPixelBufferGetWidth(CMSampleBufferGetImageBuffer(sample)) == 80) {
		second = YES;
		dispatch_semaphore_signal(resized);
	}
}

- (void)stream:(SCStream *)stream didStopWithError:(NSError *)error
{
	printf("stopped: %s\n", error.description.UTF8String);
	dispatch_semaphore_signal(stopped);
}
@end

int main(void)
{
	@autoreleasepool {
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block SCDisplay *display = nil;
		__block NSError *result = nil;
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *content, NSError *error) {
			display = [content.displays.firstObject retain];
			dispatch_semaphore_signal(sem);
		}];
		CHECK(arrives(sem));

		SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];
		Output *output = [[Output alloc] init];
		output->busy = dispatch_semaphore_create(0);
		output->updated = dispatch_semaphore_create(0);
		output->resized = dispatch_semaphore_create(0);
		output->stopped = dispatch_semaphore_create(0);
		config.width = 160;
		config.height = 100;
		SCStream *stream = [[SCStream alloc]
			initWithFilter:[[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]]
			configuration:config delegate:output];
		// Without a queue the output is called on the queue of the stream.
		CHECK([stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:NULL]);
		[stream startCaptureWithCompletionHandler:^(NSError *error) {
			result = [error retain];
			dispatch_semaphore_signal(sem);
		}];
		CHECK(arrives(sem));
		if (result != nil) {
			printf("SKIP: no capture here (%ld)\n", (long)result.code);
			return 77;
		}
		CHECK(arrives(output->busy));

		config.width = 80;
		config.height = 50;
		[stream updateConfiguration:config completionHandler:^(NSError *error) {
			result = [error retain];
			dispatch_semaphore_signal(output->updated);
			dispatch_semaphore_signal(sem);
		}];
		CHECK(arrives(sem));
		CHECK(result == nil);
		CHECK(arrives(output->resized));
		CHECK(dispatch_semaphore_wait(output->stopped, dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC)) != 0);

		[stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(sem); }];
		CHECK(arrives(sem));
	}
	puts(failures ? "FAILED" : "OK");
	return failures != 0;
}
