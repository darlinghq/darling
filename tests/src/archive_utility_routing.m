// CFLAGS: -framework Foundation -framework AppKit -framework CoreServices -fobjc-arc
// ARGS: "$(mktemp -d)/r"
// Copyright (C) 2026 Lubos Dolezel
//
// Launch Services routes archives to Archive Utility (src/ArchiveUtility, installed as
// /System/Library/CoreServices/Archive Utility.app): for a file of each archive type it declares, the application
// LaunchServices opens it with (LSCopyDefaultApplicationURLForURL, NSWorkspace's URLForApplicationToOpenURL:) is
// Archive Utility, it is among the applications offered (LSCopyApplicationURLsForURL), and the type is the archive
// type the file's extension stands for (public.archive is what they conform to). A text file is not routed to it.
// See tests/archive-utility.md. Usage: archive_utility_routing <new directory>.
// Prints PASS/FAIL lines; exits 1 on a failure.
#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static BOOL isArchiveUtility(NSURL *url)
{
    return [[url lastPathComponent] isEqual: @"Archive Utility.app"];
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 2) {
            fprintf(stderr, "usage: %s <new directory>\n", argv[0]);
            return 2;
        }
        setvbuf(stdout, NULL, _IONBF, 0);
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *dir = [NSString stringWithUTF8String: argv[1]];
        [fm createDirectoryAtPath: dir withIntermediateDirectories: YES attributes: nil error: NULL];

        NSArray *extensions = @[ @"zip", @"gz", @"bz2", @"tar", @"tgz", @"tbz", @"tbz2", @"cpio", @"hqx", @"sit", @"bin", @"xz", @"7z",
                                 @"rar", @"lha", @"lzh", @"cab", @"arj", @"zoo" ];
        for (NSString *extension in extensions) {
            NSString *path = [dir stringByAppendingPathComponent: [@"sample." stringByAppendingString: extension]];
            [fm createFileAtPath: path contents: [NSData data] attributes: nil];
            NSURL *url = [NSURL fileURLWithPath: path];
            NSURL *preferred = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) url, kLSRolesAll, NULL));
            expect(isArchiveUtility(preferred), [NSString stringWithFormat: @".%@: opens with Archive Utility (%@)", extension, [preferred path]]);
            NSArray<NSURL *> *offered = CFBridgingRelease(LSCopyApplicationURLsForURL((__bridge CFURLRef) url, kLSRolesAll));
            BOOL listed = NO;
            for (NSURL *application in offered)
                listed |= isArchiveUtility(application);
            expect(listed, [NSString stringWithFormat: @".%@: Archive Utility is among the applications offered", extension]);
            NSString *type = nil;
            [url getResourceValue: &type forKey: NSURLTypeIdentifierKey error: NULL];
            expect(type != nil && UTTypeConformsTo((__bridge CFStringRef) type, CFSTR("public.archive")) && ![type hasPrefix: @"dyn."],
                   [NSString stringWithFormat: @".%@: the type is an archive type (%@)", extension, type]);
        }

        NSURL *workspaceChoice = [[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL: [NSURL fileURLWithPath: [dir stringByAppendingPathComponent: @"sample.zip"]]];
        expect(isArchiveUtility(workspaceChoice), [NSString stringWithFormat: @"NSWorkspace gives Archive Utility for a zip (%@)", [workspaceChoice path]]);

        NSString *text = [dir stringByAppendingPathComponent: @"sample.txt"];
        [fm createFileAtPath: text contents: [NSData data] attributes: nil];
        NSURL *textApplication = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) [NSURL fileURLWithPath: text], kLSRolesAll, NULL));
        expect(!isArchiveUtility(textApplication), @"a text file is not opened with Archive Utility");

        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
