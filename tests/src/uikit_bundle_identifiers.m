// UIKit and UIKitCore can be found by their bundle identifiers once UIKit is
// loaded, as in a Mac Catalyst process on macOS 26.7.3 (x86_64), where the same
// lookups give the paths checked here. Code uses the identifier to get UIKit's
// bundle for localized button titles.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int failures;

static void expect(NSString *identifier, NSString *path)
{
    CFBundleRef bundle = CFBundleGetBundleWithIdentifier((CFStringRef)identifier);
    NSString *found = nil;
    if (bundle) {
        NSURL *url = (NSURL *)CFBundleCopyBundleURL(bundle);
        found = [url path];
        [url autorelease];
    }
    BOOL ok = [found isEqualToString:path] && [[[NSBundle bundleWithIdentifier:identifier] bundlePath] isEqualToString:path];
    printf("%s: %s -> %s\n", ok ? "PASS" : "FAIL", [identifier UTF8String], found ? [found UTF8String] : "NULL");
    if (!ok)
        failures++;
}

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/iOSSupport/System/Library/Frameworks/UIKit.framework/UIKit", RTLD_NOW)) {
            fprintf(stderr, "dlopen: %s\n", dlerror());
            return 2;
        }
        expect(@"com.apple.UIKit", @"/System/iOSSupport/System/Library/Frameworks/UIKit.framework");
        expect(@"com.apple.UIKitCore", @"/System/iOSSupport/System/Library/PrivateFrameworks/UIKitCore.framework");
        // A missing string comes back as its key.
        NSString *ok = [[NSBundle bundleWithIdentifier:@"com.apple.UIKit"] localizedStringForKey:@"OK" value:nil table:nil];
        BOOL found = [ok isEqualToString:@"OK"];
        printf("%s: localized OK\n", found ? "PASS" : "FAIL");
        if (!found)
            failures++;
    }
    return failures != 0;
}
