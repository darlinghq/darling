// Copyright (C) 2026 Lubos Dolezel
//
// The default handler of plain text stays TextEdit when other applications claim public.plain-text, or the txt name
// extension, with any handler rank, even Owner. Observed on macOS 10.14.4: a test application registered with such a
// claim is listed among the applications for a .txt file, and LSCopyDefaultRoleHandlerForContentType,
// -[NSWorkspace URLForApplicationToOpenURL:], LSCopyDefaultApplicationURLForURL and LSGetApplicationForURL still give
// TextEdit for all of the claims. (macOS 26.7.3 does not register a test application from a temporary directory, so
// the test prints SKIP there.) Needs TextEdit installed. Exits 1 on a failure.
#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;

static void report(NSString *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [name UTF8String]);
    if (!ok)
        failures++;
}

static NSString *textEditPath(NSURL *url)
{
    return [[url path] lastPathComponent];
}

int main(void)
{
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat: @"texthandler.%d", getpid()]];
        [fm createDirectoryAtPath: root withIntermediateDirectories: YES attributes: nil error: NULL];
        NSString *file = [root stringByAppendingPathComponent: @"note.txt"];
        [@"text\n" writeToFile: file atomically: YES encoding: NSUTF8StringEncoding error: NULL];
        NSURL *fileURL = [NSURL fileURLWithPath: file];

        NSMutableArray *apps = [NSMutableArray array];
        for (NSString *how in @[@"uti", @"extension"])
            for (NSString *rank in @[@"Owner", @"Default", @"Alternate"]) {
                NSString *name = [NSString stringWithFormat: @"Claim%@%@", how, rank];
                NSString *app = [root stringByAppendingPathComponent: [name stringByAppendingString: @".app"]];
                NSString *exe = [app stringByAppendingPathComponent: [@"Contents/MacOS/" stringByAppendingString: name]];
                [fm createDirectoryAtPath: [exe stringByDeletingLastPathComponent] withIntermediateDirectories: YES attributes: nil error: NULL];
                NSMutableDictionary *type = [@{ @"CFBundleTypeName": @"Text", @"CFBundleTypeRole": @"Editor", @"LSHandlerRank": rank } mutableCopy];
                if ([how isEqualToString: @"uti"])
                    type[@"LSItemContentTypes"] = @[ @"public.plain-text" ];
                else
                    type[@"CFBundleTypeExtensions"] = @[ @"txt" ];
                NSDictionary *info = @{
                    @"CFBundleIdentifier": [@"org.example.test." stringByAppendingString: [name lowercaseString]],
                    @"CFBundleName": name, @"CFBundleExecutable": name, @"CFBundlePackageType": @"APPL",
                    @"CFBundleDocumentTypes": @[ type ] };
                [info writeToFile: [app stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];
                [@"#!/bin/sh\n" writeToFile: exe atomically: YES encoding: NSUTF8StringEncoding error: NULL];
                chmod([exe fileSystemRepresentation], 0755);
                LSRegisterURL((CFURLRef) [NSURL fileURLWithPath: app], true);
                [apps addObject: app];
            }
        // LaunchServices may take a moment to take the registrations in
        NSArray *listed = nil;
        for (int i = 0; i < 20; i++) {
            listed = (NSArray *) LSCopyApplicationURLsForURL((CFURLRef) fileURL, kLSRolesAll);
            if ([listed count] > [apps count] / 2)
                break;
            [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.5]];
        }
        BOOL claimed = NO;
        for (NSURL *url in listed)
            if ([[[url path] lastPathComponent] hasPrefix: @"Claim"])
                claimed = YES;
        BOOL textEditListed = NO;
        for (NSURL *url in listed)
            if ([textEditPath(url) isEqualToString: @"TextEdit.app"])
                textEditListed = YES;
        report(@"TextEdit is among the applications for a .txt file", textEditListed);
        NSArray *byId = (NSArray *) LSCopyApplicationURLsForBundleIdentifier(CFSTR("com.apple.TextEdit"), NULL);
        report(@"LSCopyApplicationURLsForBundleIdentifier finds com.apple.TextEdit",
               [byId count] > 0 && [textEditPath([byId objectAtIndex: 0]) isEqualToString: @"TextEdit.app"]);
        if (!claimed)
            printf("SKIP: the test applications were not registered, so there is nothing to rank against\n");
        else {
            report(@"the test applications are listed for the .txt file", claimed);
            CFStringRef handler = LSCopyDefaultRoleHandlerForContentType(CFSTR("public.plain-text"), kLSRolesAll);
            report(@"the default handler of public.plain-text is TextEdit",
                   handler != NULL && [(NSString *) handler isEqualToString: @"com.apple.TextEdit"]);
            if (handler != NULL)
                CFRelease(handler);
            NSURL *opener = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL: fileURL];
            report(@"URLForApplicationToOpenURL: of a .txt file is TextEdit.app",
                   [textEditPath(opener) isEqualToString: @"TextEdit.app"]);
            CFURLRef def = LSCopyDefaultApplicationURLForURL((CFURLRef) fileURL, kLSRolesAll, NULL);
            report(@"LSCopyDefaultApplicationURLForURL of a .txt file is TextEdit.app",
                   def != NULL && [textEditPath((NSURL *) def) isEqualToString: @"TextEdit.app"]);
            if (def != NULL)
                CFRelease(def);
            CFURLRef got = NULL;
            OSStatus status = LSGetApplicationForURL((CFURLRef) fileURL, kLSRolesAll, NULL, &got);
            report(@"LSGetApplicationForURL of a .txt file is TextEdit.app",
                   status == noErr && got != NULL && [textEditPath((NSURL *) got) isEqualToString: @"TextEdit.app"]);
            if (got != NULL)
                CFRelease(got);
        }
        [fm removeItemAtPath: root error: NULL];
    }
    return failures != 0;
}
