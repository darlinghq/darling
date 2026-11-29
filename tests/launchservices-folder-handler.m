// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: the default handler of folders when another application claims public.folder.
// On macOS 26.7.3 (observed through the same calls, with the applications of the system that claim
// folders: QuickTime Player, Archive Utility, Books) Finder stays the default handler:
// - LSCopyDefaultRoleHandlerForContentType(public.folder, kLSRolesAll) is com.apple.finder;
// - -[NSWorkspace URLForApplicationToOpenURL:] of a directory is Finder.app;
// - Finder is also the first of the applications that claim the folder type.
// The test registers an application that claims public.folder (role Viewer, rank Owner, the highest) and checks
// the same on Darling. It must run where Finder is installed (/System/Library/CoreServices/Finder.app).
// The claiming application must not have a bundle identifier of the system vendors (com.apple.*, org.darlinghq.*):
// those are platform applications and are listed before the user's whatever their rank.
#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#include <sys/stat.h>

static int failures;

static void report(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat:@"folderclaim.%d", getpid()]];
        NSString *app = [root stringByAppendingPathComponent:@"FolderClaim.app"];
        NSString *dir = [root stringByAppendingPathComponent:@"plain folder"];
        [fm createDirectoryAtPath:[app stringByAppendingPathComponent:@"Contents/MacOS"] withIntermediateDirectories:YES attributes:nil error:NULL];
        [fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:NULL];
        NSDictionary *info = @{
            @"CFBundleIdentifier": @"com.example.test.folderclaim",
            @"CFBundleName": @"FolderClaim",
            @"CFBundleExecutable": @"FolderClaim",
            @"CFBundlePackageType": @"APPL",
            @"CFBundleDocumentTypes": @[ @{
                @"CFBundleTypeName": @"Folder",
                @"CFBundleTypeRole": @"Viewer",
                @"LSHandlerRank": @"Owner",
                @"LSItemContentTypes": @[ @"public.folder" ],
            } ],
        };
        [info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];
        [@"#!/bin/sh\n" writeToFile:[app stringByAppendingPathComponent:@"Contents/MacOS/FolderClaim"] atomically:YES encoding:NSUTF8StringEncoding error:NULL];
        chmod([[app stringByAppendingPathComponent:@"Contents/MacOS/FolderClaim"] fileSystemRepresentation], 0755);

        NSURL *appURL = [NSURL fileURLWithPath:app isDirectory:YES];
        NSURL *dirURL = [NSURL fileURLWithPath:dir isDirectory:YES];
        report("LSRegisterURL of the claiming application", LSRegisterURL((CFURLRef)appURL, true) == noErr);

        CFStringRef handler = LSCopyDefaultRoleHandlerForContentType(kUTTypeFolder, kLSRolesAll);
        report("default handler of public.folder is Finder",
               handler != NULL && [(NSString *)handler isEqualToString:@"com.apple.finder"]);
        if (handler != NULL)
            CFRelease(handler);

        NSURL *opener = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:dirURL];
        report("URLForApplicationToOpenURL: of a directory is Finder.app",
               [[opener lastPathComponent] isEqualToString:@"Finder.app"]);

        CFURLRef def = LSCopyDefaultApplicationURLForURL((CFURLRef)dirURL, kLSRolesAll, NULL);
        report("LSCopyDefaultApplicationURLForURL of a directory is Finder.app",
               def != NULL && [[(NSURL *)def lastPathComponent] isEqualToString:@"Finder.app"]);
        if (def != NULL)
            CFRelease(def);

        [fm removeItemAtPath:root error:NULL];
    }
    return failures != 0;
}
