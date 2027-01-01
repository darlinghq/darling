/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/
// CFLAGS: -framework Foundation -framework CoreServices
// The applications inside an application are registered with it when they are in a directory called Applications, in
// Contents or one level below, or among its login items; those elsewhere are not. The types they declare are known then:
// a directory of a type that conforms to com.apple.package is a package, and a listing that skips the contents of packages
// does not go into it. The application is moved into /Applications in one step, so that only the move is reported, not
// the files in it.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int g_failures;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL %d: %s\n", __LINE__, #__VA_ARGS__); g_failures++; } } while (0)

// The registry keeps what it knows of removed applications, and a process ID comes back after a restart: the names of
// each run have a random number.
static uint32_t g_run;

static NSString* identifierOf(NSString* place)
{
	return [NSString stringWithFormat:@"org.darlinghq.test.nested%u.%@", g_run, place];
}

static void makeApp(NSString* path, NSString* place, NSDictionary* more)
{
	NSString* macos = [path stringByAppendingPathComponent:@"Contents/MacOS"];
	[[NSFileManager defaultManager] createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
	[@"x" writeToFile:[macos stringByAppendingPathComponent:@"app"] atomically:YES encoding:NSUTF8StringEncoding error:NULL];
	NSMutableDictionary* info = [NSMutableDictionary dictionaryWithDictionary:more];
	[info setObject:identifierOf(place) forKey:@"CFBundleIdentifier"];
	[info setObject:@"app" forKey:@"CFBundleExecutable"];
	[info setObject:@"APPL" forKey:@"CFBundlePackageType"];
	CHECK([info writeToFile:[path stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES]);
}

static BOOL isRegistered(NSString* place)
{
	CFArrayRef urls = LSCopyApplicationURLsForBundleIdentifier((CFStringRef) identifierOf(place), NULL);
	BOOL found = urls != NULL && CFArrayGetCount(urls) > 0;
	if (urls != NULL)
		CFRelease(urls);
	return found;
}

// The items a listing returns below a directory, without the contents of packages.
static NSUInteger itemsBelow(NSString* directory)
{
	return [[[[NSFileManager defaultManager] enumeratorAtURL:[NSURL fileURLWithPath:directory isDirectory:YES]
		includingPropertiesForKeys:nil options:NSDirectoryEnumerationSkipsPackageDescendants errorHandler:nil] allObjects] count];
}

int main(void)
{
	@autoreleasepool
	{
		g_run = arc4random();
		NSFileManager* files = [NSFileManager defaultManager];
		char temporary[PATH_MAX];
		snprintf(temporary, sizeof(temporary), "%s/nested-applications.XXXXXX", [NSHomeDirectory() fileSystemRepresentation]);
		if (mkdtemp(temporary) == NULL)
			return 1;
		NSString* root = [NSString stringWithUTF8String:temporary];
		NSString* made = [root stringByAppendingPathComponent:@"Outer.app"];
		NSString* outer = [NSString stringWithFormat:@"/Applications/NestedTest%u.app", g_run];
		NSString* extension = [NSString stringWithFormat:@"lsnested%u", g_run];

		makeApp(made, @"outer", @{});
		makeApp([made stringByAppendingPathComponent:@"Contents/Applications/A.app"], @"contents", @{});
		makeApp([made stringByAppendingPathComponent:@"Contents/Tools/Applications/B.app"], @"below",
			@{ @"UTExportedTypeDeclarations": @[ @{
				@"UTTypeIdentifier": identifierOf(@"type"),
				@"UTTypeConformsTo": @[ @"com.apple.package" ],
				@"UTTypeTagSpecification": @{ @"public.filename-extension": @[ extension ] } } ] });
		makeApp([made stringByAppendingPathComponent:@"Contents/Library/LoginItems/C.app"], @"login", @{});
		makeApp([made stringByAppendingPathComponent:@"Contents/Resources/D.app"], @"resources", @{});
		makeApp([made stringByAppendingPathComponent:@"Contents/Tools/Library/Agents/E.app"], @"agents", @{});

		// a directory of that type with something in it
		NSString* list = [root stringByAppendingPathComponent:@"list"];
		CHECK([files createDirectoryAtPath:[list stringByAppendingPathComponent:[@"item." stringByAppendingString:extension]]
			withIntermediateDirectories:YES attributes:nil error:NULL]);
		CHECK([files createDirectoryAtPath:[list stringByAppendingPathComponent:[NSString stringWithFormat:@"item.%@/a/b", extension]]
			withIntermediateDirectories:YES attributes:nil error:NULL]);
		CHECK(itemsBelow(list) == 3);

		CHECK(rename([made fileSystemRepresentation], [outer fileSystemRepresentation]) == 0);
		for (int i = 0; i < 300 && !(isRegistered(@"outer") && isRegistered(@"contents") && isRegistered(@"below") && isRegistered(@"login")); i++)
			usleep(100000);
		CHECK(isRegistered(@"outer"));
		CHECK(isRegistered(@"contents"));
		CHECK(isRegistered(@"below"));
		CHECK(isRegistered(@"login"));
		CHECK(!isRegistered(@"resources"));
		CHECK(!isRegistered(@"agents"));
		CHECK(itemsBelow(list) == 1);

		CHECK([files removeItemAtPath:outer error:NULL]);
		CHECK([files removeItemAtPath:root error:NULL]);
	}
	printf(g_failures ? "FAILED (%d)\n" : "PASSED\n", g_failures);
	return g_failures != 0;
}
