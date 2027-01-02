// Copyright (C) 2026 Lubos Dolezel
//
// A program that imports these names must be able to load: MobileDevice.framework exports the functions below and
// defines the class. With no device attached the functions are stubs that return NULL.
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

static const char *const functions[] = {
    "AMDeviceCopyBonjourFullServiceName",
    "AMDeviceCreateWithRemoteDeviceWithError",
    "AMDeviceRemoteCopyMountedDevicesList",
    "AMDeviceRemoteImageMounted",
    "AMDeviceRemoteMountImage",
    "AMDeviceRemoteMountPersonalizedBundle",
    "AMDeviceRemoteUnmountImage",
    "AMRestorableDeviceCopyProperties",
    "AMRestorableDeviceGetStateWithVersion",
    "AMRestorableDevicePutIntoDFU",
    "IXRemotePerformInstallation",
    NULL
};

int main(void)
{
    void *library = dlopen("/System/Library/PrivateFrameworks/MobileDevice.framework/MobileDevice", RTLD_NOW);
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
    if (!objc_getClass("IXRemoteInstallConfiguration")) {
        fprintf(stderr, "FAIL: class IXRemoteInstallConfiguration is not defined\n");
        failures++;
    }
    if (failures) {
        return 1;
    }
    printf("PASS: MobileDevice CoreDevice symbols\n");
    return 0;
}
