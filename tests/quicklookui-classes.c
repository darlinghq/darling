// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: /System/Library/Frameworks/QuickLookUI.framework/QuickLookUI exports the functions and data below,
// defines the classes, and the string constants have the values observed on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const char *const functions[] = { NULL };
static const char *const classes[] = {
    "QLPreviewDocument",
    "QLSeamlessDocumentCloser",
    "QLSeamlessOpener",
    NULL
};
static const char *const strings[][2] = { {NULL, NULL} };

// An importing program binds the class symbol, which a class that is merely registered does not provide.
static int exports_class(void *library, const char *name)
{
#if defined(__i386__)
    // The fragile runtime has no symbol that dlsym() can name.
    (void) library;
    return objc_getClass(name) != NULL;
#else
    char symbol[256];

    snprintf(symbol, sizeof symbol, "OBJC_CLASS_$_%s", name);
    return dlsym(library, symbol) != NULL;
#endif
}

int main(void)
{
    void *library = dlopen("/System/Library/Frameworks/QuickLookUI.framework/QuickLookUI", RTLD_NOW);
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
        if (classes[i] && !exports_class(library, classes[i])) {
            fprintf(stderr, "FAIL: class %s is not exported\n", classes[i]);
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
