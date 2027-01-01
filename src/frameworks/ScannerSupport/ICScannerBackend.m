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

#import "ICScannerBackend.h"
#include <libkern/OSAtomic.h>
#include <math.h>

@implementation ICScannerRange
@end

@implementation ICScannerUnitDescription

- (void)dealloc
{
    [source release];
    [duplexSource release];
    [lineartMode release];
    [grayMode release];
    [colorMode release];
    [resolutions release];
    [brightness release];
    [contrast release];
    [threshold release];
    [super dealloc];
}

@end

static int users;
// The open devices, handle to SANE name.
static NSMutableDictionary *openDevices;
static NSArray *knownDevices;
static volatile int32_t scanning;

dispatch_queue_t ICScannerBackendQueue(void)
{
    static dispatch_queue_t queue;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        queue = dispatch_queue_create("org.darlinghq.scanner", NULL);
    });
    return queue;
}

BOOL ICScannerBackendAcquire(void)
{
    const SANEHost *host = SANEHostLibrary();
    if (!host || (users == 0 && host->init() != DARLING_SANE_GOOD)) {
        return NO;
    }
    users++;
    return YES;
}

void ICScannerBackendRelease(void)
{
    if (users > 0 && --users == 0) {
        SANEHostLibrary()->exit();
    }
}

NSArray *ICScannerBackendDevices(void)
{
    const SANEHost *host = SANEHostLibrary();
    NSMutableArray *devices = [NSMutableArray array];
    int32_t count = 0;
    if ([openDevices count] && knownDevices) {
        return knownDevices;
    }
    if (!host || host->get_devices(&count) != DARLING_SANE_GOOD) {
        return devices;
    }
    for (int32_t i = 0; i < count; i++) {
        char name[256], vendor[256], model[256];
        if (host->get_device(i, name, vendor, model, sizeof(name)) != DARLING_SANE_GOOD) {
            continue;
        }
        [devices addObject:@{ @"name": [NSString stringWithUTF8String:name] ?: @"",
            @"vendor": [NSString stringWithUTF8String:vendor] ?: @"",
            @"model": [NSString stringWithUTF8String:model] ?: @"" }];
    }
    [knownDevices release];
    knownDevices = [devices copy];
    return devices;
}

int32_t ICScannerBackendOpen(NSString *name, int32_t *handle)
{
    if ([[openDevices allValues] containsObject:name]) {
        return DARLING_SANE_DEVICE_BUSY;
    }
    int32_t status = SANEHostLibrary()->open([name UTF8String], handle);
    if (status == DARLING_SANE_GOOD) {
        if (!openDevices) {
            openDevices = [[NSMutableDictionary alloc] init];
        }
        [openDevices setObject:name forKey:@(*handle)];
    }
    return status;
}

void ICScannerBackendClose(int32_t handle)
{
    SANEHostLibrary()->close(handle);
    [openDevices removeObjectForKey:@(handle)];
}

BOOL ICScannerBackendHasOpenDevice(void)
{
    return [openDevices count] > 0;
}

BOOL ICScannerBackendIsScanning(void)
{
    return scanning != 0;
}

static NSString *modeNamed(NSArray *modes, NSArray *names)
{
    for (NSString *name in names) {
        for (NSString *mode in modes) {
            if ([mode caseInsensitiveCompare:name] == NSOrderedSame) {
                return mode;
            }
        }
    }
    return nil;
}

static BOOL depthAllowsOneBit(int32_t handle)
{
    DarlingSANEOption depth;
    if (!SANEFindOption(handle, "depth", &depth) || depth.constraint != DARLING_SANE_CONSTRAINT_WORD_LIST) {
        return NO;
    }
    for (int32_t i = 0; i < depth.word_count; i++) {
        if (depth.words[i] == 1) {
            return YES;
        }
    }
    return NO;
}

static const char *resolutionOption(int32_t handle)
{
    DarlingSANEOption option;
    return SANEFindOption(handle, "resolution", &option) ? "resolution" : "x-resolution";
}

static NSIndexSet *resolutionsOf(int32_t handle, NSUInteger current)
{
    NSMutableIndexSet *set = [NSMutableIndexSet indexSet];
    DarlingSANEOption option;
    if (SANEFindOption(handle, resolutionOption(handle), &option)) {
        if (option.constraint == DARLING_SANE_CONSTRAINT_WORD_LIST) {
            for (int32_t i = 0; i < option.word_count; i++) {
                double value = SANEValue(&option, option.words[i]);
                if (value >= 1) {
                    [set addIndex:(NSUInteger)lround(value)];
                }
            }
        } else if (option.constraint == DARLING_SANE_CONSTRAINT_RANGE) {
            double low = fmax(1, SANEValue(&option, option.min));
            double high = fmin(19200, SANEValue(&option, option.max));
            double step = fmax(1, SANEValue(&option, option.quant));
            for (double value = low; value <= high; value += step) {
                [set addIndex:(NSUInteger)lround(value)];
            }
        }
    }
    if (![set count]) {
        [set addIndex:current];
    }
    return set;
}

// The extent of one axis of the scan area, from the options "tl-x" and "br-x" or "tl-y" and "br-y".
static double axisLength(int32_t handle, const char *low, const char *high, double resolution, double fallback)
{
    DarlingSANEOption first, last;
    if (!SANEFindOption(handle, low, &first) || !SANEFindOption(handle, high, &last)
        || first.constraint != DARLING_SANE_CONSTRAINT_RANGE || last.constraint != DARLING_SANE_CONSTRAINT_RANGE) {
        return fallback;
    }
    double length = SANEValue(&last, last.max) - SANEValue(&first, first.min);
    return last.unit == DARLING_SANE_UNIT_PIXEL ? length / resolution : length / 25.4;
}

static ICScannerRange *rangeNamed(int32_t handle, const char *name)
{
    DarlingSANEOption option;
    if (!SANEFindOption(handle, name, &option) || !(option.cap & DARLING_SANE_CAP_SOFT_SELECT)
        || option.constraint != DARLING_SANE_CONSTRAINT_RANGE
        || (option.type != DARLING_SANE_TYPE_INT && option.type != DARLING_SANE_TYPE_FIXED)) {
        return nil;
    }
    ICScannerRange *range = [[[ICScannerRange alloc] init] autorelease];
    range->minimum = SANEValue(&option, option.min);
    range->maximum = SANEValue(&option, option.max);
    range->step = SANEValue(&option, option.quant);
    range->current = SANEGetValue(handle, name, range->minimum);
    return range;
}

static ICScannerUnitDescription *describeSource(int32_t handle, ICScannerBackendUnitType type, NSString *source)
{
    if (source) {
        SANESetString(handle, "source", source);
    }
    ICScannerUnitDescription *unit = [[[ICScannerUnitDescription alloc] init] autorelease];
    unit->type = type;
    unit->source = [source copy];

    NSArray *modes = SANEStringList(handle, "mode");
    unit->grayMode = [modeNamed(modes, @[ @"Gray", @"Grayscale" ]) copy];
    unit->colorMode = [modeNamed(modes, @[ @"Color", @"Colour" ]) copy];
    unit->lineartMode = [modeNamed(modes, @[ @"Lineart", @"Binary" ]) copy];
    if (!unit->lineartMode && unit->grayMode && depthAllowsOneBit(handle)) {
        unit->lineartMode = [unit->grayMode copy];
        unit->lineartByDepth = YES;
    }
    NSString *mode = SANEGetString(handle, "mode");
    unit->pixelDataType = [mode isEqualToString:unit->colorMode] ? ICScannerBackendPixelRGB
        : [mode isEqualToString:unit->lineartMode] && !unit->lineartByDepth ? ICScannerBackendPixelBW
        : ICScannerBackendPixelGray;

    unit->resolution = (NSUInteger)lround(SANEGetValue(handle, resolutionOption(handle), 75));
    unit->resolutions = [resolutionsOf(handle, unit->resolution) copy];
    unit->width = axisLength(handle, "tl-x", "br-x", unit->resolution, 8.5);
    unit->height = axisLength(handle, "tl-y", "br-y", unit->resolution, 11.0);
    unit->brightness = [rangeNamed(handle, "brightness") retain];
    unit->contrast = [rangeNamed(handle, "contrast") retain];
    unit->threshold = [rangeNamed(handle, "threshold") retain];
    return unit;
}

// The sources of SANE have no standard names; these are the words the backends use.
static BOOL mentions(NSString *source, NSString *word)
{
    return [source rangeOfString:word options:NSCaseInsensitiveSearch].location != NSNotFound;
}

NSArray *ICScannerBackendDescribe(int32_t handle)
{
    NSString *flatbed = nil, *feeder = nil, *duplex = nil, *positive = nil, *negative = nil;
    for (NSString *source in SANEStringList(handle, "source")) {
        if (mentions(source, @"negative")) {
            negative = negative ?: source;
        } else if (mentions(source, @"transparen") || mentions(source, @"TPU")) {
            positive = positive ?: source;
        } else if (mentions(source, @"ADF") || mentions(source, @"feeder")) {
            if (mentions(source, @"duplex")) {
                duplex = duplex ?: source;
            } else {
                feeder = feeder ?: source;
            }
        } else if (mentions(source, @"flatbed") || mentions(source, @"platen")) {
            flatbed = flatbed ?: source;
        }
    }
    NSString *initial = SANEGetString(handle, "source");

    NSMutableArray *units = [NSMutableArray array];
    if (flatbed) {
        [units addObject:describeSource(handle, ICScannerBackendUnitFlatbed, flatbed)];
    }
    if (positive) {
        [units addObject:describeSource(handle, ICScannerBackendUnitPositiveTransparency, positive)];
    }
    if (negative) {
        [units addObject:describeSource(handle, ICScannerBackendUnitNegativeTransparency, negative)];
    }
    if (feeder || duplex) {
        ICScannerUnitDescription *unit = describeSource(handle, ICScannerBackendUnitDocumentFeeder,
            feeder ?: duplex);
        unit->duplexSource = [duplex copy];
        [units addObject:unit];
    }
    if (![units count]) {
        // A device without a source option, or with names we do not know: one flatbed, using what is selected.
        [units addObject:describeSource(handle, ICScannerBackendUnitFlatbed, nil)];
    } else if (initial) {
        SANESetString(handle, "source", initial);
    }
    return units;
}

static void setCorner(int32_t handle, const char *name, double inches, double resolution)
{
    DarlingSANEOption option;
    if (!SANEFindOption(handle, name, &option) || option.constraint != DARLING_SANE_CONSTRAINT_RANGE) {
        return;
    }
    double scale = option.unit == DARLING_SANE_UNIT_PIXEL ? resolution : 25.4;
    SANESetValue(handle, name, SANEValue(&option, option.min) + inches * scale);
}

int32_t ICScannerBackendStart(int32_t handle, const ICScanSettings *settings)
{
    // The source first: it decides what the other options allow.
    if (settings->source) {
        SANESetString(handle, "source", settings->source);
    }
    if (settings->mode) {
        SANESetString(handle, "mode", settings->mode);
    }
    SANESetValue(handle, "depth", settings->depth);
    DarlingSANEOption option;
    if (SANEFindOption(handle, "resolution", &option)) {
        SANESetValue(handle, "resolution", settings->resolution);
    } else {
        SANESetValue(handle, "x-resolution", settings->resolution);
        SANESetValue(handle, "y-resolution", settings->resolution);
    }
    // Widen to the whole area first: a backend may not allow a corner to pass the opposite one.
    setCorner(handle, "br-x", 1000, settings->resolution);
    setCorner(handle, "br-y", 1000, settings->resolution);
    setCorner(handle, "tl-x", settings->left, settings->resolution);
    setCorner(handle, "tl-y", settings->top, settings->resolution);
    setCorner(handle, "br-x", settings->left + settings->width, settings->resolution);
    setCorner(handle, "br-y", settings->top + settings->height, settings->resolution);
    if (!isnan(settings->brightness)) {
        SANESetValue(handle, "brightness", settings->brightness);
    }
    if (!isnan(settings->contrast)) {
        SANESetValue(handle, "contrast", settings->contrast);
    }
    if (!isnan(settings->threshold)) {
        SANESetValue(handle, "threshold", settings->threshold);
    }
    int32_t status = SANEHostLibrary()->start(handle);
    if (status == DARLING_SANE_GOOD) {
        OSAtomicCompareAndSwap32Barrier(0, 1, &scanning);
    }
    return status;
}

int32_t ICScannerBackendStartNext(int32_t handle)
{
    return SANEHostLibrary()->start(handle);
}

int32_t ICScannerBackendRead(int32_t handle, SANEImage *image, SANEProgress progress, void *context)
{
    return SANEReadPage(handle, image, progress, context);
}

void ICScannerBackendStop(int32_t handle)
{
    SANEHostLibrary()->cancel(handle);
    OSAtomicCompareAndSwap32Barrier(1, 0, &scanning);
}
