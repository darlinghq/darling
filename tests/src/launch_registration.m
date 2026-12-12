// Copyright (C) 2026 Lubos Dolezel
//
// An application's declarations get into the LaunchServices database when it is launched, also
// from a directory LaunchServices does not watch, as observed on macOS 26.7.3 (black-box, tier 2):
//   - opened through LaunchServices (LSOpenCFURLRef, open(1)): registered before it starts;
//   - its executable run directly: registered when it creates NSApp (+[NSApplication
//     sharedApplication]); a program that never creates NSApp is not registered.
// Registration is observed through NSURLIsPackageKey in another process (this one) for a directory
// whose extension the application's Info.plist exports as a type conforming to com.apple.package.
// Covers the QUIRK comments in LaunchServices' launch path and in NSApplication's -init.
//
// The program builds throw-away app bundles from its own executable, with a new extension each
// run (the database keeps old registrations). AppKit needs a display (X11 or Wayland). Run with no
// arguments; build for x86_64 and i386.
#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#include <mach-o/dyld.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

#define ID_PREFIX @"org.darlinghq.test.launchreg."
#define SAMPLE_KEY @"DarlingTestSampleDirectory"

static int failures;
#define CHECK(cond, what) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, what); failures++; } \
	else printf("ok   %s\n", what); } while (0)

static NSString *LogPath(NSString *bundleID)
{
	// Not per user: LaunchServices starts applications through launchd.
	return [NSString stringWithFormat:@"/tmp/%@.log", bundleID];
}

static void AppendLog(NSString *bundleID, NSString *line)
{
	FILE *f = fopen([LogPath(bundleID) fileSystemRepresentation], "a");
	if (f) {
		fprintf(f, "%s\n", [line UTF8String]);
		fclose(f);
	}
}

static BOOL IsPackage(NSString *path)
{
	NSURL *url = [NSURL fileURLWithPath:path isDirectory:YES];
	NSNumber *value = nil;
	return [url getResourceValue:&value forKey:NSURLIsPackageKey error:NULL] && [value boolValue];
}

// Another process sees a new registration after a moment (on macOS too): asks for up to 5 seconds.
static BOOL BecomesPackage(NSString *path)
{
	for (int i = 0; i < 50; i++) {
		if (IsPackage(path))
			return YES;
		usleep(100000);
	}
	return NO;
}

// ---- application side ----

static int RunApp(NSString *bundleID)
{
	NSString *sample = [[NSBundle mainBundle] objectForInfoDictionaryKey:SAMPLE_KEY];
	if ([bundleID rangeOfString:@".appkit."].location != NSNotFound) {
		[NSApplication sharedApplication];
		AppendLog(bundleID, [NSString stringWithFormat:@"after sharedApplication %d", IsPackage(sample)]);
	}
	AppendLog(bundleID, @"done");
	return 0;
}

// ---- driver side ----

static NSString *ReadLog(NSString *bundleID)
{
	NSString *s = [NSString stringWithContentsOfFile:LogPath(bundleID) encoding:NSUTF8StringEncoding error:NULL];
	return s ? s : @"";
}

static BOOL WaitForDone(NSString *bundleID, int seconds)
{
	for (int i = 0; i < seconds * 10; i++) {
		if ([ReadLog(bundleID) rangeOfString:@"done\n"].location != NSNotFound)
			return YES;
		usleep(100000);
	}
	return NO;
}

// An application bundle with this program as its executable, exporting a package type with the extension.
static NSString *MakeBundle(NSString *root, NSString *bundleID, NSString *extension, NSString *sample, NSString *exe)
{
	NSFileManager *fm = [NSFileManager defaultManager];
	NSString *app = [root stringByAppendingPathComponent:[bundleID stringByAppendingString:@".app"]];
	NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	[fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
	[fm copyItemAtPath:exe toPath:[macos stringByAppendingPathComponent:@"launchreg"] error:NULL];

	NSDictionary *tags = [NSDictionary dictionaryWithObject:[NSArray arrayWithObject:extension]
		forKey:@"public.filename-extension"];
	NSDictionary *type = [NSDictionary dictionaryWithObjectsAndKeys:
		[bundleID stringByAppendingString:@".package"], @"UTTypeIdentifier",
		[NSArray arrayWithObject:@"com.apple.package"], @"UTTypeConformsTo",
		@"Test package", @"UTTypeDescription",
		tags, @"UTTypeTagSpecification", nil];
	NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
		bundleID, @"CFBundleIdentifier",
		@"launchreg", @"CFBundleName",
		@"launchreg", @"CFBundleExecutable",
		@"APPL", @"CFBundlePackageType",
		@"1", @"CFBundleVersion",
		[NSNumber numberWithBool:YES], @"LSUIElement",
		[NSArray arrayWithObject:type], @"UTExportedTypeDeclarations",
		sample, SAMPLE_KEY, nil];
	[info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];
	return app;
}

static void RunDirectly(NSString *app)
{
	NSString *exe = [app stringByAppendingPathComponent:@"Contents/MacOS/launchreg"];
	char *argv[] = { (char *) [exe fileSystemRepresentation], NULL };
	pid_t pid;
	int status;
	if (posix_spawn(&pid, argv[0], NULL, NULL, argv, environ) == 0)
		waitpid(pid, &status, 0);
}

static OSStatus OpenThroughLaunchServices(NSString *app)
{
	return LSOpenCFURLRef((CFURLRef) [NSURL fileURLWithPath:app isDirectory:YES], NULL);
}

enum { DIRECT, OPENED };

static void Scenario(NSString *root, NSString *exe, NSString *kind, int how, BOOL expectRegistered)
{
	NSString *extension = [NSString stringWithFormat:@"lr%08x", arc4random()];
	NSString *bundleID = [NSString stringWithFormat:@"%@%@.%@", ID_PREFIX, kind, extension];
	NSString *sample = [root stringByAppendingPathComponent:[@"sample." stringByAppendingString:extension]];
	NSString *label = [NSString stringWithFormat:@"%@ %@", kind, how == DIRECT ? @"run directly" : @"opened"];
	char what[256];

	[[NSFileManager defaultManager] createDirectoryAtPath:sample withIntermediateDirectories:YES attributes:nil error:NULL];
	unlink([LogPath(bundleID) fileSystemRepresentation]);
	NSString *app = MakeBundle(root, bundleID, extension, sample, exe);

	snprintf(what, sizeof what, "%s: not a package before the launch", [label UTF8String]);
	CHECK(!IsPackage(sample), what);

	if (how == DIRECT)
		RunDirectly(app);
	else {
		OSStatus st = OpenThroughLaunchServices(app);
		snprintf(what, sizeof what, "%s: LSOpenCFURLRef succeeds", [label UTF8String]);
		CHECK(st == noErr, what);
	}
	snprintf(what, sizeof what, "%s: the application ran", [label UTF8String]);
	CHECK(WaitForDone(bundleID, 30), what);

	if ([kind isEqualToString:@"appkit"]) {
		snprintf(what, sizeof what, "%s: a package in the application after +sharedApplication", [label UTF8String]);
		CHECK([ReadLog(bundleID) rangeOfString:@"after sharedApplication 1\n"].location != NSNotFound, what);
	}
	snprintf(what, sizeof what, expectRegistered ? "%s: a package in another process afterwards"
		: "%s: still not a package in another process afterwards", [label UTF8String]);
	CHECK(BecomesPackage(sample) == expectRegistered, what);

	unlink([LogPath(bundleID) fileSystemRepresentation]);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSString *bundleID = [[NSBundle mainBundle] bundleIdentifier];
	if ([bundleID hasPrefix:ID_PREFIX]) {
		int rc = RunApp(bundleID);
		[pool drain];
		return rc;
	}

	char path[4096];
	uint32_t len = sizeof(path);
	_NSGetExecutablePath(path, &len);
	NSString *exe = [[NSString stringWithUTF8String:path] stringByResolvingSymlinksInPath];
	char tmpl[] = "/tmp/launchreg.XXXXXX";
	NSString *root = [NSString stringWithUTF8String:mkdtemp(tmpl)];
	chmod(tmpl, 0755);

	Scenario(root, exe, @"plain", DIRECT, NO);
	Scenario(root, exe, @"plain", OPENED, YES);
	Scenario(root, exe, @"appkit", DIRECT, YES);

	[[NSFileManager defaultManager] removeItemAtPath:root error:NULL];
	printf(failures ? "FAILED (%d)\n" : "PASS\n", failures);
	[pool drain];
	return failures != 0;
}
