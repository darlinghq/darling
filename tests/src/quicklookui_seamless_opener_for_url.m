// CFLAGS: -framework Foundation
// QLSeamlessDocumentOpener +seamlessDocumentOpenerForURL: returning a non-nil opener
// for a file URL was observed on macOS 26.1; Xcode calls it at launch.
// The unknown-selector check below tests Darling's stub forwarding only; a real Mac
// raises there, so that part is not expected to pass on macOS.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/Frameworks/QuickLookUI.framework/Versions/A/QuickLookUI", RTLD_LAZY)) {
            fprintf(stderr, "FAIL: %s\n", dlerror());
            return 1;
        }
        Class cls = NSClassFromString(@"QLSeamlessDocumentOpener");
        if (!cls) {
            puts("FAIL: QLSeamlessDocumentOpener missing");
            return 1;
        }

        NSURL *url = [NSURL fileURLWithPath:@"/etc/hosts"];
        id opener = [cls performSelector:NSSelectorFromString(@"seamlessDocumentOpenerForURL:") withObject:url];
        if (!opener) {
            puts("FAIL: seamlessDocumentOpenerForURL: returned nil");
            return 1;
        }

        // Darling stub behaviour, not macOS: an unobserved selector returns nil, no raise.
        id other = nil;
        @try {
            other = [opener performSelector:NSSelectorFromString(@"someUnknownSelector:") withObject:url];
        } @catch (NSException *e) {
            printf("FAIL: unknown selector raised %s\n", [[e name] UTF8String]);
            return 1;
        }
        if (other) {
            puts("FAIL: unknown selector returned non-nil");
            return 1;
        }
        puts("PASS: QLSeamlessDocumentOpener +seamlessDocumentOpenerForURL:");
        return 0;
    }
}
