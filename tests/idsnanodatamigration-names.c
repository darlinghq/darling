// Copyright (C) 2026 Lubos Dolezel
//
// Programs that import these names must be able to load: IDSSimulatorSupport, NanoRegistry and DataMigration
// export them. The functions are stubs (no transport, no paired watch, no migration), they report nothing and
// do not crash; the registry class exists.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>

static int failures;
static void check(int condition, const char *what)
{
    printf("%s: %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
        failures++;
}

int main(void)
{
    void *ids = dlopen("/System/Library/PrivateFrameworks/IDSSimulatorSupport.framework/IDSSimulatorSupport", RTLD_NOW);
    void *nano = dlopen("/System/Library/PrivateFrameworks/NanoRegistry.framework/NanoRegistry", RTLD_NOW);
    void *migration = dlopen("/System/Library/PrivateFrameworks/DataMigration.framework/DataMigration", RTLD_NOW);
    if (!ids || !nano || !migration) {
        fprintf(stderr, "FAIL: %s\n", dlerror());
        return 1;
    }
    static const char *const ids_names[] = {"IDSSimulatorLocalPairingTransportConnect", "IDSSimulatorLocalPairingTransportDisconnect",
        "IDSSimulatorLocalPairingTransportResume", "IDSSimulatorLocalPairingTransportSuspend", NULL};
    for (int i = 0; ids_names[i]; i++)
        check(dlsym(ids, ids_names[i]) != NULL, ids_names[i]);
    void *(*connect_transport)(void) = dlsym(ids, "IDSSimulatorLocalPairingTransportConnect");
    check(connect_transport && connect_transport() == NULL, "there is no local pairing transport to connect to");
    void (*suspend)(void) = dlsym(ids, "IDSSimulatorLocalPairingTransportSuspend");
    void (*resume)(void) = dlsym(ids, "IDSSimulatorLocalPairingTransportResume");
    void (*disconnect)(void) = dlsym(ids, "IDSSimulatorLocalPairingTransportDisconnect");
    if (suspend && resume && disconnect) {
        suspend();
        resume();
        disconnect();
    }

    CFStringRef *key = dlsym(nano, "NRDevicePropertyPairingID");
    check(key && *key && CFGetTypeID(*key) == CFStringGetTypeID(), "NRDevicePropertyPairingID is a string");
    check(objc_getClass("NRPairedDeviceRegistry") != NULL, "NRPairedDeviceRegistry exists");

    CFStringRef (*describe)(int) = dlsym(migration, "DMCopyMigrationPhaseDescription");
    CFArrayRef (*results)(void) = dlsym(migration, "DMGetMigrationPluginResults");
    check(describe && describe(0) == NULL, "no migration phase has a description");
    check(results && results() == NULL, "there are no migration plug-in results");
    printf("%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
