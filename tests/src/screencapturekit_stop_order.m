// Copyright (C) 2026 Darling contributors
//
// The calls of one stream take effect in their order, and after the completion handler of a stop there are no more
// frames: with a stop right after the start, with an output that is still busy, and with an update after the stop. A stop
// of a stream that does not run gives SCStreamErrorAttemptToStopStreamState. The completion handlers may start and stop
// the stream themselves. Needs a window system that lets the screen be read (77, skipped, without one).
#import <Foundation/Foundation.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdatomic.h>
#include <stdio.h>
#include <unistd.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

static BOOL arrives(dispatch_semaphore_t sem)
{
	return dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0;
}

@interface Output : NSObject <SCStreamOutput> {
@public
	atomic_int _frames, _busy;
	useconds_t _delay;
}
@end

@implementation Output
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	atomic_fetch_add(&_busy, 1);
	atomic_fetch_add(&_frames, 1);
	usleep(_delay);
	atomic_fetch_sub(&_busy, 1);
}
@end

static NSInteger start(SCStream *stream)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSInteger code = 0;
	[stream startCaptureWithCompletionHandler:^(NSError *error) { code = error.code; dispatch_semaphore_signal(sem); }];
	CHECK(arrives(sem));
	return code;
}

static NSInteger stop(SCStream *stream)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSInteger code = 0;
	[stream stopCaptureWithCompletionHandler:^(NSError *error) { code = error.code; dispatch_semaphore_signal(sem); }];
	CHECK(arrives(sem));
	return code;
}

// Starts the stream and waits for its first frame.
static void startAndSeeFrame(SCStream *stream, Output *output)
{
	int before = atomic_load(&output->_frames);
	CHECK(start(stream) == 0);
	for (int wait = 0; atomic_load(&output->_frames) == before && wait < 5000; wait++)
		usleep(1000);
	CHECK(atomic_load(&output->_frames) > before);
}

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
		config.width = 160;
		config.height = 100;

		Output *output = [[Output alloc] init];
		SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
		dispatch_queue_t queue = dispatch_queue_create("frames", NULL);
		[stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:queue error:NULL];
		CHECK(stop(stream) == SCStreamErrorAttemptToStopStreamState);
		NSInteger code = start(stream);
		if (code != 0) {
			printf("SKIP: no capture here (%ld)\n", (long)code);
			return 77;
		}
		CHECK(stop(stream) == 0);
		CHECK(stop(stream) == SCStreamErrorAttemptToStopStreamState);

		// The frame that is being handled when the stop comes
		output->_delay = 200000;
		startAndSeeFrame(stream, output);
		CHECK(stop(stream) == 0);
		CHECK(atomic_load(&output->_busy) == 0);
		output->_delay = 0;

		// The frames that wait for a queue that is blocked
		dispatch_semaphore_t block = dispatch_semaphore_create(0);
		dispatch_async(queue, ^{ dispatch_semaphore_wait(block, DISPATCH_TIME_FOREVER); });
		int before = atomic_load(&output->_frames);
		CHECK(start(stream) == 0);
		usleep(200000);
		CHECK(stop(stream) == 0);
		dispatch_semaphore_signal(block);
		dispatch_sync(queue, ^{});
		CHECK(atomic_load(&output->_frames) == before);

		// The start after the stop counts, in every order of the work behind them.
		for (int i = 0; i < 100; i++) {
			[stream startCaptureWithCompletionHandler:nil];
			[stream stopCaptureWithCompletionHandler:nil];
			CHECK(start(stream) == 0);
			CHECK(stream.capturing);
			CHECK(stop(stream) == 0);
		}
		startAndSeeFrame(stream, output);

		// An update does not start a stream again that was stopped.
		for (int i = 0; i < 100; i++) {
			dispatch_semaphore_t updated = dispatch_semaphore_create(0);
			CHECK(i == 0 || start(stream) == 0);
			if (i % 2)
				[stream stopCaptureWithCompletionHandler:nil];
			[stream updateConfiguration:config completionHandler:^(NSError *error) { dispatch_semaphore_signal(updated); }];
			if (!(i % 2))
				CHECK(stop(stream) == 0);
			CHECK(arrives(updated));
			CHECK(!stream.capturing);
		}

		// Handlers that stop and start
		[stream startCaptureWithCompletionHandler:^(NSError *error) {
			[stream stopCaptureWithCompletionHandler:^(NSError *error) {
				[stream startCaptureWithCompletionHandler:^(NSError *error) {
					[stream stopCaptureWithCompletionHandler:^(NSError *error) {
						CHECK(error == nil);
						dispatch_semaphore_signal(sem);
					}];
				}];
			}];
		}];
		CHECK(arrives(sem));
		CHECK(!stream.capturing);

		// A stream gives its first frame at once, so one that runs on after its stop is noticed.
		int late = 0, running = 0;
		for (int i = 0; i < 200; i++) {
			Output *output = [[Output alloc] init];
			SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
			[stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:NULL];
			dispatch_semaphore_t started = dispatch_semaphore_create(0);
			[stream startCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(started); }];
			CHECK(stop(stream) == 0);
			int frames = atomic_load(&output->_frames);
			CHECK(arrives(started));
			usleep(20000);
			late += atomic_load(&output->_frames) > frames;
			running += stream.capturing;
		}
		printf("stop right after the start: %d of 200 streams give frames after it, %d run on\n", late, running);
		CHECK(late == 0 && running == 0);
	}
	puts(failures ? "FAILED" : "OK");
	return failures != 0;
}
