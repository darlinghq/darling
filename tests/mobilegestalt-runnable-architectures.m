// Copyright (C) 2026 Lubos Dolezel
//
// MobileGestalt_copy_runnableArchitectures_obj answers with the names of the architectures programs can run,
// preferred first (on Intel macOS 26.7.3: x86_64h, x86_64). The local device is nil.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        void *library = dlopen("/usr/lib/libMobileGestalt.dylib", RTLD_NOW);
        NSArray *(*copyArchitectures)(id) = library ? dlsym(library, "MobileGestalt_copy_runnableArchitectures_obj") : NULL;

        if (!copyArchitectures) {
            fputs("FAIL: MobileGestalt_copy_runnableArchitectures_obj is not exported\n", stderr);
            return 1;
        }
        NSArray *architectures = copyArchitectures(nil);
#if defined(__arm64__)
        NSString *own = @"arm64";
#else
        NSString *own = @"x86_64";
#endif
        if (![architectures isKindOfClass:[NSArray class]] || ![architectures containsObject:own]) {
            fprintf(stderr, "FAIL: %s\n", [[architectures description] UTF8String]);
            return 1;
        }
        puts("PASS");
    }
    return 0;
}
