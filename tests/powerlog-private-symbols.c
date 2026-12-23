// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: PowerLog.framework exports the functions below.
// With no powerlog daemon they are stubs that return NULL.
#include <dlfcn.h>
#include <stdio.h>

static const char *const functions[] = {
    "PPSCreateTelemetryIdentifier",
    "PPSSendTelemetry",
    NULL
};

int main(void)
{
    void *library = dlopen("/System/Library/PrivateFrameworks/PowerLog.framework/PowerLog", RTLD_NOW);
    int failures = 0;

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    for (size_t i = 0; functions[i]; i++) {
        void *(*function)(void) = (void *(*)(void))dlsym(library, functions[i]);

        if (!function) {
            fprintf(stderr, "FAIL: %s is not exported\n", functions[i]);
            failures++;
        } else if (function() != NULL) {
            fprintf(stderr, "FAIL: %s returned a non-NULL value\n", functions[i]);
            failures++;
        }
    }
    if (failures) {
        return 1;
    }
    printf("PASS: PowerLog private symbols\n");
    return 0;
}
