// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices: whether a directory is a package (kCFURLIsPackageKey) follows the types that
// registered applications declare. A directory is a package when its extension belongs to an
// exported or imported type that conforms to com.apple.package, or to a document type
// (CFBundleDocumentTypes) declared with LSTypeIsPackage; a document type without LSTypeIsPackage
// does not make one. The system's own imported declarations count too (.pages). The extension's case does not matter,
// the Finder's bundle bit makes a single directory a package, and a registration, also one by another process, counts
// from the next question on in a program that has asked before.
// Run with no arguments. It registers a throw-away application in ~/Applications, so run it only
// under Darling, not on a real Mac.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

extern char **environ;

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } else { printf("PASS %s\n", #cond); } } while (0)

// A fresh URL each time, so that no cached resource value is reused.
static int isPackage(NSString *path)
{
	NSURL *url = [NSURL fileURLWithPath:path isDirectory:YES];
	NSNumber *value = nil;
	if (![url getResourceValue:&value forKey:NSURLIsPackageKey error:NULL] || value == nil)
		return -1;
	return [value boolValue] ? 1 : 0;
}

// The same for a path that may be a symbolic link: no trailing slash, which would lead to its target.
static int linkIsPackage(NSString *path)
{
	NSURL *url = [NSURL fileURLWithPath:path isDirectory:NO];
	NSNumber *value = nil;
	if (![url getResourceValue:&value forKey:NSURLIsPackageKey error:NULL] || value == nil)
		return -1;
	return [value boolValue] ? 1 : 0;
}

// An application that declares one document type, a package with the extension.
static NSString *makeDocumentApplication(NSString *directory, NSString *name, NSString *extension)
{
	NSFileManager *fm = [NSFileManager defaultManager];
	NSString *app = [directory stringByAppendingPathComponent:[name stringByAppendingString:@".app"]];
	NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	[fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
	[fm copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:[macos stringByAppendingPathComponent:@"x"] error:NULL];
	NSDictionary *document = [NSDictionary dictionaryWithObjectsAndKeys:
		@"Package document", @"CFBundleTypeName",
		@"Viewer", @"CFBundleTypeRole",
		[NSArray arrayWithObject:extension], @"CFBundleTypeExtensions",
		[NSNumber numberWithBool:YES], @"LSTypeIsPackage",
		nil];
	NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
		[@"org.darlinghq.test." stringByAppendingString:name], @"CFBundleIdentifier",
		@"x", @"CFBundleExecutable",
		@"APPL", @"CFBundlePackageType",
		@"1", @"CFBundleVersion",
		@"x", @"CFBundleName",
		[NSArray arrayWithObject:document], @"CFBundleDocumentTypes",
		nil];
	[info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];
	return app;
}

static int registerApplication(const char *path)
{
	NSURL *url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];
	return LSRegisterURL((CFURLRef) url, true) == noErr ? 0 : 1;
}

int main(int argc, char **argv)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	if (argc == 3 && strcmp(argv[1], "register") == 0)
		return registerApplication(argv[2]);

	NSFileManager *fm = [NSFileManager defaultManager];
	NSString *apps = [NSHomeDirectory() stringByAppendingPathComponent:@"Applications"];
	[fm createDirectoryAtPath:apps withIntermediateDirectories:YES attributes:nil error:NULL];

	// Registrations of removed bundles stay in the database (as on macOS), so each run uses its own names. The process id
	// alone is not unique: after the container restarts the same ids come again, and a registration left by an earlier
	// run under the same names is found again as soon as the bundle is back at its path.
	NSString *tag = [NSString stringWithFormat:@"%d%08x", (int) getpid(), arc4random()];
	NSString *typeExtension = [@"darlingpkgtype" stringByAppendingString:tag];
	NSString *docExtension = [@"darlingpkgdoc" stringByAppendingString:tag];
	NSString *plainExtension = [@"darlingplaindoc" stringByAppendingString:tag];
	NSString *importedExtension = [@"darlingpkgimport" stringByAppendingString:tag];

	NSString *otherExtension = [@"darlingpkgother" stringByAppendingString:tag];
	NSString *unknownExtension = [@"darlingunknown" stringByAppendingString:tag];

	NSString *app = [apps stringByAppendingPathComponent:[NSString stringWithFormat:@"darlingpackagetypes%@.app", tag]];
	NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
	[fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
	[fm copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:[macos stringByAppendingPathComponent:@"x"] error:NULL];

	NSDictionary *exported = [NSDictionary dictionaryWithObjectsAndKeys:
		[@"org.darlinghq.test.packagetype" stringByAppendingString:tag], @"UTTypeIdentifier",
		[NSArray arrayWithObject:@"com.apple.package"], @"UTTypeConformsTo",
		[NSDictionary dictionaryWithObject:[NSArray arrayWithObject:typeExtension] forKey:@"public.filename-extension"], @"UTTypeTagSpecification",
		nil];
	NSDictionary *imported = [NSDictionary dictionaryWithObjectsAndKeys:
		[@"org.darlinghq.test.importedtype" stringByAppendingString:tag], @"UTTypeIdentifier",
		[NSArray arrayWithObject:@"com.apple.package"], @"UTTypeConformsTo",
		[NSDictionary dictionaryWithObject:[NSArray arrayWithObject:importedExtension] forKey:@"public.filename-extension"], @"UTTypeTagSpecification",
		nil];
	NSDictionary *packageDocument = [NSDictionary dictionaryWithObjectsAndKeys:
		@"Package document", @"CFBundleTypeName",
		@"Viewer", @"CFBundleTypeRole",
		[NSArray arrayWithObject:docExtension], @"CFBundleTypeExtensions",
		[NSNumber numberWithBool:YES], @"LSTypeIsPackage",
		nil];
	NSDictionary *plainDocument = [NSDictionary dictionaryWithObjectsAndKeys:
		@"Folder document", @"CFBundleTypeName",
		@"Viewer", @"CFBundleTypeRole",
		[NSArray arrayWithObject:plainExtension], @"CFBundleTypeExtensions",
		nil];
	NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
		[@"org.darlinghq.test.packagetypes" stringByAppendingString:tag], @"CFBundleIdentifier",
		@"x", @"CFBundleExecutable",
		@"APPL", @"CFBundlePackageType",
		@"1", @"CFBundleVersion",
		@"x", @"CFBundleName",
		[NSArray arrayWithObject:exported], @"UTExportedTypeDeclarations",
		[NSArray arrayWithObject:imported], @"UTImportedTypeDeclarations",
		[NSArray arrayWithObjects:packageDocument, plainDocument, nil], @"CFBundleDocumentTypes",
		nil];
	[info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];

	char dirTemplate[] = "/tmp/lspackagetypes.XXXXXX";
	NSString *dir = [NSString stringWithUTF8String:mkdtemp(dirTemplate)];
	NSString *typed = [dir stringByAppendingPathComponent:[@"a." stringByAppendingString:typeExtension]];
	NSString *document = [dir stringByAppendingPathComponent:[@"b." stringByAppendingString:docExtension]];
	NSString *plain = [dir stringByAppendingPathComponent:[@"c." stringByAppendingString:plainExtension]];
	NSString *application = [dir stringByAppendingPathComponent:@"d.app"];
	NSString *importedType = [dir stringByAppendingPathComponent:[@"e." stringByAppendingString:importedExtension]];
	NSString *pages = [dir stringByAppendingPathComponent:@"f.pages"];
	NSString *upperCase = [dir stringByAppendingPathComponent:[@"g." stringByAppendingString:[typeExtension uppercaseString]]];
	NSString *unknown = [dir stringByAppendingPathComponent:[@"h." stringByAppendingString:unknownExtension]];
	NSString *unknownWithBit = [dir stringByAppendingPathComponent:[@"i." stringByAppendingString:unknownExtension]];
	NSString *other = [dir stringByAppendingPathComponent:[@"j." stringByAppendingString:otherExtension]];
	NSString *link = [dir stringByAppendingPathComponent:@"k.app"];
	for (NSString *path in [NSArray arrayWithObjects:typed, document, plain, application, importedType, pages, upperCase,
		unknown, unknownWithBit, other, nil])
		[fm createDirectoryAtPath:path withIntermediateDirectories:NO attributes:nil error:NULL];

	[fm createSymbolicLinkAtPath:link withDestinationPath:application error:NULL];

	// kHasBundle (0x2000) in the Finder flags, big-endian at offset 8 of the Finder information.
	unsigned char finderInfo[32] = { 0 };
	finderInfo[8] = 0x20;
	CHECK(setxattr([unknownWithBit fileSystemRepresentation], XATTR_FINDERINFO_NAME, finderInfo, sizeof(finderInfo), 0, 0) == 0);

	// No application declares these extensions yet.
	CHECK(isPackage(typed) == 0);
	CHECK(isPackage(document) == 0);
	CHECK(isPackage(plain) == 0);
	CHECK(isPackage(application) == 1);
	CHECK(isPackage(importedType) == 0);
	CHECK(isPackage(pages) == 1);
	CHECK(isPackage(upperCase) == 0);
	CHECK(isPackage(other) == 0);
	CHECK(linkIsPackage(link) == 0);

	// The bit is one directory's, in both orders of asking.
	CHECK(isPackage(unknown) == 0);
	CHECK(isPackage(unknownWithBit) == 1);
	CHECK(isPackage(unknown) == 0);

	OSStatus status = LSRegisterURL((CFURLRef) [NSURL fileURLWithPath:app], true);
	CHECK(status == noErr);

	CHECK(isPackage(typed) == 1);
	CHECK(isPackage(document) == 1);
	CHECK(isPackage(plain) == 0);
	CHECK(isPackage(application) == 1);
	CHECK(isPackage(importedType) == 1);
	CHECK(isPackage(upperCase) == 1);
	CHECK(isPackage(unknown) == 0);
	CHECK(isPackage(other) == 0);

	// Another process registers an application while this one goes on asking.
	NSString *otherApp = makeDocumentApplication(apps, [@"darlingpackageother" stringByAppendingString:tag], otherExtension);
	const char *arguments[] = { argv[0], "register", [otherApp fileSystemRepresentation], NULL };
	const char *self = [[[NSBundle mainBundle] executablePath] fileSystemRepresentation];
	pid_t child = 0;
	int childStatus = -1;
	CHECK(posix_spawn(&child, self, NULL, NULL, (char *const *) arguments, environ) == 0);
	while (child > 0 && waitpid(child, &childStatus, WNOHANG) == 0)
	{
		NSAutoreleasePool *inner = [[NSAutoreleasePool alloc] init];
		isPackage(other);
		[inner drain];
	}
	CHECK(childStatus == 0);
	CHECK(isPackage(other) == 1);
	CHECK(isPackage(typed) == 1);
	CHECK(isPackage(plain) == 0);
	CHECK(isPackage(unknown) == 0);

	[fm removeItemAtPath:otherApp error:NULL];
	[fm removeItemAtPath:dir error:NULL];
	[fm removeItemAtPath:app error:NULL];
	printf(g_failures ? "FAILED (%d)\n" : "PASSED\n", g_failures);
	[pool drain];
	return g_failures != 0;
}
