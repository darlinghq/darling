// Copyright (C) 2026 Darling contributors
// launchservices-initial-event: the initial event of LSApplicationParameters, given to LSOpenApplication and
// LSOpenURLsWithRole, is the first event a launched AppKit application gets. A reopen event comes instead of an
// open-application event, not after one, and is handled before applicationDidFinishLaunching:, which follows within
// 3 s and is told that this was no default launch. With LSOpenURLsWithRole the documents come after it, and an
// application that is running gets both as well.
// The program copies its own executable into a throw-away application bundle without a Dock icon, which records what it
// receives in log.txt next to the bundle. Run with no arguments. Prints "FAIL: ..." for each check that does not hold
// and exits 1 if any did. Link with -framework AppKit -framework CoreServices. Also passes on macOS 26.7.3.
#import <AppKit/AppKit.h>
#include <CoreServices/CoreServices.h>
#include <mach-o/dyld.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

static void record(NSString *line)
{
	NSString *directory = [[[NSBundle mainBundle] bundlePath] stringByDeletingLastPathComponent];
	FILE *file = fopen([[directory stringByAppendingPathComponent:@"log.txt"] fileSystemRepresentation], "a");

	fprintf(file, "%s\n", [line UTF8String]);
	fclose(file);
}

// Sees every event that arrives, whoever handles it. Documents are recorded when the delegate gets them.
static OSErr receive(const AppleEvent *received, AppleEvent *reply, SRefCon refcon)
{
	AEEventID eventID = 0;
	DescType type;
	Size size;
	char text[32] = "";

	AEGetAttributePtr(received, keyEventIDAttr, typeType, &type, &eventID, sizeof(eventID), &size);
	if (eventID == kAEOpenDocuments)
		return errAEEventNotHandled;
	if (eventID == kAEReopenApplication)
		AEGetParamPtr(received, keyDirectObject, typeUTF8Text, &type, text, sizeof(text) - 1, &size);
	record(eventID == kAEReopenApplication ? [NSString stringWithFormat:@"reopen %s", text]
		: eventID == kAEOpenApplication ? @"open" : @"other");
	return errAEEventNotHandled;
}

@interface Recorder : NSObject <NSApplicationDelegate>
{
	CFAbsoluteTime start;
}
@end

@implementation Recorder
- (void)applicationWillFinishLaunching:(NSNotification *)n
{
	start = CFAbsoluteTimeGetCurrent();
	record([NSString stringWithFormat:@"will-finish %d", (int) getpid()]);
}
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible
{
	record(@"should-handle-reopen");
	return NO;
}
- (BOOL)applicationShouldOpenUntitledFile:(NSApplication *)app
{
	record(@"untitled");
	return NO;
}
- (void)application:(NSApplication *)app openURLs:(NSArray<NSURL *> *)urls
{
	record(@"documents");
}
- (void)applicationDidFinishLaunching:(NSNotification *)n
{
	record([NSString stringWithFormat:@"did-finish default=%d late=%d",
		[[[n userInfo] objectForKey:NSApplicationLaunchIsDefaultLaunchKey] boolValue],
		CFAbsoluteTimeGetCurrent() - start > 3]);
}
@end

static OSStatus openWithEvent(NSString *app, NSString *text, NSArray *urls)
{
	NSAppleEventDescriptor *event = [NSAppleEventDescriptor appleEventWithEventClass:kCoreEventClass
		eventID:kAEReopenApplication targetDescriptor:nil returnID:kAutoGenerateReturnID transactionID:kAnyTransactionID];
	FSRef ref;

	[event setParamDescriptor:[NSAppleEventDescriptor descriptorWithString:text] forKeyword:keyDirectObject];
	FSPathMakeRef((const UInt8 *)[app fileSystemRepresentation], &ref, NULL);
	LSApplicationParameters params = { .flags = kLSLaunchDontSwitch | kLSLaunchDontAddToRecents, .application = &ref,
		.initialEvent = (AppleEvent *)[event aeDesc] };
	return urls != nil ? LSOpenURLsWithRole((CFArrayRef)urls, kLSRolesAll, NULL, &params, NULL, 0)
		: LSOpenApplication(&params, NULL);
}

// Compares the log, once it did not change for a second, without the process ID; the log starts anew
static pid_t expectLog(NSString *log, NSString *expected, const char *what)
{
	NSString *text = nil, *last = nil;
	pid_t pid = 0;

	for (int i = 0; i < 12 && (text == nil || ![text isEqualToString:last]); i++)
	{
		last = text;
		usleep(1000000);
		text = [NSString stringWithContentsOfFile:log encoding:NSUTF8StringEncoding error:NULL];
	}
	if ([text hasPrefix:@"will-finish "])
	{
		pid = [[text substringFromIndex:12] intValue];
		text = [@"will-finish" stringByAppendingString:[text substringFromIndex:[text rangeOfString:@"\n"].location]];
	}
	if (![text isEqualToString:expected])
	{
		printf("FAIL: %s: got\n%s\nexpected\n%s\n", what, [text UTF8String], [expected UTF8String]);
		failures++;
	}
	[[NSFileManager defaultManager] removeItemAtPath:log error:NULL];
	return pid;
}

int main(void)
{
	@autoreleasepool
	{
		if ([[[NSBundle mainBundle] bundlePath] hasSuffix:@".app"])
		{
			alarm(20);
			AEInstallSpecialHandler(keyPreDispatch, receive, false);
			[[NSApplication sharedApplication] setDelegate:[[Recorder alloc] init]];
			[NSApp run];
			return 0;
		}

		char path[PATH_MAX], executable[PATH_MAX];
		uint32_t size = sizeof(executable);
		const char *temporary = getenv("TMPDIR");
		snprintf(path, sizeof(path), "%s/initial-event.XXXXXX", temporary ? temporary : "/tmp");
		if (_NSGetExecutablePath(executable, &size) != 0 || mkdtemp(path) == NULL)
			return 2;
		NSFileManager *fm = [NSFileManager defaultManager];
		NSString *dir = [NSString stringWithUTF8String:path];
		NSString *log = [dir stringByAppendingPathComponent:@"log.txt"];
		NSString *document = [dir stringByAppendingPathComponent:@"document.txt"];
		NSArray *urls = [NSArray arrayWithObject:[NSURL fileURLWithPath:document]];
		NSString *apps[2];
		pid_t pids[2];

		[@"x" writeToFile:document atomically:YES encoding:NSUTF8StringEncoding error:NULL];
		for (int i = 0; i < 2; i++)
		{
			apps[i] = [dir stringByAppendingPathComponent:[NSString stringWithFormat:@"Initial%d.app", i]];
			NSString *contents = [apps[i] stringByAppendingPathComponent:@"Contents"];
			[fm createDirectoryAtPath:[contents stringByAppendingPathComponent:@"MacOS"] withIntermediateDirectories:YES
				attributes:nil error:NULL];
			[fm copyItemAtPath:[NSString stringWithUTF8String:executable]
				toPath:[contents stringByAppendingPathComponent:@"MacOS/Initial"] error:NULL];
			[[NSDictionary dictionaryWithObjectsAndKeys:@"Initial", @"CFBundleExecutable", @"APPL", @"CFBundlePackageType",
				[NSString stringWithFormat:@"org.darlinghq.test.initial-event.%d", i], @"CFBundleIdentifier",
				[NSNumber numberWithBool:YES], @"LSUIElement", nil]
				writeToFile:[contents stringByAppendingPathComponent:@"Info.plist"] atomically:YES];
		}

		NSString *launch = @"will-finish\nreopen first\nshould-handle-reopen\ndid-finish default=0 late=0\n";
		if (openWithEvent(apps[0], @"first", nil) != noErr)
			failures++, printf("FAIL: LSOpenApplication failed\n");
		pids[0] = expectLog(log, launch, "LSOpenApplication");
		if (openWithEvent(apps[1], @"first", urls) != noErr)
			failures++, printf("FAIL: LSOpenURLsWithRole failed\n");
		pids[1] = expectLog(log, [launch stringByAppendingString:@"documents\n"], "LSOpenURLsWithRole");
		if (openWithEvent(apps[1], @"second", urls) != noErr)
			failures++, printf("FAIL: LSOpenURLsWithRole failed for a running application\n");
		expectLog(log, @"reopen second\nshould-handle-reopen\ndocuments\n", "LSOpenURLsWithRole, running");

		for (int i = 0; i < 2; i++)
			if (pids[i] > 0)
				kill(pids[i], SIGKILL);
		[fm removeItemAtPath:dir error:NULL];
	}
	if (failures == 0)
		printf("PASS\n");
	return failures != 0;
}
