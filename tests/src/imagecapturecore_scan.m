// CFLAGS: -framework Foundation -framework ImageCaptureCore -framework CoreGraphics -framework ImageIO
// Copyright (C) 2026 Lubos Dolezel
//
// Browsing for a scanner, a session with it, and scans of its flatbed to a file and to memory bands, through
// ImageCaptureCore. Needs SANE's "test" backend (sane_test_backend.h). Without it, which is also the case without libsane, it
// prints SKIP and exits with 77.
//
// imagecapturecore_scan [--real-scanner] [-n]
//   --real-scanner  use the first scanner there is
//   -n              no scanner must be found (run it where libsane is missing)
#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ImageCaptureCore.h>
#import <ImageIO/ImageIO.h>
#include <math.h>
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

@interface Client : NSObject <ICDeviceBrowserDelegate, ICScannerDeviceDelegate>
{
@public
    ICScannerDevice *scanner;
    BOOL enumerated, opened, ready, closed, selected, completed, overviewCompleted;
    NSError *error;
    NSURL *url;
    NSUInteger bands, rows, width, height, bytesPerRow, bitsPerPixel;
    ICScannerPixelDataType pixelType;
}
@end

@implementation Client

- (void)setError:(NSError *)value
{
    [error release];
    error = [value retain];
}

- (void)deviceBrowser:(ICDeviceBrowser *)browser didAddDevice:(ICDevice *)device moreComing:(BOOL)moreComing
{
    CHECK([NSThread isMainThread]);
    CHECK((device.type & ICDeviceTypeScanner) != 0);
    CHECK([device.name length] > 0);
    printf("found: %s\n", [device.name UTF8String]);
    if (!scanner) {
        scanner = [(ICScannerDevice *)device retain];
    }
}

- (void)deviceBrowser:(ICDeviceBrowser *)browser didRemoveDevice:(ICDevice *)device moreGoing:(BOOL)moreGoing
{
}

- (void)deviceBrowserDidEnumerateLocalDevices:(ICDeviceBrowser *)browser
{
    enumerated = YES;
}

- (void)didRemoveDevice:(ICDevice *)device
{
}

- (void)device:(ICDevice *)device didOpenSessionWithError:(NSError *)value
{
    CHECK([NSThread isMainThread]);
    [self setError:value];
    opened = YES;
}

- (void)deviceDidBecomeReady:(ICDevice *)device
{
    ready = YES;
}

- (void)device:(ICDevice *)device didCloseSessionWithError:(NSError *)value
{
    [self setError:value];
    closed = YES;
}

- (void)scannerDevice:(ICScannerDevice *)device didSelectFunctionalUnit:(ICScannerFunctionalUnit *)unit
    error:(NSError *)value
{
    [self setError:value];
    selected = YES;
}

- (void)scannerDevice:(ICScannerDevice *)device didScanToURL:(NSURL *)value
{
    CHECK([NSThread isMainThread]);
    [url release];
    url = [value retain];
}

- (void)scannerDevice:(ICScannerDevice *)device didScanToBandData:(ICScannerBandData *)band
{
    CHECK([NSThread isMainThread]);
    CHECK(band.dataStartRow == rows);
    CHECK(band.dataSize == band.dataNumRows * band.bytesPerRow);
    CHECK([band.dataBuffer length] == band.dataSize);
    bands++;
    rows += band.dataNumRows;
    width = band.fullImageWidth;
    height = band.fullImageHeight;
    bytesPerRow = band.bytesPerRow;
    bitsPerPixel = band.bitsPerPixel;
    pixelType = band.pixelDataType;
}

- (void)scannerDevice:(ICScannerDevice *)device didCompleteOverviewScanWithError:(NSError *)value
{
    [self setError:value];
    overviewCompleted = YES;
}

- (void)scannerDevice:(ICScannerDevice *)device didCompleteScanWithError:(NSError *)value
{
    [self setError:value];
    completed = YES;
}

@end

// The callbacks arrive on the main thread, so the main run loop has to run.
static BOOL waitFor(BOOL *flag, double seconds)
{
    NSDate *end = [NSDate dateWithTimeIntervalSinceNow:seconds];
    while (!*flag && [end timeIntervalSinceNow] > 0) {
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    return *flag;
}

static void scanOnce(Client *client, ICScannerTransferMode mode)
{
    client->completed = NO;
    client->bands = client->rows = 0;
    client->scanner.transferMode = mode;
    [client->scanner requestScan];
    CHECK(waitFor(&client->completed, 120));
    if (client->error) {
        printf("scan: %s\n", [[client->error localizedDescription] UTF8String]);
    }
    CHECK(client->error == nil);
}

static void checkSize(double measured, double inches, double dpi)
{
    // Devices round the area to what they can do.
    CHECK(fabs(measured - inches * dpi) <= dpi * 0.1 + 8);
}

static void checkScans(Client *client, ICScannerPixelDataType type)
{
    ICScannerFunctionalUnit *unit = client->scanner.selectedFunctionalUnit;
    unit.pixelDataType = type;
    if (unit.pixelDataType != type) {
        printf("pixel type %d: not offered\n", (int)type);
        return;
    }
    ICScannerBitDepth depth = type == ICScannerPixelDataTypeBW ? ICScannerBitDepth1Bit : ICScannerBitDepth8Bits;
    CHECK([unit.supportedBitDepths containsIndex:depth]);
    unit.bitDepth = depth;
    unit.resolution = 100;
    double dpi = unit.resolution;
    CHECK([unit.supportedResolutions containsIndex:unit.resolution]);
    unit.scanArea = NSMakeRect(0, 0, 2, 1.5);
    NSUInteger bits = type == ICScannerPixelDataTypeBW ? 1 : type == ICScannerPixelDataTypeGray ? 8 : 24;

    scanOnce(client, ICScannerTransferModeMemoryBased);
    CHECK(client->bands > 0);
    CHECK(client->rows == client->height);
    CHECK(client->bitsPerPixel == bits);
    CHECK(client->pixelType == type);
    CHECK(client->bytesPerRow >= (client->width * bits + 7) / 8);
    checkSize(client->width, 2, dpi);
    checkSize(client->height, 1.5, dpi);
    printf("bands: %lu x %lu, %lu bits, %lu bands\n", (unsigned long)client->width, (unsigned long)client->height,
        (unsigned long)client->bitsPerPixel, (unsigned long)client->bands);

    [client->url release];
    client->url = nil;
    scanOnce(client, ICScannerTransferModeFileBased);
    CHECK(client->url != nil);
    if (!client->url) {
        return;
    }
    CGImageSourceRef source = CGImageSourceCreateWithURL((CFURLRef)client->url, NULL);
    CGImageRef image = source ? CGImageSourceCreateImageAtIndex(source, 0, NULL) : NULL;
    CHECK(image != NULL);
    if (image) {
        checkSize(CGImageGetWidth(image), 2, dpi);
        checkSize(CGImageGetHeight(image), 1.5, dpi);
        CGImageRelease(image);
    }
    if (source) {
        CFRelease(source);
    }
    [[NSFileManager defaultManager] removeItemAtURL:client->url error:NULL];
}

int main(int argc, char **argv)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    int guard = sane_test_config_guard(&argc, argv);
    BOOL none = argc > 1 && strcmp(argv[1], "-n") == 0;
    if (!guard && !none) {
        guard = sane_test_device_guard();
    }
    if (guard) {
        return guard;
    }
    BOOL skipped = NO;
    Client *client = [[Client alloc] init];
    ICDeviceBrowser *browser = [[ICDeviceBrowser alloc] init];
    browser.delegate = client;
    browser.browsedDeviceTypeMask = (ICDeviceTypeMask)(ICDeviceTypeMaskScanner | ICDeviceLocationTypeMaskLocal
        | ICDeviceLocationTypeMaskShared | ICDeviceLocationTypeMaskBonjour);
    [browser start];
    CHECK(browser.browsing);
    waitFor(&client->enumerated, 60);
    CHECK(client->enumerated);

    if (none) {
        CHECK(client->scanner == nil);
        CHECK([browser.devices count] == 0);
    } else if (!client->scanner) {
        printf("SKIP: no scanner (is libsane there?)\n");
        skipped = YES;
    } else {
        ICScannerDevice *scanner = client->scanner;
        scanner.delegate = client;
        scanner.downloadsDirectory = [NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES];
        scanner.documentName = @"imagecapturecore_scan";
        scanner.documentUTI = @"public.png";
        [scanner requestOpenSession];
        CHECK(waitFor(&client->ready, 60));
        CHECK(client->opened && client->error == nil);
        CHECK(scanner.hasOpenSession);
        CHECK([scanner.availableFunctionalUnitTypes containsObject:@(ICScannerFunctionalUnitTypeFlatbed)]);

        client->selected = NO;
        [scanner requestSelectFunctionalUnit:ICScannerFunctionalUnitTypeFlatbed];
        CHECK(waitFor(&client->selected, 30));
        CHECK(client->error == nil);
        ICScannerFunctionalUnit *unit = scanner.selectedFunctionalUnit;
        CHECK(unit.type == ICScannerFunctionalUnitTypeFlatbed);
        CHECK(unit.physicalSize.width > 2 && unit.physicalSize.height > 1.5);
        unit.measurementUnit = ICScannerMeasurementUnitCentimeters;
        double centimeters = unit.physicalSize.width;
        unit.measurementUnit = ICScannerMeasurementUnitInches;
        CHECK(fabs(centimeters - unit.physicalSize.width * 2.54) < 0.001);

        [unit setOverviewResolution:75];
        [scanner requestOverviewScan];
        CHECK(waitFor(&client->overviewCompleted, 120));
        CHECK(client->error == nil);
        CHECK(unit.overviewImage != NULL);

        checkScans(client, ICScannerPixelDataTypeGray);
        checkScans(client, ICScannerPixelDataTypeRGB);
        checkScans(client, ICScannerPixelDataTypeBW);

        [scanner requestCloseSession];
        CHECK(waitFor(&client->closed, 60));
        CHECK(!scanner.hasOpenSession);
    }
    [browser stop];
    CHECK(!browser.browsing);
    [pool drain];
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : skipped ? SANE_TEST_SKIP : 0;
}
