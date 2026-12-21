// Copyright (C) 2026 Lubos Dolezel
//
// MobileGestalt_copy_hardwarePlatform_obj, _marketingSOCNameString_obj and _physicalHardwareNameString_obj.
// Intel (black-box observation on Intel macOS 26.7.3): the first two are nil, and the physical hardware name is
// hw.model without its trailing "<major>,<minor>" ("iMac" for "iMac19,1"), nil when there is no model.
// arm64 (inference, no Apple silicon observation): hw.machine and machdep.cpu.brand_string stand in.
// The expected values are computed from the sysctls, so the test holds on any host. A foreign device is nil
// (Darling's convention for every MobileGestalt_copy_*_obj accessor).
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/sysctl.h>

static NSString *sysctlString(const char *name)
{
    char value[128];
    size_t size = sizeof(value);
    if (sysctlbyname(name, value, &size, NULL, 0) != 0 || size == 0 || size > sizeof(value) || value[size - 1] != '\0')
        return nil;
    return [NSString stringWithUTF8String:value];
}

static NSString *modelFamily(NSString *model)
{
    if (!model)
        return nil;
    NSRange r = [model rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789,"] invertedSet]
                                       options:NSBackwardsSearch];
    if (r.location == NSNotFound)
        return model;
    return [model substringToIndex:r.location + 1];
}

int main(void)
{
#if defined(__arm64__) || defined(__aarch64__)
    NSString *platform = sysctlString("hw.machine");
    NSString *soc = sysctlString("machdep.cpu.brand_string");
#else
    NSString *platform = nil;
    NSString *soc = nil;
#endif
    const struct {
        const char *symbol;
        NSString *expected;
    } cases[] = {
        {"MobileGestalt_copy_hardwarePlatform_obj", platform},
        {"MobileGestalt_copy_marketingSOCNameString_obj", soc},
        {"MobileGestalt_copy_physicalHardwareNameString_obj", modelFamily(sysctlString("hw.model"))},
    };
    int failed = 0;

    if ([modelFamily(@"iMac19,1") isEqualToString:@"iMac"] == NO) {
        fputs("FAIL: the test's own model family rule\n", stderr);
        failed = 1;
    }

    @autoreleasepool {
        void *library = dlopen("/usr/lib/libMobileGestalt.dylib", RTLD_NOW);
        if (!library) {
            fprintf(stderr, "FAIL: %s\n", dlerror());
            return 1;
        }
        id (*currentDevice)(void) = dlsym(library, "MobileGestalt_get_current_device");
        id handle = currentDevice ? currentDevice() : nil;
        id foreign = [[NSObject alloc] init]; // ARC releases it
        if (!handle) {
            fputs("FAIL: MobileGestalt_get_current_device returned no device\n", stderr);
            failed = 1;
        }

        for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
            NSString *(*copyValue)(id) = dlsym(library, cases[i].symbol);
            if (!copyValue) {
                fprintf(stderr, "FAIL: %s is not exported\n", cases[i].symbol);
                failed = 1;
                continue;
            }
            NSString *expected = cases[i].expected;
            id devices[] = {nil, handle};
            const char *names[] = {"nil", "current device"};
            for (int d = 0; d < 2; d++) {
                NSString *local = copyValue(devices[d]);
                printf("%s(%s) = %s (expected %s)\n", cases[i].symbol, names[d], [[local description] UTF8String],
                    [[expected description] UTF8String]);
                if (local != expected && ![local isEqual:expected]) {
                    fprintf(stderr, "FAIL: %s(%s)\n", cases[i].symbol, names[d]);
                    failed = 1;
                }
            }
            if (copyValue(foreign) != nil) {
                fprintf(stderr, "FAIL: %s(foreign object) is not nil\n", cases[i].symbol);
                failed = 1;
            }
        }
    }
    if (!failed)
        puts("PASS");
    return failed;
}
