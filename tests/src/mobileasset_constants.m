// CFLAGS: -framework Foundation
// Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    @autoreleasepool {
        void *lib = dlopen("/System/Library/PrivateFrameworks/MobileAsset.framework/MobileAsset", RTLD_NOW);
        if (!lib) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlopen MobileAsset failed: %s\n", err ? err : "<unknown>");
            return 1;
        }
        dlerror();
        NSString *const *sym = (NSString *const *)dlsym(lib, "ASAttributeContentVersion");
        if (!sym) {
            const char *err = dlerror();
            fprintf(stderr, "FAIL: dlsym failed for ASAttributeContentVersion: %s\n", err ? err : "<unknown>");
            return 1;
        }
        NSString *val = *sym;
        if (!val) {
            fprintf(stderr, "FAIL: ASAttributeContentVersion is nil\n");
            return 1;
        }
        if (![val isKindOfClass:[NSString class]] ||
            ![val isEqualToString:@"_ContentVersion"]) {
            const char *got = [val isKindOfClass:[NSString class]]
                ? ([val UTF8String] ?: "(nil)")
                : "<non-string>";
            fprintf(stderr, "FAIL: ASAttributeContentVersion expected \"_ContentVersion\", got \"%s\"\n", got);
            return 1;
        }
        printf("PASS: mobileasset-constants\n");
        return 0;
    }
}
