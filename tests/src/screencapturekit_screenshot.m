// Copyright (C) 2026 Darling contributors
//
// SCScreenshotManager's captureImage and captureSampleBuffer deliver one frame of a stream: a window with a red left and
// a blue right half, in the size and pixel format of the configuration, off the main thread. What a stream refuses (a
// pixel format it does not have, a missing filter) and a screen that cannot be captured are errors of SCStreamErrorDomain
// without an image. The pictures need a window system that lets the screen be read; without one only the errors are
// checked.
#import <Cocoa/Cocoa.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

@interface TwoColours : NSView
@end

@implementation TwoColours
- (void)drawRect:(NSRect)rect
{
	NSRect left, right;
	NSDivideRect(self.bounds, &left, &right, self.bounds.size.width / 2, NSMinXEdge);
	[[NSColor colorWithDeviceRed:1 green:0 blue:0 alpha:1] set];
	NSRectFill(left);
	[[NSColor colorWithDeviceRed:0 green:0 blue:1 alpha:1] set];
	NSRectFill(right);
}
@end

static void run(NSTimeInterval seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (end.timeIntervalSinceNow > 0) {
		NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:end inMode:NSDefaultRunLoopMode dequeue:YES];
		if (event)
			[NSApp sendEvent:event];
	}
}

static NSError *lastError;
static BOOL onMainThread;

static void finish(dispatch_semaphore_t sem, NSError *error)
{
	lastError = [error retain];
	onMainThread = [NSThread isMainThread];
	dispatch_semaphore_signal(sem);
}

static void checkError(BOOL delivered)
{
	CHECK(!onMainThread);
	CHECK(delivered == (lastError == nil));
	if (lastError != nil)
		CHECK([lastError.domain isEqualToString:SCStreamErrorDomain]);
}

static CGImageRef copyImage(SCContentFilter *filter, SCStreamConfiguration *config)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block CGImageRef result = NULL;
	[SCScreenshotManager captureImageWithFilter:filter configuration:config completionHandler:^(CGImageRef image, NSError *error) {
		result = CGImageRetain(image);
		finish(sem, error);
	}];
	CHECK(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
	checkError(result != NULL);
	return result;
}

static CMSampleBufferRef copySample(SCContentFilter *filter, SCStreamConfiguration *config)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block CMSampleBufferRef result = NULL;
	[SCScreenshotManager captureSampleBufferWithFilter:filter configuration:config
		completionHandler:^(CMSampleBufferRef sample, NSError *error) {
		result = sample != NULL ? (CMSampleBufferRef)CFRetain(sample) : NULL;
		finish(sem, error);
	}];
	CHECK(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 30 * NSEC_PER_SEC)) == 0);
	checkError(result != NULL);
	return result;
}

// 'r', 'b' or '?' for the opaque colour in the middle of the left (0) or right (1) half of an image.
static char colour(CGImageRef image, int half)
{
	uint8_t pixel[4] = {0};
	CGFloat width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(pixel, 1, 1, 8, 4, space,
		(CGBitmapInfo)kCGImageAlphaPremultipliedLast);
	CGContextDrawImage(context, CGRectMake(-floor(width * (half ? 0.75 : 0.25)), -floor(height / 2), width, height), image);
	CGContextRelease(context);
	CGColorSpaceRelease(space);
	if (pixel[0] > 250 && pixel[1] < 5 && pixel[2] < 5 && pixel[3] == 255)
		return 'r';
	return pixel[0] < 5 && pixel[1] < 5 && pixel[2] > 250 && pixel[3] == 255 ? 'b' : '?';
}

static void checkPictures(SCContentFilter *filter, SCStreamConfiguration *config, NSString *name)
{
	// The position of red, green, blue and alpha in the memory of a pixel.
	static const struct { OSType format; int red, green, blue, alpha; } formats[] = {
		{ 'BGRA', 2, 1, 0, 3 }, { 'RGBA', 0, 1, 2, 3 }, { kCVPixelFormatType_32ARGB, 1, 2, 3, 0 }, { 'ABGR', 3, 2, 1, 0 },
		{ kCVPixelFormatType_ARGB2101010LEPacked },
	};

	for (int i = 0; i < 5; i++) {
		config.pixelFormat = formats[i].format;
		CGImageRef image = copyImage(filter, config);
		if (image != NULL) {
			printf("%s %08x: image %zux%zu %c%c\n", name.UTF8String, formats[i].format, CGImageGetWidth(image),
				CGImageGetHeight(image), colour(image, 0), colour(image, 1));
			CHECK(CGImageGetWidth(image) == config.width && CGImageGetHeight(image) == config.height);
			CHECK(colour(image, 0) == 'r' && colour(image, 1) == 'b');
		}
		CGImageRelease(image);

		CMSampleBufferRef sample = copySample(filter, config);
		CVPixelBufferRef pixels = sample != NULL ? CMSampleBufferGetImageBuffer(sample) : NULL;
		CHECK(pixels != NULL);
		if (pixels != NULL) {
			CHECK(CVPixelBufferGetPixelFormatType(pixels) == formats[i].format);
			CHECK(CVPixelBufferGetWidth(pixels) == config.width && CVPixelBufferGetHeight(pixels) == config.height);
			CVPixelBufferLockBaseAddress(pixels, kCVPixelBufferLock_ReadOnly);
			const uint8_t *left = (const uint8_t *)CVPixelBufferGetBaseAddress(pixels)
				+ config.height / 2 * CVPixelBufferGetBytesPerRow(pixels) + config.width / 4 * 4;
			if (formats[i].format == kCVPixelFormatType_ARGB2101010LEPacked)
				CHECK(*(const uint32_t *)left == 0xfff00000); // 2 bits of alpha, 10 each of red, green and blue
			else
				CHECK(left[formats[i].red] == 255 && left[formats[i].green] == 0 && left[formats[i].blue] == 0 &&
					left[formats[i].alpha] == 255);
			CVPixelBufferUnlockBaseAddress(pixels, kCVPixelBufferLock_ReadOnly);
			NSDictionary *info = [(NSArray *)CMSampleBufferGetSampleAttachmentsArray(sample, false) objectAtIndex:0];
			CHECK([[info objectForKey:SCStreamFrameInfoStatus] integerValue] == SCFrameStatusComplete);
			CFRelease(sample);
		}
	}
}

int main(void)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(300, 300, 400, 200)
			styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
		window.contentView = [[TwoColours alloc] initWithFrame:NSMakeRect(0, 0, 400, 200)];
		window.level = NSScreenSaverWindowLevel;
		[window makeKeyAndOrderFront:nil];
		run(1);

		dispatch_semaphore_t sem = dispatch_semaphore_create(0);
		__block SCDisplay *display = nil;
		__block SCWindow *shared = nil;
		[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *content, NSError *error) {
			for (SCDisplay *candidate in content.displays)
				if (candidate.displayID == CGMainDisplayID())
					display = [candidate retain];
			for (SCWindow *candidate in content.windows)
				if (candidate.windowID == (CGWindowID)window.windowNumber && candidate.owningApplication.processID == getpid())
					shared = [candidate retain];
			dispatch_semaphore_signal(sem);
		}];
		dispatch_semaphore_wait(sem, DISPATCH_TIME_FOREVER);
		CHECK(display != nil && shared != nil);
		SCContentFilter *whole = [[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]];
		SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];

		// What a stream refuses.
		CHECK(copyImage(nil, config) == NULL);
		CHECK(lastError.code == SCStreamErrorInvalidParameter);
		config.pixelFormat = 'xxxx';
		CHECK(copyImage(whole, config) == NULL);
		CHECK(lastError.code == SCStreamErrorFailedToStart);
		CHECK(copySample(whole, config) == NULL);
		CHECK(lastError.code == SCStreamErrorFailedToStart);
		[SCScreenshotManager captureImageWithFilter:whole configuration:config completionHandler:nil];

		config.pixelFormat = 'BGRA';
		CGImageRef image = copyImage(whole, config);
		if (image == NULL) {
			printf("no capture here: error %ld\n", (long)lastError.code);
			CHECK(copySample(whole, config) == NULL);
			CHECK(CGDisplayCreateImage(CGMainDisplayID()) == NULL);
		} else {
			CHECK(CGImageGetWidth(image) == (size_t)display.width && CGImageGetHeight(image) == (size_t)display.height);
			CGImageRelease(image);
			// The window by its place on the display at half its size, then the window itself.
			config.width = 200;
			config.height = 100;
			config.sourceRect = CGRectMake(300, display.height - 500, 400, 200);
			checkPictures(whole, config, @"display");
			config.width = 400;
			config.height = 200;
			config.sourceRect = CGRectZero;
			checkPictures([[SCContentFilter alloc] initWithDesktopIndependentWindow:shared], config, @"window");
		}
	}
	puts(failures ? "FAILED" : "OK");
	return failures != 0;
}
