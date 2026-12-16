/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */

#include <dlfcn.h>
#include <stdio.h>

int main(void)
{
    const char *path = "/System/Library/Frameworks/Network.framework/Versions/A/Network";
    void *network = dlopen(path, RTLD_NOW | RTLD_FIRST);
    if (!network) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }

    /* NWInterface.InterfaceType.wiredEthernet, exported by the Swift overlay. */
    const char *symbol = "$s7Network11NWInterfaceV13InterfaceTypeO13wiredEthernetyA2EmFWC";
    if (!dlsym(network, symbol)) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }

    /* The NWPathMonitor metadata accessor that Xcode's ContentDelivery.framework binds to Network. */
    if (!dlsym(network, "$s7Network13NWPathMonitorCMa")) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }

    if (!dlsym(network, "nw_path_get_status")) {
        fprintf(stderr, "%s\n", dlerror());
        return 1;
    }

    dlclose(network);
    puts("PASS: Network re-exports its Swift overlay and C API");
    return 0;
}
