/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The scanner functions of the ICA API, on the private scanner library that ImageCaptureCore uses too
// (../../../ScannerSupport): Mac OS X has both as clients of its Image Capture daemon, and neither links the other.
// Device and session state is used on the backend's queue; completion routines and notifications run on the main run
// loop.
//
// The behaviour is that of the headers' API of Mac OS X 10.2 to 10.6: on 10.14.4 and macOS 26.7.3 the functions
// tried (device list, dictionaries, sessions, notifications) only return unimpErr (black-box observation).

#import <ImageCapture/ICAApplication.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdlib.h>
#import "ICScannerBackend.h"
#import "ScannerImage.h"

#define EXPORT __attribute__((visibility("default")))

// Exported by the library, but in no public header.
extern const CFStringRef kICAModelNameKey, kICAVendorNameKey;

#define DEVICE_LIST_OBJECT 1
#define FIRST_DEVICE_OBJECT 0x100
// SANE has no notification of devices coming and going, so the list is read again this often.
#define POLL_SECONDS 15
#define BAND_BYTES (1024 * 1024)

// QUIRK: the ICA headers and documentation do not name the keys of the dictionaries of ICAScannerGetParameters and
// ICAScannerSetParameters. Evidence: observations of what Mac OS X's Image Capture exchanges with scanner device
// modules, published by third parties (https://github.com/tthoma24/brscan-mac/blob/main/docs/ICA-PROTOCOL.md, other
// open-source modules use the same names). That the client API carries the same dictionaries is an inference,
// approved by the maintainer.
// Entries are TWAIN containers: { type, value } and for an enumeration the indices current and default.
// Test: tests/src/imagecapture_ica_scan.c
#define KEY_DEVICE @"device"
#define KEY_USER_SCAN_AREA @"userScanArea"
#define KEY_FUNCTIONAL_UNITS @"functionalUnits"
#define KEY_AVAILABLE_UNITS @"availableFunctionalUnitTypes"
#define KEY_SELECTED_UNIT @"selectedFunctionalUnitType"

@interface ICASession : NSObject {
@public
    ICAScannerSessionID identifier;
    ICAObject object;
    int32_t handle;
    NSArray *units;
    // The parameters of the next scan.
    ICScannerUnitDescription *unit;
    NSUInteger resolution;
    ICScannerBackendPixelType pixelType;
    int measurementUnit;    // as ICScannerMeasurementUnit: inches, cm, picas, points, twips, pixels
    double left, top, width, height;    // inches; an empty area is the whole bed
    BOOL duplex, overview;
    NSString *folder, *name, *format;
    // Set and cleared under the lock below.
    BOOL scanning;
    volatile BOOL cancelled;
}
- (void)reset;
@end

@implementation ICASession

- (void)reset
{
    unit = [units objectAtIndex:0];
    resolution = unit->resolution;
    pixelType = unit->pixelDataType;
    measurementUnit = 0;
    left = top = width = height = 0;
    duplex = overview = NO;
    [folder release];
    [name release];
    [format release];
    folder = name = format = nil;
}

- (void)dealloc
{
    [units release];
    [folder release];
    [name release];
    [format release];
    [super dealloc];
}

@end

@interface ICARegistration : NSObject {
@public
    ICAObject object;
    NSArray *events;
    ICANotification proc;
    unsigned long refcon;
}
@end

@implementation ICARegistration

- (void)dealloc
{
    [events release];
    [super dealloc];
}

@end

// All three under @synchronized (lock()).
static NSMutableDictionary *devices;        // object -> description of a device that is there
static NSMutableDictionary *sessions;       // session -> ICASession
static NSMutableArray *registrations;

static id lock(void)
{
    static id object;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        object = [[NSObject alloc] init];
        devices = [[NSMutableDictionary alloc] init];
        sessions = [[NSMutableDictionary alloc] init];
        registrations = [[NSMutableArray alloc] init];
    });
    return object;
}

static void onMainRunLoop(void (^block)(void))
{
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, block);
    CFRunLoopWakeUp(CFRunLoopGetMain());
}

static void post(CFStringRef type, ICAObject object, NSDictionary *extra)
{
    NSArray *current;
    @synchronized (lock()) {
        current = [[registrations copy] autorelease];
    }
    for (ICARegistration *registration in current) {
        if (registration->object && registration->object != object && registration->object != DEVICE_LIST_OBJECT) {
            continue;
        }
        if (registration->events && ![registration->events containsObject:(NSString *)type]) {
            continue;
        }
        NSMutableDictionary *info = [NSMutableDictionary dictionaryWithDictionary:extra ?: @{}];
        [info setObject:(NSString *)type forKey:(NSString *)kICANotificationTypeKey];
        [info setObject:@(object) forKey:(NSString *)kICANotificationICAObjectKey];
        [info setObject:@(object) forKey:(NSString *)kICANotificationDeviceICAObjectKey];
        [info setObject:@(DEVICE_LIST_OBJECT) forKey:(NSString *)kICANotificationDeviceListICAObjectKey];
        [info setObject:@(registration->refcon) forKey:(NSString *)kICARefconKey];
        ICANotification proc = registration->proc;
        onMainRunLoop(^{
            proc(type, (CFDictionaryRef)info);
        });
    }
}

#pragma mark Devices

// The transport, as far as the SANE name tells it (as ImageCaptureCore does).
static CFStringRef transportOf(NSString *name)
{
    if ([name hasPrefix:@"net:"] || [name hasPrefix:@"airscan:"] || [name hasPrefix:@"escl:"]) {
        return kICATCPIPTransportType;
    }
    if ([name rangeOfString:@"usb"].location != NSNotFound) {
        return kICAUSBTransportType;
    }
    return NULL;
}

// Reads the list of scanners and announces the changes. On the backend's queue.
static void refreshDevices(BOOL announce)
{
    // Objects keep their numbers while the process lives.
    static NSMutableDictionary *numbers;
    static ICAObject next = FIRST_DEVICE_OBJECT;
    NSArray *found = @[];
    if (ICScannerBackendAcquire()) {
        found = [[ICScannerBackendDevices() retain] autorelease];
        ICScannerBackendRelease();
    }
    NSMutableArray *added = [NSMutableArray array], *removed = [NSMutableArray array];
    @synchronized (lock()) {
        if (!numbers) {
            numbers = [[NSMutableDictionary alloc] init];
        }
        NSMutableDictionary *present = [NSMutableDictionary dictionary];
        for (NSDictionary *device in found) {
            NSString *name = [device objectForKey:@"name"];
            NSNumber *number = [numbers objectForKey:name];
            if (!number) {
                number = @(next++);
                [numbers setObject:number forKey:name];
            }
            NSString *vendor = [device objectForKey:@"vendor"], *model = [device objectForKey:@"model"];
            NSString *title = [[NSString stringWithFormat:@"%@ %@", vendor, model]
                stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
            NSMutableDictionary *entry = [NSMutableDictionary dictionaryWithObjectsAndKeys:
                name, @"sane",
                number, (NSString *)kICAObjectKey,
                [title length] ? title : name, (NSString *)kICAObjectNameKey,
                (NSString *)kICADeviceTypeScanner, (NSString *)kICADeviceTypeKey,
                model, (NSString *)kICAModelNameKey,
                vendor, (NSString *)kICAVendorNameKey, nil];
            if (transportOf(name)) {
                [entry setObject:(NSString *)transportOf(name) forKey:(NSString *)kICATransportTypeKey];
            }
            [present setObject:entry forKey:number];
            if (![devices objectForKey:number]) {
                [added addObject:number];
            }
        }
        for (NSNumber *number in devices) {
            if (![present objectForKey:number]) {
                [removed addObject:number];
            }
        }
        [devices setDictionary:present];
    }
    if (announce) {
        for (NSNumber *number in added) {
            post(kICANotificationTypeDeviceAdded, [number unsignedIntValue], nil);
        }
        for (NSNumber *number in removed) {
            post(kICANotificationTypeDeviceRemoved, [number unsignedIntValue], nil);
        }
    }
}

static NSDictionary *publicEntry(NSDictionary *entry)
{
    NSMutableDictionary *copy = [NSMutableDictionary dictionaryWithDictionary:entry];
    [copy removeObjectForKey:@"sane"];
    return copy;
}

static void startPolling(void)
{
    static dispatch_source_t timer;
    if (timer) {
        return;
    }
    refreshDevices(NO);
    timer = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, ICScannerBackendQueue());
    dispatch_source_set_timer(timer, dispatch_time(DISPATCH_TIME_NOW, POLL_SECONDS * NSEC_PER_SEC),
        POLL_SECONDS * NSEC_PER_SEC, NSEC_PER_SEC);
    dispatch_source_set_event_handler(timer, ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        if (!ICScannerBackendHasOpenDevice()) {
            refreshDevices(YES);
        }
        [pool drain];
    });
    dispatch_resume(timer);
}

#pragma mark Calls

// Runs a call on the backend's queue: at once without a completion routine, else reporting to it on the main run
// loop. A synchronous call does not wait behind a running scan.
static ICAError perform(ICAHeader *header, ICACompletion completion, ICAError (^work)(void))
{
    if (!completion) {
        __block ICAError error = kICAIOPendingErr;
        if (!ICScannerBackendIsScanning()) {
            dispatch_sync(ICScannerBackendQueue(), ^{
                NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
                error = work();
                [pool drain];
            });
        }
        header->err = error;
        return error;
    }
    header->err = noErr;
    dispatch_async(ICScannerBackendQueue(), ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        header->err = work();
        onMainRunLoop(^{
            completion(header);
        });
        [pool drain];
    });
    return noErr;
}

// For the calls that only touch state of their own and so never wait for the queue.
static ICAError finish(ICAHeader *header, ICACompletion completion, ICAError error)
{
    header->err = error;
    if (!completion) {
        return error;
    }
    onMainRunLoop(^{
        completion(header);
    });
    return noErr;
}

static ICASession *sessionNamed(ICAScannerSessionID identifier)
{
    @synchronized (lock()) {
        return [[[sessions objectForKey:@(identifier)] retain] autorelease];
    }
}

static BOOL isScanning(ICASession *session)
{
    @synchronized (lock()) {
        return session->scanning;
    }
}

EXPORT ICAError ICAGetDeviceList(ICAGetDeviceListPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    pb->object = DEVICE_LIST_OBJECT;
    return finish(&pb->header, completion, noErr);
}

EXPORT ICAError ICACopyObjectPropertyDictionary(ICACopyObjectPropertyDictionaryPB *pb, ICACompletion completion)
{
    if (!pb || !pb->theDict) {
        return paramErr;
    }
    // While a scan occupies the queue the list that is known answers a synchronous call.
    BOOL scanRunning = !completion && ICScannerBackendIsScanning();
    ICAError (^copy)(void) = ^ICAError {
        if (!scanRunning && !ICScannerBackendIsScanning()) {
            refreshDevices(NO);
        }
        @synchronized (lock()) {
            if (pb->object == DEVICE_LIST_OBJECT) {
                NSMutableArray *list = [NSMutableArray array];
                for (NSNumber *number in [[devices allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
                    [list addObject:publicEntry([devices objectForKey:number])];
                }
                *pb->theDict = (CFDictionaryRef)[[NSDictionary alloc] initWithObjectsAndKeys:
                    list, (NSString *)kICADevicesArrayKey, nil];
                return noErr;
            }
            NSDictionary *entry = [devices objectForKey:@(pb->object)];
            if (!entry) {
                return kICAInvalidObjectErr;
            }
            *pb->theDict = (CFDictionaryRef)[publicEntry(entry) retain];
            return noErr;
        }
    };
    if (scanRunning) {
        return finish(&pb->header, NULL, copy());
    }
    return perform(&pb->header, completion, copy);
}

EXPORT ICAError ICARegisterForEventNotification(ICARegisterForEventNotificationPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    if (!pb->notificationProc) {
        return finish(&pb->header, completion, kICADeviceInvalidParamErr);
    }
    ICARegistration *registration = [[[ICARegistration alloc] init] autorelease];
    registration->object = pb->objectOfInterest;
    registration->events = [(NSArray *)pb->eventsOfInterest copy];
    registration->proc = pb->notificationProc;
    registration->refcon = pb->header.refcon;
    @synchronized (lock()) {
        for (NSUInteger i = [registrations count]; i > 0; i--) {
            ICARegistration *old = [registrations objectAtIndex:i - 1];
            if (old->proc == registration->proc && old->object == registration->object) {
                [registrations removeObjectAtIndex:i - 1];
            }
        }
        [registrations addObject:registration];
    }
    if (!registration->events
        || [registration->events containsObject:(NSString *)kICANotificationTypeDeviceAdded]
        || [registration->events containsObject:(NSString *)kICANotificationTypeDeviceRemoved]) {
        dispatch_async(ICScannerBackendQueue(), ^{
            NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
            startPolling();
            [pool drain];
        });
    }
    return finish(&pb->header, completion, noErr);
}

#pragma mark Sessions

EXPORT ICAError ICAScannerOpenSession(ICAScannerOpenSessionPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    return perform(&pb->header, completion, ^ICAError {
        static ICAScannerSessionID last;
        NSString *name;
        @synchronized (lock()) {
            name = [[[[devices objectForKey:@(pb->object)] objectForKey:@"sane"] retain] autorelease];
        }
        if (!name) {
            return kICAInvalidObjectErr;
        }
        if (!ICScannerBackendAcquire()) {
            return kICACommunicationErr;
        }
        int32_t handle;
        int32_t status = ICScannerBackendOpen(name, &handle);
        if (status != DARLING_SANE_GOOD) {
            ICScannerBackendRelease();
            return status == DARLING_SANE_DEVICE_BUSY ? kICADeviceAlreadyOpenErr : kICACommunicationErr;
        }
        ICASession *session = [[[ICASession alloc] init] autorelease];
        session->identifier = ++last;
        session->object = pb->object;
        session->handle = handle;
        session->units = [ICScannerBackendDescribe(handle) retain];
        [session reset];
        @synchronized (lock()) {
            [sessions setObject:session forKey:@(session->identifier)];
        }
        pb->sessionID = session->identifier;
        return noErr;
    });
}

// Also ends a running scan: the scan sees the flag between two reads and the close is queued behind it.
EXPORT ICAError ICAScannerCloseSession(ICAScannerCloseSessionPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    ICASession *session;
    @synchronized (lock()) {
        session = [[[sessions objectForKey:@(pb->sessionID)] retain] autorelease];
        [sessions removeObjectForKey:@(pb->sessionID)];
    }
    if (!session) {
        return finish(&pb->header, completion, kICAInvalidSessionErr);
    }
    session->cancelled = YES;
    dispatch_async(ICScannerBackendQueue(), ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        ICScannerBackendClose(session->handle);
        ICScannerBackendRelease();
        post(kICANotificationTypeScannerSessionClosed, session->object, nil);
        [pool drain];
    });
    return finish(&pb->header, completion, noErr);
}

EXPORT ICAError ICAScannerInitialize(ICAScannerInitializePB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    return perform(&pb->header, completion, ^ICAError {
        ICASession *session = sessionNamed(pb->sessionID);
        if (!session) {
            return kICAInvalidSessionErr;
        }
        if (isScanning(session)) {
            return kICAIOPendingErr;
        }
        [session reset];
        return noErr;
    });
}

// The documentation does not say what the status holds; it is 0, and the error tells a running scan.
EXPORT ICAError ICAScannerStatus(ICAScannerStatusPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    ICASession *session = sessionNamed(pb->sessionID);
    pb->status = 0;
    return finish(&pb->header, completion,
        !session ? kICAInvalidSessionErr : isScanning(session) ? kICAIOPendingErr : noErr);
}

#pragma mark Parameters

static NSDictionary *oneValue(id value)
{
    return @{ @"type": @"TWON_ONEVALUE", @"value": value };
}

static NSDictionary *enumeration(NSArray *values, id current, id fallback)
{
    NSUInteger index = [values indexOfObject:current], standard = [values indexOfObject:fallback];
    return @{ @"type": @"TWON_ENUMERATION", @"value": values,
        @"current": @(index == NSNotFound ? 0 : index), @"default": @(standard == NSNotFound ? 0 : standard) };
}

static NSString *modeOf(ICScannerUnitDescription *unit, ICScannerBackendPixelType type)
{
    return type == ICScannerBackendPixelRGB ? unit->colorMode
        : type == ICScannerBackendPixelBW ? unit->lineartMode : unit->grayMode;
}

static NSDictionary *describeParameters(ICASession *session)
{
    ICScannerUnitDescription *unit = session->unit;
    NSMutableArray *resolutions = [NSMutableArray array];
    [unit->resolutions enumerateIndexesUsingBlock:^(NSUInteger value, BOOL *stop) {
        [resolutions addObject:@(value)];
    }];
    NSMutableArray *pixelTypes = [NSMutableArray array];
    for (NSUInteger type = ICScannerBackendPixelBW; type <= ICScannerBackendPixelRGB; type++) {
        if (modeOf(unit, type)) {
            [pixelTypes addObject:@(type)];
        }
    }
    NSMutableArray *unitTypes = [NSMutableArray array];
    for (ICScannerUnitDescription *each in session->units) {
        [unitTypes addObject:@(each->type)];
    }
    NSDictionary *resolution = enumeration(resolutions, @(session->resolution), @(unit->resolution));
    NSNumber *depth = session->pixelType == ICScannerBackendPixelBW ? @1 : @8;
    BOOL feeder = unit->type == ICScannerBackendUnitDocumentFeeder;
    NSMutableDictionary *device = [NSMutableDictionary dictionaryWithDictionary:@{
        @"ICAP_XRESOLUTION": resolution,
        @"ICAP_YRESOLUTION": resolution,
        @"ICAP_PIXELTYPE": enumeration(pixelTypes, @(session->pixelType), @(unit->pixelDataType)),
        @"ICAP_BITDEPTH": enumeration(@[ depth ], depth, depth),
        @"ICAP_PHYSICALWIDTH": oneValue(@(unit->width)),
        @"ICAP_PHYSICALHEIGHT": oneValue(@(unit->height)),
        @"ICAP_UNITS": enumeration(@[ @0, @1, @2, @3, @4, @5 ], @(session->measurementUnit), @0),
        @"CAP_FEEDERENABLED": oneValue(@(feeder ? 1 : 0)),
        @"CAP_DUPLEX": oneValue(@(unit->duplexSource ? 2 : 0)),
        KEY_FUNCTIONAL_UNITS: @{ KEY_AVAILABLE_UNITS: unitTypes, KEY_SELECTED_UNIT: @(unit->type) },
    }];
    if (feeder) {
        [device setObject:oneValue(@(session->duplex ? 1 : 0)) forKey:@"CAP_DUPLEXENABLED"];
        [device setObject:oneValue(@1) forKey:@"CAP_AUTOFEED"];
    }
    return @{ KEY_DEVICE: device };
}

// Fills the caller's dictionary; without one a new dictionary is returned, which the caller releases.
EXPORT ICAError ICAScannerGetParameters(ICAScannerGetParametersPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    return perform(&pb->header, completion, ^ICAError {
        ICASession *session = sessionNamed(pb->sessionID);
        if (!session) {
            return kICAInvalidSessionErr;
        }
        if (isScanning(session)) {
            return kICAIOPendingErr;
        }
        if (!pb->theDict) {
            pb->theDict = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
                &kCFTypeDictionaryValueCallBacks);
        }
        [(NSMutableDictionary *)pb->theDict addEntriesFromDictionary:describeParameters(session)];
        return noErr;
    });
}

// The value of an entry given as it is or as a TWAIN container.
static id valueOf(NSDictionary *request, NSString *key)
{
    id entry = [request objectForKey:key];
    if ([entry isKindOfClass:[NSDictionary class]]) {
        id value = [entry objectForKey:@"value"];
        if ([value isKindOfClass:[NSArray class]]) {
            NSUInteger index = [[entry objectForKey:@"current"] unsignedIntegerValue];
            value = index < [value count] ? [value objectAtIndex:index] : nil;
        }
        return value;
    }
    return entry;
}

static NSNumber *numberFor(NSDictionary *request, NSString *key)
{
    id value = valueOf(request, key);
    return [value respondsToSelector:@selector(doubleValue)] ? @([value doubleValue]) : nil;
}

static NSString *stringFor(NSDictionary *request, NSString *key)
{
    id value = valueOf(request, key);
    return [value isKindOfClass:[NSString class]] && [value length] ? value : nil;
}

static double inches(double value, int measurementUnit, NSUInteger resolution)
{
    const double perInch[] = { 1, 2.54, 6, 72, 1440 };
    return value / (measurementUnit == 5 ? (double)resolution : perInch[measurementUnit]);
}

// Takes the whole request or nothing.
static ICAError apply(ICASession *session, NSDictionary *request)
{
    id units = [request objectForKey:KEY_FUNCTIONAL_UNITS];
    NSNumber *type = numberFor([units isKindOfClass:[NSDictionary class]] ? units : request, KEY_SELECTED_UNIT);
    if (!type && [numberFor(request, @"CAP_FEEDERENABLED") intValue]) {
        type = @(ICScannerBackendUnitDocumentFeeder);
    }
    ICScannerUnitDescription *unit = session->unit;
    BOOL changed = NO;
    if (type && [type unsignedIntegerValue] != unit->type) {
        ICScannerUnitDescription *found = nil;
        for (ICScannerUnitDescription *each in session->units) {
            if (each->type == [type unsignedIntegerValue]) {
                found = each;
            }
        }
        if (!found) {
            return kICADeviceInvalidParamErr;
        }
        unit = found;
        changed = YES;
    }
    NSNumber *resolution = numberFor(request, @"ICAP_XRESOLUTION");
    NSNumber *pixelType = numberFor(request, @"ICAP_PIXELTYPE");
    NSNumber *measurement = numberFor(request, @"ICAP_UNITS");
    NSUInteger dpi = resolution ? [resolution unsignedIntegerValue] : changed ? unit->resolution : session->resolution;
    ICScannerBackendPixelType pixels = pixelType ? [pixelType unsignedIntegerValue]
        : changed ? unit->pixelDataType : session->pixelType;
    int measure = measurement ? [measurement intValue] : session->measurementUnit;
    if (![unit->resolutions containsIndex:dpi] || pixels > ICScannerBackendPixelRGB || !modeOf(unit, pixels)
        || measure < 0 || measure > 5) {
        return kICADeviceInvalidParamErr;
    }

    session->unit = unit;
    session->resolution = dpi;
    session->pixelType = pixels;
    session->measurementUnit = measure;
    if (changed) {
        session->left = session->top = session->width = session->height = 0;
        session->duplex = NO;
    }
    NSNumber *value;
    if ((value = numberFor(request, @"offsetX"))) {
        session->left = inches([value doubleValue], measure, dpi);
    }
    if ((value = numberFor(request, @"offsetY"))) {
        session->top = inches([value doubleValue], measure, dpi);
    }
    if ((value = numberFor(request, @"width"))) {
        session->width = inches([value doubleValue], measure, dpi);
    }
    if ((value = numberFor(request, @"height"))) {
        session->height = inches([value doubleValue], measure, dpi);
    }
    if ((value = numberFor(request, @"CAP_DUPLEXENABLED"))) {
        session->duplex = [value intValue] != 0 && unit->duplexSource;
    }
    session->overview = [stringFor(request, @"scan mode") isEqualToString:@"overview"];
    // The destination belongs to one request: without a folder the image comes as bands.
    [session->folder release];
    [session->name release];
    [session->format release];
    session->folder = [stringFor(request, @"document folder") copy];
    session->name = [stringFor(request, @"document name") copy];
    session->format = [stringFor(request, @"document format") copy];
    if (session->format && !ScannerImageExtension(session->format)) {
        [session->folder release];
        session->folder = nil;
        return kICADeviceUnsupportedErr;
    }
    return noErr;
}

EXPORT ICAError ICAScannerSetParameters(ICAScannerSetParametersPB *pb, ICACompletion completion)
{
    if (!pb || !pb->theDict) {
        return paramErr;
    }
    return perform(&pb->header, completion, ^ICAError {
        ICASession *session = sessionNamed(pb->sessionID);
        if (!session) {
            return kICAInvalidSessionErr;
        }
        if (isScanning(session)) {
            return kICAIOPendingErr;
        }
        NSDictionary *request = (NSDictionary *)pb->theDict;
        id nested = [request objectForKey:KEY_USER_SCAN_AREA] ?: [request objectForKey:KEY_DEVICE];
        return apply(session, [nested isKindOfClass:[NSDictionary class]] ? nested : request);
    });
}

#pragma mark Scanning

static BOOL progressed(void *context, size_t received, size_t expected)
{
    return !((ICASession *)context)->cancelled;
}

// The bands of a page as scan progress notifications, with the rows as SANE gives them, padded to 32 bits.
static void sendBands(ICASession *session, const SANEImage *image)
{
    int rows = (int)(BAND_BYTES / image->bytesPerRow);
    rows = rows < 1 ? 1 : rows;
    for (int row = 0; row < image->height && !session->cancelled; row += rows) {
        int count = image->height - row < rows ? image->height - row : rows;
        NSData *data = [NSData dataWithBytes:image->pixels + (size_t)row * image->bytesPerRow
            length:(size_t)count * image->bytesPerRow];
        post(kICANotificationTypeScanProgressStatus, session->object, @{
            (NSString *)kICANotificationImageWidthKey: @(image->width),
            (NSString *)kICANotificationImageHeightKey: @(image->height),
            (NSString *)kICANotificationImageBytesPerRowKey: @(image->bytesPerRow),
            (NSString *)kICANotificationImageStartRowKey: @(row),
            (NSString *)kICANotificationImageNumberOfRowsKey: @(count),
            (NSString *)kICANotificationImageDataSizeKey: @([data length]),
            (NSString *)kICANotificationImageDataKey: data,
        });
    }
}

// Sends one page on its way: into a file when a folder was named, else as bands.
static BOOL deliver(ICASession *session, const SANEImage *image, NSUInteger dpi)
{
    if (session->overview || !session->folder) {
        sendBands(session, image);
        return YES;
    }
    NSURL *url = ScannerImageWrite(image, [NSURL fileURLWithPath:session->folder isDirectory:YES],
        session->name ?: @"Scan", session->format ?: @"public.tiff", dpi);
    if (!url) {
        return NO;
    }
    post(kICANotificationTypeScannerPageDone, session->object, @{
        (NSString *)kICANotificationScannerDocumentNameKey: [url path],
    });
    return YES;
}

// The smallest resolution that still gives a usable preview.
static NSUInteger overviewResolution(ICScannerUnitDescription *unit)
{
    NSUInteger found = [unit->resolutions indexGreaterThanOrEqualToIndex:50];
    return found == NSNotFound ? [unit->resolutions lastIndex] : found;
}

// On the backend's queue.
static void scan(ICASession *session)
{
    ICScannerUnitDescription *unit = session->unit;
    BOOL whole = session->overview || session->width <= 0 || session->height <= 0;
    ICScanSettings settings = {
        .source = session->duplex && unit->duplexSource ? unit->duplexSource : unit->source,
        .mode = modeOf(unit, session->pixelType),
        .depth = session->pixelType == ICScannerBackendPixelBW ? 1 : 8,
        .resolution = session->overview ? overviewResolution(unit) : session->resolution,
        .left = whole ? 0 : session->left,
        .top = whole ? 0 : session->top,
        .width = whole ? unit->width : session->width,
        .height = whole ? unit->height : session->height,
        .brightness = NAN,
        .contrast = NAN,
        .threshold = NAN,
    };
    BOOL written = YES;
    int32_t status = DARLING_SANE_CANCELLED;
    if (!session->cancelled) {
        status = ICScannerBackendStart(session->handle, &settings);
        int pages = 0;
        while (status == DARLING_SANE_GOOD) {
            SANEImage image;
            status = ICScannerBackendRead(session->handle, &image, progressed, session);
            if (status != DARLING_SANE_GOOD) {
                break;
            }
            written = deliver(session, &image, settings.resolution);
            free(image.pixels);
            pages++;
            if (!written || unit->type != ICScannerBackendUnitDocumentFeeder) {
                break;
            }
            status = session->cancelled ? DARLING_SANE_CANCELLED : ICScannerBackendStartNext(session->handle);
        }
        // A feeder that ran out after some pages has done its work.
        if (status == DARLING_SANE_NO_DOCS && pages > 0) {
            status = DARLING_SANE_GOOD;
        }
        ICScannerBackendStop(session->handle);
    }
    BOOL cancelled = session->cancelled || status == DARLING_SANE_CANCELLED;
    ICAError error = noErr;
    if (!cancelled && (status != DARLING_SANE_GOOD || !written)) {
        error = status == DARLING_SANE_GOOD ? kICADeviceInternalErr : kICACommunicationErr;
    }
    // Before the notifications, so that their receiver can start the next scan.
    @synchronized (lock()) {
        session->scanning = NO;
    }
    if (cancelled) {
        post(kICANotificationTypeTransactionCanceled, session->object, nil);
    }
    post(kICANotificationTypeScannerScanDone, session->object, @{ (NSString *)kICAErrorKey: @(error) });
}

// Returns when the scan is under way; pages and the end of the scan come as notifications.
EXPORT ICAError ICAScannerStart(ICAScannerStartPB *pb, ICACompletion completion)
{
    if (!pb) {
        return paramErr;
    }
    ICASession *session = sessionNamed(pb->sessionID);
    if (!session) {
        return finish(&pb->header, completion, kICAInvalidSessionErr);
    }
    @synchronized (lock()) {
        if (session->scanning) {
            return finish(&pb->header, completion, kICAIOPendingErr);
        }
        session->scanning = YES;
        session->cancelled = NO;
    }
    dispatch_async(ICScannerBackendQueue(), ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        scan(session);
        [pool drain];
    });
    return finish(&pb->header, completion, noErr);
}
