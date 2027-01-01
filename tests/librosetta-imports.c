// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: /usr/lib/libRosetta.dylib exports the functions and data below,
// defines the classes, and the string constants have the values observed on macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *const functions[] = {
    "rosetta_get_expected_version",
    "rosetta_get_runtime_location",
    "rosetta_get_runtime_version",
    "rosetta_is_process_translated",
    "rosetta_is_translation_available",
    "aot_address_in_shared_cache",
    "aot_get_shared_cache_fragment_type",
    "aot_get_x86_address",
    "aot_get_x86_address_shared_cache",
    "aot_init_shared_cache_info",
    "aot_symbolication_session_create",
    "aot_symbolication_session_destroy",
    NULL
};
static const char *const classes[] = { NULL };
static const char *const strings[][2] = { {NULL, NULL} };

int main(void)
{
    void *library = dlopen("/usr/lib/libRosetta.dylib", RTLD_NOW);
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
    // There is no translator: not available, and no version of it.
    bool (*available)(void) = (bool (*)(void)) dlsym(library, "rosetta_is_translation_available");
    if (available && available()) {
        fprintf(stderr, "FAIL: a translator is reported\n");
        failures++;
    }
    static const char *const versions[] = { "rosetta_get_expected_version", "rosetta_get_runtime_version" };
    for (size_t i = 0; i < 2; i++) {
        uint64_t (*version)(void) = (uint64_t (*)(void)) dlsym(library, versions[i]);
        if (version && version() != 0) {
            fprintf(stderr, "FAIL: %s is not 0\n", versions[i]);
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
