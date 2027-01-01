// CFLAGS: -framework AppKit -framework ApplicationServices
//
// Copyright (C) 2026 Darling contributors
//
// AXUIElementCopyElementAtPosition with the system-wide element asks the application that has the frontmost window at
// the point. The program starts itself as two applications with a window each, the second over the first.
// macOS refuses this without the user's permission; the test says so there and ends.
// On Wayland no program knows which window of another program is in front. If the window list does not have the second
// window before the first, the point that is in both is not checked, and the test says so. If the list does not have
// the windows of other processes at all, nothing can be checked.
// Prints OK, or one line per failure with a non-zero exit status.

#import <AppKit/AppKit.h>
#import <ApplicationServices/ApplicationServices.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>

extern char **environ;
static int failures;

@interface TestApplication : NSApplication
@end

@implementation TestApplication
// The application itself for every point: which element it is does not matter here
- (id) accessibilityHitTest: (NSPoint) point
{
	return self;
}

- (id) accessibilityAttributeValue: (NSString *) attribute
{
	if ([attribute isEqualToString: @"TestFrame"])
		return [NSValue valueWithRect: [[[self windows] objectAtIndex: 0] frame]];
	return [super accessibilityAttributeValue: attribute];
}
@end

static int serve(CGFloat x)
{
	[TestApplication sharedApplication];
	NSWindow *window = [[NSWindow alloc] initWithContentRect: NSMakeRect(x, 200, 200, 100)
		styleMask: NSWindowStyleMaskBorderless backing: NSBackingStoreBuffered defer: NO];
	[window orderFront: nil];
	alarm(60);
	[NSApp run];
	return 0;
}

static pid_t start(char *path, char *x, CGRect *frame)
{
	char *arguments[] = { path, x, NULL };
	pid_t pid;
	CFTypeRef value = NULL;
	AXError error = kAXErrorCannotComplete;

	if (posix_spawn(&pid, path, NULL, NULL, arguments, environ) != 0) {
		printf("FAIL: an application does not start\n");
		exit(1);
	}
	AXUIElementRef app = AXUIElementCreateApplication(pid);
	for (int i = 0; i < 300 && error == kAXErrorCannotComplete; i++) {
		usleep(100000);
		error = AXUIElementCopyAttributeValue(app, CFSTR("TestFrame"), &value);
	}
	CFRelease(app);
	if (error != kAXErrorSuccess) {
		kill(pid, SIGKILL);
		if (error == kAXErrorAPIDisabled) {
			printf("SKIP: this system needs the user's permission for requests to other processes\n");
			exit(0);
		}
		printf("FAIL: an application does not answer: error %d\n", (int) error);
		exit(1);
	}
	AXValueGetValue(value, kAXValueCGRectType, frame);
	CFRelease(value);
	return pid;
}

// expected: the process, or 0 for none
static void expectProcess(const char *what, CGFloat x, CGFloat y, pid_t expected)
{
	AXUIElementRef systemWide = AXUIElementCreateSystemWide(), element = NULL;
	const AXError error = AXUIElementCopyElementAtPosition(systemWide, x, y, &element);
	pid_t pid = 0;

	if (error == kAXErrorSuccess)
		AXUIElementGetPid(element, &pid);
	if (error != (expected != 0 ? kAXErrorSuccess : kAXErrorNoValue) || pid != expected) {
		printf("FAIL: %s: error %d, process %d, not %d\n", what, (int) error, pid, expected);
		failures++;
	}
	if (element != NULL)
		CFRelease(element);
	CFRelease(systemWide);
}

// The place of the process's window in the window list, or -1
static int placeInList(pid_t pid)
{
	NSArray *windows = [(NSArray *) CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID) autorelease];
	for (NSUInteger i = 0; i < [windows count]; i++)
		if ([[[windows objectAtIndex: i] objectForKey: (NSString *) kCGWindowOwnerPID] intValue] == pid)
			return (int) i;
	return -1;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	@autoreleasepool {
		if (argc > 1)
			return serve(atoi(argv[1]));

		char path[4096];
		uint32_t size = sizeof path;
		CGRect lower, upper;
		_NSGetExecutablePath(path, &size);
		const pid_t first = start(path, "200", &lower), second = start(path, "300", &upper);
		usleep(500000);

		const int firstPlace = placeInList(first), secondPlace = placeInList(second);
		if (firstPlace < 0 || secondPlace < 0) {
			printf("SKIP: the display server does not list the windows of other processes\n");
			kill(first, SIGKILL);
			kill(second, SIGKILL);
			return 0;
		}

		expectProcess("only the lower window", lower.origin.x + 10, lower.origin.y + 50, first);
		if (secondPlace > firstPlace)
			printf("SKIP: both windows: the display server does not tell which one is in front\n");
		else
			expectProcess("both windows", CGRectGetMaxX(lower) - 10, upper.origin.y + 50, second);
		expectProcess("only the upper window", CGRectGetMaxX(upper) - 10, upper.origin.y + 50, second);
		expectProcess("no window", -30000, -30000, 0);
		kill(second, SIGKILL);
		usleep(500000);
		expectProcess("the upper application has ended", CGRectGetMaxX(lower) - 10, lower.origin.y + 50, first);
		kill(first, SIGKILL);
		if (failures == 0)
			printf("OK\n");
	}
	return failures != 0;
}
