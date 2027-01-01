// Copyright (C) 2026 Darling contributors
//
// A stream may be stopped while it still starts, which can take long where the user is asked first: both completion
// handlers are called, a start that was overtaken gives an error, and no frame comes after the stop. The stop comes at
// different times of the start. Two starts at once give no error either, as nobody stopped the stream, and one stop ends
// them both. Needs a window system that lets the screen be read (77, skipped, without one).
#import <Foundation/Foundation.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

static int failures;
static atomic_int frames;
static atomic_int streams;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

static BOOL arrives(dispatch_semaphore_t sem)
{
	return dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0;
}

@interface Output : NSObject <SCStreamOutput>
@end

@implementation Output
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	atomic_fetch_add(&frames, 1);
}
@end

@interface CountedStream : SCStream
@end

@implementation CountedStream
- (void)dealloc
{
	atomic_fetch_sub(&streams, 1);
	[super dealloc];
}
@end

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block SCDisplay *display = nil;
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *content, NSError *error) {
			display = [content.displays.firstObject retain];
			dispatch_semaphore_signal(sem);
		}];
		CHECK(arrives(sem));
		if (display == nil) {
			puts("SKIP: no display");
			return 77;
		}

		SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
		SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];
		Output *output = [[Output alloc] init];
		config.width = 160;
		config.height = 100;
		int overtaken = 0;
		for (int i = -1; i < 300 && failures == 0; i++) {
			SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
			dispatch_semaphore_t started = dispatch_semaphore_create(0);
			__block NSError *result = nil;
			CHECK([stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:NULL]);
			[stream startCaptureWithCompletionHandler:^(NSError *error) {
				result = [error retain];
				dispatch_semaphore_signal(started);
			}];
			if (i < 0) { // the first one starts undisturbed
				CHECK(arrives(started));
				if (result != nil) {
					printf("SKIP: no capture here (%ld)\n", (long)result.code);
					return 77;
				}
				for (int wait = 0; atomic_load(&frames) == 0 && wait < 1000; wait++)
					usleep(10000);
				CHECK(atomic_load(&frames) > 0);
			} else {
				usleep(i % 50 * 100);
			}
			[stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(sem); }];
			CHECK(arrives(sem));
			if (i >= 0)
				CHECK(arrives(started));
			if (result != nil) {
				CHECK([result.domain isEqualToString:SCStreamErrorDomain]);
				overtaken++;
			}
			// Where the stop came before the start had begun, the stream runs.
			[stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(sem); }];
			CHECK(arrives(sem));
			[result release];
			dispatch_release(started);
			[stream release];
		}
		for (int i = 0; i < 50 && failures == 0; i++) {
			CountedStream *stream = [[CountedStream alloc] initWithFilter:filter configuration:config delegate:nil];
			atomic_fetch_add(&streams, 1);
			CHECK([stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:NULL]);
			__block NSInteger first = 0, second = 0;
			[stream startCaptureWithCompletionHandler:^(NSError *error) { first = error.code; dispatch_semaphore_signal(sem); }];
			[stream startCaptureWithCompletionHandler:^(NSError *error) { second = error.code; dispatch_semaphore_signal(sem); }];
			CHECK(arrives(sem) && arrives(sem));
			CHECK(first == 0 && second == 0);
			[stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(sem); }];
			CHECK(arrives(sem));
			[stream release];
		}
		// A display stream that runs on keeps its SCStream.
		for (int wait = 0; atomic_load(&streams) > 0 && wait < 300; wait++)
			usleep(10000);
		CHECK(atomic_load(&streams) == 0);
		usleep(300000);
		int before = atomic_load(&frames);
		usleep(300000);
		printf("%d of 300 starts overtaken, %d frames, %d after the last stop\n", overtaken, before, atomic_load(&frames) - before);
		CHECK(atomic_load(&frames) == before);
	}
	puts(failures ? "FAILED" : "OK");
	return failures != 0;
}
