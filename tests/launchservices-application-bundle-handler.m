// Copyright (C) 2026 Lubos Dolezel
//
// Guest test: the application that opens an application bundle is the bundle itself.
// Observed on macOS 26.7.3 and 10.14.4 through the same calls: -[NSWorkspace URLForApplicationToOpenURL:],
// LSCopyDefaultApplicationURLForURL and LSGetApplicationForURL answer the URL of a directory named *.app with
// that directory, whether or not its Info.plist exists or the bundle is registered. A folder is still opened by
// Finder, and a *.bundle directory is not answered with itself.
// Finder relies on this to decide whether an item can be opened before it launches an application by
// double-click (tests/launchservices-application-bundle-handler.m).
// A single-file classic application (Finder type 'APPL', no extension) is answered with itself too, as macOS
// 10.14.4 does.
#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#include <sys/xattr.h>

static int failures;

static void report(const char *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok)
        failures++;
}

static BOOL sameItem(NSURL *a, NSURL *b)
{
    return a != nil && b != nil && [[a URLByResolvingSymlinksInPath] isEqual:[b URLByResolvingSymlinksInPath]];
}

static void checkOpener(NSString *label, NSURL *item, NSURL *expected)
{
    NSURL *opener = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:item];
    report([[label stringByAppendingString:@": URLForApplicationToOpenURL:"] UTF8String], sameItem(opener, expected));

    CFURLRef def = LSCopyDefaultApplicationURLForURL((CFURLRef)item, kLSRolesAll, NULL);
    report([[label stringByAppendingString:@": LSCopyDefaultApplicationURLForURL"] UTF8String],
           sameItem((NSURL *)def, expected));
    if (def != NULL)
        CFRelease(def);

    CFURLRef old = NULL;
    OSStatus status = LSGetApplicationForURL((CFURLRef)item, kLSRolesAll, NULL, &old);
    report([[label stringByAppendingString:@": LSGetApplicationForURL"] UTF8String],
           status == noErr && sameItem((NSURL *)old, expected));
    if (old != NULL)
        CFRelease(old);
}

int main(void)
{
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat:@"appbundle.%d", getpid()]];
        NSString *app = [root stringByAppendingPathComponent:@"Foo.app"];
        NSString *bare = [root stringByAppendingPathComponent:@"Bare.app"];
        NSString *dir = [root stringByAppendingPathComponent:@"plain folder"];
        [fm createDirectoryAtPath:[app stringByAppendingPathComponent:@"Contents/MacOS"] withIntermediateDirectories:YES attributes:nil error:NULL];
        [fm createDirectoryAtPath:bare withIntermediateDirectories:YES attributes:nil error:NULL];
        [fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:NULL];
        NSDictionary *info = @{
            @"CFBundleIdentifier": @"org.darlinghq.test.appbundlehandler",
            @"CFBundleExecutable": @"Foo",
            @"CFBundlePackageType": @"APPL",
        };
        [info writeToFile:[app stringByAppendingPathComponent:@"Contents/Info.plist"] atomically:YES];

        NSURL *appURL = [NSURL fileURLWithPath:app isDirectory:YES];
        NSURL *bareURL = [NSURL fileURLWithPath:bare isDirectory:YES];
        NSURL *dirURL = [NSURL fileURLWithPath:dir isDirectory:YES];

        checkOpener(@"unregistered application bundle", appURL, appURL);
        checkOpener(@"directory named .app without Info.plist", bareURL, bareURL);
        LSRegisterURL((CFURLRef)appURL, true);
        checkOpener(@"registered application bundle", appURL, appURL);

        NSURL *opener = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:dirURL];
        report("a folder is still opened by Finder", [[opener lastPathComponent] isEqualToString:@"Finder.app"]);

        // A data fork in PEF form is classic code.
        NSString *classic = [root stringByAppendingPathComponent:@"Classic"];
        [fm createFileAtPath:classic contents:[@"Joy!peffpwpc" dataUsingEncoding:NSASCIIStringEncoding] attributes:nil];
        unsigned char finderInfo[32] = "APPLTEST";
        report("set the Finder type",
               setxattr([classic fileSystemRepresentation], "com.apple.FinderInfo", finderInfo, sizeof(finderInfo), 0, 0) == 0);
        NSURL *classicURL = [NSURL fileURLWithPath:classic isDirectory:NO];
        checkOpener(@"classic application", classicURL, classicURL);

        [fm removeItemAtPath:root error:NULL];
    }
    return failures != 0;
}
