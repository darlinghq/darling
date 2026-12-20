// Copyright (C) 2026 Lubos Dolezel
//
// MobileGestalt_copy_hardwarePlatform_obj, _marketingSOCNameString_obj and _physicalHardwareNameString_obj answer
// from the host's sysctls (hw.machine, machdep.cpu.brand_string, hw.model), or nil where the host has none.
// The test checks that contract rather than a value, so it holds on any host. A foreign device is nil.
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

int main(void)
{
    static const struct {
        const char *symbol;
        const char *key;
        int required; // the sysctl cannot fail on any host
    } cases[] = {
        {"MobileGestalt_copy_hardwarePlatform_obj", "hw.machine", 1},
        {"MobileGestalt_copy_marketingSOCNameString_obj", "machdep.cpu.brand_string", 0},
        {"MobileGestalt_copy_physicalHardwareNameString_obj", "hw.model", 0},
    };
    int failed = 0;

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
            NSString *expected = sysctlString(cases[i].key);
            printf("%s: sysctl %s = %s\n", cases[i].symbol, cases[i].key, [[expected description] UTF8String]);
            if (cases[i].required && !expected) {
                fprintf(stderr, "FAIL: sysctl %s is unavailable\n", cases[i].key);
                failed = 1;
            }
            id devices[] = {nil, handle};
            const char *names[] = {"nil", "current device"};
            for (int d = 0; d < 2; d++) {
                NSString *local = copyValue(devices[d]);
                printf("%s(%s) = %s\n", cases[i].symbol, names[d], [[local description] UTF8String]);
                if (local != expected && ![local isEqual:expected]) {
                    fprintf(stderr, "FAIL: %s(%s) does not match sysctl %s\n", cases[i].symbol, names[d], cases[i].key);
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
