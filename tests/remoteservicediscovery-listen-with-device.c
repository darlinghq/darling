// Copyright (C) 2026 Lubos Dolezel
//
// A program that links RemoteServiceDiscovery.framework and imports remote_service_listen_with_device must be able
// to load: the framework has to export the symbol. The call is a stub with no device behind it, so it returns NULL
// and must not crash.
#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    void *library = dlopen("/System/Library/PrivateFrameworks/RemoteServiceDiscovery.framework/RemoteServiceDiscovery", RTLD_NOW);

    if (!library) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    void *(*listen_with_device)(void) = (void *(*)(void))dlsym(library, "remote_service_listen_with_device");
    if (!listen_with_device) {
        fprintf(stderr, "FAIL: remote_service_listen_with_device is not exported\n");
        return 1;
    }
    if (listen_with_device() != NULL) {
        fprintf(stderr, "FAIL: the stub returned a non-NULL value\n");
        return 1;
    }
    // The documented-by-use functions that were already provided must still be there.
    if (!dlsym(library, "remote_device_start_browsing") || !dlsym(library, "remote_service_create_connected_socket")) {
        fprintf(stderr, "FAIL: an existing function disappeared\n");
        return 1;
    }
    printf("PASS: remote_service_listen_with_device\n");
    return 0;
}
