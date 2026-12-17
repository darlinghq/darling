// Copyright (C) 2026 Lubos Dolezel
#import <Foundation/Foundation.h>
#import <DiskArbitration/DiskArbitration.h>
#include <dlfcn.h>
#include <limits.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        void *library = dlopen(
            "/System/Library/PrivateFrameworks/DiskManagement.framework/Versions/A/DiskManagement",
            RTLD_NOW);
        if (!library) {
            fprintf(stderr, "%s\n", dlerror());
            return 2;
        }
        NSError *(*convert)(int) = dlsym(library, "DMNSError");
        if (!convert) {
            fprintf(stderr, "%s\n", dlerror());
            return 3;
        }

        const int codes[] = {
            INT_MIN, INT_MAX, -69808, -69842, -10814, 0,
            kDAReturnError, kDAReturnBadArgument, kDAReturnBusy,
            kDAReturnNotPermitted, kDAReturnNotPrivileged, kDAReturnNotReady,
            kDAReturnNoResources,
        };
        for (size_t i = 0; i < sizeof(codes) / sizeof(*codes); ++i) {
            if (convert(codes[i])) {
                fprintf(stderr, "Unexpected NSError for status %d\n", codes[i]);
                return 1;
            }
        }
        for (int status = -71000; status <= 4096; ++status) {
            if (status > -68000 && status < -4096)
                continue;
            @autoreleasepool {
                if (convert(status)) {
                    fprintf(stderr, "Unexpected NSError for status %d\n", status);
                    return 1;
                }
            }
        }
        puts("PASS DiskManagement leaves unrecognized statuses without an NSError");
    }
    return 0;
}
