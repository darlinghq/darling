// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices and the applications of the classic system, which are single files of Finder type 'APPL': registering
// one, and finding it for documents by their creator or by the types its bundle resource names (Inside Macintosh:
// Macintosh Toolbox Essentials, "Finder Interface"). Nothing here runs the application. Run with no arguments.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/xattr.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void setFinderCodes(NSString *path, const char *codes)
{
	char info[32] = { 0 };
	memcpy(info, codes, 8);
	CHECK(setxattr([path fileSystemRepresentation], "com.apple.FinderInfo", info, sizeof(info), 0, 0) == 0);
}

static void addResource(const void *bytes, size_t length, ResType type, short identifier)
{
	Handle handle = NULL;
	CHECK(PtrToHand(bytes, &handle, length) == noErr);
	AddResource(handle, type, identifier, "\p");
	CHECK(ResError() == noErr);
}

// A file of type 'APPL' with a CODE resource, a bundle for the creator and one file reference for the type
static void makeApplication(NSString *path, const char creator[4], const char fileType[4])
{
	CHECK([[NSData data] writeToFile:path atomically:NO]);
	FSRef ref;
	HFSUniStr255 fork;
	ResFileRefNum file = -1;
	CHECK(FSPathMakeRef((const UInt8 *) [path fileSystemRepresentation], &ref, NULL) == noErr);
	CHECK(FSGetResourceForkName(&fork) == noErr);
	CHECK(FSCreateResourceFork(&ref, fork.length, fork.unicode, 0) == noErr);
	CHECK(FSOpenResourceFile(&ref, fork.length, fork.unicode, fsRdWrPerm, &file) == noErr);

	uint8_t code[4] = { 0 };
	addResource(code, sizeof(code), 'CODE', 0);
	// signature, version, two types less one, then per type: the type, the pairs less one, local and resource IDs
	uint8_t bundle[] = { 0, 0, 0, 0, 0, 0, 0, 1,
		'F', 'R', 'E', 'F', 0, 0, 0, 0, 0, 128,
		'I', 'C', 'N', '#', 0, 0, 0, 0, 0, 128 };
	memcpy(bundle, creator, 4);
	addResource(bundle, sizeof(bundle), 'BNDL', 128);
	uint8_t reference[7] = { 0 };
	memcpy(reference, fileType, 4);
	addResource(reference, sizeof(reference), 'FREF', 128);
	uint8_t icon[256];
	memset(icon, 0xFF, sizeof(icon));
	addResource(icon, sizeof(icon), 'ICN#', 128);
	CloseResFile(file);
	setFinderCodes(path, [[NSString stringWithFormat:@"APPL%.4s", creator] UTF8String]);
}

static NSString *defaultApplication(NSString *document)
{
	NSURL *app = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) [NSURL fileURLWithPath:document], kLSRolesAll, NULL));
	return [[app URLByResolvingSymlinksInPath] path];
}

int main(void)
{
	@autoreleasepool {
		NSFileManager *fm = [NSFileManager defaultManager];
		// Registrations of removed files stay in the database, so each run has codes and names of its own
		uint32_t tag = arc4random();
		NSString *dir = [[NSTemporaryDirectory() stringByAppendingPathComponent:
			[NSString stringWithFormat:@"classicdocs%08x", tag]] stringByResolvingSymlinksInPath];
		CHECK([fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:NULL]);
		const char *digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
		char creator[5] = { 'Z', digits[tag % 62], digits[(tag >> 8) % 62], digits[(tag >> 16) % 62], 0 };
		char type[5] = { 'Y', creator[1], creator[2], creator[3], 0 };

		NSString *app = [dir stringByAppendingPathComponent:[NSString stringWithFormat:@"Classic Editor %08x", tag]];
		makeApplication(app, creator, type);
		NSURL *appURL = [NSURL fileURLWithPath:app];

		CHECK(LSRegisterURL((__bridge CFURLRef) appURL, true) == noErr);

		// The creator alone, under a name that nothing claims and under one that another application claims
		NSString *own = [dir stringByAppendingPathComponent:@"own document"];
		NSString *named = [dir stringByAppendingPathComponent:@"own document.txt"];
		// Another creator, of a type the application names
		NSString *typed = [dir stringByAppendingPathComponent:@"typed document"];
		// Neither
		NSString *other = [dir stringByAppendingPathComponent:@"other document"];
		for (NSString *document in @[ own, named, typed, other ])
			CHECK([[@"text" dataUsingEncoding:NSUTF8StringEncoding] writeToFile:document atomically:NO]);
		setFinderCodes(own, [[NSString stringWithFormat:@"TEXT%s", creator] UTF8String]);
		setFinderCodes(named, [[NSString stringWithFormat:@"TEXT%s", creator] UTF8String]);
		setFinderCodes(typed, [[NSString stringWithFormat:@"%s????", type] UTF8String]);
		setFinderCodes(other, "????????");

		OSType code = ((uint32_t) creator[0] << 24) | (creator[1] << 16) | (creator[2] << 8) | creator[3];
		CFURLRef found = NULL;
		CHECK(LSGetApplicationForInfo(kLSUnknownType, code, NULL, kLSRolesAll, NULL, &found) == noErr);
		CHECK(found != NULL && [[[(__bridge NSURL *) found URLByResolvingSymlinksInPath] path] isEqual:app]);
		if (found != NULL)
			CFRelease(found);

		printf("own: %s\nown.txt: %s\ntyped: %s\nother: %s\n", [defaultApplication(own) UTF8String],
			[defaultApplication(named) UTF8String], [defaultApplication(typed) UTF8String], [defaultApplication(other) UTF8String]);
		CHECK([defaultApplication(own) isEqual:app]);
		CHECK([defaultApplication(named) isEqual:app]);
		CHECK([defaultApplication(typed) isEqual:app]);
		CHECK(![defaultApplication(other) isEqual:app]);

		for (NSString *document in @[ own, typed ]) {
			NSURL *url = [NSURL fileURLWithPath:document];
			NSArray *all = CFBridgingRelease(LSCopyApplicationURLsForURL((__bridge CFURLRef) url, kLSRolesAll));
			CHECK([[all valueForKeyPath:@"URLByResolvingSymlinksInPath.path"] containsObject:app]);
			Boolean accepts = false;
			CHECK(LSCanURLAcceptURL((__bridge CFURLRef) url, (__bridge CFURLRef) appURL, kLSRolesAll, kLSAcceptDefault, &accepts) == noErr);
			CHECK(accepts);
		}
		Boolean accepts = true;
		CHECK(LSCanURLAcceptURL((__bridge CFURLRef) [NSURL fileURLWithPath:other], (__bridge CFURLRef) appURL, kLSRolesAll,
			kLSAcceptDefault, &accepts) == noErr);
		CHECK(!accepts);

		// A document without an icon of its own has its application's icon for its type (Darling: the function AppKit asks)
		CFDataRef (*copyIcon)(const char *) = (CFDataRef (*)(const char *)) dlsym(RTLD_DEFAULT, "_LSCopyClassicIconData");
		if (copyIcon != NULL)
		{
			// The document's type is the one the bundle names, its creator the application's
			NSString *pictured = [dir stringByAppendingPathComponent:@"pictured document"];
			CHECK([[NSData data] writeToFile:pictured atomically:NO]);
			setFinderCodes(pictured, [[NSString stringWithFormat:@"%s%s", type, creator] UTF8String]);
			CFDataRef icon = copyIcon([pictured fileSystemRepresentation]);
			CHECK(icon != NULL && CFDataGetLength(icon) > 8);
			if (icon != NULL)
				CFRelease(icon);
			// and none for a type that the bundle does not name
			CHECK(copyIcon([own fileSystemRepresentation]) == NULL);
		}

		CFStringRef kind = NULL;
		CHECK(LSCopyKindStringForURL((__bridge CFURLRef) [NSURL fileURLWithPath:own], &kind) == noErr);
		printf("kind: %s\n", kind != NULL ? [(__bridge NSString *) kind UTF8String] : "(none)");
		if (kind != NULL)
			CFRelease(kind);

		// A file reference of type '****' accepts a dropped file of any type but opens none by itself
		NSString *any = [dir stringByAppendingPathComponent:@"Classic Viewer"];
		char anyCreator[5] = { 'X', creator[1], creator[2], creator[3], 0 };
		makeApplication(any, anyCreator, "****");
		NSURL *anyURL = [NSURL fileURLWithPath:any];
		CHECK(LSRegisterURL((__bridge CFURLRef) anyURL, true) == noErr);
		CHECK(![defaultApplication(other) isEqual:any]);
		accepts = false;
		CHECK(LSCanURLAcceptURL((__bridge CFURLRef) [NSURL fileURLWithPath:other], (__bridge CFURLRef) anyURL, kLSRolesAll,
			kLSAcceptDefault, &accepts) == noErr);
		CHECK(accepts);

		// A file that is no application is still refused
		CHECK(LSRegisterURL((__bridge CFURLRef) [NSURL fileURLWithPath:other], true) == kLSNotAnApplicationErr);

		[fm removeItemAtPath:dir error:NULL];
		CHECK(![defaultApplication(own) isEqual:app]);
	}
	printf("%s\n", g_failures == 0 ? "PASS" : "FAIL");
	return g_failures != 0;
}
