// CFLAGS: -framework Foundation -F/System/Library/PrivateFrameworks -framework ConfigurationProfiles
// Value observed via dlsym in a clean-room black-box probe (in6-probe4-20261226) on macOS 26.
#import <ConfigurationProfiles/ConfigurationProfiles.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        if (!CPProfilePreferencesChangedNotification) {
            fprintf(stderr, "FAIL: CPProfilePreferencesChangedNotification is nil\n");
            return 1;
        }
        if (![CPProfilePreferencesChangedNotification isKindOfClass:[NSString class]]) {
            fprintf(stderr, "FAIL: CPProfilePreferencesChangedNotification is not an NSString\n");
            return 1;
        }
        if (![CPProfilePreferencesChangedNotification isEqualToString:@"CPProfilePreferencesChangedNotification"]) {
            fprintf(stderr, "FAIL: unexpected value: %s\n", [CPProfilePreferencesChangedNotification UTF8String] ?: "<null>");
            return 1;
        }
        void *sym = dlsym(RTLD_DEFAULT, "CPProfilePreferencesChangedNotification");
        if (!sym) {
            fprintf(stderr, "FAIL: dlsym failed for CPProfilePreferencesChangedNotification\n");
            return 1;
        }
        if (*(NSString *const *)sym != CPProfilePreferencesChangedNotification) {
            fprintf(stderr, "FAIL: dlsym pointer mismatch\n");
            return 1;
        }
        printf("PASS\n");
        return 0;
    }
}
