// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices: a program that was never registered still knows the types its own Info.plist
// declares. A directory named for an extension that the program exports as a type conforming to
// com.apple.package is a package AND has that type as its type identifier, not public.folder or a
// dynamic identifier. Declaration order, exported before imported, conformance down into the registry,
// and the registry first for a known extension are covered too. The program is an application bundle built from this executable and run
// directly, so nothing registers it. The parent process, whose bundle declares nothing, must not
// see the type. Run with no arguments; the child is the same executable with "child" and the
// directory path.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <signal.h>
#include <unistd.h>

extern char **environ;

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); failures++; } else printf("PASS %s\n", #cond); } while (0)

// Progress markers and a watchdog: a hang in a LaunchServices call ends as a FAIL line naming the last marker.
static const char *volatile lastMarker = "start";
static void Mark(const char *marker)
{
	lastMarker = marker;
	printf("MARK %s\n", marker);
}
static void TimedOut(int sig)
{
	static const char prefix[] = "FAIL: timed out after ";
	write(1, prefix, sizeof prefix - 1);
	write(1, (const char *) lastMarker, strlen((const char *) lastMarker));
	write(1, "\n", 1);
	_exit(1);
}

#define EXT @"darlingmbpkg"
#define TYPE @"org.darlinghq.test.MainBundlePackage"
#define TYPE_SECOND @"org.darlinghq.test.mainbundlepackage.second"
#define TYPE_CHILD @"org.darlinghq.test.mainbundlepackage.child"
#define EXT_CHILD @"darlingmbchild"
#define EXT_ARRAY @"darlingmbarray"
#define TYPE_ARRAY @"org.darlinghq.test.mainbundlearray"
#define EXT_KNOWN @"txt"
#define TYPE_KNOWN_OVERRIDE @"org.darlinghq.test.mainbundletxt"

// TYPE, TYPE_SECOND and six more for EXT, so that no hash order of the declarations gives this one by chance.
static NSArray *ExpectedOrder(void)
{
	NSMutableArray *order = [NSMutableArray arrayWithObjects:TYPE, TYPE_SECOND, nil];
	for (int i = 0; i < 6; i++)
		[order addObject:[NSString stringWithFormat:@"org.darlinghq.test.mainbundlepackage.more%d", i]];
	return order;
}

static NSString *Preferred(NSString *extension, NSString *conformingTo)
{
	CFStringRef type = UTTypeCreatePreferredIdentifierForTag(kUTTagClassFilenameExtension, (CFStringRef) extension, (CFStringRef) conformingTo);
	return [(NSString *) type autorelease];
}

static NSArray *All(NSString *extension, NSString *conformingTo)
{
	CFArrayRef types = UTTypeCreateAllIdentifiersForTag(kUTTagClassFilenameExtension, (CFStringRef) extension, (CFStringRef) conformingTo);
	return [(NSArray *) types autorelease];
}

static int Child(NSString *directory)
{
	// With Darling's CoreFoundation the URL keys answer through LaunchServices; another CoreFoundation
	// (the system's, in a mixed setup) does not reach it, so they are checked only when the hook exists.
	BOOL darlingCF = dlsym(RTLD_DEFAULT, "_CFURLSetPackageProvider") != NULL;
	NSURL *url = [NSURL fileURLWithPath:directory isDirectory:YES];
	NSNumber *package = nil;
	NSString *identifier = nil;

	// Preconditions: the registry exists and knows what the program's types conform to.
	CHECK(access("/private/var/db/launchservices.db", F_OK) == 0);
	CHECK(UTTypeConformsTo(CFSTR("com.apple.package"), CFSTR("public.directory")));
	CHECK(!UTTypeIsDeclared((CFStringRef) TYPE));

	// The type the program exports, as written, for its extension; the first declaration wins.
	CHECK([Preferred(EXT, @"public.directory") isEqualToString:TYPE]);
	CHECK([All(EXT, nil) isEqualToArray:ExpectedOrder()]);
	// The imported declaration of the same identifier does not replace the exported one.
	CHECK(UTTypeConformsTo((CFStringRef) TYPE, CFSTR("com.apple.package")));
	CHECK(UTTypeConformsTo((CFStringRef) [TYPE lowercaseString], CFSTR("public.directory")));
	CHECK(!UTTypeConformsTo((CFStringRef) TYPE, CFSTR("public.data")));
	// Conformance is asked for: a type that does not conform is not answered, whatever the extension.
	CHECK([Preferred(EXT, @"public.data") hasPrefix:@"dyn."]);
	// A type conforming to a declared type conforms through it, down into the registry.
	CHECK([Preferred(EXT_CHILD, @"public.directory") isEqualToString:TYPE_CHILD]);
	CHECK(UTTypeConformsTo((CFStringRef) TYPE_CHILD, (CFStringRef) TYPE));
	CHECK(UTTypeConformsTo((CFStringRef) TYPE_CHILD, CFSTR("public.item")));
	// An identifier given as a one-element array is a string in the answer.
	CHECK([Preferred(EXT_ARRAY, nil) isEqualToString:TYPE_ARRAY]);
	// A type the registry declares gets no conformance from the program.
	CHECK(UTTypeIsDeclared(CFSTR("public.plain-text")));
	CHECK(!UTTypeConformsTo(CFSTR("public.plain-text"), CFSTR("com.apple.package")));
	// The registry answers first for an extension it knows.
	CHECK([Preferred(EXT_KNOWN, nil) isEqualToString:@"public.plain-text"]);
	CHECK([Preferred(@"DARLINGMBPKG", @"public.directory") isEqualToString:TYPE]);

	if (darlingCF) {
		CHECK([url getResourceValue:&package forKey:NSURLIsPackageKey error:NULL] && [package boolValue]);
		CHECK([url getResourceValue:&identifier forKey:NSURLTypeIdentifierKey error:NULL] && [identifier isEqualToString:TYPE]);
	}
	return failures != 0;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, TimedOut);
	alarm(60);
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	if (argc == 3 && strcmp(argv[1], "child") == 0)
		return Child([NSString stringWithUTF8String:argv[2]]);

	NSFileManager *fm = [NSFileManager defaultManager];
	char template[] = "/tmp/lsmainbundle.XXXXXX";
	NSString *dir = [NSString stringWithUTF8String:mkdtemp(template)];
	NSString *app = [dir stringByAppendingPathComponent:@"Declarer.app"];
	NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	NSString *project = [dir stringByAppendingPathComponent:[@"Hello." stringByAppendingString:EXT]];
	[fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
	[fm createDirectoryAtPath:project withIntermediateDirectories:NO attributes:nil error:NULL];

	NSString *executable = [[NSBundle mainBundle] executablePath];
	[fm copyItemAtPath:executable toPath:[macos stringByAppendingPathComponent:@"x"] error:NULL];
	NSDictionary *(^declare)(id, NSArray *, NSArray *) = ^(id identifier, NSArray *conforms, NSArray *ext) {
		return @{ @"UTTypeIdentifier": identifier, @"UTTypeConformsTo": conforms,
			@"UTTypeTagSpecification": @{@"public.filename-extension": ext} };
	};
	NSArray *exported = @[
		declare(TYPE, @[@"com.apple.package"], @[EXT]),
		declare(TYPE_SECOND, @[@"com.apple.package"], @[EXT]),
		declare(@"org.darlinghq.test.mainbundlepackage.more0", @[@"com.apple.package"], @[EXT]),
		declare(@"org.darlinghq.test.mainbundlepackage.more1", @[@"com.apple.package"], @[EXT]),
		declare(@"org.darlinghq.test.mainbundlepackage.more2", @[@"com.apple.package"], @[EXT]),
		declare(@"org.darlinghq.test.mainbundlepackage.more3", @[@"com.apple.package"], @[EXT]),
		declare(@"org.darlinghq.test.mainbundlepackage.more4", @[@"com.apple.package"], @[EXT]),
		declare(@"org.darlinghq.test.mainbundlepackage.more5", @[@"com.apple.package"], @[EXT]),
		declare(TYPE_CHILD, @[TYPE], @[EXT_CHILD]),
		declare(@[TYPE_ARRAY], @[@"com.apple.package"], @[EXT_ARRAY]),
		declare(TYPE_KNOWN_OVERRIDE, @[@"public.data"], @[EXT_KNOWN]),
	];
	// Imported: the duplicate of an exported type, and a registered system type given a conformance it does not have.
	NSArray *imported = @[declare([TYPE lowercaseString], @[@"public.data"], @[EXT]),
		declare(@"public.plain-text", @[@"com.apple.package"], @[])];
	NSDictionary *info = @{
		@"CFBundleIdentifier": @"org.darlinghq.test.mainbundledeclarer",
		@"CFBundleExecutable": @"x",
		@"CFBundlePackageType": @"APPL",
		@"CFBundleVersion": @"1",
		@"UTExportedTypeDeclarations": exported,
		@"UTImportedTypeDeclarations": imported,
	};
	[info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];

	// This process declares nothing: the extension is unknown here.
	Mark("before Preferred(EXT, public.directory)");
	CHECK([Preferred(EXT, @"public.directory") hasPrefix:@"dyn."]);
	Mark("before UTTypeConformsTo(TYPE, com.apple.package)");
	CHECK(!UTTypeConformsTo((CFStringRef) TYPE, CFSTR("com.apple.package")));
	Mark("after UTTypeConformsTo(TYPE, com.apple.package)");

	Mark("before posix_spawn of the child");
	pid_t pid;
	int status = -1;
	char *childArgv[] = { (char *) [[macos stringByAppendingPathComponent:@"x"] fileSystemRepresentation], "child", (char *) [project fileSystemRepresentation], NULL };
	if (posix_spawn(&pid, childArgv[0], NULL, NULL, childArgv, environ) == 0)
		waitpid(pid, &status, 0);
	CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

	[fm removeItemAtPath:dir error:NULL];
	printf(failures ? "FAILED (%d)\n" : "PASSED\n", failures);
	[pool drain];
	return failures != 0;
}
