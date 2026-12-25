// CFLAGS: -framework Foundation -framework CoreServices -fno-objc-arc
// Copyright (C) 2026 Lubos Dolezel
//
// LaunchServices: a package document (a directory such as Project.xcodeproj) is resolved to the application
// whose document type claims the package's content type, which that application declares as an exported type
// conforming to com.apple.package. This is what "open Project.xcodeproj" needs before it can launch anything.
// Run with no arguments. Prints FAIL lines and exits 1 on a failure.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static NSString *pathOf(CFURLRef url)
{
	return url != NULL ? [[(NSURL *) url path] stringByResolvingSymlinksInPath] : @"(none)";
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

		char dirTemplate[] = "/tmp/lspkgdoc.XXXXXX";
		char *tmp = mkdtemp(dirTemplate);
		CHECK(tmp != NULL);
		if (tmp == NULL)
			return 1;
		NSString *tmpDir = [NSString stringWithUTF8String:tmp];
		NSString *project = [tmpDir stringByAppendingPathComponent:[NSString stringWithFormat:@"Demo%@.%@", tag, ext]];

		CHECK([fm createDirectoryAtPath:macos withIntermediateDirectories:YES attributes:nil error:NULL]);
		CHECK([fm copyItemAtPath:[[NSBundle mainBundle] executablePath] toPath:[macos stringByAppendingPathComponent:@"x"] error:NULL]);
		CHECK([fm createDirectoryAtPath:project withIntermediateDirectories:YES attributes:nil error:NULL]);
		CHECK([@"x" writeToFile:[project stringByAppendingPathComponent:@"project.txt"] atomically:YES encoding:NSUTF8StringEncoding error:NULL]);
		NSDictionary *infoPlist = @{
			@"CFBundleIdentifier" : [@"org.darlinghq.test.pkgdocide" stringByAppendingString:tag],
			@"CFBundleExecutable" : @"x",
			@"CFBundlePackageType" : @"APPL",
			@"CFBundleDocumentTypes" : @[ @{ @"CFBundleTypeName" : @"Project", @"CFBundleTypeRole" : @"Editor",
				@"LSHandlerRank" : @"Default", @"LSItemContentTypes" : @[ type ] } ],
			@"UTExportedTypeDeclarations" : @[ @{ @"UTTypeIdentifier" : type, @"UTTypeConformsTo" : @[ @"com.apple.package" ],
				@"UTTypeTagSpecification" : @{ @"public.filename-extension" : @[ ext ] } } ],
		};
		CHECK([infoPlist writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES]);

		NSURL *appURL = [NSURL fileURLWithPath:app isDirectory:YES];
		NSURL *projectURL = [NSURL fileURLWithPath:project isDirectory:YES];
		NSString *expectedApp = [app stringByResolvingSymlinksInPath];

		CFURLRef preType = LSCopyDefaultApplicationURLForContentType((CFStringRef) type, kLSRolesAll, NULL);
		CHECK(preType == NULL);
		if (preType != NULL)
			CFRelease(preType);
		CFURLRef preURL = LSCopyDefaultApplicationURLForURL((CFURLRef) projectURL, kLSRolesAll, NULL);
		CHECK(preURL == NULL || ![pathOf(preURL) isEqualToString:expectedApp]);
		if (preURL != NULL)
			CFRelease(preURL);
		CFURLRef preInfo = NULL;
		OSStatus preInfoStatus = LSGetApplicationForInfo(kLSUnknownType, kLSUnknownCreator, (CFStringRef) ext, kLSRolesAll, NULL, &preInfo);
		CHECK(preInfoStatus == kLSApplicationNotFoundErr && preInfo == NULL);
		if (preInfo != NULL)
			CFRelease(preInfo);

		CHECK(LSRegisterURL((CFURLRef) appURL, true) == noErr);

		// A fresh URL avoids resource values cached while the extension was unregistered.
		NSURL *postProjectURL = [NSURL fileURLWithPath:project isDirectory:YES];
		NSNumber *isPkg = nil;
		NSString *uti = nil;
		CHECK([postProjectURL getResourceValue:&isPkg forKey:NSURLIsPackageKey error:NULL] && [isPkg boolValue]);
		CHECK([postProjectURL getResourceValue:&uti forKey:NSURLTypeIdentifierKey error:NULL] && [uti isEqualToString:type]);

		CFURLRef byContentType = LSCopyDefaultApplicationURLForContentType((CFStringRef) type, kLSRolesAll, NULL);
		CHECK([pathOf(byContentType) isEqualToString:expectedApp]);
		if (byContentType != NULL)
			CFRelease(byContentType);

		CFURLRef byURL = LSCopyDefaultApplicationURLForURL((CFURLRef) postProjectURL, kLSRolesAll, NULL);
		CHECK([pathOf(byURL) isEqualToString:expectedApp]);
		if (byURL != NULL)
			CFRelease(byURL);

		CFURLRef byInfo = NULL;
		CHECK(LSGetApplicationForInfo(kLSUnknownType, kLSUnknownCreator, (CFStringRef) ext, kLSRolesAll, NULL, &byInfo) == noErr);
		CHECK([pathOf(byInfo) isEqualToString:expectedApp]);
		if (byInfo != NULL)
			CFRelease(byInfo);

		[fm removeItemAtPath:app error:NULL];
		[fm removeItemAtPath:tmpDir error:NULL];
	}
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
