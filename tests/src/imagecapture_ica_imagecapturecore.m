// Copyright (C) 2026 Lubos Dolezel
//
// One scanner seen through Carbon's ICA API and through ImageCaptureCore in one process: the same device, and only
// one of the two can have it open. Needs SANE's "test" backend (sane_test_backend.h), or a scanner with --real-scanner.
//
// CFLAGS: -framework Foundation -framework Carbon -framework ImageCaptureCore

#import <Foundation/Foundation.h>
#import <ImageCaptureCore/ImageCaptureCore.h>
#include <Carbon/Carbon.h>
#include <ImageCapture/ImageCapture.h>
#include <stdio.h>
#include "sane_test_backend.h"

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL: line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

@interface Watcher : NSObject <ICDeviceBrowserDelegate, ICScannerDeviceDelegate> {
@public
    ICDevice *device;
    NSError *openError;
    BOOL opened, closed;
}
@end

@implementation Watcher

- (void)deviceBrowser:(ICDeviceBrowser *)browser didAddDevice:(ICDevice *)added moreComing:(BOOL)more
{
    if (!device) {
        device = [added retain];
        device.delegate = self;
    }
}

- (void)deviceBrowser:(ICDeviceBrowser *)browser didRemoveDevice:(ICDevice *)removed moreGoing:(BOOL)more
{
}

- (void)didRemoveDevice:(ICDevice *)removed
{
}

- (void)device:(ICDevice *)opening didOpenSessionWithError:(NSError *)error
{
    openError = [error retain];
    opened = YES;
}

- (void)device:(ICDevice *)closing didCloseSessionWithError:(NSError *)error
{
    closed = YES;
}

@end

static void runUntil(BOOL (^done)(void))
{
    for (int i = 0; i < 600 && !done(); i++) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.1, false);
    }
    CHECK(done());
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
    @autoreleasepool {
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

        Watcher *watcher = [[Watcher alloc] init];
        ICDeviceBrowser *browser = [[ICDeviceBrowser alloc] init];
        browser.delegate = watcher;
        browser.browsedDeviceTypeMask = ICDeviceTypeMaskScanner | ICDeviceLocationTypeMaskLocal
            | ICDeviceLocationTypeMaskShared | ICDeviceLocationTypeMaskBonjour;
        [browser start];
        runUntil(^{ return (BOOL)(watcher->device != nil); });

        // Devices may share a name (SANE's "test" backend has two): both lists are in the order of SANE, so the
        // first of a name is the one that was added first.
        NSDictionary *first = nil;
        for (NSDictionary *each in devices) {
            if (!first && [[each objectForKey:(NSString *)kICAObjectNameKey] isEqualToString:watcher->device.name]) {
                first = each;
            }
        }
        CHECK(first);

        // Open through ImageCaptureCore: ICA is told that the device is taken, and gets it afterwards.
        [watcher->device requestOpenSession];
        runUntil(^{ return watcher->opened; });
        CHECK(!watcher->openError);
        ICAScannerOpenSessionPB open = { { 0 } };
        open.object = [[first objectForKey:(NSString *)kICAObjectKey] unsignedIntValue];
        CHECK(ICAScannerOpenSession(&open, NULL) == kICADeviceAlreadyOpenErr);
        [watcher->device requestCloseSession];
        runUntil(^{ return watcher->closed; });
        CHECK(ICAScannerOpenSession(&open, NULL) == noErr);

        // And the other way round.
        watcher->opened = NO;
        [watcher->openError release];
        watcher->openError = nil;
        [watcher->device requestOpenSession];
        runUntil(^{ return watcher->opened; });
        CHECK(watcher->openError);

        ICAScannerCloseSessionPB close = { { 0 } };
        close.sessionID = open.sessionID;
        CHECK(ICAScannerCloseSession(&close, NULL) == noErr);
        [browser stop];
        printf("%s\n", failures ? "FAILED" : "PASSED");
    }
    return failures != 0;
}
