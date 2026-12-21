// Copyright (C) 2026 Lubos Dolezel
//
// AuthKit adds an Apple ID context property to NSURLSessionConfiguration: once the framework is loaded, a
// configuration accepts the context and returns it. Stub: only the storage is checked; applying the context to
// requests is not established.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        if (!dlopen("/System/Library/PrivateFrameworks/AuthKit.framework/AuthKit", RTLD_NOW)) {
            fprintf(stderr, "FAIL: cannot load AuthKit: %s\n", dlerror());
            return 1;
        }
        NSURLSessionConfiguration *config = [NSURLSessionConfiguration ephemeralSessionConfiguration];
        if (![config respondsToSelector:@selector(set_appleIDContext:)] || ![config respondsToSelector:NSSelectorFromString(@"_appleIDContext")]) {
            fprintf(stderr, "FAIL: NSURLSessionConfiguration does not respond to the Apple ID context accessors\n");
            return 1;
        }
        id context = [NSObject new];
        [config performSelector:@selector(set_appleIDContext:) withObject:context];
        if ([config performSelector:NSSelectorFromString(@"_appleIDContext")] != context) {
            fprintf(stderr, "FAIL: the context was not returned\n");
            return 1;
        }
        [config performSelector:@selector(set_appleIDContext:) withObject:nil];
        if ([config performSelector:NSSelectorFromString(@"_appleIDContext")] != nil) {
            fprintf(stderr, "FAIL: the context was not cleared\n");
            return 1;
        }
    }
    printf("PASS: authkit-urlsessionconfiguration-context\n");
    return 0;
}
