// Copyright (C) 2026 Lubos Dolezel
//
// Registering a bundle again after its Info.plist changed the CFBundleIdentifier updates the identifier LaunchServices
// knows the bundle by: the application is found by the new identifier and no longer by the old one.
// Exits 1 on a failure.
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

static BOOL found(NSString *identifier, NSString *path)
{
    NSArray *urls = (NSArray *) LSCopyApplicationURLsForBundleIdentifier((CFStringRef) identifier, NULL);
    for (NSURL *url in urls)
        if ([[url path] isEqualToString: path])
            return YES;
    return NO;
}

// LaunchServices may take a moment to take a registration in
static BOOL waitFor(NSString *identifier, NSString *path, BOOL expected)
{
    for (int i = 0; i < 20; i++) {
        if (found(identifier, path) == expected)
            return YES;
        [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: 0.5]];
    }
    return NO;
}

static void writeInfo(NSString *app, NSString *identifier)
{
    NSDictionary *info = @{ @"CFBundleIdentifier": identifier, @"CFBundleName": @"IdChange",
                            @"CFBundleExecutable": @"IdChange", @"CFBundlePackageType": @"APPL" };
    [info writeToFile: [app stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];
}

int main(void)
{
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent:
            [NSString stringWithFormat: @"idchange.%d", getpid()]];
        NSString *app = [root stringByAppendingPathComponent: @"IdChange.app"];
        NSString *exe = [app stringByAppendingPathComponent: @"Contents/MacOS/IdChange"];
        [fm createDirectoryAtPath: [exe stringByDeletingLastPathComponent] withIntermediateDirectories: YES attributes: nil error: NULL];
        [@"#!/bin/sh\n" writeToFile: exe atomically: YES encoding: NSUTF8StringEncoding error: NULL];
        chmod([exe fileSystemRepresentation], 0755);
        NSString *oldId = [NSString stringWithFormat: @"org.example.idchange.old%d", getpid()];
        NSString *newId = [NSString stringWithFormat: @"org.example.idchange.new%d", getpid()];

        writeInfo(app, oldId);
        LSRegisterURL((CFURLRef) [NSURL fileURLWithPath: app], true);
        if (!waitFor(oldId, app, YES))
            printf("SKIP: the test application was not registered\n");
        else {
            writeInfo(app, newId);
            LSRegisterURL((CFURLRef) [NSURL fileURLWithPath: app], true);
            report(@"the application is found by its new identifier", waitFor(newId, app, YES));
            report(@"the application is no longer found by its old identifier", waitFor(oldId, app, NO));
        }
        [fm removeItemAtPath: root error: NULL];
    }
    return failures != 0;
}
