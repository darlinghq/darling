/*
 * Copyright (C) 2026 Lubos Dolezel
 * Darling is free software under the GNU GPL version 3 or later.
 */
// CFLAGS: -framework Foundation -framework CoreServices
// Register apps outside the daemon's watched directories and export them
// through the same guest command the Linux desktop integration runs.

#import <Foundation/Foundation.h>
#include <CoreServices/CoreServices.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
#define CHECK(condition) do { if (!(condition)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static NSString* makeApp(NSString* root, NSString* name, NSString* identifier, BOOL agent)
{
	NSString* app = [root stringByAppendingPathComponent:[name stringByAppendingPathExtension:@"app"]];
	NSString* macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	NSFileManager* files = [NSFileManager defaultManager];
	CHECK([files createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL]);
	NSString* path = [macos stringByAppendingPathComponent:@"test"];
	CHECK([@"#!/bin/sh\nexit 0\n" writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL]);
	CHECK(chmod([path fileSystemRepresentation], 0700) == 0);

	NSDictionary* info = @{ @"CFBundleIdentifier": identifier, @"CFBundleName": name,
		@"CFBundlePackageType": @"APPL", @"CFBundleExecutable": @"test", @"LSUIElement": @(agent) };
	CHECK([info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES]);
	CHECK(LSRegisterURL((CFURLRef) [NSURL fileURLWithPath:app isDirectory:YES], true) == noErr);
	return app;
}

static NSDictionary* desktopApps(void)
{
	NSTask* task = [[[NSTask alloc] init] autorelease];
	NSPipe* pipe = [NSPipe pipe];
	[task setLaunchPath:@"/usr/libexec/darling/desktop-apps"];
	[task setArguments:@[@"snapshot"]];
	[task setStandardOutput:pipe];
	[task launch];
	NSData* data = [[pipe fileHandleForReading] readDataToEndOfFile];
	[task waitUntilExit];
	CHECK([task terminationStatus] == 0);

	NSDictionary* snapshot = [NSPropertyListSerialization propertyListFromData:data
		mutabilityOption:NSPropertyListImmutable format:NULL errorDescription:NULL];
	CHECK([[snapshot objectForKey:@"version"] isEqual:@1]);
	NSMutableDictionary* result = [NSMutableDictionary dictionary];
	for (NSDictionary* app in [snapshot objectForKey:@"apps"])
		[result setObject:app forKey:[app objectForKey:@"path"]];
	return result;
}

int main(void)
{
	@autoreleasepool {
		char temporary[PATH_MAX];
		int length = snprintf(temporary, sizeof(temporary), "%s/desktop-snapshot.XXXXXX",
			[NSHomeDirectory() fileSystemRepresentation]);
		if (length < 0 || (size_t) length >= sizeof(temporary) || !mkdtemp(temporary))
			return 1;
		NSString* root = [NSString stringWithUTF8String:temporary];
		NSString* identifier = [NSString stringWithFormat:@"org.darlinghq.desktop-test.%d", getpid()];
		NSString* first = makeApp(root, @"First Viewer", identifier, NO);
		NSString* second = makeApp(root, @"Second Viewer", identifier, NO);
		NSString* agent = makeApp(root, @"Agent", identifier, YES);
		NSString* nested = makeApp([first stringByAppendingPathComponent:@"Contents/Applications"], @"Nested",
			[identifier stringByAppendingString:@".nested"], NO);
		NSDictionary* apps = desktopApps();
		CHECK([[[apps objectForKey:first] objectForKey:@"name"] isEqual:@"First Viewer"]);
		CHECK([[[apps objectForKey:second] objectForKey:@"bundle_id"] isEqual:identifier]);
		CHECK([apps objectForKey:agent] == nil);
		CHECK([apps objectForKey:nested] == nil);

		NSFileManager* files = [NSFileManager defaultManager];
		CHECK([files removeItemAtPath:first error:NULL]);
		makeApp(root, @"Second Viewer", [identifier stringByAppendingString:@".changed"], NO);
		apps = desktopApps();
		CHECK([apps objectForKey:first] == nil);
		CHECK([[[apps objectForKey:second] objectForKey:@"bundle_id"] isEqual:[identifier stringByAppendingString:@".changed"]]);
		CHECK([files removeItemAtPath:root error:NULL]);
	}
	return failures ? 1 : 0;
}
