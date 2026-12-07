// Copyright (C) 2026 Lubos Dolezel
//
// Run linked against the candidate LaunchServices and CoreFoundation, under Darling.
// QUIRK test (inference tier) for the open-option and audit-token key constants in
// LaunchServices constants.c: each name resolves by dlsym (as the dynamic loader resolves another framework's data
// import) in LaunchServices itself, is a CFString equal to its own name, and all are distinct. No behaviour or Apple
// value is claimed for them.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *const kNames[] = {
    "_kLSAuditTokenKey",
    "_kLSOpenOptionActivateKey",
    "_kLSOpenOptionArchitectureKey",
    "_kLSOpenOptionArgumentsKey",
    "_kLSOpenOptionEnvironmentVariablesKey",
    "_kLSOpenOptionIncludeCurrentEnvironmentValuesKey",
    "_kLSOpenOptionLaunchStdErrPathKey",
    "_kLSOpenOptionLaunchStdInPathKey",
    "_kLSOpenOptionLaunchStdOutPathKey",
    "_kLSOpenOptionPreferRunningInstanceKey",
    "_kLSOpenOptionStopProcessKey",
    "_kLSOpenOptionWaitForApplicationToCheckInKey",
};

int main(void) {
    // The lookup goes through the handle, so a definition in some other loaded image cannot satisfy it.
    void *handle = dlopen("/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/LaunchServices", RTLD_NOW);
    if (!handle) {
        printf("FAIL: cannot load LaunchServices: %s\n", dlerror());
        return 1;
    }
    const size_t count = sizeof(kNames) / sizeof(kNames[0]);
    CFMutableSetRef seen = CFSetCreateMutable(kCFAllocatorDefault, 0, &kCFTypeSetCallBacks);
    int fails = 0;
    for (size_t i = 0; i < count; i++) {
        const CFStringRef *slot = dlsym(handle, kNames[i]);
        if (!slot || !*slot) { printf("FAIL %s: not found\n", kNames[i]); fails++; continue; }
        CFStringRef name = CFStringCreateWithCString(kCFAllocatorDefault, kNames[i], kCFStringEncodingUTF8);
        if (CFGetTypeID(*slot) != CFStringGetTypeID() || !CFEqual(*slot, name)) { printf("FAIL %s: not a CFString equal to its name\n", kNames[i]); fails++; CFRelease(name); continue; }
        CFRelease(name);
        if (CFSetContainsValue(seen, *slot)) { printf("FAIL %s: not distinct\n", kNames[i]); fails++; continue; }
        CFSetAddValue(seen, *slot);
    }
    CFRelease(seen);
    if (fails) { printf("FAILED fails=%d\n", fails); return 1; }
    printf("PASSED fails=0 (%zu constants)\n", count);
    return 0;
}
