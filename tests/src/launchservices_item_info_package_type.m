// Copyright (C) 2026 Lubos Dolezel
//
// LSCopyItemInfoForURL answers kLSItemInfoIsPackage from the type database by itself, so that it is
// right when CoreFoundation is not Darling's (a CoreFoundation taken from macOS has no hook for
// LaunchServices to answer kCFURLIsPackageKey through, and LaunchServices must still load over it).
// A directory is a package by its type: .bundle and .pages are, a plain folder and a symbolic link
// to a package are not. Unlike launchservices_item_info_package.m this does not compare with
// kCFURLIsPackageKey. Runs unchanged on macOS. Run with no arguments.
// Without the LSInfo.m fallback this fails only over a CoreFoundation lacking _CFURLSetPackageProvider
// (the mixed macOS-cache setup); under Darling's own CoreFoundation it passes either way.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>

static int g_failures = 0;

static int infoIsPackage(NSString *path)
{
	LSItemInfoRecord info;
	if (LSCopyItemInfoForURL((CFURLRef) [NSURL fileURLWithPath:path], kLSRequestBasicFlagsOnly, &info) != noErr)
		return -1;
	return (info.flags & kLSItemInfoIsPackage) ? 1 : 0;
}

static void expectPackage(NSString *dir, NSString *name, int expected)
{
	int got = infoIsPackage([dir stringByAppendingPathComponent:name]);
	printf("%s %s: package %d (expected %d)\n", got == expected ? "PASS" : "FAIL", [name UTF8String], got, expected);
	if (got != expected)
		g_failures++;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSFileManager *fm = [NSFileManager defaultManager];
	char dirTemplate[] = "/tmp/lsitemtype.XXXXXX";
	NSString *dir = [NSString stringWithUTF8String:mkdtemp(dirTemplate)];
	for (NSString *name in @[@"plain", @"c.bundle", @"d.pages"])
		[fm createDirectoryAtPath:[dir stringByAppendingPathComponent:name] withIntermediateDirectories:NO attributes:nil error:NULL];
	[fm createSymbolicLinkAtPath:[dir stringByAppendingPathComponent:@"link.bundle"] withDestinationPath:@"c.bundle" error:NULL];

	expectPackage(dir, @"plain", 0);
	expectPackage(dir, @"c.bundle", 1);
	expectPackage(dir, @"d.pages", 1);
	expectPackage(dir, @"link.bundle", 0);

	[fm removeItemAtPath:dir error:NULL];
	printf(g_failures ? "FAILED (%d)\n" : "PASSED\n", g_failures);
	[pool drain];
	return g_failures != 0;
}
