// Copyright (C) 2027 Lubos Dolezel

// The frameworks and libraries of Mac OS X 10.4 and 10.5 that a program links although it may use little of them: each one
// loads with everything it needs bound, and has the classes or functions that its headers declare.
#include <dlfcn.h>
#include <objc/objc.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *path, *class, *symbol; } libraries[] = {
#define FRAMEWORK(name, class, symbol) { "/System/Library/Frameworks/" name ".framework/" name, class, symbol }
    FRAMEWORK("AddressBook", "ABAddressBook", NULL),
    FRAMEWORK("Automator", "AMBundleAction", NULL),
    FRAMEWORK("CalendarStore", "CalCalendarStore", NULL),
    FRAMEWORK("Collaboration", "CBIdentity", NULL),
    FRAMEWORK("CoreAudioKit", "AUGenericView", NULL),
    FRAMEWORK("CoreMIDI", NULL, "MIDIClientCreate"),
    FRAMEWORK("CoreMIDIServer", NULL, "MIDIDeviceCreate"),
    FRAMEWORK("DiscRecording", "DRDevice", NULL),
    FRAMEWORK("DiscRecordingUI", "DRBurnSetupPanel", NULL),
    FRAMEWORK("ExceptionHandling", "NSExceptionHandler", "NSStackTraceKey"),
    FRAMEWORK("GLUT", NULL, "glutInit"),
    FRAMEWORK("ICADevices", NULL, NULL),
    FRAMEWORK("IOBluetooth", "IOBluetoothDevice", NULL),
    FRAMEWORK("IOBluetoothUI", "IOBluetoothDeviceSelectorController", NULL),
    FRAMEWORK("InputMethodKit", "IMKServer", NULL),
    FRAMEWORK("InstantMessage", "IMService", NULL),
    FRAMEWORK("JavaVM", "NSJavaVirtualMachine", NULL),
    FRAMEWORK("Message", NULL, NULL),
    FRAMEWORK("OSAKit", "OSAScript", NULL),
    FRAMEWORK("OpenAL", NULL, "alcOpenDevice"),
    FRAMEWORK("ScreenSaver", "ScreenSaverView", NULL),
    FRAMEWORK("ScriptingBridge", "SBApplication", NULL),
    FRAMEWORK("SecurityFoundation", "SFAuthorization", NULL),
#ifndef __ppc__ // needs the certificate and trust functions, which the ppc slice of Security does not have
    FRAMEWORK("SecurityInterface", "SFCertificatePanel", NULL),
#endif
    FRAMEWORK("SyncServices", "ISyncManager", NULL),
    { "/usr/lib/libbsm.dylib", NULL, "au_open" },
    { "/usr/lib/libedit.2.dylib", NULL, "el_init" },
    { "/usr/lib/libexslt.0.dylib", NULL, "exsltRegisterAll" },
    { "/usr/lib/libxslt.1.dylib", NULL, "xsltApplyStylesheet" },
    { "/usr/lib/libSystem.B.dylib", NULL, "getaudit" },
};

int main(void)
{
    int failures = 0;

    for (size_t i = 0; i < sizeof(libraries) / sizeof(libraries[0]); i++) {
        void *library = dlopen(libraries[i].path, RTLD_NOW);
        if (!library) {
            printf("FAIL: %s\n", dlerror());
            failures++;
            continue;
        }
        if (libraries[i].class && !objc_getClass(libraries[i].class)) {
            printf("FAIL: %s has no class %s\n", libraries[i].path, libraries[i].class);
            failures++;
        }
        if (libraries[i].symbol && !dlsym(library, libraries[i].symbol)) {
            printf("FAIL: %s has no %s\n", libraries[i].path, libraries[i].symbol);
            failures++;
        }
    }
    if (!failures)
        puts("PASS");
    return failures != 0;
}
