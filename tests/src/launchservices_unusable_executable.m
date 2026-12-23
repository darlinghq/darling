// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreServices
// Copyright (C) 2026 Lubos Dolezel
//
// LSOpenCFURLRef of an application whose executable is missing or not a program gives an error for each,
// as observed on macOS 26.7.3 (black-box, tier 2). Covers the QUIRK comment on ls_check_executable().
// The program makes throw-away application bundles; the one that works is a copy of this program.
#import <CoreServices/CoreServices.h>
#import <Foundation/Foundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void must(BOOL ok, const char *what)
{
	if (!ok)
	{
		printf("FAIL setup: %s\n", what);
		exit(2);
	}
}

// contents nil: no executable file.
static void checkLaunch(NSString *directory, NSString *name, NSData *contents, OSStatus expected)
{
	NSString *app = [directory stringByAppendingPathComponent:[name stringByAppendingPathExtension:@"app"]];
	NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	NSString *executable = [macos stringByAppendingPathComponent:@"program"];
	NSDictionary *info = @{
		@"CFBundleIdentifier" : [NSString stringWithFormat:@"org.darlinghq.test.unusable.%@.%d", name, getpid()],
		@"CFBundleExecutable" : @"program",
		@"CFBundleName" : name,
		@"CFBundlePackageType" : @"APPL",
	};

	must([[NSFileManager defaultManager] createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL], "mkdir");
	must([info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES], "Info.plist");
	if (contents != nil)
	{
		must([contents writeToFile:executable atomically:YES], "executable");
		must(chmod([executable fileSystemRepresentation], 0755) == 0, "chmod");
	}

	OSStatus status = LSOpenCFURLRef((CFURLRef) [NSURL fileURLWithPath:app isDirectory:YES], NULL);
	printf("%s %s: status %d, expected %d\n", status == expected ? "ok  " : "FAIL", [name UTF8String], (int) status, (int) expected);
	if (status != expected)
		failures++;
}

int main(void)
{
	@autoreleasepool
	{
		if ([[[[NSBundle mainBundle] executablePath] lastPathComponent] isEqualToString:@"program"])
			return 0;

		char template[] = "/tmp/unusable-executable-XXXXXX";
		must(mkdtemp(template) != NULL, "mkdtemp");
		NSString *directory = [NSString stringWithUTF8String:template];
		NSData *program = [NSData dataWithContentsOfFile:[[NSBundle mainBundle] executablePath]];
		must(program != nil, "read this program");

		checkLaunch(directory, @"works", program, noErr);
		checkLaunch(directory, @"script", [@"#!/bin/sh\nexit 0\n" dataUsingEncoding:NSUTF8StringEncoding], noErr);
		// Not observed on macOS: Darling's execve gives a text file to /bin/sh.
		checkLaunch(directory, @"plaintext", [@"echo started\nexit 0\n" dataUsingEncoding:NSUTF8StringEncoding], noErr);
		checkLaunch(directory, @"garbage", [NSData dataWithBytes:"\x7f" "BAD" length:4], -10661); // kLSExecutableIncorrectFormat
		checkLaunch(directory, @"empty", [NSData data], -10661);
		checkLaunch(directory, @"missing", nil, -10827); // kLSNoExecutableErr
		// fnfErr, observed on macOS 10.14.4
		checkLaunch(directory, @"interpreter", [@"#!/nonexistent/interpreter\n" dataUsingEncoding:NSUTF8StringEncoding], -43);

		if (failures == 0)
		{
			[[NSFileManager defaultManager] removeItemAtPath:directory error:NULL];
			printf("PASS\n");
		}
	}
	return failures == 0 ? 0 : 1;
}
