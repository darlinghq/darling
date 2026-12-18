// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: /System/Library/Frameworks/IOSurface.framework/IOSurface exports the
// functions and data below, defines the classes, and the string constants have the values observed on
// macOS 26.7.3. The classes and functions are stubs (behaviour not established).
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const functions[] = {
    NULL
};
static const char *const classes[] = {
    "IOSurfaceRemoteServer",
    NULL
};
static const char *const strings[][2] = {
    { "kIOSurfaceRemoteServiceName", "com.apple.IOSurface.Remote" },
    {NULL, NULL}
};

int main(void)
{
    void *library = dlopen("/System/Library/Frameworks/IOSurface.framework/IOSurface", RTLD_NOW);
    int failures = 0;

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; i < sizeof functions / sizeof *functions; i++) {
        if (functions[i] && !dlsym(library, functions[i])) {
            fprintf(stderr, "FAIL: %s is not exported\n", functions[i]);
            failures++;
        }
    }
    for (size_t i = 0; i < sizeof classes / sizeof *classes; i++) {
        if (classes[i] && !objc_getClass(classes[i])) {
            fprintf(stderr, "FAIL: class %s is not defined\n", classes[i]);
            failures++;
        }
    }
    for (size_t i = 0; i < sizeof strings / sizeof *strings; i++) {
        const char **symbol = strings[i][0] ? dlsym(library, strings[i][0]) : NULL;

        if (!strings[i][0]) {
            continue;
        }
        if (!symbol || !*symbol || strcmp(*symbol, strings[i][1]) != 0) {
            fprintf(stderr, "FAIL: %s is missing or has the wrong value\n", strings[i][0]);
            failures++;
        }
    }
    if (failures == 0) {
        puts("PASS");
    }
    return failures ? 1 : 0;
}
