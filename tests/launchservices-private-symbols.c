// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: /System/Library/Frameworks/CoreServices.framework/CoreServices exports the functions and data below,
// defines the classes, and the string constants have the values observed on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const functions[] = {
    "_LSCompareASNs",
    "_LSCopyFrontUIApplication",
    "_LSKillApplication",
    "_LSModifyNotification",
    "_LSScheduleNotificationOnQueueWithBlock",
    "_LSUnscheduleNotificationFunction",
    "_UTTypeGetStatus",
    NULL
};
static const char *const classes[] = { NULL };
static const char *const strings[][2] = {
    {"_kLSExecutableFilenameLowerCaseKey", "LSExecutableFilenameLowerCaseKey"},
    {"_kLSLaunchBeforeTranslocationLaunchBundlePathKey", "LSLaunchBeforeTranslocationLaunchBundlePathKey"},
    {NULL, NULL}
};

int main(void)
{
    void *library = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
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
        CFStringRef *symbol = strings[i][0] ? dlsym(library, strings[i][0]) : NULL;
        char buffer[256] = "";

        if (!strings[i][0]) {
            continue;
        }
        if (!symbol || !*symbol || !CFStringGetCString(*symbol, buffer, sizeof buffer, kCFStringEncodingUTF8) || strcmp(buffer, strings[i][1]) != 0) {
            fprintf(stderr, "FAIL: %s is missing or has the wrong value (%s)\n", strings[i][0], buffer);
            failures++;
        }
    }
    if (failures == 0) {
        puts("PASS");
    }
    return failures ? 1 : 0;
}
