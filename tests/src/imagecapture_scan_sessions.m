// Copyright (C) 2026 Lubos Dolezel
//
// Scans of a document feeder, cancelling and closing during a scan and restarting the device browser, through
// ImageCaptureCore and Carbon's ICA API. Needs SANE's "test" backend (sane_test_backend.h), set up as the argument says:
//
// imagecapture_scan_sessions feeder   the backend's defaults (tests/src/sane): its feeder has ten sheets. Without an argument too
// imagecapture_scan_sessions empty    test.conf has read-status-code "SANE_STATUS_NO_DOCS" (tests/src/sane-empty)
// imagecapture_scan_sessions cancel   test.conf has read-delay true and read-delay-duration 200000 (tests/src/sane-slow)
//
// CFLAGS: -framework Foundation -framework Carbon -framework ImageCaptureCore

#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ImageCaptureCore.h>
#include <Carbon/Carbon.h>
#include <ImageCapture/ImageCapture.h>
#include <stdio.h>
#include <string.h>
#include "sane_test_backend.h"

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL: line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

@interface Client : NSObject <ICDeviceBrowserDelegate, ICScannerDeviceDelegate> {
@public
    ICScannerDevice *scanner;
    int ready, closed, completed, selected, pages, files, found, ticks;
    NSError *error;
    NSMutableArray *urls, *events;
}
@end

@implementation Client

- (instancetype)init
{
    if ((self = [super init])) {
        urls = [[NSMutableArray alloc] init];
        events = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)deviceBrowser:(ICDeviceBrowser *)browser didAddDevice:(ICDevice *)device moreComing:(BOOL)moreComing
{
    found++;
    if (!scanner) {
        scanner = [(ICScannerDevice *)device retain];
        scanner.delegate = self;
    }
}

- (void)deviceBrowser:(ICDeviceBrowser *)browser didRemoveDevice:(ICDevice *)device moreGoing:(BOOL)moreGoing
{
}

- (void)didRemoveDevice:(ICDevice *)device
{
}

- (void)device:(ICDevice *)device didOpenSessionWithError:(NSError *)value
{
    CHECK(!value);
}

- (void)deviceDidBecomeReady:(ICDevice *)device
{
    ready++;
}

- (void)device:(ICDevice *)device didCloseSessionWithError:(NSError *)value
{
    [events addObject:@"closed"];
    closed++;
}

- (void)scannerDevice:(ICScannerDevice *)device didSelectFunctionalUnit:(ICScannerFunctionalUnit *)unit
    error:(NSError *)value
{
    CHECK(!value);
    selected++;
}

- (void)scannerDevice:(ICScannerDevice *)device didScanToURL:(NSURL *)url
{
    files++;
    [urls addObject:url];
}

- (void)scannerDevice:(ICScannerDevice *)device didScanToBandData:(ICScannerBandData *)band
{
    if (band.dataStartRow == 0) {
        pages++;
    }
}

- (void)scannerDevice:(ICScannerDevice *)device didCompleteScanWithError:(NSError *)value
{
    [error release];
    error = [value retain];
    [events addObject:@"completed"];
    completed++;
}

@end

static void spin(double seconds)
{
    CFRunLoopRunInMode(kCFRunLoopDefaultMode, seconds, false);
}

static BOOL waitFor(int *counter, int value)
{
    for (int i = 0; i < 1200 && *counter < value; i++) {
        spin(0.05);
    }
    CHECK(*counter >= value);
    return *counter >= value;
}

static void openScanner(Client *client)
{
    int ready = client->ready;
    [client->scanner requestOpenSession];
    waitFor(&client->ready, ready + 1);
}

static void closeScanner(Client *client)
{
    int closed = client->closed;
    [client->scanner requestCloseSession];
    waitFor(&client->closed, closed + 1);
}

static void prepare(Client *client, ICScannerFunctionalUnitType type, NSRect area, NSUInteger dpi)
{
    int selected = client->selected;
    [client->scanner requestSelectFunctionalUnit:type];
    waitFor(&client->selected, selected + 1);
    ICScannerFunctionalUnit *unit = client->scanner.selectedFunctionalUnit;
    CHECK(unit.type == type);
    unit.pixelDataType = ICScannerPixelDataTypeGray;
    unit.bitDepth = ICScannerBitDepth8Bits;
    unit.resolution = dpi;
    unit.scanArea = area;
}

// ICA

static int icaPages, icaDone, icaClosed, icaCanceled, icaError;

static void notified(CFStringRef type, CFDictionaryRef info)
{
    if (CFEqual(type, kICANotificationTypeScannerPageDone)) {
        icaPages++;
        NSString *path = [(NSDictionary *)info objectForKey:(NSString *)kICANotificationScannerDocumentNameKey];
        CHECK([[NSFileManager defaultManager] removeItemAtPath:path error:NULL]);
    } else if (CFEqual(type, kICANotificationTypeScannerScanDone)) {
        icaError = [[(NSDictionary *)info objectForKey:(NSString *)kICAErrorKey] intValue];
        icaDone++;
    } else if (CFEqual(type, kICANotificationTypeTransactionCanceled)) {
        icaCanceled++;
    } else if (CFEqual(type, kICANotificationTypeScannerSessionClosed)) {
        icaClosed++;
    }
}

static ICAScannerSessionID icaOpen(UInt32 object)
{
    ICAScannerOpenSessionPB open = { { 0 } };
    open.object = object;
    CHECK(ICAScannerOpenSession(&open, NULL) == noErr);
    return open.sessionID;
}

static void icaClose(ICAScannerSessionID session)
{
    ICAScannerCloseSessionPB close = { { 0 } };
    close.sessionID = session;
    CHECK(ICAScannerCloseSession(&close, NULL) == noErr);
}

static void icaSet(ICAScannerSessionID session, NSDictionary *area)
{
    ICAScannerSetParametersPB pb = { { 0 } };
    pb.sessionID = session;
    pb.theDict = (CFMutableDictionaryRef)@{ @"userScanArea": area };
    CHECK(ICAScannerSetParameters(&pb, NULL) == noErr);
}

static ICAError icaStart(ICAScannerSessionID session)
{
    ICAScannerStartPB pb = { { 0 } };
    pb.sessionID = session;
    return ICAScannerStart(&pb, NULL);
}

int main(int argc, char **argv)
{
    int guard = sane_test_config_guard(&argc, argv);
    if (!guard) {
        guard = sane_test_device_guard();
    }
    if (guard) {
        return guard;
    }
    const char *what = argc > 1 ? argv[1] : "feeder";
    @autoreleasepool {
        ICARegisterForEventNotificationPB registration = { { 0 } };
        registration.notificationProc = notified;
        CHECK(ICARegisterForEventNotification(&registration, NULL) == noErr);
        ICAGetDeviceListPB list = { { 0 } };
        CHECK(ICAGetDeviceList(&list, NULL) == noErr);
        NSDictionary *dictionary = nil;
        ICACopyObjectPropertyDictionaryPB copy = { { 0 } };
        copy.object = list.object;
        copy.theDict = (CFDictionaryRef *)&dictionary;
        CHECK(ICACopyObjectPropertyDictionary(&copy, NULL) == noErr);
        NSArray *devices = [dictionary objectForKey:(NSString *)kICADevicesArrayKey];
        if (![devices count]) {
            printf("no scanner: skipped\n");
            return failures ? 1 : SANE_TEST_SKIP;
        }
        UInt32 object = [[[devices objectAtIndex:0] objectForKey:(NSString *)kICAObjectKey] unsignedIntValue];

        Client *client = [[Client alloc] init];
        ICDeviceBrowser *browser = [[ICDeviceBrowser alloc] init];
        browser.delegate = client;
        browser.browsedDeviceTypeMask = (ICDeviceTypeMask)(ICDeviceTypeMaskScanner | ICDeviceLocationTypeMaskLocal
            | ICDeviceLocationTypeMaskShared | ICDeviceLocationTypeMaskBonjour);
        [browser start];
        waitFor(&client->found, 1);
        spin(0.5);
        int count = (int)[browser.devices count];

        // Restarting the browser, at once and after a while.
        for (int i = 0; i < 4; i++) {
            [browser stop];
            CHECK([browser.devices count] == 0);
            [browser start];
            if (i & 1) {
                [browser stop];
                [browser start];
            }
            int before = client->found;
            waitFor(&client->found, before + count);
            spin(0.3);
            CHECK((int)[browser.devices count] == count);
        }
        printf("browser restarts: %d devices\n", count);
        [client->scanner release];
        client->scanner = [(ICScannerDevice *)[browser.devices objectAtIndex:0] retain];
        client->scanner.delegate = client;
        client->scanner.downloadsDirectory = [NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
        client->scanner.documentName = @"imagecapture_scan_sessions";
        client->scanner.documentUTI = @"public.png";

        NSDictionary *small = @{ @"ICAP_XRESOLUTION": @50, @"ICAP_PIXELTYPE": @1, @"ICAP_UNITS": @0, @"offsetX": @0,
            @"offsetY": @0, @"width": @1, @"height": @1, @"document folder": NSTemporaryDirectory(),
            @"document name": @"imagecapture_scan_sessions_ica", @"document format": @"public.png",
            @"CAP_FEEDERENABLED": @1 };

        if (!strcmp(what, "feeder")) {
            openScanner(client);
            prepare(client, ICScannerFunctionalUnitTypeDocumentFeeder, NSMakeRect(0, 0, 1, 1), 50);
            client->scanner.transferMode = ICScannerTransferModeMemoryBased;
            [client->scanner requestScan];
            waitFor(&client->completed, 1);
            CHECK(!client->error);
            CHECK(client->pages == 10);
            printf("feeder, bands: %d pages\n", client->pages);
            // A new session fills the backend's feeder again.
            closeScanner(client);
            openScanner(client);
            prepare(client, ICScannerFunctionalUnitTypeDocumentFeeder, NSMakeRect(0, 0, 1, 1), 50);
            client->scanner.transferMode = ICScannerTransferModeFileBased;
            [client->scanner requestScan];
            waitFor(&client->completed, 2);
            CHECK(!client->error);
            CHECK(client->files == 10);
            CHECK([[NSSet setWithArray:client->urls] count] == 10);
            for (NSURL *url in client->urls) {
                CHECK([[NSFileManager defaultManager] removeItemAtURL:url error:NULL]);
            }
            printf("feeder, files: %d\n", client->files);
            closeScanner(client);

            ICAScannerSessionID session = icaOpen(object);
            icaSet(session, small);
            CHECK(icaStart(session) == noErr);
            waitFor(&icaDone, 1);
            CHECK(icaError == 0);
            CHECK(icaPages == 10);
            printf("feeder, ICA: %d pages\n", icaPages);
            icaClose(session);
            waitFor(&icaClosed, 1);
        } else if (!strcmp(what, "empty")) {
            openScanner(client);
            prepare(client, ICScannerFunctionalUnitTypeDocumentFeeder, NSMakeRect(0, 0, 1, 1), 50);
            [client->scanner requestScan];
            waitFor(&client->completed, 1);
            CHECK(client->error.code == ICReturnScannerFailedToCompleteScan);
            CHECK(client->files == 0);
            printf("empty feeder: %s\n", [[client->error localizedDescription] UTF8String]);
            closeScanner(client);

            ICAScannerSessionID session = icaOpen(object);
            icaSet(session, small);
            CHECK(icaStart(session) == noErr);
            waitFor(&icaDone, 1);
            CHECK(icaError != 0);
            CHECK(icaPages == 0);
            printf("empty feeder, ICA: error %d\n", icaError);
            icaClose(session);
            waitFor(&icaClosed, 1);
        } else if (!strcmp(what, "cancel")) {
            // Cancel.
            openScanner(client);
            prepare(client, ICScannerFunctionalUnitTypeFlatbed, NSMakeRect(0, 0, 0, 0), 100);
            NSDate *started = [NSDate date];
            [client->scanner requestScan];
            spin(1);
            CHECK(client->completed == 0);
            [client->scanner cancelScan];
            waitFor(&client->completed, 1);
            CHECK(client->error.code == ICReturnScanOperationCanceled);
            CHECK(client->files == 0);
            printf("cancel: over after %.1f s\n", -[started timeIntervalSinceNow]);

            // Close during a scan.
            [client->events removeAllObjects];
            [client->scanner requestScan];
            spin(1);
            closeScanner(client);
            CHECK(client->completed == 2);
            CHECK(client->error.code == ICReturnScanOperationCanceled);
            CHECK([client->events isEqual:(@[ @"completed", @"closed" ])]);
            CHECK(!client->scanner.hasOpenSession);
            printf("close during scan: completed, then closed\n");

            // The device is free again.
            openScanner(client);
            prepare(client, ICScannerFunctionalUnitTypeFlatbed, NSMakeRect(0, 0, 1, 1), 50);
            [client->scanner requestScan];
            waitFor(&client->completed, 3);
            CHECK(!client->error);
            CHECK(client->files == 1);
            for (NSURL *url in client->urls) {
                [[NSFileManager defaultManager] removeItemAtURL:url error:NULL];
            }

            // Stopping the browser during a scan.
            prepare(client, ICScannerFunctionalUnitTypeFlatbed, NSMakeRect(0, 0, 0, 0), 50);
            client->scanner.transferMode = ICScannerTransferModeMemoryBased;
            [client->scanner requestScan];
            spin(0.5);
            [browser stop];
            [browser start];
            waitFor(&client->completed, 4);
            CHECK(!client->error);
            CHECK(client->pages > 0);
            closeScanner(client);
            printf("browser restart during a scan: ok\n");

            // ICA: closing cancels the scan.
            ICAScannerSessionID session = icaOpen(object);
            icaSet(session, @{ @"ICAP_XRESOLUTION": @100, @"ICAP_PIXELTYPE": @1 });
            CHECK(icaStart(session) == noErr);
            spin(1);
            CHECK(icaDone == 0);
            ICAScannerGetParametersPB get = { { 0 } };
            get.sessionID = session;
            CHECK(ICAScannerGetParameters(&get, NULL) == kICAIOPendingErr);
            ICAScannerStatusPB status = { { 0 } };
            status.sessionID = session;
            CHECK(ICAScannerStatus(&status, NULL) == kICAIOPendingErr);
            started = [NSDate date];
            icaClose(session);
            waitFor(&icaDone, 1);
            waitFor(&icaClosed, 1);
            CHECK(icaCanceled == 1);
            CHECK(icaError == 0);
            printf("ICA close during scan: over after %.1f s\n", -[started timeIntervalSinceNow]);

            session = icaOpen(object);
            icaSet(session, small);
            icaSet(session, @{ @"functionalUnits": @{ @"selectedFunctionalUnitType": @0 }, @"ICAP_XRESOLUTION": @50,
                @"ICAP_PIXELTYPE": @1, @"width": @1, @"height": @1, @"document folder": NSTemporaryDirectory(),
                @"document format": @"public.png" });
            CHECK(icaStart(session) == noErr);
            waitFor(&icaDone, 2);
            CHECK(icaError == 0 && icaPages == 1);
            // Leave with a scan running: the process must still end.
            icaSet(session, @{ @"ICAP_XRESOLUTION": @100 });
            CHECK(icaStart(session) == noErr);
            spin(0.5);
            printf("exiting with a scan running\n");
        } else {
            printf("usage: imagecapture_scan_sessions feeder|empty|cancel\n");
            return 2;
        }
        printf("%s\n", failures ? "FAILED" : "PASSED");
    }
    return failures != 0;
}
