/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/


#include <MobileGestalt/MobileGestalt.h>
#include <Foundation/Foundation.h>
#include <SystemConfiguration/SCDynamicStoreCopySpecific.h>
#include <stdlib.h>
#include <stdio.h>
#include <sys/sysctl.h>

// Each handle represents the local Darling guest.
@interface DarlingMobileGestaltDevice : NSObject
@end

@implementation DarlingMobileGestaltDevice
@end

id MobileGestalt_get_current_device(void)
{
    return [[[DarlingMobileGestaltDevice alloc] init] autorelease];
}

static BOOL isLocalDevice(id device)
{
    // QUIRK: nil also refers to the current device. Native black-box
    // observation on macOS 26.7.3. Test: tests/src/mobilegestalt_local_device.m.
    return !device || [device isKindOfClass:[DarlingMobileGestaltDevice class]];
}

static NSString *localString(id device, const char *name)
{
    if (!isLocalDevice(device))
        return nil;
    char value[128];
    size_t size = sizeof(value);
    if (sysctlbyname(name, value, &size, NULL, 0) != 0 ||
        size == 0 || size > sizeof(value) || value[size - 1] != '\0')
        return nil;
    return [NSString stringWithUTF8String:value];
}

NSString *MobileGestalt_copy_humanReadableProductVersionString_obj(id device)
{
    return localString(device, "kern.osproductversion");
}

NSString *MobileGestalt_copy_productType_obj(id device)
{
    return localString(device, "hw.model");
}

NSString *MobileGestalt_copy_supplementalBuildVersion_obj(id device)
{
    return localString(device, "kern.osversion");
}

NSString *MobileGestalt_copy_userAssignedDeviceName_obj(id device)
{
    if (!isLocalDevice(device))
        return nil;
    return [(NSString *)SCDynamicStoreCopyComputerName(NULL, NULL) autorelease];
}

static int localCPUValue(id device, const char *name)
{
    int value;
    size_t size = sizeof(value);
    if (!isLocalDevice(device) || sysctlbyname(name, &value, &size, NULL, 0) != 0 || size != sizeof(value))
        return 0;
    return value;
}

int MobileGestalt_get_cpuType(id device)
{
    return localCPUValue(device, "hw.cputype");
}

int MobileGestalt_get_cpuSubType(id device)
{
    return localCPUValue(device, "hw.cpusubtype");
}

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* MGCancelNotifications(void)
{
    if (verbose) puts("STUB: MGCancelNotifications called");
    return NULL;
}

CFStringRef MGCopyAnswer(CFStringRef key, void* unknown)
{
    if (key && CFEqual(key, CFSTR("BuildVersion")))
        return (CFStringRef)[localString(nil, "kern.osversion") retain];

    return NULL;
}

void* MGCopyAnswerWithError(void)
{
    if (verbose) puts("STUB: MGCopyAnswerWithError called");
    return NULL;
}

void* MGCopyMultipleAnswers(void)
{
    if (verbose) puts("STUB: MGCopyMultipleAnswers called");
    return NULL;
}

void* MGGetBoolAnswer(void)
{
    if (verbose) puts("STUB: MGGetBoolAnswer called");
    return NULL;
}

void* MGGetFloat32Answer(void)
{
    if (verbose) puts("STUB: MGGetFloat32Answer called");
    return NULL;
}

void* MGGetProductType(void)
{
    if (verbose) puts("STUB: MGGetProductType called");
    return NULL;
}

void* MGGetSInt32Answer(void)
{
    if (verbose) puts("STUB: MGGetSInt32Answer called");
    return NULL;
}

void* MGGetSInt64Answer(void)
{
    if (verbose) puts("STUB: MGGetSInt64Answer called");
    return NULL;
}

void* MGGetStringAnswer(void)
{
    if (verbose) puts("STUB: MGGetStringAnswer called");
    return NULL;
}

void* MGIsDeviceOfType(void)
{
    if (verbose) puts("STUB: MGIsDeviceOfType called");
    return NULL;
}

void* MGIsDeviceOneOfType(void)
{
    if (verbose) puts("STUB: MGIsDeviceOneOfType called");
    return NULL;
}

void* MGIsQuestionValid(void)
{
    if (verbose) puts("STUB: MGIsQuestionValid called");
    return NULL;
}

void* MGRegisterForBulkUpdates(void)
{
    if (verbose) puts("STUB: MGRegisterForBulkUpdates called");
    return NULL;
}

void* MGRegisterForUpdates(void)
{
    if (verbose) puts("STUB: MGRegisterForUpdates called");
    return NULL;
}

void* MGSetAnswer(void)
{
    if (verbose) puts("STUB: MGSetAnswer called");
    return NULL;
}

void* MGSetLogHandler(void)
{
    if (verbose) puts("STUB: MGSetLogHandler called");
    return NULL;
}

void* _MGCacheCopyValueForKey(void)
{
    if (verbose) puts("STUB: _MGCacheCopyValueForKey called");
    return NULL;
}

void* _MGCacheValid(void)
{
    if (verbose) puts("STUB: _MGCacheValid called");
    return NULL;
}

void* _MGClearInProcessCache(void)
{
    if (verbose) puts("STUB: _MGClearInProcessCache called");
    return NULL;
}

void* _MGCopyDeviceDescription(void)
{
    if (verbose) puts("STUB: _MGCopyDeviceDescription called");
    return NULL;
}

void* _MGCopyIteratedDeviceDescription(void)
{
    if (verbose) puts("STUB: _MGCopyIteratedDeviceDescription called");
    return NULL;
}

void* _MGGetFastPathLog(void)
{
    if (verbose) puts("STUB: _MGGetFastPathLog called");
    return NULL;
}

void* _MGIterateDevices(void)
{
    if (verbose) puts("STUB: _MGIterateDevices called");
    return NULL;
}

void* _MGLog(void)
{
    if (verbose) puts("STUB: _MGLog called");
    return NULL;
}

void* _MGPrintIteratedDeviceDescription(void)
{
    if (verbose) puts("STUB: _MGPrintIteratedDeviceDescription called");
    return NULL;
}

void* _MGRebuildCache(void)
{
    if (verbose) puts("STUB: _MGRebuildCache called");
    return NULL;
}

void* _MGServerCopyAnswerWithError(void)
{
    if (verbose) puts("STUB: _MGServerCopyAnswerWithError called");
    return NULL;
}

void* _MGServerQuestionIsPlatform(void)
{
    if (verbose) puts("STUB: _MGServerQuestionIsPlatform called");
    return NULL;
}

void* _MGSetServer(void)
{
    if (verbose) puts("STUB: _MGSetServer called");
    return NULL;
}

void* _MGWaitForDevices(void)
{
    if (verbose) puts("STUB: _MGWaitForDevices called");
    return NULL;
}

void* _MGWriteCache(void)
{
    if (verbose) puts("STUB: _MGWriteCache called");
    return NULL;
}
