// CFLAGS: -framework Foundation -framework CoreFoundation -F/System/Library/PrivateFrameworks -framework SkyLight
// Value observed via dlsym in a clean-room black-box probe (in6-probe4-20261226) on macOS 26.
#import <SkyLight/SkyLight.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    if (!kSLSConnectionHasPluginPower) {
        fprintf(stderr, "FAIL: kSLSConnectionHasPluginPower is NULL\n");
        return 1;
    }
    if (CFGetTypeID(kSLSConnectionHasPluginPower) != CFStringGetTypeID()) {
        fprintf(stderr, "FAIL: kSLSConnectionHasPluginPower is not a CFString\n");
        return 1;
    }
    if (!CFEqual(kSLSConnectionHasPluginPower, CFSTR("ConnectionHasPluginPower"))) {
        char buf[256];
        if (CFStringGetCString(kSLSConnectionHasPluginPower, buf, sizeof(buf), kCFStringEncodingUTF8))
            fprintf(stderr, "FAIL: unexpected value: %s\n", buf);
        else
            fprintf(stderr, "FAIL: unexpected unconvertible CFString value\n");
        return 1;
    }
    void *sym = dlsym(RTLD_DEFAULT, "kSLSConnectionHasPluginPower");
    if (!sym) {
        fprintf(stderr, "FAIL: dlsym failed for kSLSConnectionHasPluginPower\n");
        return 1;
    }
    if (*(const CFStringRef *)sym != kSLSConnectionHasPluginPower) {
        fprintf(stderr, "FAIL: dlsym pointer mismatch\n");
        return 1;
    }
    printf("PASS\n");
    return 0;
}
