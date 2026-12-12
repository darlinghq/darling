// Copyright (C) 2026 Lubos Dolezel
// The PackageKit data symbol and its NSString value were checked on macOS 26.7.3.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        void *packageKit = dlopen("/System/Library/PrivateFrameworks/PackageKit.framework/Versions/A/PackageKit", RTLD_LAZY);
        if (!packageKit) {
            fprintf(stderr, "FAIL: %s\n", dlerror());
            return 1;
        }

        NSErrorDomain const *domain = dlsym(packageKit, "PKInstallErrorDomain");
        BOOL matches = domain && [*domain isKindOfClass:[NSString class]] &&
            [*domain isEqualToString:@"PKInstallErrorDomain"];
        puts(matches ? "PASS: PKInstallErrorDomain" : "FAIL: PKInstallErrorDomain missing or incorrect");
        dlclose(packageKit);
        return matches ? 0 : 1;
    }
}
