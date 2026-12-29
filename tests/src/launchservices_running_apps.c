// CFLAGS: -framework CoreFoundation -framework CoreServices
// Observed via clean-room black-box probe (in6-probe8-20261226, p-qt-cs) on macOS 26:
// call(0) == NULL.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlopen CoreServices failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    dlerror();
    CFArrayRef (*fn)(int) = (CFArrayRef (*)(int))dlsym(lib, "_LSCopyRunningApplicationArray");
    if (!fn) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym _LSCopyRunningApplicationArray failed: %s\n", err ? err : "<unknown>");
        return 1;
    }
    CFArrayRef res = fn(0);
    if (res != NULL) {
        fprintf(stderr, "FAIL: _LSCopyRunningApplicationArray(0) returned non-NULL (%p)\n", (const void *)res);
        CFRelease(res);
        return 1;
    }
    printf("PASS: launchservices-running-apps\n");
    return 0;
}
