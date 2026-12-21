/* Copyright (C) 2026 Lubos Dolezel */

#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/sysctl.h>

static uint64_t hardwareValue(const char* key)
{
    uint64_t wide;
    size_t size = sizeof(wide);
    if (sysctlbyname(key, &wide, &size, NULL, 0) != 0)
        return 0;
    if (size == sizeof(wide))
        return wide;
    uint32_t narrow;
    size = sizeof(narrow);
    return sysctlbyname(key, &narrow, &size, NULL, 0) == 0 ? narrow : 0;
}

int main(void)
{
    void* library = dlopen("/System/Library/PrivateFrameworks/AppleSystemInfo.framework/AppleSystemInfo", RTLD_NOW);
    if (!library)
        return 3;
    CFStringRef (*getDescription)(int) = dlsym(library, "ASI_GetCurrentCPUDescriptionWithFormat");
    CFStringRef (*copyDescription)(void) = dlsym(library, "ASI_CopyCurrentCPUDescription");
    CFStringRef (*copyKind)(void) = dlsym(library, "ASI_CopyCPUKind");
    unsigned int (*cpuCount)(void) = dlsym(library, "ASI_NumberOfCPUs");
    uint64_t (*ramSize)(void) = dlsym(library, "ASI_PhysicalMemorySize");
    uint64_t (*cpuSpeed)(void) = dlsym(library, "ASI_CPUSpeedInHz");
    uint64_t (*busSpeed)(void) = dlsym(library, "ASI_BusSpeedInHz");
    if (!getDescription || !copyDescription || !copyKind || !cpuCount || !ramSize || !cpuSpeed || !busSpeed)
        return 4;

    CFStringRef kind = copyKind();
    CFStringRef description = copyDescription();
    CFStringRef shortDescription = getDescription(0);
    CFStringRef longDescription = getDescription(1);
    if (!kind || !description || !shortDescription || !longDescription || !getDescription(2) ||
        !CFStringGetLength(kind) || !CFEqual(kind, shortDescription) ||
        !CFEqual(description, longDescription) || !CFEqual(description, getDescription(2)))
        return 5;

    if (cpuCount() != hardwareValue("hw.packages") || ramSize() != hardwareValue("hw.memsize") ||
        cpuSpeed() != hardwareValue("hw.cpufrequency") || busSpeed() != hardwareValue("hw.busfrequency"))
        return 6;

    if (cpuSpeed() != 0 && !CFStringHasSuffix(description, kind))
        return 7;

    CFRelease(kind);
    CFRelease(description);
    puts("PASS CPU descriptions, package count, memory size and clock frequencies");
    return 0;
}
