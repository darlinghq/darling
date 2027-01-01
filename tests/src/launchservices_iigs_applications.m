// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices and the applications of the Apple IIgs: a file is one by its ProDOS type S16, which the AppleDouble companion, the end of the
// name or the Finder information gives it, and by what it begins with. Nothing here runs an application. Run with no arguments.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <sys/xattr.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSString *g_directory;

static NSString *makeFile(NSString *name, BOOL load)
{
	// The header of the first segment of a load file (GS/OS Reference, appendix F)
	uint8_t bytes[200] = { [0] = 200, [14] = 4, [15] = 2, [34] = 1 };
	if (!load)
		bytes[15] = 0;
	NSString *path = [g_directory stringByAppendingPathComponent:name];
	CHECK([[NSData dataWithBytes:bytes length:sizeof(bytes)] writeToFile:path atomically:NO]);
	return path;
}

static void setFinderCodes(NSString *path, const char *codes)
{
	char info[32] = { 0 };
	memcpy(info, codes, 8);
	CHECK(setxattr([path fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof(info), 0, 0) == 0);
}

// A companion with the ProDOS entry only: access, type, auxiliary type
static void setProDOSType(NSString *path, uint8_t type)
{
	uint8_t bytes[46] = { 0, 5, 0x16, 7, 0, 2, [25] = 1, [29] = 11, [33] = 38, [37] = 8, [39] = 0xc3, [41] = type };
	NSString *companion = [g_directory stringByAppendingPathComponent:[@"._" stringByAppendingString:[path lastPathComponent]]];
	CHECK([[NSData dataWithBytes:bytes length:sizeof(bytes)] writeToFile:companion atomically:NO]);
}

static BOOL isApplication(NSString *path)
{
	CFURLRef url = (__bridge CFURLRef) [NSURL fileURLWithPath:path];
	LSItemInfoRecord info;
	CHECK(LSCopyItemInfoForURL(url, kLSRequestBasicFlagsOnly, &info) == noErr && (info.flags & kLSItemInfoIsPlainFile));
	CHECK(!(info.flags & (kLSItemInfoIsClassicApp | kLSItemInfoIsNativeApp)));
	BOOL application = (info.flags & kLSItemInfoIsApplication) != 0;
	// It is its own application.
	NSURL *opener = CFBridgingRelease(LSCopyDefaultApplicationURLForURL(url, kLSRolesAll, NULL));
	CHECK(application == [[[opener URLByResolvingSymlinksInPath] path] isEqual:[[[NSURL fileURLWithPath:path] URLByResolvingSymlinksInPath] path]]);
	return application;
}

int main(void)
{
	@autoreleasepool {
		if (access("/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchIIgsApp", X_OK) != 0) {
			printf("skipped: LaunchIIgsApp is not installed\n");
			return 77;
		}
		g_directory = [NSTemporaryDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"iigsapps%08x", arc4random()]];
		CHECK([[NSFileManager defaultManager] createDirectoryAtPath:g_directory withIntermediateDirectories:YES attributes:nil error:NULL]);

		// each source of the type
		CHECK(isApplication(makeFile(@"Name,B3DB03", YES)));
		CHECK(isApplication(makeFile(@"name,b30000", YES)));
		NSString *file = makeFile(@"Finder", YES);
		CHECK(!isApplication(file));
		setFinderCodes(file, "PS16pdos");
		CHECK(isApplication(file));
		setFinderCodes(file, "p\xb3\xdb\x03pdos");
		CHECK(isApplication(file));
		setFinderCodes(file, "PS16abcd");
		CHECK(!isApplication(file));
		file = makeFile(@"Companion", YES);
		setProDOSType(file, 0xb3);
		CHECK(isApplication(file));

		// a symbolic link under another name
		NSString *link = [g_directory stringByAppendingPathComponent:@"Link"];
		CHECK(symlink("Name,B3DB03", [link fileSystemRepresentation]) == 0);
		CFURLRef linkURL = (__bridge CFURLRef) [NSURL fileURLWithPath:link];
		LSItemInfoRecord info;
		CHECK(LSCopyItemInfoForURL(linkURL, kLSRequestBasicFlagsOnly, &info) == noErr && (info.flags & kLSItemInfoIsApplication));

		// other types, and the order of the sources
		CHECK(!isApplication(makeFile(@"Name,B50000", YES)));
		CHECK(!isApplication(makeFile(@"Name,FF2000", YES)));
		file = makeFile(@"Order,B30000", YES);
		setProDOSType(file, 0xb5);
		CHECK(!isApplication(file));
		file = makeFile(@"Order,B50000", YES);
		setFinderCodes(file, "PS16pdos");
		CHECK(!isApplication(file));

		// something else than a load file, and a folder
		CHECK(!isApplication(makeFile(@"Data,B30000", NO)));
		file = [g_directory stringByAppendingPathComponent:@"Folder,B30000"];
		CHECK([[NSFileManager defaultManager] createDirectoryAtPath:file withIntermediateDirectories:NO attributes:nil error:NULL]);
		CHECK(LSCopyItemInfoForURL((__bridge CFURLRef) [NSURL fileURLWithPath:file], kLSRequestBasicFlagsOnly, &info) == noErr);
		CHECK(!(info.flags & kLSItemInfoIsApplication));

		[[NSFileManager defaultManager] removeItemAtPath:g_directory error:NULL];
	}
	printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
	return g_failures != 0;
}
