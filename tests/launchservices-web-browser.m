// Copyright (C) 2026 Lubos Dolezel
//
// There is an application that opens web addresses: LSCopyDefaultApplicationURLForURL, LSGetApplicationForURL and
// -[NSWorkspace URLForApplicationToOpenURL:] give one for http and https URLs, whose bundle declares the URL's
// scheme, and LSCopyApplicationURLsForURL lists it (observed on macOS 26.7.3: Safari for all of them; programs that
// let the user preview a page in a browser look for it like this). With --open, the URL is also opened with that
// application (LSOpenFromURLSpec with the application), which must succeed; in Darling the page then shows in the
// host's browser. Exits 1 on a failure.
//   launchservices-web-browser [--open]
#import <Cocoa/Cocoa.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>

static int failures;

static void report(NSString *name, BOOL ok)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [name UTF8String]);
    if (!ok)
        failures++;
}

// Whether the application's bundle declares the URL scheme.
static BOOL declaresScheme(NSURL *app, NSString *scheme)
{
    NSBundle *bundle = app != nil ? [NSBundle bundleWithURL: app] : nil;
    for (NSDictionary *type in [bundle objectForInfoDictionaryKey: @"CFBundleURLTypes"])
        for (NSString *declared in [type objectForKey: @"CFBundleURLSchemes"])
            if ([declared caseInsensitiveCompare: scheme] == NSOrderedSame)
                return YES;
    return NO;
}

static NSURL *checkScheme(NSString *string)
{
    NSURL *url = [NSURL URLWithString: string];
    NSString *scheme = [url scheme];

    CFErrorRef error = NULL;
    NSURL *viewer = (NSURL *) LSCopyDefaultApplicationURLForURL((CFURLRef) url, kLSRolesViewer, &error);
    report([NSString stringWithFormat: @"LSCopyDefaultApplicationURLForURL %@ (viewer) gives an application declaring %@: %@",
                     string, scheme, viewer], declaresScheme(viewer, scheme));
    if (error != NULL)
        CFRelease(error);

    NSURL *any = (NSURL *) LSCopyDefaultApplicationURLForURL((CFURLRef) url, kLSRolesAll, NULL);
    report([NSString stringWithFormat: @"LSCopyDefaultApplicationURLForURL %@ (all roles) is the same application", string],
           viewer != nil && [any isEqual: viewer]);

    CFURLRef found = NULL;
    OSStatus status = LSGetApplicationForURL((CFURLRef) url, kLSRolesAll, NULL, &found);
    report([NSString stringWithFormat: @"LSGetApplicationForURL %@ succeeds with the same application (status %d)", string,
                     (int) status], status == noErr && found != NULL && viewer != nil && CFEqual(found, (CFURLRef) viewer));
    if (found != NULL)
        CFRelease(found);

    NSArray *all = (NSArray *) LSCopyApplicationURLsForURL((CFURLRef) url, kLSRolesViewer);
    report([NSString stringWithFormat: @"LSCopyApplicationURLsForURL %@ lists it", string],
           viewer != nil && [all containsObject: viewer]);
    [all release];

    NSURL *workspace = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL: url];
    report([NSString stringWithFormat: @"-[NSWorkspace URLForApplicationToOpenURL:] %@ is the same application", string],
           viewer != nil && [workspace isEqual: viewer]);

    [any release];
    return [viewer autorelease];
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    BOOL open = argc > 1 && strcmp(argv[1], "--open") == 0;
    @autoreleasepool {
        checkScheme(@"http://example.org/");
        NSURL *browser = checkScheme(@"https://example.org/index.html");

        if (open && browser != nil) {
            NSURL *page = [NSURL URLWithString: @"https://example.org/"];
            LSLaunchURLSpec spec = { 0 };
            spec.appURL = (CFURLRef) browser;
            spec.itemURLs = (CFArrayRef) [NSArray arrayWithObject: page];
            spec.launchFlags = kLSLaunchDontSwitch;
            OSStatus status = LSOpenFromURLSpec(&spec, NULL);
            report([NSString stringWithFormat: @"the URL opens with that application (status %d)", (int) status],
                   status == noErr);
        }
    }
    printf(failures ? "FAILED\n" : "PASS\n");
    return failures != 0;
}
