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
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonHMAC.h>
#include <Foundation/Foundation.h>
#include <darling/emulation/linux_premigration/ext/for-platform-identity.h>
#include <SystemConfiguration/SCDynamicStoreCopySpecific.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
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

// QUIRK: in spite of "copy" in their names, the MobileGestalt_copy_*_obj accessors return objects that the caller
// does not own. Black-box observation of their retain counts on Intel macOS 26.7.3. Test:
// tests/src/mobilegestalt_copy_ownership.m.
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

// The architectures the system runs programs of, as an array of names, preferred first. On Intel macOS 26.7.3 it
// is x86_64h then x86_64 (black-box observation). Darling runs x86_64 and i386 programs on Intel hosts and
// arm64 programs on arm64 hosts.
NSArray<NSString *> *MobileGestalt_copy_runnableArchitectures_obj(id device)
{
    if (!isLocalDevice(device))
        return nil;
#if defined(__arm64__) || defined(__aarch64__)
    return @[@"arm64"];
#else
    return @[@"x86_64", @"i386"];
#endif
}

// QUIRK: the SoC platform identifier. Intel Macs have none: on Intel macOS 26.7.3 this returns nil, and so does the
// marketing SoC name below (black-box observation). Test: tests/mobilegestalt-hardware-identity.m.
// INFERENCE (arm64 only): Apple silicon reports an identifier such as "t8103", which no Linux host has, so the
// host's machine type stands in.
NSString *MobileGestalt_copy_hardwarePlatform_obj(id device)
{
#if defined(__arm64__) || defined(__aarch64__)
    return localString(device, "hw.machine");
#else
    return nil;
#endif
}

NSString *MobileGestalt_copy_humanReadableProductVersionString_obj(id device)
{
    return localString(device, "kern.osproductversion");
}

// QUIRK: the marketing SoC name is nil on Intel, as above (evidence and test as above). INFERENCE (arm64 only): taken from machdep.cpu.brand_string,
// which in the guest is darlingserver's configured CPUBrandString, else "ARM64".
NSString *MobileGestalt_copy_marketingSOCNameString_obj(id device)
{
#if defined(__arm64__) || defined(__aarch64__)
    return localString(device, "machdep.cpu.brand_string");
#else
    return nil;
#endif
}

// QUIRK: the model family, hw.model without its trailing "<major>,<minor>" version. On Intel macOS 26.7.3 it is "iMac" where
// hw.model is "iMac19,1" (black-box observation). nil when darlingserver's platform identity carries no model.
// Test: tests/mobilegestalt-hardware-identity.m.
NSString *MobileGestalt_copy_physicalHardwareNameString_obj(id device)
{
    NSString *model = localString(device, "hw.model");
    if (!model)
        return nil;
    NSUInteger end = model.length;
    while (end > 0) {
        unichar c = [model characterAtIndex:end - 1];
        if ((c < '0' || c > '9') && c != ',')
            break;
        end--;
    }
    if (end == 0)
        return model;
    return [model substringToIndex:end];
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

static NSString *localUniqueDeviceID;
static pthread_once_t localUniqueDeviceIDOnce = PTHREAD_ONCE_INIT;

static void loadLocalUniqueDeviceID(void)
{
    dserver_platform_identity_t identity;
    if (__darling_get_platform_identity(&identity) != 0 ||
        (identity.present & DSERVER_PLATFORM_IDENTITY_HAS_PLATFORM_UUID))
        return;

    static const uint8_t zeroUUID[16] = {0};
    if (memcmp(identity.platform_uuid, zeroUUID, sizeof(zeroUUID)) == 0)
        return;

    // The unconfigured platform UUID is generated by Darlingserver. Use a
    // separate domain so this identifier is distinct from the guest UUID.
    // Keep the domain and format stable across process and server restarts.
    static const char domain[] = "org.darlinghq.mobilegestalt.local-device-id:v1";
    uint8_t digest[CC_SHA256_DIGEST_LENGTH];
    CCHmac(kCCHmacAlgSHA256, identity.platform_uuid, sizeof(identity.platform_uuid),
        domain, sizeof(domain) - 1, digest);

    // The local device identifier is 20 digest bytes in lowercase hexadecimal.
    static const char hex[] = "0123456789abcdef";
    enum { identifierBytes = 20 };
    char encoded[identifierBytes * 2];
    for (size_t i = 0; i < identifierBytes; ++i) {
        encoded[2 * i] = hex[digest[i] >> 4];
        encoded[2 * i + 1] = hex[digest[i] & 0x0f];
    }
    localUniqueDeviceID = [[NSString alloc] initWithBytes:encoded
        length:sizeof(encoded) encoding:NSASCIIStringEncoding];
}

NSString *MobileGestalt_copy_uniqueDeviceID_obj(id device)
{
    if (!isLocalDevice(device))
        return nil;

    pthread_once(&localUniqueDeviceIDOnce, loadLocalUniqueDeviceID);
    return localUniqueDeviceID;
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

// WAPI is the Wi-Fi security standard of phones sold in China. False on a Mac with macOS 26.7.3 as well.
Boolean MobileGestalt_get_wapiCapability(id device)
{
    return false;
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

// Read with dlsym on macOS 26.7.3. Test: tests/src/avf_mobilegestalt_ls_strings.m
NSString *const kMGQDiskUsageTotalDataAvailable = @"TotalDataAvailable";
NSString *const kMGQDiskUsageTotalDataCapacity = @"TotalDataCapacity";
NSString *const kMGQDiskUsageTotalDiskCapacity = @"TotalDiskCapacity";
NSString *const kMGQDiskUsageTotalSystemAvailable = @"TotalSystemAvailable";
NSString *const kMGQDiskUsageTotalSystemCapacity = @"TotalSystemCapacity";
