// Copyright (C) 2026 Darling contributors
//
// What a content filter lets into a picture, with the windows of two other processes: a window of known colours and
// text, and a red one that covers part of it. A picture of the single window has all of it and nothing of the cover. A
// picture of the display without the cover, named as a window or by its application, shows what is behind the cover, and
// an excepted window is the other way round. Screenshots and streams do the same, a stream also with a window that
// appears, is drawn again or is resized while it runs. A hidden window has no picture, and its stream goes on when it is
// shown again. A window that is not shared is in no picture.
//
// With the argument "refused": the window system cannot do that, so the filters are errors and there is no picture.
// The variable SHOTS names a directory for the pictures.
#import <Cocoa/Cocoa.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <sys/wait.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

extern char **environ;

// The other processes. The commands come through standard input: 'c' and 'd' change the colour, 'g' grows the window, 'h' and
// 's' hide and show it, 'o' and 'b' move it off the screen and back, 'n' stops sharing it.
@interface Colours : NSView
@end

static NSColor *ownColour;
static BOOL withText;

@implementation Colours
- (void)drawRect:(NSRect)rect
{
	NSRect left, right;
	NSDivideRect(self.bounds, &left, &right, 200, NSMinXEdge);
	[ownColour set];
	NSRectFill(self.bounds);
	if (!withText)
		return;
	[[NSColor colorWithDeviceRed:0 green:0 blue:1 alpha:1] set];
	NSRectFill(right);
	[@"Known text 42" drawAtPoint:NSMakePoint(130, 90) withAttributes:@{
		NSFontAttributeName: [NSFont systemFontOfSize:30],
		NSForegroundColorAttributeName: [NSColor colorWithDeviceRed:1 green:1 blue:1 alpha:1] }];
}
@end

static int child(const char *role)
{
	withText = strcmp(role, "cover") != 0;
	NSRect frame = withText ? NSMakeRect(200, 150, 400, 300) : NSMakeRect(300, 100, 400, 250);
	ownColour = [[NSColor colorWithDeviceRed:strcmp(role, "text") != 0 green:strcmp(role, "text") == 0
		blue:strcmp(role, "second") == 0 alpha:1] retain];
	[NSApplication sharedApplication];
	[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
	NSWindow *window = [[NSWindow alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskBorderless
		backing:NSBackingStoreBuffered defer:NO];
	window.contentView = [[[Colours alloc] initWithFrame:NSZeroRect] autorelease];
	[window orderFrontRegardless];
	dispatch_source_t commands = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, 0, 0, dispatch_get_main_queue());
	dispatch_source_set_event_handler(commands, ^{
		char command;
		if (read(0, &command, 1) != 1)
			exit(0);
		switch (command) {
			case 'c':
			case 'd':
				ownColour = [[NSColor colorWithDeviceRed:command == 'c' green:1 blue:0 alpha:1] retain];
				[window.contentView setNeedsDisplay:YES];
				break;
			case 'g': {
				NSRect larger = window.frame;
				larger.size.width += 60;
				[window setFrame:larger display:YES];
				break;
			}
			case 'h': [window orderOut:nil]; break;
			case 's': [window orderFrontRegardless]; break;
			case 'o': [window setFrameOrigin:NSMakePoint(-2000, -2000)]; break;
			case 'b': [window setFrameOrigin:frame.origin]; break;
			case 'n': window.sharingType = NSWindowSharingNone; break;
		}
	});
	dispatch_resume(commands);
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
		printf("%ld\n", (long)window.windowNumber);
		fflush(stdout);
	});
	[NSApp run];
	return 0;
}

struct process {
	pid_t pid;
	int input;
	CGWindowID window;
};

static struct process start(const char *role)
{
	struct process result = {0};
	char path[PATH_MAX], line[32] = "";
	uint32_t size = sizeof(path);
	int input[2], output[2];
	posix_spawn_file_actions_t actions;

	_NSGetExecutablePath(path, &size);
	pipe(input);
	pipe(output);
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, input[0], 0);
	posix_spawn_file_actions_adddup2(&actions, output[1], 1);
	int all[] = { input[0], input[1], output[0], output[1] };
	for (int i = 0; i < 4; i++)
		posix_spawn_file_actions_addclose(&actions, all[i]);
	char *arguments[] = { path, "--child", (char *)role, NULL };
	posix_spawn(&result.pid, path, &actions, NULL, arguments, environ);
	posix_spawn_file_actions_destroy(&actions);
	close(input[0]);
	close(output[1]);
	result.input = input[1];
	FILE *file = fdopen(output[0], "r");
	fgets(line, sizeof(line), file);
	fclose(file);
	result.window = (CGWindowID)atoi(line);
	return result;
}

static void tell(struct process process, char command)
{
	write(process.input, &command, 1);
	usleep(700000);
}

static SCShareableContent *content(void)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block SCShareableContent *result = nil;
	[SCShareableContent getShareableContentWithCompletionHandler:^(SCShareableContent *found, NSError *error) {
		result = [found retain];
		dispatch_semaphore_signal(sem);
	}];
	dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
	return [result autorelease];
}

static SCWindow *windowOf(struct process process)
{
	for (SCWindow *window in content().windows)
		if (window.windowID == process.window && window.owningApplication.processID == process.pid)
			return window;
	return nil;
}

static CGFloat scale;

static SCStreamConfiguration *configuration(CGSize points)
{
	SCStreamConfiguration *config = [[[SCStreamConfiguration alloc] init] autorelease];
	config.width = points.width * scale;
	config.height = points.height * scale;
	config.pixelFormat = 'BGRA';
	config.showsCursor = NO;
	return config;
}

// A picture as rows of BGRA pixels
static NSData *pixels(CGImageRef image)
{
	size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
	NSMutableData *data = [NSMutableData dataWithLength:width * height * 4];
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(data.mutableBytes, width, height, 8, width * 4, space,
		(CGBitmapInfo)kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
	CGColorSpaceRelease(space);
	CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
	CGContextRelease(context);
	return data;
}

static NSData *samplePixels(CMSampleBufferRef sample)
{
	CVPixelBufferRef buffer = CMSampleBufferGetImageBuffer(sample);
	size_t width = CVPixelBufferGetWidth(buffer), height = CVPixelBufferGetHeight(buffer);
	NSMutableData *data = [NSMutableData dataWithLength:width * height * 4];
	CVPixelBufferLockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	for (size_t y = 0; y < height; y++)
		memcpy((char *)data.mutableBytes + y * width * 4,
			(char *)CVPixelBufferGetBaseAddress(buffer) + y * CVPixelBufferGetBytesPerRow(buffer), width * 4);
	CVPixelBufferUnlockBaseAddress(buffer, kCVPixelBufferLock_ReadOnly);
	return data;
}

// How many pixels have a colour (0xRRGGBB, opaque) exactly.
static size_t count(NSData *data, uint32_t colour)
{
	const uint32_t *pixel = data.bytes;
	size_t result = 0;
	for (size_t i = 0; i < data.length / 4; i++)
		result += pixel[i] == (0xff000000 | colour);
	return result;
}

static NSError *lastError;

static NSData *shot(SCContentFilter *filter, SCStreamConfiguration *config, NSString *name)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSData *result = nil, *sampled = nil;
	[SCScreenshotManager captureImageWithFilter:filter configuration:config completionHandler:^(CGImageRef image, NSError *error) {
		lastError = [error retain];
		if (image != NULL) {
			result = [pixels(image) retain];
			CHECK(CGImageGetWidth(image) == config.width && CGImageGetHeight(image) == config.height);
			if (getenv("SHOTS") != NULL) {
				NSBitmapImageRep *rep = [[[NSBitmapImageRep alloc] initWithCGImage:image] autorelease];
				[[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:
					[NSString stringWithFormat:@"%s/%@-%gx.png", getenv("SHOTS"), name, scale] atomically:NO];
			}
		}
		dispatch_semaphore_signal(sem);
	}];
	CHECK(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC)) == 0);
	[SCScreenshotManager captureSampleBufferWithFilter:filter configuration:config
		completionHandler:^(CMSampleBufferRef sample, NSError *error) {
		if (sample != NULL) {
			CHECK(CVPixelBufferGetPixelFormatType(CMSampleBufferGetImageBuffer(sample)) == 'BGRA');
			sampled = [samplePixels(sample) retain];
		}
		dispatch_semaphore_signal(sem);
	}];
	CHECK(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 20 * NSEC_PER_SEC)) == 0);
	CHECK(result == sampled || [result isEqualToData:sampled]);
	printf("%-28s %s", name.UTF8String, result == nil ? "no picture" : "picture");
	if (result != nil)
		printf(" green %zu blue %zu white %zu red %zu yellow %zu", count(result, 0x00ff00), count(result, 0x0000ff),
			count(result, 0xfefefe), count(result, 0xff0000), count(result, 0xffff00));
	else
		printf(" error %s %ld", lastError.domain.UTF8String, (long)lastError.code);
	printf("\n");
	return [result autorelease];
}

@interface Frames : NSObject <SCStreamOutput>
@property (retain) NSData *last;
@property int count, red, magenta;
@end

@implementation Frames
- (void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)sample ofType:(SCStreamOutputType)type
{
	@autoreleasepool {
		self.last = samplePixels(sample);
		self.count++;
		self.red += count(self.last, 0xff0000) > 0;
		self.magenta += count(self.last, 0xff00ff) > 0;
	}
}
@end

static SCStream *startStream(SCContentFilter *filter, SCStreamConfiguration *config, Frames *frames)
{
	SCStream *stream = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block BOOL started = NO;
	[stream addStreamOutput:frames type:SCStreamOutputTypeScreen sampleHandlerQueue:dispatch_queue_create("frames", NULL)
		error:NULL];
	[stream startCaptureWithCompletionHandler:^(NSError *error) {
		started = error == nil;
		dispatch_semaphore_signal(sem);
	}];
	dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
	CHECK(started);
	usleep(700000);
	return stream;
}

static void stopStream(SCStream *stream)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	[stream stopCaptureWithCompletionHandler:^(NSError *error) { dispatch_semaphore_signal(sem); }];
	dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC));
}

static void checkRefused(SCContentFilter *filter, SCStreamConfiguration *config, NSString *name)
{
	CHECK(shot(filter, config, name) == nil);
	CHECK([lastError.domain isEqualToString:SCStreamErrorDomain] && lastError.code == SCStreamErrorFailedToStart);
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc == 3 && strcmp(argv[1], "--child") == 0)
			return child(argv[2]);
		[NSApplication sharedApplication];
		setvbuf(stdout, NULL, _IONBF, 0);
		scale = [NSScreen mainScreen].backingScaleFactor;
		SCDisplay *display = content().displays.firstObject;
		struct process text = start("text");
		SCWindow *textWindow = windowOf(text);
		CHECK(textWindow != nil);
		CGRect frame = textWindow.frame;
		SCStreamConfiguration *small = configuration(frame.size), *whole = configuration(display.frame.size);
		SCContentFilter *all = [[[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[]] autorelease];
		size_t points = scale * scale;

		// The window as the screen shows it, while nothing covers it
		SCStreamConfiguration *part = configuration(frame.size);
		part.sourceRect = frame;
		NSData *reference = shot(all, part, @"uncovered on the screen");
		CHECK(argc == 2 || (count(reference, 0x00ff00) > 50000 * points && count(reference, 0x0000ff) > 50000 * points &&
			count(reference, 0xfefefe) > 500 * points));

		struct process cover = start("cover");
		SCWindow *coverWindow = windowOf(cover);
		CHECK(coverWindow != nil);
		SCContentFilter *single = [[[SCContentFilter alloc] initWithDesktopIndependentWindow:textWindow] autorelease];
		SCContentFilter *noWindow = [[[SCContentFilter alloc] initWithDisplay:display excludingWindows:@[ coverWindow ]] autorelease];
		SCContentFilter *noApplication = [[[SCContentFilter alloc] initWithDisplay:display
			excludingApplications:@[ coverWindow.owningApplication ] exceptingWindows:@[]] autorelease];
		SCContentFilter *exceptions = [[[SCContentFilter alloc] initWithDisplay:display
			excludingApplications:@[ coverWindow.owningApplication ] exceptingWindows:@[ coverWindow, textWindow ]] autorelease];
		// These are not captured yet, and must not show the rest of the display instead.
		checkRefused([[[SCContentFilter alloc] initWithDisplay:display includingApplications:@[ textWindow.owningApplication ]
			exceptingWindows:@[]] autorelease], whole, @"one application");
		checkRefused([[[SCContentFilter alloc] initWithDisplay:display includingWindows:@[ textWindow, coverWindow ]] autorelease],
			whole, @"two windows");
		checkRefused([[[SCContentFilter alloc] initWithDisplay:display includingWindows:@[ textWindow ]] autorelease], whole,
			@"one window of the display");
		checkRefused([[[SCContentFilter alloc] initWithDisplay:display includingWindows:@[]] autorelease], whole, @"no window");
		if (argc == 2) {
			checkRefused(single, small, @"single window");
			checkRefused(noWindow, whole, @"without a window");
			checkRefused(noApplication, whole, @"without an application");
		} else {
			NSData *covered = shot(all, part, @"covered on the screen");
			CHECK(count(covered, 0xff0000) > 0 && ![covered isEqualToData:reference]);
			// A process that does not run cannot draw its window, and the screen does not say whose pixels it shows there. The
			// window is in a picture only where a compositing window manager has its own pixels.
			kill(text.pid, SIGSTOP);
			NSData *stopped = shot(single, small, @"window of a stopped process");
			CHECK(stopped == nil ? lastError.code == SCStreamErrorFailedToStart : [stopped isEqualToData:reference]);
			stopped = shot(noWindow, part, @"without a window, stopped");
			CHECK(stopped != nil && count(stopped, 0xff0000) == 0);
			CHECK(count(stopped, 0x00ff00) == 0 || [stopped isEqualToData:reference]);
			kill(text.pid, SIGCONT);
			CHECK([shot(single, small, @"single window") isEqualToData:reference]);
			CHECK([shot(noWindow, part, @"without a window, part") isEqualToData:reference]);
			CHECK([shot(noApplication, part, @"without an application, part") isEqualToData:reference]);
			NSData *data = shot(noWindow, whole, @"without a window");
			CHECK(count(data, 0xff0000) == 0 && count(data, 0x00ff00) == count(reference, 0x00ff00));
			CHECK([shot(noApplication, whole, @"without an application") isEqualToData:data]);
			data = shot(exceptions, whole, @"exceptions");
			CHECK(count(data, 0xff0000) == 100000 * points && count(data, 0x00ff00) == 0);

			Frames *window = [[Frames alloc] init], *screen = [[Frames alloc] init];
			SCStream *windowStream = startStream(single, small, window), *screenStream = startStream(noApplication, part, screen);
			CHECK([window.last isEqualToData:reference] && [screen.last isEqualToData:reference]);
			tell(cover, 'h');
			tell(cover, 's');
			tell(cover, 'g');
			CHECK([window.last isEqualToData:reference] && [screen.last isEqualToData:reference]);
			tell(text, 'c');
			CHECK(count(window.last, 0xffff00) == count(reference, 0x00ff00) && count(window.last, 0x00ff00) == 0);
			CHECK([screen.last isEqualToData:window.last]);
			struct process second = start("second"); // the same in magenta
			usleep(500000);
			CHECK(count(screen.last, 0xff00ff) == count(reference, 0x00ff00));
			tell(second, 'g');
			tell(second, 'h');
			tell(second, 's');
			kill(second.pid, SIGKILL);
			waitpid(second.pid, NULL, 0);
			usleep(700000);
			CHECK([screen.last isEqualToData:window.last]);
			printf("frames of the window %d, with the cover %d; of the display %d, with the cover %d\n", window.count,
				window.red, screen.count, screen.red);
			CHECK(window.red == 0 && window.magenta == 0 && screen.red == 0);

			tell(text, 'o');
			CHECK([shot([[[SCContentFilter alloc] initWithDesktopIndependentWindow:windowOf(text)] autorelease], small,
				@"off the screen") isEqualToData:window.last]);
			tell(text, 'b');
			int before = window.count;
			tell(text, 'h');
			checkRefused(single, small, @"hidden");
			CHECK(window.count == before);
			tell(text, 's');
			tell(text, 'd');
			CHECK(window.count > before && count(window.last, 0x00ff00) == count(reference, 0x00ff00));
			CHECK(window.red == 0 && window.magenta == 0);
			stopStream(windowStream);
			stopStream(screenStream);

			tell(text, 'n');
			checkRefused(single, small, @"window that is not shared");
			data = shot(noWindow, whole, @"without the one not shared");
			CHECK(data != nil && count(data, 0x00ff00) == 0 && count(data, 0xff0000) == 0);
			data = shot(all, whole, @"all but the one not shared");
			CHECK(count(data, 0x00ff00) == 0 && count(data, 0xff0000) > 0);
		}
		kill(text.pid, SIGKILL);
		kill(cover.pid, SIGKILL);
		waitpid(text.pid, NULL, 0);
		waitpid(cover.pid, NULL, 0);
		printf(failures ? "FAILED\n" : "PASSED\n");
	}
	return failures != 0;
}
