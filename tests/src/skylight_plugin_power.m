// CFLAGS: -framework CoreFoundation
// Value observed via dlsym in a clean-room black-box probe (in6-probe4-20261226) on macOS 26.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/PrivateFrameworks/SkyLight.framework/SkyLight", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlopen SkyLight failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    dlerror();
    const CFStringRef *sym = (const CFStringRef *)dlsym(lib, "kSLSConnectionHasPluginPower");
    if (!sym) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym failed for kSLSConnectionHasPluginPower: %s\n", err ? err : "<unknown>");
        return 1;
    }
    CFStringRef val = *sym;
    if (!val) {
        fprintf(stderr, "FAIL: kSLSConnectionHasPluginPower is NULL\n");
        return 1;
    }
    if (CFGetTypeID(val) != CFStringGetTypeID()) {
        fprintf(stderr, "FAIL: kSLSConnectionHasPluginPower is not a CFString\n");
        return 1;
    }
    if (!CFEqual(val, CFSTR("ConnectionHasPluginPower"))) {
        char buf[256];
        if (CFStringGetCString(val, buf, sizeof(buf), kCFStringEncodingUTF8))
            fprintf(stderr, "FAIL: unexpected value: %s\n", buf);
        else
            fprintf(stderr, "FAIL: unexpected unconvertible CFString value\n");
        return 1;
    }
    printf("PASS\n");
    return 0;
}
