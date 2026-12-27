// CFLAGS: -framework CoreFoundation -framework CoreServices
// Value observed via clean-room black-box probe (in6-probe7-20261226, p-contactsui-cs) on macOS 26.
// Only the key string is tested; no behavior is claimed.
#include <CoreFoundation/CoreFoundation.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlopen CoreServices failed: %s\n", err ? err : "(unknown)");
        return 1;
    }
    const CFStringRef *key = (const CFStringRef *)dlsym(lib, "kLSSharedFileListApplicationRecentDocuments");
    int ok = key != NULL && *key != NULL &&
             CFGetTypeID(*key) == CFStringGetTypeID() &&
             CFEqual(*key, CFSTR("com.apple.LSSharedFileList.ApplicationRecentDocuments"));
    dlclose(lib);
    if (!ok) {
        fprintf(stderr, "FAIL: kLSSharedFileListApplicationRecentDocuments missing, wrong type, or unexpected value\n");
        return 1;
    }
    printf("PASS: sharedfilelist-app-recent-documents\n");
    return 0;
}
