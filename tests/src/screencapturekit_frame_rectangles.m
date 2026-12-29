// Copyright (C) 2026 Darling contributors
//
// The rectangles in the attachments of a stream's frames are dictionaries that CGRectMakeWithDictionaryRepresentation()
// reads. The content, bounding and dirty rectangles lie in the frame: the content rectangle holds exactly the pixels of
// the captured area, here a red window, when that area does not have the proportions of the output. The screen rectangle
// is where the area is on the screen. Needs a window system that lets the screen be read (77, skipped, without one).
#import <Cocoa/Cocoa.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

static void run(NSTimeInterval seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (end.timeIntervalSinceNow > 0) {
		NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:end inMode:NSDefaultRunLoopMode dequeue:YES];
		if (event)
			[NSApp sendEvent:event];
	}
}

static CGRect rectangle(id value)
{
	CGRect rect = CGRectNull;
	CHECK(value != nil && CFGetTypeID(value) == CFDictionaryGetTypeID());
	if (value != nil && CFGetTypeID(value) == CFDictionaryGetTypeID())
		CHECK(CGRectMakeWithDictionaryRepresentation((CFDictionaryRef)value, &rect));
	return rect;
}

// The smallest rectangle around the red pixels.
static CGRect redPixels(CVPixelBufferRef image)
{
	CGRect red = CGRectNull;
	CVPixelBufferLockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	for (size_t y = 0; y < CVPixelBufferGetHeight(image); y++) {
		const uint8_t *row = (const uint8_t *)CVPixelBufferGetBaseAddress(image) + y * CVPixelBufferGetBytesPerRow(image);
		for (size_t x = 0; x < CVPixelBufferGetWidth(image); x++)
			if (row[4 * x + 2] > 200 && row[4 * x + 1] < 50 && row[4 * x] < 50)
				red = CGRectUnion(red, CGRectMake(x, y, 1, 1));
	}
	CVPixelBufferUnlockBaseAddress(image, kCVPixelBufferLock_ReadOnly);
	return red;
}

@interface Output : NSObject <SCStreamOutput> {
@public
	CMSampleBufferRef frame;
}
@end

@implementation Output
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	@synchronized (self) {
		if (frame == NULL)
			frame = (CMSampleBufferRef)CFRetain(sample);
	}
}
@end

// Captures the area (display coordinates) into a 200x200 frame and expects its content in `content`.
static void capture(SCDisplay *display, CGRect area, CGRect destination, BOOL proportions, CGRect content)
{
	SCContentFilter *filter = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
	SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];
	Output *output = [[Output alloc] init];
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSError *startError = nil;

	config.width = config.height = 200;
	config.sourceRect = area;
	config.destinationRect = destination;
	config.preservesAspectRatio = proportions;
	SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
	[stream addStreamOutput:output type:SCStreamOutputTypeScreen sampleHandlerQueue:nil error:NULL];
	[stream startCaptureWithCompletionHandler:^(NSError *e) {
		startError = [e retain];
		dispatch_semaphore_signal(sem);
	}];
	dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
	if (startError != nil) {
		printf("SKIP: no capture here (%ld)\n", (long)startError.code);
		exit(77);
	}
	run(1);
	[stream stopCaptureWithCompletionHandler:^(NSError *e) { dispatch_semaphore_signal(sem); }];
	dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);

	@synchronized (output) {
		CHECK(output->frame != NULL);
		if (output->frame == NULL)
			return;
		NSDictionary *info = [(NSArray *)CMSampleBufferGetSampleAttachmentsArray(output->frame, false) objectAtIndex:0];
		NSArray *dirty = [info objectForKey:SCStreamFrameInfoDirtyRects];
		CGRect red = redPixels(CMSampleBufferGetImageBuffer(output->frame));
		CGRect found = rectangle([info objectForKey:SCStreamFrameInfoContentRect]);

		printf("red pixels %s, content rectangle %s\n", NSStringFromRect(red).UTF8String, NSStringFromRect(found).UTF8String);
		CHECK(CGRectEqualToRect(red, content));
		CHECK(CGRectEqualToRect(found, content));
		CHECK(CGRectEqualToRect(rectangle([info objectForKey:SCStreamFrameInfoBoundingRect]), content));
		CHECK(CGRectEqualToRect(rectangle([info objectForKey:SCStreamFrameInfoScreenRect]),
			CGRectOffset(area, display.frame.origin.x, display.frame.origin.y)));
		CHECK([dirty isKindOfClass:[NSArray class]] && dirty.count > 0);
		// The first frame is new as a whole.
		CGRect changed = CGRectNull;
		for (id value in dirty)
			changed = CGRectUnion(changed, rectangle(value));
		CHECK(CGRectEqualToRect(changed, content));
	}
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(300, 300, 500, 300)
			styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
		window.backgroundColor = [NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:1];
		window.level = NSScreenSaverWindowLevel;
		[window makeKeyAndOrderFront:nil];
		run(1);

		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block SCDisplay *display = nil;
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *content, NSError *error) {
			for (SCDisplay *candidate in content.displays)
				if (candidate.displayID == CGMainDisplayID())
					display = [candidate retain];
			dispatch_semaphore_signal(sem);
		}];
		dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
		CHECK(display != nil);

		// 400x200 points in the middle of the window, whose y the display counts from its top.
		CGRect area = CGRectMake(350, display.height - 550, 400, 200);
		capture(display, area, CGRectZero, YES, CGRectMake(0, 50, 200, 100));
		capture(display, area, CGRectZero, NO, CGRectMake(0, 0, 200, 200));
		capture(display, area, CGRectMake(20, 40, 100, 100), YES, CGRectMake(20, 65, 100, 50));
	}
	puts(failures ? "FAILED" : "OK");
	return failures != 0;
}
