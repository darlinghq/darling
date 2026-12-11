// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices: a package document (a directory such as Project.xcodeproj) is resolved to the application
// whose document type claims the package's content type, which that application declares as an exported type
// conforming to com.apple.package. This is what "open Project.xcodeproj" needs before it can launch anything.
// Run with no arguments. Prints FAIL lines and exits 1 on a failure.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSString *pathOf(CFURLRef url)
{
	return url != NULL ? [[(NSURL *) url path] stringByStandardizingPath] : @"(none)";
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		NSFileManager *fm = [NSFileManager defaultManager];
		NSString *root = [NSHomeDirectory() stringByAppendingPathComponent:@"Applications"];
		// Registrations of removed bundles stay in the database, so each run uses its own names.
		NSString *tag = [NSString stringWithFormat:@"%d%08x", (int) getpid(), arc4random()];
		NSString *app = [root stringByAppendingPathComponent:[NSString stringWithFormat:@"pkgdocide%@.app", tag]];
		NSString *macos = [app stringByAppendingPathComponent:@"Contents/MacOS"];
		NSString *ext = [@"pkgdoc" stringByAppendingString:tag];
		NSString *type = [@"org.darlinghq.test.pkgdoc" stringByAppendingString:tag];
		NSString *project = [root stringByAppendingPathComponent:[NSString stringWithFormat:@"Demo%@.%@", tag, ext]];

		[fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL];
		[fm copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:[macos stringByAppendingPathComponent:@"x"] error:NULL];
		[fm createDirectoryAtPath:project withIntermediateDirectories:YES attributes:nil error:NULL];
		[@"x" writeToFile:[project stringByAppendingPathComponent:@"project.txt"] atomically:YES encoding:NSUTF8StringEncoding error:NULL];
		[@{
			@"CFBundleIdentifier" : [@"org.darlinghq.test.pkgdocide" stringByAppendingString:tag],
			@"CFBundleExecutable" : @"x",
			@"CFBundlePackageType" : @"APPL",
			@"CFBundleDocumentTypes" : @[ @{ @"CFBundleTypeName" : @"Project", @"CFBundleTypeRole" : @"Editor",
				@"LSHandlerRank" : @"Default", @"LSItemContentTypes" : @[ type ] } ],
			@"UTExportedTypeDeclarations" : @[ @{ @"UTTypeIdentifier" : type, @"UTTypeConformsTo" : @[ @"com.apple.package" ],
				@"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ ext ] } } ],
		} writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];

		NSURL *appURL = [NSURL fileURLWithPath:app isDirectory:YES];
		NSURL *projectURL = [NSURL fileURLWithPath:project isDirectory:YES];
		CHECK(LSRegisterURL((CFURLRef) appURL, true) == noErr);

		CFURLRef byContentType = LSCopyDefaultApplicationURLForContentType((CFStringRef) type, kLSRolesAll, NULL);
		CHECK([pathOf(byContentType) isEqualToString:[app stringByStandardizingPath]]);

		CFURLRef byURL = LSCopyDefaultApplicationURLForURL((CFURLRef) projectURL, kLSRolesAll, NULL);
		CHECK([pathOf(byURL) isEqualToString:[app stringByStandardizingPath]]);

		CFURLRef byInfo = NULL;
		CHECK(LSGetApplicationForInfo(kLSUnknownType, kLSUnknownCreator, (CFStringRef) ext, kLSRolesAll, NULL, &byInfo) == noErr);
		CHECK([pathOf(byInfo) isEqualToString:[app stringByStandardizingPath]]);

		[fm removeItemAtPath:app error:NULL];
		[fm removeItemAtPath:project error:NULL];
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
