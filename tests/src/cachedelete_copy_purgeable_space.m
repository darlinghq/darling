// CFLAGS: -fno-objc-arc -framework Foundation -framework CoreFoundation
// Behavior observed via clean-room black-box probes (in6-probe4-20261226, in6-probe5-20261226) on macOS 26.
#import <Foundation/Foundation.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

typedef CFDictionaryRef (*CopyPurgeableFn)(CFDictionaryRef);

static int check_bad_volume(CopyPurgeableFn fn, const char *label, CFDictionaryRef input, NSString *expectedErr)
{
    CFDictionaryRef res = NULL;
    @autoreleasepool {
        res = fn(input);
    }
    if (!res) {
        fprintf(stderr, "FAIL: %s returned NULL\n", label);
        return 1;
    }
    if (CFGetTypeID(res) != CFDictionaryGetTypeID()) {
        fprintf(stderr, "FAIL: %s did not return a CFDictionary\n", label);
        CFRelease(res);
        return 1;
    }
    id err = [(NSDictionary *)res objectForKey:@"CACHE_DELETE_ERROR"];
    if (![err isKindOfClass:[NSString class]] || ![err isEqualToString:expectedErr]) {
        const char *got = [err isKindOfClass:[NSString class]] ? [(NSString *)err UTF8String] : NULL;
        fprintf(stderr, "FAIL: %s expected \"%s\", got \"%s\"\n",
                label, [expectedErr UTF8String] ?: "<null>", got ? got : "<non-string>");
        CFRelease(res);
        return 1;
    }
    CFRelease(res);
    return 0;
}

static int check_valid_volume(CopyPurgeableFn fn, const char *label, NSString *path)
{
    CFDictionaryRef res = NULL;
    @autoreleasepool {
        res = fn((CFDictionaryRef)@{@"CACHE_DELETE_VOLUME": path});
    }
    if (!res) {
        fprintf(stderr, "FAIL: %s returned NULL\n", label);
        return 1;
    }
    if (CFGetTypeID(res) != CFDictionaryGetTypeID()) {
        fprintf(stderr, "FAIL: %s did not return a CFDictionary\n", label);
        CFRelease(res);
        return 1;
    }
    id err = [(NSDictionary *)res objectForKey:@"CACHE_DELETE_ERROR"];
    if (err) {
        if (![err isKindOfClass:[NSString class]]
            || [(NSString *)err rangeOfString:@"CacheDeleteErrorDomain"].location == NSNotFound
            || [(NSString *)err rangeOfString:@"Code=2"].location == NSNotFound) {
            const char *got = [err isKindOfClass:[NSString class]] ? [(NSString *)err UTF8String] : NULL;
            fprintf(stderr, "FAIL: %s unexpected error: %s\n", label, got ? got : "<non-string>");
            CFRelease(res);
            return 1;
        }
    } else if (CFDictionaryGetCount(res) == 0) {
        fprintf(stderr, "FAIL: %s returned empty dictionary\n", label);
        CFRelease(res);
        return 1;
    }
    CFRelease(res);
    return 0;
}

int main(void)
{
    @autoreleasepool {
        void *lib = dlopen("/System/Library/PrivateFrameworks/CacheDelete.framework/CacheDelete", RTLD_NOW);
        if (!lib) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlopen CacheDelete failed: %s\n", err ? err : "<unknown>");
            return 1;
        }
        dlerror();
        CopyPurgeableFn fn = (CopyPurgeableFn)dlsym(lib, "CacheDeleteCopyPurgeableSpaceWithInfo");
        if (!fn) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlsym failed for CacheDeleteCopyPurgeableSpaceWithInfo: %s\n", err ? err : "<unknown>");
            return 1;
        }

        int fails = 0;
        fails += check_bad_volume(fn, "NULL", NULL, @"Bad volume: (null)");
        fails += check_bad_volume(fn, "nonexistent",
                                  (CFDictionaryRef)@{@"CACHE_DELETE_VOLUME": @"/nonexistent-cachedelete-probe"},
                                  @"Bad volume: /nonexistent-cachedelete-probe");
        fails += check_bad_volume(fn, "non-dict",
                                  (CFDictionaryRef)CFSTR("/tmp"),
                                  @"Bad volume: (null)");
        fails += check_valid_volume(fn, "/tmp", @"/tmp");
        fails += check_valid_volume(fn, "/", @"/");

        if (fails != 0)
            return 1;
        printf("PASS\n");
        return 0;
    }
}
