// CFLAGS: -framework CoreFoundation -framework CoreServices
// Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26.
// Only the key string is tested; no behavior is claimed.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
    if (!lib) {
        fprintf(stderr, "FAIL: dlopen CoreServices failed: %s\n", dlerror() ?: "(unknown)");
        return 1;
    }
    const CFStringRef *key = (const CFStringRef *)dlsym(lib, "LSReferrerURLKey");
    int ok = key != NULL && *key != NULL &&
             CFGetTypeID(*key) == CFStringGetTypeID() &&
             CFEqual(*key, CFSTR("ReferrerURL"));
    dlclose(lib);
    if (!ok) {
        fprintf(stderr, "FAIL: LSReferrerURLKey missing, wrong type, or != \"ReferrerURL\"\n");
        return 1;
    }
    printf("PASS: launchservices-referrer-url-key\n");
    return 0;
}
