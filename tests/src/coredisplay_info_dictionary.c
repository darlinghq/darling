// CFLAGS: -framework CoreFoundation
// CoreDisplay_DisplayCreateInfoDictionary, imported by System Information.app.
// Expected values: clean-room black-box probe (in6-probe6-20261226) on macOS 26.
#include <CoreFoundation/CFDictionary.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

int main(void)
{
    void *lib = dlopen("/System/Library/Frameworks/CoreDisplay.framework/CoreDisplay", RTLD_NOW);
    if (!lib) {
        const char *err = dlerror();
        printf("FAIL dlopen: %s\n", err ? err : "<null>");
        return 1;
    }
    CFDictionaryRef (*fn)(uint32_t) =
        (CFDictionaryRef (*)(uint32_t))dlsym(lib, "CoreDisplay_DisplayCreateInfoDictionary");
    if (!fn) {
        const char *err = dlerror();
        printf("FAIL lookup: %s\n", err ? err : "<null>");
        dlclose(lib);
        return 1;
    }

    int failures = 0;
    CFDictionaryRef d0 = fn(0);
    if (d0 != NULL) {
        printf("FAIL display 0 returned non-NULL (%p)\n", (const void *)d0);
        fflush(stdout);
        CFRelease(d0);
        failures++;
    }
    CFDictionaryRef dunknown = fn(0xdeadbeefU);
    if (dunknown != NULL) {
        printf("FAIL display 0xdeadbeef returned non-NULL (%p)\n", (const void *)dunknown);
        fflush(stdout);
        CFRelease(dunknown);
        failures++;
    }
    dlclose(lib);
    if (failures)
        return 1;
    puts("PASS: coredisplay-info-dictionary");
    return 0;
}
