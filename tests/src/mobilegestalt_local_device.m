// Copyright (C) 2026 Lubos Dolezel
// A nil MobileGestalt device handle reports the local device just like an explicit handle.
#import <Foundation/Foundation.h>
#import <SystemConfiguration/SystemConfiguration.h>
#include <dlfcn.h>
#include <stdio.h>
#include <sys/sysctl.h>

static int checkVersion(const char *name, NSString *value)
{
    char buffer[128];
    size_t length = sizeof(buffer);
    if (sysctlbyname(name, buffer, &length, NULL, 0) != 0 ||
        ![value isEqualToString:[NSString stringWithUTF8String:buffer]]) {
        fprintf(stderr, "%s does not match the reported guest version\n", name);
        return 0;
    }
    printf("%s matches (%s)\n", name, buffer);
    return 1;
}

static BOOL equalStrings(NSString *left, NSString *right)
{
    return left == right || [left isEqualToString:right];
}

static int checkCPUValue(const char *name, int value)
{
    int expected;
    size_t length = sizeof(expected);
    if (sysctlbyname(name, &expected, &length, NULL, 0) != 0 ||
        length != sizeof(expected) || value != expected) {
        fprintf(stderr, "%s does not match the reported guest CPU\n", name);
        return 0;
    }
    printf("%s matches (%d)\n", name, expected);
    return 1;
}

int main(int argc, char **argv)
{
    if (argc > 2)
        return 2;

    @autoreleasepool {
        const char *path = argc == 2 ? argv[1] : "/usr/lib/libMobileGestalt.dylib";
        void *lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!lib) {
            fprintf(stderr, "%s\n", dlerror());
            return 1;
        }
        id (*device)(void) = dlsym(lib, "MobileGestalt_get_current_device");
        CFStringRef (*copyAnswer)(CFStringRef, void *) = dlsym(lib, "MGCopyAnswer");
        NSString *(*productVersion)(id) = dlsym(lib, "MobileGestalt_copy_humanReadableProductVersionString_obj");
        NSString *(*buildVersion)(id) = dlsym(lib, "MobileGestalt_copy_supplementalBuildVersion_obj");
        int (*cpuType)(id) = dlsym(lib, "MobileGestalt_get_cpuType");
        int (*cpuSubType)(id) = dlsym(lib, "MobileGestalt_get_cpuSubType");
        NSString *(*productType)(id) = dlsym(lib, "MobileGestalt_copy_productType_obj");
        NSString *(*deviceName)(id) = dlsym(lib, "MobileGestalt_copy_userAssignedDeviceName_obj");
        if (!device || !copyAnswer || !productVersion || !buildVersion || !cpuType || !cpuSubType ||
            !productType || !deviceName) {
            fprintf(stderr, "missing a local MobileGestalt entry point\n");
            return 1;
        }

        id current = device();
        if (!current || current == device()) {
            fprintf(stderr, "expected separate current-device handles\n");
            return 1;
        }
        CFStringRef answer;
        @autoreleasepool {
            answer = copyAnswer(CFSTR("BuildVersion"), NULL);
        }
        BOOL buildAnswerMatches = answer && CFGetTypeID(answer) == CFStringGetTypeID() &&
            checkVersion("kern.osversion", (__bridge NSString *)answer);
        if (answer)
            CFRelease(answer);
        if (!buildAnswerMatches) {
            fprintf(stderr, "MGCopyAnswer did not return the guest build version\n");
            return 1;
        }
        CFStringRef unknown = copyAnswer(CFSTR("DarlingFixtureUnknownMobileGestaltQuestion"), NULL);
        if (unknown) {
            CFRelease(unknown);
            fprintf(stderr, "MGCopyAnswer returned a value for an unknown key\n");
            return 1;
        }
        if (!checkVersion("kern.osproductversion", productVersion(current)) ||
            !checkVersion("kern.osproductversion", productVersion(nil)) ||
            !checkVersion("kern.osversion", buildVersion(current)) ||
            !checkVersion("kern.osversion", buildVersion(nil)) ||
            !checkCPUValue("hw.cputype", cpuType(current)) ||
            !checkCPUValue("hw.cputype", cpuType(nil)) ||
            !checkCPUValue("hw.cpusubtype", cpuSubType(current)) ||
            !checkCPUValue("hw.cpusubtype", cpuSubType(nil)))
            return 1;
        char model[128];
        size_t length = sizeof(model);
        NSString *expectedModel = nil;
        if (sysctlbyname("hw.model", model, &length, NULL, 0) == 0)
            expectedModel = [NSString stringWithUTF8String:model];
        if (!equalStrings(productType(current), expectedModel) || !equalStrings(productType(nil), expectedModel)) {
            fprintf(stderr, "MobileGestalt product type did not match hw.model\n");
            return 1;
        }
        CFStringRef computerName = SCDynamicStoreCopyComputerName(NULL, NULL);
        BOOL nameMatches = equalStrings(deviceName(current), (__bridge NSString *)computerName) &&
            equalStrings(deviceName(nil), (__bridge NSString *)computerName);
        if (computerName)
            CFRelease(computerName);
        if (!nameMatches) {
            fprintf(stderr, "MobileGestalt device name did not match SystemConfiguration\n");
            return 1;
        }
        puts("PASS MobileGestalt local device version, CPU, model, and name");
    }
    return 0;
}
