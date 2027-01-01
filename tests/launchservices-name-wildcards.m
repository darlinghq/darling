// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreServices
// Copyright (C) 2026 Darling contributors
//
// LSFindApplicationForInfo takes the name of an application as it is: "%" and "_" in it are no wildcards, so a name
// finds its own application even when one registered before it would match as a pattern. The bundles are made in a
// temporary folder and removed; their registrations stay, as there is no call that removes one. Prints PASS on success.
#import <Foundation/Foundation.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int failures;

static void expect(BOOL condition, const char *what) {
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", what);
        failures++;
    }
}

static void registerApplication(NSString *directory, NSString *name) {
    NSString *app = [directory stringByAppendingPathComponent: name];
    NSDictionary *info = [NSDictionary dictionaryWithObjectsAndKeys:
            [@"org.darlinghq.test.wildcards." stringByAppendingString: [name stringByReplacingOccurrencesOfString: @" " withString: @"-"]],
            @"CFBundleIdentifier", @"APPL", @"CFBundlePackageType", nil];

    expect([[NSFileManager defaultManager] createDirectoryAtPath: [app stringByAppendingPathComponent: @"Contents"]
                                    withIntermediateDirectories: YES attributes: nil error: NULL] &&
                   [info writeToFile: [app stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: YES] &&
                   LSRegisterURL((CFURLRef) [NSURL fileURLWithPath: app], true) == noErr,
           "register an application");
}

// The file name of the application found for a name, or nil.
static NSString *found(NSString *name) {
    CFURLRef url = NULL;
    if (LSFindApplicationForInfo(kLSUnknownCreator, NULL, (CFStringRef) name, NULL, &url) != noErr)
        return nil;
    return [[(NSURL *) url autorelease] lastPathComponent];
}

int main(void) {
    @autoreleasepool {
        char template[] = "/tmp/name-wildcards-XXXXXX";
        if (mkdtemp(template) == NULL)
            return 2;
        NSString *directory = [NSString stringWithUTF8String: template];
        NSString *spaced = [NSString stringWithFormat: @"Wild Card%d.app", getpid()];
        NSString *underscored = [NSString stringWithFormat: @"Wild_Card%d.app", getpid()];

        registerApplication(directory, spaced);
        registerApplication(directory, underscored);
        expect([found(underscored) isEqualToString: underscored], "\"_\" stands for itself");
        expect([found(spaced) isEqualToString: spaced], "a plain name");
        expect(found([NSString stringWithFormat: @"Wild%%%d.app", getpid()]) == nil, "\"%\" stands for itself");

        [[NSFileManager defaultManager] removeItemAtPath: directory error: NULL];
        if (failures == 0)
            printf("PASS\n");
    }
    return failures == 0 ? 0 : 1;
}
