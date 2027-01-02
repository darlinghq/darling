// Copyright (C) 2026 Lubos Dolezel
//
// Scanning through the ICA C API of Carbon's ImageCapture: the constants, the device list and its dictionaries,
// calls with objects and sessions that do not exist, completion routines and notifications on the main run loop,
// parameters, a scan to bands and one to a file.
// Needs SANE's "test" backend (sane_test_backend.h).
//
// cc imagecapture_ica_scan.c -framework Carbon -framework CoreFoundation -o imagecapture_ica_scan
//
// imagecapture_ica_scan [--real-scanner] [-n]
//   --real-scanner  use the first scanner there is
//   -n              no scanner must be found (libsane or the adapter is missing)

#include <Carbon/Carbon.h>
#include <ImageCapture/ImageCapture.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "sane_test_backend.h"

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL: line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static int completions, bandRows, bandHeight, pages, done, scanError, closed;
static char documentPath[1024];

static void completed(ICAHeader *header)
{
    CHECK(pthread_main_np());
    CHECK(header->refcon == 42);
    completions++;
}

static int number(CFDictionaryRef dictionary, CFStringRef key)
{
    int value = -1;
    CFNumberRef n = dictionary ? CFDictionaryGetValue(dictionary, key) : NULL;
    if (n) {
        CFNumberGetValue(n, kCFNumberIntType, &value);
    }
    return value;
}

static void notified(CFStringRef type, CFDictionaryRef info)
{
    CHECK(pthread_main_np());
    CHECK(CFEqual(type, CFDictionaryGetValue(info, kICANotificationTypeKey)));
    if (CFEqual(type, kICANotificationTypeScanProgressStatus)) {
        CFDataRef data = CFDictionaryGetValue(info, kICANotificationImageDataKey);
        CHECK(data);
        CHECK(number(info, kICANotificationImageStartRowKey) == bandRows);
        CHECK(data && CFDataGetLength(data) == (CFIndex)number(info, kICANotificationImageNumberOfRowsKey)
            * number(info, kICANotificationImageBytesPerRowKey));
        bandRows += number(info, kICANotificationImageNumberOfRowsKey);
        bandHeight = number(info, kICANotificationImageHeightKey);
    } else if (CFEqual(type, kICANotificationTypeScannerPageDone)) {
        CFStringRef path = CFDictionaryGetValue(info, kICANotificationScannerDocumentNameKey);
        CHECK(path && CFStringGetCString(path, documentPath, sizeof(documentPath), kCFStringEncodingUTF8));
        pages++;
    } else if (CFEqual(type, kICANotificationTypeScannerScanDone)) {
        scanError = number(info, kICAErrorKey);
        done++;
    } else if (CFEqual(type, kICANotificationTypeScannerSessionClosed)) {
        closed++;
    }
}

static void runUntil(const int *flag)
{
    for (int i = 0; i < 600 && !*flag; i++) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
    }
    CHECK(*flag);
}

static CFDictionaryRef container(int value)
{
    CFNumberRef n = CFNumberCreate(NULL, kCFNumberIntType, &value);
    const void *keys[] = { CFSTR("type"), CFSTR("value") };
    const void *values[] = { CFSTR("TWON_ONEVALUE"), n };
    CFDictionaryRef result = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    CFRelease(n);
    return result;
}

static void put(CFMutableDictionaryRef dictionary, CFStringRef key, int value)
{
    CFDictionaryRef entry = container(value);
    CFDictionarySetValue(dictionary, key, entry);
    CFRelease(entry);
}

// A request of the lowest of the usual resolutions, gray, 2 x 1.5 inches.
static ICAError setParameters(ICAScannerSessionID session, const char *folder, int resolution)
{
    CFMutableDictionaryRef area = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    put(area, CFSTR("ICAP_XRESOLUTION"), resolution);
    put(area, CFSTR("ICAP_PIXELTYPE"), 1);
    put(area, CFSTR("ICAP_UNITS"), 0);
    put(area, CFSTR("offsetX"), 0);
    put(area, CFSTR("offsetY"), 0);
    put(area, CFSTR("width"), 2);
    put(area, CFSTR("height"), 2);
    if (folder) {
        CFStringRef path = CFStringCreateWithCString(NULL, folder, kCFStringEncodingUTF8);
        CFDictionarySetValue(area, CFSTR("document folder"), path);
        CFDictionarySetValue(area, CFSTR("document name"), CFSTR("page"));
        CFDictionarySetValue(area, CFSTR("document format"), CFSTR("public.png"));
        CFRelease(path);
    }
    const void *key = CFSTR("userScanArea"), *value = area;
    CFDictionaryRef request = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
        &kCFTypeDictionaryValueCallBacks);
    ICAScannerSetParametersPB pb = { { 0 } };
    pb.sessionID = session;
    pb.theDict = (CFMutableDictionaryRef)request;
    ICAError error = ICAScannerSetParameters(&pb, NULL);
    CFRelease(request);
    CFRelease(area);
    return error;
}

static void start(ICAScannerSessionID session)
{
    bandRows = bandHeight = pages = done = 0;
    scanError = -1;
    ICAScannerStartPB pb = { { 0 } };
    pb.sessionID = session;
    CHECK(ICAScannerStart(&pb, NULL) == noErr);
    // The call returns before the scan is over, and a second one is refused.
    CHECK(ICAScannerStart(&pb, NULL) == kICAIOPendingErr);
    runUntil(&done);
    CHECK(scanError == 0);
}

int main(int argc, char **argv)
{
    int guard = sane_test_config_guard(&argc, argv);
    int none = argc > 1 && !strcmp(argv[1], "-n");
    if (!guard && !none) {
        guard = sane_test_device_guard();
    }
    if (guard) {
        return guard;
    }
    CHECK(CFEqual(kICADeviceTypeScanner, CFSTR("scanner")));
    CHECK(CFEqual(kICADevicesArrayKey, CFSTR("devices")));
    CHECK(CFEqual(kICANotificationTypeScannerScanDone, CFSTR("ICANotificationTypeScannerScanDone")));

    // Objects and sessions that do not exist.
    ICAScannerOpenSessionPB bogus = { { 0 } };
    bogus.object = 0x7fff1234;
    CHECK(ICAScannerOpenSession(&bogus, NULL) == kICAInvalidObjectErr);
    ICAScannerStartPB startBogus = { { 0 } };
    startBogus.sessionID = 0x1234;
    CHECK(ICAScannerStart(&startBogus, NULL) == kICAInvalidSessionErr);
    ICAScannerCloseSessionPB closeBogus = { { 0 } };
    closeBogus.sessionID = 0x1234;
    CHECK(ICAScannerCloseSession(&closeBogus, NULL) == kICAInvalidSessionErr);

    ICARegisterForEventNotificationPB registration = { { 0 } };
    registration.notificationProc = notified;
    CHECK(ICARegisterForEventNotification(&registration, NULL) == noErr);

    ICAGetDeviceListPB list = { { 0 } };
    list.header.refcon = 42;
    CHECK(ICAGetDeviceList(&list, completed) == noErr);
    CHECK(completions == 0);    // not before the run loop runs
    runUntil(&completions);
    CHECK(list.header.err == noErr && list.object);

    CFDictionaryRef dictionary = NULL;
    ICACopyObjectPropertyDictionaryPB copy = { { 0 } };
    copy.object = list.object;
    copy.theDict = &dictionary;
    CHECK(ICACopyObjectPropertyDictionary(&copy, NULL) == noErr && dictionary);
    CFArrayRef devices = dictionary ? CFDictionaryGetValue(dictionary, kICADevicesArrayKey) : NULL;
    CHECK(devices);
    CFDictionaryRef device = devices && CFArrayGetCount(devices) ? CFArrayGetValueAtIndex(devices, 0) : NULL;
    if (none || !device) {
        CHECK(none == !device);
        if (!none) {
            printf("no scanner: skipping the scans\n");
        }
        printf("%s\n", failures ? "FAILED" : none ? "PASSED" : "SKIPPED");
        return failures ? 1 : none ? 0 : SANE_TEST_SKIP;
    }
    CHECK(CFEqual(CFDictionaryGetValue(device, kICADeviceTypeKey), kICADeviceTypeScanner));
    CHECK(CFDictionaryGetValue(device, kICAObjectNameKey));

    ICAScannerOpenSessionPB open = { { 0 } };
    open.object = number(device, kICAObjectKey);
    CHECK(ICAScannerOpenSession(&open, NULL) == noErr && open.sessionID);
    ICAScannerOpenSessionPB again = { { 0 } };
    again.object = open.object;
    CHECK(ICAScannerOpenSession(&again, NULL) == kICADeviceAlreadyOpenErr);

    ICAScannerInitializePB initialize = { { 0 } };
    initialize.sessionID = open.sessionID;
    CHECK(ICAScannerInitialize(&initialize, NULL) == noErr);

    ICAScannerGetParametersPB get = { { 0 } };
    get.sessionID = open.sessionID;
    CHECK(ICAScannerGetParameters(&get, NULL) == noErr && get.theDict);
    CFDictionaryRef capabilities = get.theDict ? CFDictionaryGetValue(get.theDict, CFSTR("device")) : NULL;
    CHECK(capabilities);
    CHECK(capabilities && CFDictionaryGetValue(capabilities, CFSTR("ICAP_XRESOLUTION")));
    CHECK(capabilities && CFDictionaryGetValue(capabilities, CFSTR("ICAP_PIXELTYPE")));
    CHECK(capabilities && CFDictionaryGetValue(capabilities, CFSTR("ICAP_PHYSICALWIDTH")));
    CHECK(capabilities && CFDictionaryGetValue(capabilities, CFSTR("functionalUnits")));

    // The "test" backend takes every resolution from 1 to 1200.
    CHECK(setParameters(open.sessionID, NULL, 100000) == kICADeviceInvalidParamErr);
    CHECK(setParameters(open.sessionID, NULL, 100) == noErr);
    start(open.sessionID);
    CHECK(bandHeight > 0 && bandRows == bandHeight && pages == 0);

    char folder[] = "/tmp/icascan.XXXXXX";
    CHECK(mkdtemp(folder));
    CHECK(setParameters(open.sessionID, folder, 100) == noErr);
    start(open.sessionID);
    struct stat info;
    CHECK(pages == 1 && bandRows == 0 && !stat(documentPath, &info) && info.st_size > 0);
    unlink(documentPath);
    rmdir(folder);

    ICAScannerCloseSessionPB close = { { 0 } };
    close.sessionID = open.sessionID;
    CHECK(ICAScannerCloseSession(&close, NULL) == noErr);
    runUntil(&closed);
    ICAScannerStatusPB status = { { 0 } };
    status.sessionID = open.sessionID;
    CHECK(ICAScannerStatus(&status, NULL) == kICAInvalidSessionErr);

    printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures != 0;
}
