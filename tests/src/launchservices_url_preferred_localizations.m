// Copyright (C) 2026 Lubos Dolezel
//
// -[NSURL ls_preferredLocalizations] (LaunchServices SPI, not declared in any SDK header).
// Observed on macOS 10.14.4 and 26.7.3: the getter answers nil for the URL of a bundle, a plain directory, a
// package directory, a regular file, a missing file and a non-file URL, also after ls_setPreferredLocalizations:
// was sent. This test pins that the selectors exist and answer so (no unrecognized-selector exception).
// Build without ARC and link CoreServices (the category lives in LaunchServices); prints PASS or FAIL.
#import <Foundation/Foundation.h>
#import <objc/message.h>
#include <stdio.h>

@interface NSURL (LSPreferredLocalizationsSPI)
- (id) ls_preferredLocalizations;
- (void) ls_setPreferredLocalizations: (id) localizations;
@end

static int failures;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); failures++; } } while (0)

int main(void) {
    @autoreleasepool {
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *root = [NSTemporaryDirectory() stringByAppendingPathComponent: [NSString stringWithFormat: @"lsprefloc-%d", getpid()]];
        NSString *bundle = [root stringByAppendingPathComponent: @"B.bundle"];
        NSString *plain = [root stringByAppendingPathComponent: @"Plain"];
        NSString *pkg = [root stringByAppendingPathComponent: @"P.xcodeproj"];
        NSString *file = [root stringByAppendingPathComponent: @"file.txt"];
        for (NSString *d in [NSArray arrayWithObjects: [bundle stringByAppendingPathComponent: @"Contents/Resources/en.lproj"],
                             [bundle stringByAppendingPathComponent: @"Contents/Resources/fr.lproj"], plain, pkg, nil])
            [fm createDirectoryAtPath: d withIntermediateDirectories: YES attributes: nil error: NULL];
        [[NSDictionary dictionaryWithObjectsAndKeys: @"x.y", @"CFBundleIdentifier", @"en", @"CFBundleDevelopmentRegion", nil]
            writeToFile: [bundle stringByAppendingPathComponent: @"Contents/Info.plist"] atomically: NO];
        [@"x" writeToFile: file atomically: NO encoding: NSUTF8StringEncoding error: NULL];

        NSArray *urls = [NSArray arrayWithObjects: [NSURL fileURLWithPath: bundle], [NSURL fileURLWithPath: plain isDirectory: YES],
                         [NSURL fileURLWithPath: pkg isDirectory: YES], [NSURL fileURLWithPath: file],
                         [NSURL fileURLWithPath: [root stringByAppendingPathComponent: @"missing"]],
                         [NSURL URLWithString: @"http://example.com/"], nil];
        for (NSURL *u in urls) {
            CHECK([u respondsToSelector: @selector(ls_preferredLocalizations)], "getter exists");
            CHECK([u respondsToSelector: @selector(ls_setPreferredLocalizations:)], "setter exists");
            id r = [u ls_preferredLocalizations];
            if (r != nil) printf("note: %s answered %s\n", [[u description] UTF8String], [[r description] UTF8String]);
            CHECK(r == nil, "getter answers nil");
            [u ls_setPreferredLocalizations: [NSArray arrayWithObject: @"fr"]];
            CHECK([u ls_preferredLocalizations] == nil, "getter still nil after the setter");
        }
        [fm removeItemAtPath: root error: NULL];
    }
    printf("%s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
