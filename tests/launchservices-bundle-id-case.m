// Copyright (C) 2026 Lubos Dolezel
//
// Launch Services compares bundle identifiers without regard to case: LSCopyApplicationURLsForBundleIdentifier,
// LSFindApplicationForInfo and NSWorkspace find an application by its identifier in any case (observed on macOS
// 26.7.3 with TextEdit). In Darling it also registers an application of its own and makes it the default handler of
// a throw-away URL scheme by its identifier in upper case; the scheme must then lead to the application. That part
// changes the handler settings, so it runs only with --set-handler. Exits 1 on a failure.
//   launchservices-bundle-id-case <identifier of an installed application> [--set-handler]
#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void report(NSString *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [name UTF8String]);
    if (!ok)
        failures++;
}

static void checkIdentifier(NSString *identifier, NSURL *expected)
{
    NSArray *all = (NSArray *) LSCopyApplicationURLsForBundleIdentifier((CFStringRef) identifier, NULL);
    report([NSString stringWithFormat: @"LSCopyApplicationURLsForBundleIdentifier %@", identifier],
           expected != nil && [all containsObject: expected]);
    [all release];

    CFURLRef found = NULL;
    OSStatus status = LSFindApplicationForInfo(kLSUnknownCreator, (CFStringRef) identifier, NULL, NULL, &found);
    report([NSString stringWithFormat: @"LSFindApplicationForInfo %@ (status %d)", identifier, (int) status],
           status == noErr && found != NULL && expected != nil && CFEqual(found, (CFURLRef) expected));
    if (found != NULL)
        CFRelease(found);

    report([NSString stringWithFormat: @"-[NSWorkspace URLForApplicationWithBundleIdentifier:] %@", identifier],
           expected != nil &&
               [[[NSWorkspace sharedWorkspace] URLForApplicationWithBundleIdentifier: identifier] isEqual: expected]);
}

static void checkHandler(void)
{
    NSString *tag = [NSString stringWithFormat: @"%d", (int) getpid()];
    NSString *identifier = [@"org.darlinghq.test.IdCase" stringByAppendingString: tag];
    NSString *scheme = [@"darlingidcase" stringByAppendingString: tag];
    NSString *bundle = [NSString stringWithFormat: @"/private/tmp/idcase%@.app", tag];
    NSFileManager *files = [NSFileManager defaultManager];

    [files createDirectoryAtPath: [bundle stringByAppendingPathComponent: @"Contents/MacOS"]
        withIntermediateDirectories: YES attributes: nil error: NULL];
    [files copyItemAtPath: [[NSBundle mainBundle] executablePath]
                   toPath: [bundle stringByAppendingPathComponent: @"Contents/MacOS/helper"] error: NULL];
    [@{
        @"CFBundleIdentifier" : identifier,
        @"CFBundleExecutable" : @"helper",
        @"CFBundlePackageType" : @"APPL",
        @"CFBundleURLTypes" : @[ @{@"CFBundleURLName" : identifier, @"CFBundleURLSchemes" : @[ scheme ]} ],
    } writeToFile: [bundle stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES];

    NSURL *application = [NSURL fileURLWithPath: bundle isDirectory: YES];
    report(@"the application is registered", LSRegisterURL((CFURLRef) application, true) == noErr);
    report(@"LSSetDefaultHandlerForURLScheme with the identifier in upper case",
           LSSetDefaultHandlerForURLScheme((CFStringRef) scheme, (CFStringRef) [identifier uppercaseString]) == noErr);

    NSURL *handler = [[NSWorkspace sharedWorkspace]
        URLForApplicationToOpenURL: [NSURL URLWithString: [scheme stringByAppendingString: @"://x"]]];
    report([NSString stringWithFormat: @"the scheme's application is the registered one: %@", [handler path]],
           [[[handler path] lastPathComponent] isEqualToString: [bundle lastPathComponent]]);
    [files removeItemAtPath: bundle error: NULL];
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (argc < 2) {
        fprintf(stderr, "usage: %s <identifier of an installed application> [--set-handler]\n", argv[0]);
        return 2;
    }
    @autoreleasepool {
        NSString *identifier = [NSString stringWithUTF8String: argv[1]];
        NSURL *expected = [[NSWorkspace sharedWorkspace] URLForApplicationWithBundleIdentifier: identifier];
        checkIdentifier(identifier, expected);
        checkIdentifier([identifier uppercaseString], expected);
        checkIdentifier([identifier lowercaseString], expected);

        CFArrayRef unknown = LSCopyApplicationURLsForBundleIdentifier(CFSTR("org.darlinghq.test.nosuch"), NULL);
        report(@"an unknown identifier finds nothing", unknown == NULL);
        if (argc > 2 && strcmp(argv[2], "--set-handler") == 0)
            checkHandler();
    }
    printf(failures ? "FAILED\n" : "PASS\n");
    return failures != 0;
}
