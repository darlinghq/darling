// Copyright (C) 2026 Darling contributors
//
// The configuration and the filter of a stream may be replaced while it makes frames. A window that changes its colour
// keeps the frames coming. Needs a window system that lets the screen be read (77, skipped, without one).
#import <AppKit/AppKit.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdatomic.h>
#include <stdio.h>

static atomic_int frames;

@interface Output : NSObject <SCStreamOutput>
@end

@implementation Output
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	atomic_fetch_add(&frames, 1);
}
@end

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		[NSApplication sharedApplication];
		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 200, 200)
			styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
		[window orderFrontRegardless];

		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block SCDisplay *display = nil;
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *content, NSError *error) {
			display = [content.displays.firstObject retain];
			dispatch_semaphore_signal(sem);
		}];
		dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
		if (display == nil) {
			puts("SKIP: no display");
			return 77;
		}
		SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
		SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];
		config.width = 1000;
		config.height = 800;
		config.minimumFrameInterval = CMTimeMake(1, 1000);
		SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
		[stream addStreamOutput:[[Output alloc] init] type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:NULL];

		__block atomic_int done = 0, failed = 0;
		void (^answer)(NSError *) = ^(NSError *error) {
			if (error != nil)
				atomic_fetch_add(&failed, 1);
			atomic_fetch_add(&done, 1);
		};
		[stream startCaptureWithCompletionHandler:answer];
		int calls = 1;
		NSDate *end = [NSDate dateWithTimeIntervalSinceNow:60];
		for (int i = 0; calls <= 1500 && end.timeIntervalSinceNow > 0; i++) {
			@autoreleasepool {
				window.backgroundColor = i % 2 ? NSColor.redColor : NSColor.blueColor;
				[window display];
				[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.001 * (i % 8)]];
				if (atomic_load(&done) < calls)
					continue;
				// A start can take longer to give its first frame than the wait above. Every fourth update waits for one, so
				// that the updates that follow come while frames are being made.
				if (calls % 4 == 0) {
					int before = atomic_load(&frames);
					NSDate *frameEnd = [NSDate dateWithTimeIntervalSinceNow:1];
					while (atomic_load(&frames) == before && frameEnd.timeIntervalSinceNow > 0) {
						window.backgroundColor = NSColor.greenColor;
						[window display];
						[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.002]];
					}
				}
				if (atomic_load(&failed) > 0 && calls == 1) {
					puts("SKIP: no capture here");
					return 77;
				}
				if (calls++ % 2)
					[stream updateConfiguration:config completionHandler:answer];
				else
					[stream updateContentFilter:filter completionHandler:answer];
			}
		}
		[stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(sem); }];
		dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
		printf("%d updates, %d failed, %d frames\n", calls - 1, atomic_load(&failed), atomic_load(&frames));
		if (calls <= 1500 || atomic_load(&failed) > 0 || atomic_load(&frames) < 100) {
			puts("FAILED");
			return 1;
		}
	}
	puts("OK");
	return 0;
}
