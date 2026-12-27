// Copyright (C) 2026 Darling contributors
//
// What SCShareableContent says about applications and windows: the display name and bundle identifier of another
// application and of the caller, one SCRunningApplication for each application that has a window (a caller without
// one is not listed), isOnScreen for a shown and a hidden window whatever was asked for, and isActive only while a
// stream captures the window. The last part needs a window system that lets the screen be read, and is left out
// elsewhere. Needs an X11 display: a Wayland client does not see the windows of other processes.
//
// The program makes two throw-away application bundles from its own executable, runs one with a shown and a hidden
// window, and the other as the one that asks.
#import <Cocoa/Cocoa.h>
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

static NSWindow *makeWindow(CGFloat x, NSString *title)
{
	NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(x, 200, 200, 100)
		styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
	window.title = title;
	[window orderFrontRegardless];
	return window;
}

static void run(NSTimeInterval seconds)
{
	NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
	while (end.timeIntervalSinceNow > 0) {
		NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:end inMode:NSDefaultRunLoopMode dequeue:YES];
		if (event)
			[NSApp sendEvent:event];
	}
}

static void wait10(dispatch_semaphore_t sem)
{
	CHECK(dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC)) == 0);
}

typedef enum { Everything, OnScreenOnly, CurrentProcess } Which;

static SCShareableContent *shareableContent(Which which)
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block SCShareableContent *content = nil;
	void (^handler)(SCShareableContent *, NSError *) = ^(SCShareableContent *c, NSError *e) {
		content = [c retain];
		dispatch_semaphore_signal(sem);
	};
	if (which == CurrentProcess)
		[SCShareableContent getCurrentProcessShareableContentWithCompletionHandler:handler];
	else
		[SCShareableContent getShareableContentExcludingDesktopWindows:NO onScreenWindowsOnly:which == OnScreenOnly
			completionHandler:handler];
	wait10(sem);
	CHECK(content != nil);
	return [content autorelease];
}

static SCRunningApplication *applicationOf(SCShareableContent *content, pid_t pid)
{
	SCRunningApplication *found = nil;
	for (SCRunningApplication *application in content.applications) {
		if (application.processID != pid)
			continue;
		CHECK(found == nil);
		found = application;
	}
	return found;
}

static SCWindow *windowOf(SCShareableContent *content, NSInteger number, pid_t pid)
{
	for (SCWindow *window in content.windows)
		if (window.windowID == (CGWindowID)number && window.owningApplication.processID == pid)
			return window;
	return nil;
}

// "<pid> <shown window> <hidden window>" of the other application on its standard output.
static int runOwner(void)
{
	NSWindow *shown = makeWindow(100, @"shown"), *hidden = makeWindow(400, @"hidden");
	run(0.5);
	[hidden orderOut:nil];
	run(0.5);
	printf("%d %ld %ld\n", getpid(), (long)shown.windowNumber, (long)hidden.windowNumber);
	fflush(stdout);
	run(60);
	return 0;
}

static void checkActive(SCWindow *window)
{
	SCContentFilter *filter = [[SCContentFilter alloc] initWithDesktopIndependentWindow:window];
	SCStreamConfiguration *config = [[SCStreamConfiguration alloc] init];
	SCStream *streams[2];
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block NSError *startError = nil;
	pid_t pid = window.owningApplication.processID;

	CHECK(![window isActive]);
	for (int i = 0; i < 2; i++) {
		streams[i] = [[SCStream alloc] initWithFilter:filter configuration:config delegate:nil];
		[streams[i] startCaptureWithCompletionHandler:^(NSError *e) {
			if (e != nil)
				startError = [e retain];
			dispatch_semaphore_signal(sem);
		}];
		wait10(sem);
	}
	if (startError != nil) {
		printf("SKIP isActive: no capture here (%ld)\n", (long)startError.code);
		CHECK(![windowOf(shareableContent(Everything), window.windowID, pid) isActive]);
		return;
	}
	for (int running = 2; running >= 0; running--) {
		SCWindow *now = windowOf(shareableContent(Everything), window.windowID, pid);
		CHECK(now != nil && [now isActive] == (running > 0));
		if (running == 0)
			break;
		[streams[running - 1] stopCaptureWithCompletionHandler:^(NSError *e) { dispatch_semaphore_signal(sem); }];
		wait10(sem);
	}
	puts("isActive checked");
}

static int runCaller(pid_t owner, NSInteger shown, NSInteger hidden)
{
	SCShareableContent *content = shareableContent(Everything);
	SCRunningApplication *application = applicationOf(content, owner);

	printf("other application: '%s' '%s'\n", application.applicationName.UTF8String, application.bundleIdentifier.UTF8String);
	CHECK([application.applicationName isEqualToString:@"Window Owner"]);
	CHECK([application.bundleIdentifier isEqualToString:@"org.darlinghq.test.sck.owner"]);
	CHECK(windowOf(content, shown, owner).owningApplication == application);
	CHECK([windowOf(content, shown, owner) isOnScreen]);
	CHECK(windowOf(content, hidden, owner) != nil);
	CHECK(![windowOf(content, hidden, owner) isOnScreen]);
	content = shareableContent(OnScreenOnly);
	CHECK([windowOf(content, shown, owner) isOnScreen]);
	CHECK(windowOf(content, hidden, owner) == nil);

	// The caller: not an owner of shareable content until it has a window.
	CHECK(applicationOf(content, getpid()) == nil);
	CHECK(shareableContent(CurrentProcess).applications.count == 0);
	NSWindow *window = makeWindow(700, @"caller");
	run(0.5);
	for (Which which = Everything; which <= CurrentProcess; which++) {
		content = shareableContent(which);
		application = applicationOf(content, getpid());
		printf("caller: '%s' '%s'\n", application.applicationName.UTF8String, application.bundleIdentifier.UTF8String);
		CHECK([application.applicationName isEqualToString:@"Content Caller"]);
		CHECK([application.bundleIdentifier isEqualToString:NSBundle.mainBundle.bundleIdentifier]);
		CHECK([windowOf(content, window.windowNumber, getpid()) isOnScreen]);
	}
	CHECK(content.applications.count == 1);

	checkActive(windowOf(shareableContent(Everything), shown, owner));
	return failures != 0;
}

// Makes the bundle and runs it with the arguments, its standard output on the descriptor.
static pid_t launch(NSString *directory, NSString *name, NSString *displayName, char *const arguments[], int output)
{
	char path[4096];
	uint32_t size = sizeof(path);
	NSFileManager *files = [NSFileManager defaultManager];
	NSString *contents = [directory stringByAppendingFormat:@"/%@.app/Contents", name];
	NSString *executable = [contents stringByAppendingFormat:@"/MacOS/%@", name];
	NSDictionary *info = @{ @"CFBundleExecutable": name, @"CFBundlePackageType": @"APPL", @"CFBundleName": name,
		@"CFBundleDisplayName": displayName, @"CFBundleIdentifier": [@"org.darlinghq.test.sck." stringByAppendingString:name] };

	_NSGetExecutablePath(path, &size);
	[files createDirectoryAtPath:[contents stringByAppendingPathComponent:@"MacOS"] withIntermediateDirectories:YES
		attributes:nil error:NULL];
	[info writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
	CHECK([files copyItemAtPath:@(path) toPath:executable error:NULL]);

	posix_spawn_file_actions_t actions;
	pid_t pid = -1;
	posix_spawn_file_actions_init(&actions);
	posix_spawn_file_actions_adddup2(&actions, output, STDOUT_FILENO);
	CHECK(posix_spawn(&pid, executable.fileSystemRepresentation, &actions, NULL, arguments, environ) == 0);
	posix_spawn_file_actions_destroy(&actions);
	return pid;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	@autoreleasepool {
		if (argc > 1) {
			[NSApplication sharedApplication];
			[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
			return argc == 2 ? runOwner() : runCaller(atoi(argv[1]), atoi(argv[2]), atoi(argv[3]));
		}
		if (getenv("DISPLAY") == NULL) {
			puts("SKIP: no X11 display");
			return 77;
		}
		setenv("DARLING_APPKIT_BACKEND", "x11", 1);

		NSString *directory = [NSTemporaryDirectory() stringByAppendingFormat:@"sck-content-%d", getpid()];
		int fds[2], status = -1;
		char line[100] = "", shown[20], hidden[20], pid[20];
		pipe(fds);
		pid_t owner = launch(directory, @"owner", @"Window Owner", (char *[]) { "owner", "owner", NULL }, fds[1]);
		read(fds[0], line, sizeof(line) - 1);
		CHECK(sscanf(line, "%19s %19s %19s", pid, shown, hidden) == 3);
		if (failures == 0) {
			pid_t caller = launch(directory, @"caller", @"Content Caller", (char *[]) { "caller", pid, shown, hidden, NULL },
				STDOUT_FILENO);
			waitpid(caller, &status, 0);
			CHECK(status == 0);
		}
		kill(owner, SIGKILL);
		waitpid(owner, &status, 0);
		[[NSFileManager defaultManager] removeItemAtPath:directory error:NULL];
	}
	puts(failures ? "FAILED" : "OK");
	return failures != 0;
}
