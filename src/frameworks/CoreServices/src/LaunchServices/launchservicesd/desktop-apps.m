/*
 * Copyright (C) 2026 Lubos Dolezel
 * Darling is free software under the GNU GPL version 3 or later.
 */

#import <Foundation/Foundation.h>
#import <AppKit/NSAlert.h>
#import <AppKit/NSApplication.h>
#include <dlfcn.h>
#include <CoreServices/CoreServices.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../LSDMachProtocol.h"

static NSString* canonicalPath(NSString* path, BOOL* incomplete)
{
	char resolved[PATH_MAX];
	const char* bytes = [path fileSystemRepresentation];
	if (!bytes || ![path isAbsolutePath])
		return nil;
	if (!realpath(bytes, resolved)) {
		if (errno != ENOENT && errno != ENOTDIR && errno != ELOOP)
			*incomplete = YES;
		return nil;
	}
	return [NSString stringWithUTF8String:resolved];
}

static BOOL isApplicationPath(NSString* path)
{
	NSArray* components = [path pathComponents];
	if (![[[path pathExtension] lowercaseString] isEqualToString:@"app"])
		return NO;
	for (NSUInteger i = 0; i + 1 < [components count]; ++i) {
		NSString* extension = [[[components objectAtIndex:i] pathExtension] lowercaseString];
		if ([extension isEqualToString:@"app"] || [extension isEqualToString:@"appex"] ||
			[extension isEqualToString:@"framework"] || [extension isEqualToString:@"bundle"])
			return NO;
	}
	return YES;
}

// Return live metadata for the exact registration, using the same bundle layout
// as LaunchServices' launcher. An uninspectable path makes the snapshot incomplete.
static NSDictionary* desktopApplication(NSString* path, NSString* identifier, BOOL* incomplete)
{
	path = canonicalPath(path, incomplete);
	if (!path || !isApplicationPath(path))
		return nil;

	NSString* plist = canonicalPath([path stringByAppendingPathComponent:@"Contents/Info.plist"], incomplete);
	NSString* prefix = [path stringByAppendingString:@"/"];
	if (![plist hasPrefix:prefix])
		return nil;

	struct stat st;
	if (stat([plist fileSystemRepresentation], &st) != 0) {
		if (errno != ENOENT && errno != ENOTDIR)
			*incomplete = YES;
		return nil;
	}
	if (!S_ISREG(st.st_mode) || st.st_size > 1024 * 1024)
		return nil;

	NSData* data = [NSData dataWithContentsOfFile:plist];
	if (!data) {
		*incomplete = YES;
		return nil;
	}
	if ([data length] > 1024 * 1024)
		return nil;
	NSPropertyListFormat format;
	id info = [NSPropertyListSerialization propertyListFromData:data mutabilityOption:NSPropertyListImmutable
		format:&format errorDescription:NULL];
	if (![info isKindOfClass:[NSDictionary class]] || ![[info objectForKey:@"CFBundleIdentifier"] isEqual:identifier])
		return nil;

	for (NSString* key in @[@"LSBackgroundOnly", @"LSUIElement"]) {
		id value = [info objectForKey:key];
		if (value && (![value respondsToSelector:@selector(boolValue)] || [value boolValue]))
			return nil;
	}

	id executable = [info objectForKey:@"CFBundleExecutable"];
	if (![executable isKindOfClass:[NSString class]] || ![executable length] ||
		[executable rangeOfString:@"/" options:NSLiteralSearch].location != NSNotFound ||
		[executable rangeOfCharacterFromSet:[NSCharacterSet controlCharacterSet]].location != NSNotFound ||
		[executable isEqualToString:@"."] || [executable isEqualToString:@".."])
		return nil;
	NSString* executablePath = canonicalPath([[path stringByAppendingPathComponent:@"Contents/MacOS"]
		stringByAppendingPathComponent:executable], incomplete);
	if (![executablePath hasPrefix:prefix])
		return nil;
	const char* file = [executablePath fileSystemRepresentation];
	if (stat(file, &st) != 0) {
		if (errno != ENOENT && errno != ENOTDIR)
			*incomplete = YES;
		return nil;
	}
	if (!S_ISREG(st.st_mode) || access(file, X_OK) != 0)
		return nil;

	id bundleName = [info objectForKey:@"CFBundleName"];
	if (bundleName && ![bundleName isKindOfClass:[NSString class]])
		return nil;
	id name = [info objectForKey:@"CFBundleDisplayName"];
	if (![name isKindOfClass:[NSString class]] || ![name length])
		name = [bundleName length] ? bundleName : [[path lastPathComponent] stringByDeletingPathExtension];
	if ([name length] > 512)
		name = [[path lastPathComponent] stringByDeletingPathExtension];
	return @{ @"path": path, @"bundle_id": identifier, @"name": name };
}

static NSArray* registeredApplications(void)
{
	CFMutableDictionaryRef request = CFDictionaryCreateMutable(NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	lsdMachSetString(request, LSD_KEY_OP, LSD_OP_DESKTOP_SNAPSHOT);
	CFDictionaryRef reply = lsdMachCall(lsdMachServicePort(), LSD_MACH_MSGID_REQUEST, request,
		MACH_PORT_NULL, 0, 10000, NULL);
	CFRelease(request);
	if (!reply)
		return nil;

	CFDataRef data = lsdMachGetData(reply, LSD_KEY_DESKTOP_RECORDS);
	CFPropertyListRef records = NULL;
	if (lsdMachGetInt64(reply, LSD_KEY_ERR) == 0 && data && CFDataGetLength(data) <= LSD_DESKTOP_MAX_BYTES)
		records = CFPropertyListCreateWithData(NULL, data, kCFPropertyListImmutable, NULL, NULL);
	CFRelease(reply);
	if (records == NULL)
		return nil;
	id list = [(id) records autorelease];
	return [list isKindOfClass:[NSArray class]] && [list count] <= LSD_DESKTOP_MAX_APPS ? list : nil;
}

static int listApplications(void)
{
	NSArray* records = registeredApplications();
	if (!records)
		return 1;

	NSMutableDictionary* applications = [NSMutableDictionary dictionary];
	BOOL incomplete = NO;
	NSUInteger names = 0;
	for (NSDictionary* record in records) {
		@autoreleasepool {
			if (![record isKindOfClass:[NSDictionary class]])
				return 1;
			NSString* path = [record objectForKey:@LSD_KEY_PATH];
			NSString* identifier = [record objectForKey:@LSD_KEY_BUNDLE_ID];
			if (![path isKindOfClass:[NSString class]] || ![identifier isKindOfClass:[NSString class]])
				return 1;
			NSDictionary* app = desktopApplication(path, identifier, &incomplete);
			if (app) {
				names += [[app objectForKey:@"name"] lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
				if (names > LSD_DESKTOP_MAX_BYTES)
					return 1;
				[applications setObject:app forKey:[app objectForKey:@"path"]];
			}
		}
	}
	if (incomplete)
		return 1;

	NSArray* paths = [[applications allKeys] sortedArrayUsingSelector:@selector(compare:)];
	NSMutableArray* sorted = [NSMutableArray arrayWithCapacity:[paths count]];
	for (NSString* path in paths)
		[sorted addObject:[applications objectForKey:path]];

	CFDataRef data = CFPropertyListCreateData(NULL, (CFPropertyListRef) @{ @"version": @1, @"apps": sorted },
		kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	if (!data)
		return 1;
	CFIndex length = CFDataGetLength(data);
	BOOL success = length <= LSD_DESKTOP_MAX_BYTES &&
		fwrite(CFDataGetBytePtr(data), 1, (size_t) length, stdout) == (size_t) length &&
		fflush(stdout) == 0;
	CFRelease(data);
	return success ? 0 : 1;
}

// A menu entry of the host desktop has no terminal to read the reason in. AppKit is loaded only for this, and a
// build without it keeps the message on stderr.
static void showNotSupportedAlert(NSString* name)
{
	if (dlopen("/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit", RTLD_NOW) == NULL)
		return;
	NSApplication* application = [NSClassFromString(@"NSApplication") sharedApplication];
	NSAlert* alert = [[[NSClassFromString(@"NSAlert") alloc] init] autorelease];
	alert.messageText = [NSString stringWithFormat:@"You can’t open the application “%@” because it is not "
		@"supported on this system.", name];
	alert.informativeText = @"This system can run none of its architectures.";
	[application activateIgnoringOtherApps:YES];
	[alert runModal];
}

static int launchApplication(NSString* path, NSString* identifier)
{
	BOOL incomplete = NO;
	NSDictionary* app = desktopApplication(path, identifier, &incomplete);
	if (!app || ![path isEqual:[app objectForKey:@"path"]])
		return 1;

	CFArrayRef registered = LSCopyApplicationURLsForBundleIdentifier((CFStringRef) identifier, NULL);
	BOOL found = NO;
	for (NSURL* url in (NSArray*) registered) {
		if ([path isEqualToString:canonicalPath([url path], &incomplete)]) {
			found = YES;
			break;
		}
	}
	if (registered)
		CFRelease(registered);
	if (!found)
		return 1;

	LSLaunchURLSpec spec = { 0 };
	spec.appURL = (CFURLRef) [NSURL fileURLWithPath:path isDirectory:YES];
	// The current LS reuse lookup is bundle-ID-only. Start an instance at the
	// requested URL so a different registered copy cannot receive this launch.
	spec.launchFlags = kLSLaunchNewInstance;
	OSStatus status = LSOpenFromURLSpec(&spec, NULL);
	if (status == kLSExecutableIncorrectFormat)
		showNotSupportedAlert([[path lastPathComponent] stringByDeletingPathExtension]);
	if (status != noErr)
		fprintf(stderr, "darling-desktop: LaunchServices returned %d\n", (int) status);
	return status == noErr ? 0 : 1;
}

int main(int argc, char** argv)
{
	@autoreleasepool {
		int result;
		if (argc == 2 && strcmp(argv[1], "snapshot") == 0) {
			result = listApplications();
			if (result)
				fprintf(stderr, "darling-desktop: cannot obtain a complete LaunchServices snapshot\n");
			return result;
		}
		if (argc == 4 && strcmp(argv[1], "launch") == 0) {
			result = launchApplication([NSString stringWithUTF8String:argv[2]],
				[NSString stringWithUTF8String:argv[3]]);
			if (result)
				fprintf(stderr, "darling-desktop: cannot launch the registered application\n");
			return result;
		}
		fprintf(stderr, "usage: desktop-apps snapshot | launch PATH BUNDLE-ID\n");
		return 2;
	}
}
