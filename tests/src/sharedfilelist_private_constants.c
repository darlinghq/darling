// CFLAGS: -framework CoreServices -framework CoreFoundation
// Values observed via dlsym in a clean-room black-box probe (in6-probe5-20261226) on macOS 26.
#include <CoreServices/CoreServices.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

static int check_one(const char *name, CFStringRef priv_val, CFStringRef pub_val, CFStringRef expected)
{
    if (!priv_val) {
        fprintf(stderr, "FAIL: %s is NULL\n", name);
        return 1;
    }
    if (CFGetTypeID(priv_val) != CFStringGetTypeID()) {
        fprintf(stderr, "FAIL: %s is not a CFString\n", name);
        return 1;
    }
    if (!CFEqual(priv_val, expected)) {
        char buf[256];
        if (CFStringGetCString(priv_val, buf, sizeof(buf), kCFStringEncodingUTF8))
            fprintf(stderr, "FAIL: %s unexpected value: %s\n", name, buf);
        else
            fprintf(stderr, "FAIL: %s unexpected unconvertible or oversized value\n", name);
        return 1;
    }
    if (!pub_val || !CFEqual(priv_val, pub_val)) {
        fprintf(stderr, "FAIL: %s does not equal public counterpart\n", name);
        return 1;
    }
    void *sym = dlsym(RTLD_DEFAULT, name);
    if (!sym) {
        const char *err = dlerror();
        fprintf(stderr, "FAIL: dlsym(%s) failed: %s\n", name, err ? err : "<null>");
        return 1;
    }
    if (*(const CFStringRef *)sym != priv_val) {
        fprintf(stderr, "FAIL: dlsym(%s) pointer mismatch\n", name);
        return 1;
    }
    return 0;
}

int main(void)
{
    int fails = 0;
    fails += check_one("_kLSSharedFileListFavoriteItems",
                       _kLSSharedFileListFavoriteItems,
                       kLSSharedFileListFavoriteItems,
                       CFSTR("com.apple.LSSharedFileList.FavoriteItems"));
    fails += check_one("_kLSSharedFileListRecentApplicationItems",
                       _kLSSharedFileListRecentApplicationItems,
                       kLSSharedFileListRecentApplicationItems,
                       CFSTR("com.apple.LSSharedFileList.RecentApplications"));
    fails += check_one("_kLSSharedFileListRecentDocumentItems",
                       _kLSSharedFileListRecentDocumentItems,
                       kLSSharedFileListRecentDocumentItems,
                       CFSTR("com.apple.LSSharedFileList.RecentDocuments"));
    fails += check_one("_kLSSharedFileListRecentServerItems",
                       _kLSSharedFileListRecentServerItems,
                       kLSSharedFileListRecentServerItems,
                       CFSTR("com.apple.LSSharedFileList.RecentServers"));
    fails += check_one("_kLSSharedFileListRecentItemsMaxAmount",
                       _kLSSharedFileListRecentItemsMaxAmount,
                       kLSSharedFileListRecentItemsMaxAmount,
                       CFSTR("com.apple.LSSharedFileList.MaxAmount"));
    if (fails != 0)
        return 1;
    printf("PASS\n");
    return 0;
}
