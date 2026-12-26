// CFLAGS: -framework Foundation
// Value observed via dlsym in a clean-room black-box probe (in6-probe4-20261226) on macOS 26.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        void *lib = dlopen("/System/Library/PrivateFrameworks/ConfigurationProfiles.framework/ConfigurationProfiles", RTLD_NOW);
        if (!lib) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlopen ConfigurationProfiles failed: %s\n", err ? err : "<unknown>");
            return 1;
        }
        dlerror();
        NSString *const *sym = (NSString *const *)dlsym(lib, "CPProfilePreferencesChangedNotification");
        if (!sym) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlsym failed for CPProfilePreferencesChangedNotification: %s\n", err ? err : "<unknown>");
            return 1;
        }
        NSString *val = *sym;
        if (!val) {
            fprintf(stderr, "FAIL: CPProfilePreferencesChangedNotification is nil\n");
            return 1;
        }
        if (![val isKindOfClass:[NSString class]]) {
            fprintf(stderr, "FAIL: CPProfilePreferencesChangedNotification is not an NSString\n");
            return 1;
        }
        if (![val isEqualToString:@"CPProfilePreferencesChangedNotification"]) {
            fprintf(stderr, "FAIL: unexpected value: %s\n", [val UTF8String] ?: "<null>");
            return 1;
        }
        printf("PASS\n");
        return 0;
    }
}
