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

// The data source for the host's SANE scanners (TWAIN Specification 1.9). There is one source for all of them,
// because TWAIN identifies a source by its bundle: the source's dialog chooses the scanner, which is remembered;
// until then, and for acquisitions without a dialog, the first one SANE reports is used. One image per
// acquisition is transferred (the flatbed, or one sheet).

#import <AppKit/AppKit.h>
#include <TWAIN/TWAIN.h>
#ifndef __LP64__
#include <QD/QD.h>
#endif
#include <math.h>
#include <stddef.h>
#include <string.h>
#import "SANEScanner.h"

static CFStringRef const kPreferences = CFSTR("org.darlinghq.twain.sane");
static CFStringRef const kDeviceKey = CFSTR("Device");

typedef struct {
    int pixelType;      // TWPT_
    double xResolution; // dots per inch
    double yResolution;
    double left, top, right, bottom; // inches, from the top left corner of the scan area
} Settings;

// TWAIN states 3 (closed) to 7 (transferring).
static int state = 3;
static TW_UINT16 conditionCode = TWCC_SUCCESS;
static TW_IDENTITY source;
static TW_IDENTITY application;
static int32_t device;
static Settings settings, defaults;
static double physicalWidth, physicalHeight;
static TW_INT16 xferCount = -1;
static TW_UINT16 xferMech;
static TW_UINT16 pendingNotice = MSG_NULL;
static unsigned enableGeneration;
static DarlingSANEParameters scanParameters;
static SANEImage image;
static int nextRow;

#ifdef __LP64__
#define DEFAULT_XFERMECH TWSX_MEMORY    // QuickDraw pictures are 32-bit only
#else
#define DEFAULT_XFERMECH TWSX_NATIVE
#endif

static TW_UINT16 fail(TW_UINT16 code)
{
    conditionCode = code;
    return TWRC_FAILURE;
}

static TW_UINT16 succeed(void)
{
    conditionCode = TWCC_SUCCESS;
    return TWRC_SUCCESS;
}

static TW_UINT16 conditionForStatus(int32_t status)
{
    switch (status) {
        case DARLING_SANE_JAMMED:
        case DARLING_SANE_NO_DOCS:
            return TWCC_PAPERJAM;
        case DARLING_SANE_DEVICE_BUSY:
            return TWCC_MAXCONNECTIONS;
        case DARLING_SANE_NO_MEM:
            return TWCC_LOWMEMORY;
        case DARLING_SANE_IO_ERROR:
            return TWCC_CHECKDEVICEONLINE;
        default:
            return TWCC_OPERATIONERROR;
    }
}

static TW_FIX32 toFix32(double value)
{
    int32_t fixed = (int32_t)lround(value * 65536.0);
    TW_FIX32 result = { (TW_INT16)(fixed >> 16), (TW_UINT16)(fixed & 0xffff) };
    return result;
}

static double fromFix32(TW_FIX32 value)
{
    return value.Whole + value.Frac / 65536.0;
}

static void setName(TW_STR32 destination, const char *name)
{
    size_t length = strlen(name);
    if (length > sizeof(TW_STR32) - 2) {
        length = sizeof(TW_STR32) - 2;
    }
    memset(destination, 0, sizeof(TW_STR32));
    destination[0] = (unsigned char)length;
    memcpy(destination + 1, name, length);
}

static void fillIdentity(pTW_IDENTITY identity)
{
    identity->Version.MajorNum = 1;
    identity->Version.MinorNum = 0;
    identity->Version.Language = TWLG_USA;
    identity->Version.Country = TWCY_USA;
    setName(identity->Version.Info, "1.0");
    identity->ProtocolMajor = TWON_PROTOCOLMAJOR;
    identity->ProtocolMinor = TWON_PROTOCOLMINOR;
    identity->SupportedGroups = DG_CONTROL | DG_IMAGE;
    setName(identity->Manufacturer, "Darling");
    setName(identity->ProductFamily, "SANE");
    setName(identity->ProductName, "SANE Scanner");
}

#pragma mark Device

// The scan area option names of SANE: "tl-x" and "br-x", "tl-y" and "br-y", in millimetres or pixels.
static double axisLength(const char *low, const char *high, double resolution, double fallback)
{
    DarlingSANEOption first, last;
    if (!SANEFindOption(device, low, &first) || !SANEFindOption(device, high, &last)
        || first.constraint != DARLING_SANE_CONSTRAINT_RANGE || last.constraint != DARLING_SANE_CONSTRAINT_RANGE) {
        return fallback;
    }
    double length = SANEValue(&last, last.max) - SANEValue(&first, first.min);
    return last.unit == DARLING_SANE_UNIT_PIXEL ? length / resolution : length / 25.4;
}

static void setCorner(const char *name, double inches, double resolution)
{
    DarlingSANEOption option;
    if (!SANEFindOption(device, name, &option) || option.constraint != DARLING_SANE_CONSTRAINT_RANGE) {
        return;
    }
    double scale = option.unit == DARLING_SANE_UNIT_PIXEL ? resolution : 25.4;
    SANESetValue(device, name, SANEValue(&option, option.min) + inches * scale);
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

// Black and white is a mode of its own on most devices, or the gray mode with one bit per pixel.
static BOOL depthAllowsOneBit(void)
{
    DarlingSANEOption depth;
    if (!SANEFindOption(device, "depth", &depth) || depth.constraint != DARLING_SANE_CONSTRAINT_WORD_LIST) {
        return NO;
    }
    for (int32_t i = 0; i < depth.word_count; i++) {
        if (depth.words[i] == 1) {
            return YES;
        }
    }
    return NO;
}

static NSString *modeForPixelType(int pixelType)
{
    NSArray *modes = SANEStringList(device, "mode");
    switch (pixelType) {
        case TWPT_BW: {
            NSString *mode = modeNamed(modes, @[ @"Lineart", @"Binary" ]);
            return mode ? mode : (depthAllowsOneBit() ? modeNamed(modes, @[ @"Gray", @"Grayscale" ]) : nil);
        }
        case TWPT_GRAY:
            return modeNamed(modes, @[ @"Gray", @"Grayscale" ]);
        case TWPT_RGB:
            return modeNamed(modes, @[ @"Color", @"Colour" ]);
        default:
            return nil;
    }
}

static int availablePixelTypes(double *types)
{
    int count = 0;
    for (int type = TWPT_BW; type <= TWPT_RGB; type++) {
        if (modeForPixelType(type)) {
            types[count++] = type;
        }
    }
    if (!count) {
        types[count++] = settings.pixelType;
    }
    return count;
}

static void readDefaults(void)
{
    NSString *mode = SANEGetString(device, "mode");
    defaults.pixelType = TWPT_GRAY;
    for (int type = TWPT_BW; mode && type <= TWPT_RGB; type++) {
        if ([mode isEqualToString:modeForPixelType(type)]) {
            defaults.pixelType = type;
            if (type != TWPT_BW || (int)SANEGetValue(device, "depth", 1) == 1) {
                break;
            }
        }
    }
    defaults.xResolution = SANEGetValue(device, "resolution", SANEGetValue(device, "x-resolution", 72));
    defaults.yResolution = SANEGetValue(device, "resolution", SANEGetValue(device, "y-resolution",
        defaults.xResolution));
    physicalWidth = axisLength("tl-x", "br-x", defaults.xResolution, 8.5);
    physicalHeight = axisLength("tl-y", "br-y", defaults.yResolution, 11.0);
    defaults.left = 0;
    defaults.top = 0;
    defaults.right = physicalWidth;
    defaults.bottom = physicalHeight;
    settings = defaults;
}

static void setResolution(double value, BOOL horizontal)
{
    DarlingSANEOption option;
    if (SANEFindOption(device, "resolution", &option)) {
        settings.xResolution = settings.yResolution = SANESetValue(device, "resolution", value);
    } else if (horizontal) {
        settings.xResolution = SANESetValue(device, "x-resolution", value);
    } else {
        settings.yResolution = SANESetValue(device, "y-resolution", value);
    }
}

static void applySettings(void)
{
    NSString *mode = modeForPixelType(settings.pixelType);
    if (mode) {
        SANESetString(device, "mode", mode);
    }
    SANESetValue(device, "depth", settings.pixelType == TWPT_BW ? 1 : 8);
    setResolution(settings.xResolution, YES);
    setResolution(settings.yResolution, NO);
    // Widen to the whole area first: a backend may not allow a corner to pass the opposite one.
    setCorner("br-x", physicalWidth, settings.xResolution);
    setCorner("br-y", physicalHeight, settings.yResolution);
    setCorner("tl-x", settings.left, settings.xResolution);
    setCorner("tl-y", settings.top, settings.yResolution);
    setCorner("br-x", settings.right, settings.xResolution);
    setCorner("br-y", settings.bottom, settings.yResolution);
}

// The names of the scanners, and a description of each for the dialog.
static NSArray *deviceNames(NSMutableArray *titles)
{
    const SANEHost *host = SANEHostLibrary();
    NSMutableArray *names = [NSMutableArray array];
    int32_t count = 0;
    if (host->get_devices(&count) != DARLING_SANE_GOOD) {
        return names;
    }
    for (int32_t i = 0; i < count; i++) {
        char name[256], vendor[256], model[256];
        if (host->get_device(i, name, vendor, model, sizeof(name)) != DARLING_SANE_GOOD) {
            continue;
        }
        [names addObject:[NSString stringWithUTF8String:name] ?: @""];
        [titles addObject:[NSString stringWithFormat:@"%s %s (%s)", vendor, model, name]];
    }
    return names;
}

static int32_t openDevice(NSString *name)
{
    int32_t handle = 0;
    int32_t status = SANEHostLibrary()->open([name UTF8String], &handle);
    if (status != DARLING_SANE_GOOD) {
        conditionCode = conditionForStatus(status);
        return 0;
    }
    return handle;
}

static TW_UINT16 openSource(pTW_IDENTITY origin, pTW_IDENTITY identity)
{
    const SANEHost *host = SANEHostLibrary();
    if (state != 3) {
        return fail(TWCC_MAXCONNECTIONS);
    }
    if (!host || host->init() != DARLING_SANE_GOOD) {
        return fail(TWCC_OPERATIONERROR);
    }
    NSMutableArray *titles = [NSMutableArray array];
    NSArray *names = deviceNames(titles);
    if (![names count]) {
        host->exit();
        return fail(TWCC_CHECKDEVICEONLINE);
    }
    NSString *chosen = [(id)CFPreferencesCopyAppValue(kDeviceKey, kPreferences) autorelease];
    if (!chosen || ![names containsObject:chosen]) {
        chosen = [names objectAtIndex:0];
    }
    device = openDevice(chosen);
    if (!device) {
        host->exit();
        return TWRC_FAILURE;
    }
    application = *origin;
    fillIdentity(identity);
    source = *identity;
    readDefaults();
    xferCount = -1;
    xferMech = DEFAULT_XFERMECH;
    state = 4;
    return succeed();
}

static TW_UINT16 closeSource(void)
{
    if (state != 4) {
        return fail(TWCC_SEQERROR);
    }
    SANEHostLibrary()->close(device);
    SANEHostLibrary()->exit();
    device = 0;
    state = 3;
    return succeed();
}

#pragma mark Capabilities

typedef struct {
    TW_UINT16 itemType;
    int container;          // TWON_ONEVALUE, TWON_ENUMERATION, TWON_RANGE or TWON_ARRAY
    int count;
    double items[DARLING_SANE_MAX_WORDS];
    int current;            // index in items
    int initial;            // index of the default in items
    double min, max, step, value, defaultValue; // of a range
    BOOL settable;
} Capability;

static const TW_UINT16 supportedCapabilities[] = {
    CAP_SUPPORTEDCAPS, CAP_XFERCOUNT, CAP_INDICATORS, CAP_UICONTROLLABLE, ICAP_XFERMECH, ICAP_UNITS,
    ICAP_PIXELTYPE, ICAP_BITDEPTH, ICAP_PIXELFLAVOR, ICAP_PLANARCHUNKY, ICAP_COMPRESSION,
    ICAP_XRESOLUTION, ICAP_YRESOLUTION, ICAP_PHYSICALWIDTH, ICAP_PHYSICALHEIGHT,
};
#define CAPABILITY_COUNT (sizeof(supportedCapabilities) / sizeof(supportedCapabilities[0]))

static int bitsForPixelType(int pixelType)
{
    return pixelType == TWPT_BW ? 1 : pixelType == TWPT_GRAY ? 8 : 24;
}

static void single(Capability *capability, TW_UINT16 itemType, double value)
{
    capability->itemType = itemType;
    capability->container = TWON_ONEVALUE;
    capability->count = 1;
    capability->items[0] = value;
}

static void enumeration(Capability *capability, TW_UINT16 itemType, double current, double initial)
{
    capability->itemType = itemType;
    capability->container = TWON_ENUMERATION;
    for (int i = 0; i < capability->count; i++) {
        if (capability->items[i] == current) {
            capability->current = i;
        }
        if (capability->items[i] == initial) {
            capability->initial = i;
        }
    }
    capability->settable = YES;
}

static void resolution(Capability *capability, BOOL horizontal)
{
    double current = horizontal ? settings.xResolution : settings.yResolution;
    double initial = horizontal ? defaults.xResolution : defaults.yResolution;
    DarlingSANEOption option;
    capability->itemType = TWTY_FIX32;
    capability->settable = YES;
    if (!SANEFindOption(device, "resolution", &option)
        && !SANEFindOption(device, horizontal ? "x-resolution" : "y-resolution", &option)) {
        single(capability, TWTY_FIX32, current);
        capability->settable = NO;
    } else if (option.constraint == DARLING_SANE_CONSTRAINT_WORD_LIST && option.word_count > 0) {
        capability->count = option.word_count;
        for (int i = 0; i < option.word_count; i++) {
            capability->items[i] = SANEValue(&option, option.words[i]);
        }
        enumeration(capability, TWTY_FIX32, current, initial);
    } else if (option.constraint == DARLING_SANE_CONSTRAINT_RANGE) {
        capability->container = TWON_RANGE;
        capability->min = SANEValue(&option, option.min);
        capability->max = SANEValue(&option, option.max);
        capability->step = option.quant ? SANEValue(&option, option.quant) : 1;
        capability->value = current;
        capability->defaultValue = initial;
    } else {
        single(capability, TWTY_FIX32, current);
    }
}

// The values of a capability, as MSG_GET reports them. NO if the capability is not supported.
static BOOL describe(TW_UINT16 cap, Capability *capability)
{
    memset(capability, 0, sizeof(*capability));
    switch (cap) {
        case CAP_SUPPORTEDCAPS:
            capability->itemType = TWTY_UINT16;
            capability->container = TWON_ARRAY;
            capability->count = CAPABILITY_COUNT;
            for (int i = 0; i < (int)CAPABILITY_COUNT; i++) {
                capability->items[i] = supportedCapabilities[i];
            }
            break;
        case CAP_XFERCOUNT:
            single(capability, TWTY_INT16, xferCount);
            capability->items[1] = -1;    // the default: every image there is
            capability->initial = 1;
            capability->settable = YES;
            break;
        case CAP_INDICATORS:
            single(capability, TWTY_BOOL, 0);
            break;
        case CAP_UICONTROLLABLE:
            single(capability, TWTY_BOOL, 1);
            break;
        case ICAP_XFERMECH:
            if (DEFAULT_XFERMECH == TWSX_NATIVE) {
                capability->items[capability->count++] = TWSX_NATIVE;
            }
            capability->items[capability->count++] = TWSX_MEMORY;
            enumeration(capability, TWTY_UINT16, xferMech, DEFAULT_XFERMECH);
            break;
        case ICAP_UNITS:
            capability->items[capability->count++] = TWUN_INCHES;
            enumeration(capability, TWTY_UINT16, TWUN_INCHES, TWUN_INCHES);
            break;
        case ICAP_PIXELTYPE:
            capability->count = availablePixelTypes(capability->items);
            enumeration(capability, TWTY_UINT16, settings.pixelType, defaults.pixelType);
            break;
        case ICAP_BITDEPTH:
            capability->items[capability->count++] = bitsForPixelType(settings.pixelType);
            enumeration(capability, TWTY_UINT16, capability->items[0], capability->items[0]);
            break;
        case ICAP_PIXELFLAVOR:
            single(capability, TWTY_UINT16, TWPF_CHOCOLATE);
            break;
        case ICAP_PLANARCHUNKY:
            single(capability, TWTY_UINT16, TWPC_CHUNKY);
            break;
        case ICAP_COMPRESSION:
            single(capability, TWTY_UINT16, TWCP_NONE);
            break;
        case ICAP_XRESOLUTION:
            resolution(capability, YES);
            break;
        case ICAP_YRESOLUTION:
            resolution(capability, NO);
            break;
        case ICAP_PHYSICALWIDTH:
            single(capability, TWTY_FIX32, physicalWidth);
            break;
        case ICAP_PHYSICALHEIGHT:
            single(capability, TWTY_FIX32, physicalHeight);
            break;
        default:
            return NO;
    }
    return YES;
}

static double currentValue(const Capability *capability)
{
    return capability->container == TWON_RANGE ? capability->value : capability->items[capability->current];
}

static double defaultValue(const Capability *capability)
{
    return capability->container == TWON_RANGE ? capability->defaultValue : capability->items[capability->initial];
}

static size_t itemSize(TW_UINT16 itemType)
{
    switch (itemType) {
        case TWTY_INT8:
        case TWTY_UINT8:
            return 1;
        case TWTY_INT16:
        case TWTY_UINT16:
        case TWTY_BOOL:
            return 2;
        default:
            return 4;
    }
}

// Items smaller than the field they are in are stored at its start.
static void storeItem(void *destination, TW_UINT16 itemType, double value)
{
    if (itemType == TWTY_FIX32) {
        TW_FIX32 fixed = toFix32(value);
        memcpy(destination, &fixed, sizeof(fixed));
    } else if (itemSize(itemType) == 1) {
        TW_UINT8 byte = (TW_UINT8)(int)value;
        memcpy(destination, &byte, sizeof(byte));
    } else if (itemSize(itemType) == 2) {
        TW_UINT16 half = (TW_UINT16)(int)value;
        memcpy(destination, &half, sizeof(half));
    } else {
        TW_UINT32 full = (TW_UINT32)(int64_t)value;
        memcpy(destination, &full, sizeof(full));
    }
}

static BOOL loadItem(const void *from, TW_UINT16 itemType, double *value)
{
    TW_FIX32 fixed;
    TW_UINT16 half;
    TW_UINT32 full;
    switch (itemType) {
        case TWTY_FIX32:
            memcpy(&fixed, from, sizeof(fixed));
            *value = fromFix32(fixed);
            return YES;
        case TWTY_INT8:
            *value = *(const TW_INT8 *)from;
            return YES;
        case TWTY_UINT8:
            *value = *(const TW_UINT8 *)from;
            return YES;
        case TWTY_INT16:
        case TWTY_UINT16:
        case TWTY_BOOL:
            memcpy(&half, from, sizeof(half));
            *value = itemType == TWTY_INT16 ? (double)(TW_INT16)half : (double)half;
            return YES;
        case TWTY_INT32:
        case TWTY_UINT32:
            memcpy(&full, from, sizeof(full));
            *value = itemType == TWTY_INT32 ? (double)(TW_INT32)full : (double)full;
            return YES;
        default:
            return NO;
    }
}

// Builds the container the application disposes of.
static TW_UINT16 makeContainer(TW_CAPABILITY *request, const Capability *capability, int container, double value)
{
    size_t size = itemSize(capability->itemType);
    TW_HANDLE handle = NULL;
    switch (container) {
        case TWON_ONEVALUE:
            handle = NewHandleClear(sizeof(TW_ONEVALUE));
            if (handle) {
                TW_ONEVALUE *one = (TW_ONEVALUE *)*handle;
                one->ItemType = capability->itemType;
                storeItem(&one->Item, capability->itemType, value);
            }
            break;
        case TWON_ENUMERATION:
            handle = NewHandleClear(offsetof(TW_ENUMERATION, ItemList) + capability->count * size);
            if (handle) {
                TW_ENUMERATION *list = (TW_ENUMERATION *)*handle;
                list->ItemType = capability->itemType;
                list->NumItems = capability->count;
                list->CurrentIndex = capability->current;
                list->DefaultIndex = capability->initial;
                for (int i = 0; i < capability->count; i++) {
                    storeItem(list->ItemList + i * size, capability->itemType, capability->items[i]);
                }
            }
            break;
        case TWON_ARRAY:
            handle = NewHandleClear(offsetof(TW_ARRAY, ItemList) + capability->count * size);
            if (handle) {
                TW_ARRAY *list = (TW_ARRAY *)*handle;
                list->ItemType = capability->itemType;
                list->NumItems = capability->count;
                for (int i = 0; i < capability->count; i++) {
                    storeItem(list->ItemList + i * size, capability->itemType, capability->items[i]);
                }
            }
            break;
        case TWON_RANGE:
            handle = NewHandleClear(sizeof(TW_RANGE));
            if (handle) {
                TW_RANGE *range = (TW_RANGE *)*handle;
                range->ItemType = capability->itemType;
                storeItem(&range->MinValue, capability->itemType, capability->min);
                storeItem(&range->MaxValue, capability->itemType, capability->max);
                storeItem(&range->StepSize, capability->itemType, capability->step);
                storeItem(&range->DefaultValue, capability->itemType, capability->defaultValue);
                storeItem(&range->CurrentValue, capability->itemType, capability->value);
            }
            break;
    }
    if (!handle) {
        return fail(TWCC_LOWMEMORY);
    }
    request->ConType = container;
    request->hContainer = handle;
    return succeed();
}

static TW_UINT16 assign(TW_UINT16 cap, const Capability *capability, double value)
{
    BOOL exact = YES;
    switch (cap) {
        case CAP_XFERCOUNT:
            if (value != -1 && value < 1) {
                return fail(TWCC_BADVALUE);
            }
            xferCount = (TW_INT16)value;
            break;
        case ICAP_XRESOLUTION:
        case ICAP_YRESOLUTION: {
            if (value <= 0) {
                return fail(TWCC_BADVALUE);
            }
            setResolution(value, cap == ICAP_XRESOLUTION);
            double now = cap == ICAP_XRESOLUTION ? settings.xResolution : settings.yResolution;
            exact = fabs(now - value) < 0.01;
            break;
        }
        default: {
            BOOL allowed = NO;
            for (int i = 0; i < capability->count; i++) {
                allowed = allowed || capability->items[i] == value;
            }
            if (!allowed) {
                return fail(TWCC_BADVALUE);
            }
            if (cap == ICAP_XFERMECH) {
                xferMech = (TW_UINT16)value;
            } else if (cap == ICAP_PIXELTYPE) {
                settings.pixelType = (int)value;
            }
            break;
        }
    }
    conditionCode = TWCC_SUCCESS;
    return exact ? TWRC_SUCCESS : TWRC_CHECKSTATUS;
}

static TW_UINT16 capabilityOperation(TW_UINT16 MSG, TW_CAPABILITY *request)
{
    if (state < 4 || ((MSG == MSG_SET || MSG == MSG_RESET) && state != 4)) {
        return fail(TWCC_SEQERROR);
    }
    if (!request) {
        return fail(TWCC_BADVALUE);
    }
    Capability capability;
    BOOL supported = describe(request->Cap, &capability);
    if (MSG == MSG_QUERYSUPPORT) {
        int mask = 0;
        if (supported) {
            mask = TWQC_GET | TWQC_GETCURRENT | TWQC_GETDEFAULT;
            if (capability.settable) {
                mask |= TWQC_SET | TWQC_RESET;
            }
        }
        Capability answer;
        memset(&answer, 0, sizeof(answer));
        single(&answer, TWTY_INT32, mask);
        return makeContainer(request, &answer, TWON_ONEVALUE, mask);
    }
    if (!supported) {
        return fail(TWCC_CAPUNSUPPORTED);
    }
    int valueContainer = capability.container == TWON_ARRAY ? TWON_ARRAY : TWON_ONEVALUE;
    switch (MSG) {
        case MSG_GET:
            return makeContainer(request, &capability, capability.container,
                capability.container == TWON_ONEVALUE ? capability.items[0] : 0);
        case MSG_GETCURRENT:
            return makeContainer(request, &capability, valueContainer,
                capability.container == TWON_ARRAY ? 0 : currentValue(&capability));
        case MSG_GETDEFAULT:
            return makeContainer(request, &capability, valueContainer,
                capability.container == TWON_ARRAY ? 0 : defaultValue(&capability));
        case MSG_RESET: {
            if (!capability.settable) {
                return fail(TWCC_CAPBADOPERATION);
            }
            double value = request->Cap == CAP_XFERCOUNT ? -1 : defaultValue(&capability);
            TW_UINT16 result = assign(request->Cap, &capability, value);
            if (result == TWRC_FAILURE) {
                return result;
            }
            describe(request->Cap, &capability);
            return makeContainer(request, &capability, TWON_ONEVALUE, currentValue(&capability));
        }
        case MSG_SET: {
            if (!capability.settable) {
                return fail(TWCC_CAPBADOPERATION);
            }
            if (!request->hContainer) {
                return fail(TWCC_BADVALUE);
            }
            double value = 0;
            BOOL read = NO;
            if (request->ConType == TWON_ONEVALUE) {
                TW_ONEVALUE *one = (TW_ONEVALUE *)*request->hContainer;
                read = loadItem(&one->Item, one->ItemType, &value);
            } else if (request->ConType == TWON_ENUMERATION) {
                TW_ENUMERATION *list = (TW_ENUMERATION *)*request->hContainer;
                if (list->CurrentIndex < list->NumItems) {
                    read = loadItem(list->ItemList + list->CurrentIndex * itemSize(list->ItemType), list->ItemType,
                        &value);
                }
            } else if (request->ConType == TWON_RANGE) {
                TW_RANGE *range = (TW_RANGE *)*request->hContainer;
                read = loadItem(&range->CurrentValue, range->ItemType, &value);
            }
            return read ? assign(request->Cap, &capability, value) : fail(TWCC_BADVALUE);
        }
        default:
            return fail(TWCC_CAPBADOPERATION);
    }
}

#pragma mark Events

// Tells the application that an image is ready or that the source wants to be closed.
static void noticeDelivered(TW_UINT16 notice)
{
    if (notice == MSG_XFERREADY && state == 5) {
        state = 6;
    }
}

// Through the application's registered callback, once the current operation has returned. Without one the
// notice waits for the application's next DG_CONTROL / DAT_EVENT / MSG_PROCESSEVENT.
static void postNotice(TW_UINT16 notice)
{
    pendingNotice = notice;
    unsigned generation = enableGeneration;
    CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
        if (generation != enableGeneration || pendingNotice != notice) {
            return;
        }
        pendingNotice = MSG_NULL;
        TW_UINT16 previous = state;
        noticeDelivered(notice);
        TW_CALLBACK message = { NULL, NULL, (TW_INT16)notice };
        if (DSM_Entry(&source, &application, DG_CONTROL, DAT_CALLBACK, MSG_INVOKE_CALLBACK,
                (TW_MEMREF)&message) != TWRC_SUCCESS) {
            state = previous;
            pendingNotice = notice;
        }
    });
    CFRunLoopWakeUp(CFRunLoopGetMain());
}

static TW_UINT16 processEvent(TW_EVENT *event)
{
    if (state < 5) {
        return fail(TWCC_SEQERROR);
    }
    if (!event) {
        return fail(TWCC_BADVALUE);
    }
    event->TWMessage = pendingNotice;
    if (pendingNotice != MSG_NULL) {
        noticeDelivered(pendingNotice);
        pendingNotice = MSG_NULL;
    }
    conditionCode = TWCC_SUCCESS;
    return TWRC_NOTDSEVENT;    // the source's dialog is modal: no event is its own
}

#pragma mark Scanning

static void releaseImage(void)
{
    free(image.pixels);
    memset(&image, 0, sizeof(image));
    nextRow = 0;
}

static int32_t startScan(void)
{
    applySettings();
    int32_t status = SANEHostLibrary()->start(device);
    if (status == DARLING_SANE_GOOD) {
        status = SANEHostLibrary()->get_parameters(device, &scanParameters);
        if (status != DARLING_SANE_GOOD) {
            SANEHostLibrary()->cancel(device);
        }
    }
    return status;
}

// A modal dialog with the scanner, the color mode and the resolution. NO if the user cancels it.
static BOOL showSettings(void)
{
    [NSApplication sharedApplication];
    NSMutableArray *titles = [NSMutableArray array];
    NSArray *names = deviceNames(titles);
    NSString *chosen = [(id)CFPreferencesCopyAppValue(kDeviceKey, kPreferences) autorelease];
    if (!chosen || ![names containsObject:chosen]) {
        chosen = [names count] ? [names objectAtIndex:0] : nil;    // the one openSource() took
    }

    NSView *view = [[[NSView alloc] initWithFrame:NSMakeRect(0, 0, 320, 96)] autorelease];
    NSPopUpButton *scanner = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 68, 320, 26)
                                                         pullsDown:NO] autorelease];
    [[scanner menu] setAutoenablesItems:NO];    // the items have no action of their own
    for (NSString *title in titles) {
        [[scanner menu] addItem:[[[NSMenuItem alloc] initWithTitle:title action:NULL keyEquivalent:@""] autorelease]];
    }
    if (chosen) {
        [scanner selectItemAtIndex:[names indexOfObject:chosen]];
    }
    [view addSubview:scanner];

    static NSString *const typeTitles[] = { @"Black and White", @"Grayscale", @"Color" };
    NSPopUpButton *mode = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 36, 320, 26) pullsDown:NO] autorelease];
    double types[3];
    int typeCount = availablePixelTypes(types);
    for (int i = 0; i < typeCount; i++) {
        [mode addItemWithTitle:typeTitles[(int)types[i]]];
        if (types[i] == settings.pixelType) {
            [mode selectItemAtIndex:i];
        }
    }
    [view addSubview:mode];

    static const int choices[] = { 75, 100, 150, 200, 300, 600, 1200 };
    NSPopUpButton *dpi = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0, 4, 320, 26) pullsDown:NO] autorelease];
    // The resolution in use first; each item's tag is its resolution, 0 to keep what is in effect.
    [dpi addItemWithTitle:[NSString stringWithFormat:@"%.0f dpi", settings.xResolution]];
    for (size_t i = 0; i < sizeof(choices) / sizeof(choices[0]); i++) {
        if (choices[i] != lround(settings.xResolution)) {
            [dpi addItemWithTitle:[NSString stringWithFormat:@"%d dpi", choices[i]]];
            [[dpi lastItem] setTag:choices[i]];
        }
    }
    [dpi selectItemAtIndex:0];
    [view addSubview:dpi];

    NSAlert *alert = [[[NSAlert alloc] init] autorelease];
    [alert setMessageText:@"Scan"];
    [alert setAccessoryView:view];
    [alert addButtonWithTitle:@"Scan"];
    [alert addButtonWithTitle:@"Cancel"];
    if ([alert runModal] != NSAlertFirstButtonReturn) {
        return NO;
    }

    NSInteger index = [scanner indexOfSelectedItem];
    if (index >= 0 && index < (NSInteger)[names count]) {
        NSString *name = [names objectAtIndex:index];
        if (![name isEqualToString:chosen]) {
            int32_t opened = openDevice(name);
            if (opened) {
                Settings wanted = settings;
                SANEHostLibrary()->close(device);
                device = opened;
                readDefaults();
                settings.pixelType = wanted.pixelType;
                CFPreferencesSetAppValue(kDeviceKey, (CFStringRef)name, kPreferences);
                CFPreferencesAppSynchronize(kPreferences);
            }
        }
    }
    NSInteger type = [mode indexOfSelectedItem];
    if (type >= 0 && type < typeCount) {
        settings.pixelType = (int)types[type];
    }
    NSInteger selected = [[dpi selectedItem] tag];
    if (selected > 0) {
        setResolution(selected, YES);
        setResolution(selected, NO);
    }
    return YES;
}

static TW_UINT16 userInterface(TW_UINT16 MSG, TW_USERINTERFACE *interface)
{
    if (MSG == MSG_ENABLEDS) {
        if (state != 4) {
            return fail(TWCC_SEQERROR);
        }
        if (!interface) {
            return fail(TWCC_BADVALUE);
        }
        if (interface->ShowUI && !showSettings()) {
            state = 5;
            enableGeneration++;
            postNotice(MSG_CLOSEDSREQ);
            return succeed();
        }
        releaseImage();
        int32_t status = startScan();
        if (status != DARLING_SANE_GOOD) {
            return fail(conditionForStatus(status));
        }
        state = 5;
        enableGeneration++;
        postNotice(MSG_XFERREADY);
        return succeed();
    }
    if (MSG == MSG_DISABLEDS) {
        if (state != 5) {
            return fail(TWCC_SEQERROR);
        }
        SANEHostLibrary()->cancel(device);
        releaseImage();
        pendingNotice = MSG_NULL;
        enableGeneration++;
        state = 4;
        return succeed();
    }
    return fail(TWCC_BADPROTOCOL);
}

static TW_UINT16 imageInfo(TW_IMAGEINFO *info)
{
    if (state != 6 && state != 7) {
        return fail(TWCC_SEQERROR);
    }
    if (!info) {
        return fail(TWCC_BADVALUE);
    }
    memset(info, 0, sizeof(*info));
    BOOL color = scanParameters.format != DARLING_SANE_FRAME_GRAY;
    info->XResolution = toFix32(settings.xResolution);
    info->YResolution = toFix32(settings.yResolution);
    info->ImageWidth = scanParameters.pixels_per_line;
    info->ImageLength = scanParameters.lines;    // -1 if the device does not know yet, as TWAIN has it
    info->SamplesPerPixel = color ? 3 : 1;
    for (int i = 0; i < info->SamplesPerPixel; i++) {
        info->BitsPerSample[i] = scanParameters.depth;
    }
    info->BitsPerPixel = info->SamplesPerPixel * scanParameters.depth;
    info->PixelType = color ? TWPT_RGB : (scanParameters.depth == 1 ? TWPT_BW : TWPT_GRAY);
    info->Compression = TWCP_NONE;
    return succeed();
}

static TW_UINT16 imageLayout(TW_UINT16 MSG, TW_IMAGELAYOUT *layout)
{
    BOOL changes = MSG == MSG_SET || MSG == MSG_RESET;
    if (state < 4 || state > 6 || (changes && state != 4)) {
        return fail(TWCC_SEQERROR);
    }
    if (!layout) {
        return fail(TWCC_BADVALUE);
    }
    TW_UINT16 result = TWRC_SUCCESS;
    const Settings *reported = &settings;
    if (MSG == MSG_SET) {
        double left = fromFix32(layout->Frame.Left), top = fromFix32(layout->Frame.Top);
        double right = fromFix32(layout->Frame.Right), bottom = fromFix32(layout->Frame.Bottom);
        if (right <= left || bottom <= top || left >= physicalWidth || top >= physicalHeight) {
            return fail(TWCC_BADVALUE);
        }
        settings.left = fmax(left, 0);
        settings.top = fmax(top, 0);
        settings.right = fmin(right, physicalWidth);
        settings.bottom = fmin(bottom, physicalHeight);
        // Half a unit of TW_FIX32 either way is rounding, not a change of the frame.
        if (fabs(settings.left - left) > 0.001 || fabs(settings.top - top) > 0.001
            || fabs(settings.right - right) > 0.001 || fabs(settings.bottom - bottom) > 0.001) {
            result = TWRC_CHECKSTATUS;
        }
    } else if (MSG == MSG_RESET) {
        settings.left = defaults.left;
        settings.top = defaults.top;
        settings.right = defaults.right;
        settings.bottom = defaults.bottom;
    } else if (MSG == MSG_GETDEFAULT) {
        reported = &defaults;
    } else if (MSG != MSG_GET && MSG != MSG_GETCURRENT) {
        return fail(TWCC_BADPROTOCOL);
    }
    layout->Frame.Left = toFix32(reported->left);
    layout->Frame.Top = toFix32(reported->top);
    layout->Frame.Right = toFix32(reported->right);
    layout->Frame.Bottom = toFix32(reported->bottom);
    layout->DocumentNumber = 1;
    layout->PageNumber = 1;
    layout->FrameNumber = 1;
    conditionCode = TWCC_SUCCESS;
    return result;
}

static TW_UINT16 setupMemory(TW_SETUPMEMXFER *setup)
{
    if (state < 4 || state > 6) {
        return fail(TWCC_SEQERROR);
    }
    if (!setup) {
        return fail(TWCC_BADVALUE);
    }
    int width, bits;
    if (state == 6) {
        width = scanParameters.pixels_per_line;
        bits = scanParameters.depth * (scanParameters.format != DARLING_SANE_FRAME_GRAY ? 3 : 1);
    } else {
        width = (int)ceil((settings.right - settings.left) * settings.xResolution) + 1;
        bits = bitsForPixelType(settings.pixelType);
    }
    TW_UINT32 row = (TW_UINT32)(((size_t)width * bits + 31) / 32 * 4);
    setup->MinBufSize = row;
    setup->Preferred = row > 65536 ? row : 65536 / row * row;
    setup->MaxBufSize = (TW_UINT32)-1;
    return succeed();
}

// Reads the whole image on the first transfer call; TWRC_XFERDONE if it is there.
static TW_UINT16 readImage(void)
{
    if (!image.pixels) {
        int32_t status = SANEReadImage(device, &image);
        if (status == DARLING_SANE_CANCELLED) {
            conditionCode = TWCC_SUCCESS;
            state = 7;
            return TWRC_CANCEL;
        }
        if (status != DARLING_SANE_GOOD) {
            state = 7;
            return fail(conditionForStatus(status));
        }
        nextRow = 0;
    }
    return TWRC_XFERDONE;
}

static TW_UINT16 memoryTransfer(TW_IMAGEMEMXFER *transfer)
{
    if (state != 6 && state != 7) {
        return fail(TWCC_SEQERROR);
    }
    if (!transfer || !transfer->Memory.TheMem) {
        return fail(TWCC_BADVALUE);
    }
    // After a failed or finished transfer only MSG_ENDXFER is valid.
    if (state == 7 && (!image.pixels || nextRow >= image.height)) {
        return fail(TWCC_SEQERROR);
    }
    TW_UINT16 result = readImage();
    if (result != TWRC_XFERDONE) {
        return result;
    }
    size_t rows = transfer->Memory.Length / image.bytesPerRow;
    if (!rows) {
        return fail(TWCC_BADVALUE);
    }
    if (rows > (size_t)(image.height - nextRow)) {
        rows = image.height - nextRow;
    }
    void *buffer = (transfer->Memory.Flags & TWMF_HANDLE) ? (void *)*(Handle)transfer->Memory.TheMem
                                                          : (void *)transfer->Memory.TheMem;
    memcpy(buffer, image.pixels + (size_t)nextRow * image.bytesPerRow, rows * image.bytesPerRow);
    transfer->Compression = TWCP_NONE;
    transfer->BytesPerRow = (TW_UINT32)image.bytesPerRow;
    transfer->Columns = image.width;
    transfer->Rows = (TW_UINT32)rows;
    transfer->XOffset = 0;
    transfer->YOffset = nextRow;
    transfer->BytesWritten = (TW_UINT32)(rows * image.bytesPerRow);
    nextRow += (int)rows;
    state = 7;
    conditionCode = TWCC_SUCCESS;
    return nextRow == image.height ? TWRC_XFERDONE : TWRC_SUCCESS;
}

#ifndef __LP64__
// The native format of the Macintosh: a QuickDraw picture of the image at its resolution.
static PicHandle makePicture(void)
{
    if (image.width > 32767 || image.height > 32767) {
        return NULL;
    }
    Rect bounds = { 0, 0, (short)image.height, (short)image.width };
    GWorldPtr world = NULL;
    if (NewGWorld(&world, 32, &bounds, NULL, NULL, 0) != noErr) {
        return NULL;
    }
    PixMapHandle pixels = GetGWorldPixMap(world);
    LockPixels(pixels);
    uint8_t *base = (uint8_t *)GetPixBaseAddr(pixels);
    long rowBytes = GetPixRowBytes(pixels);
    for (int y = 0; y < image.height; y++) {
        const uint8_t *in = image.pixels + (size_t)y * image.bytesPerRow;
        uint8_t *out = base + (size_t)y * rowBytes;
        for (int x = 0; x < image.width; x++, out += 4) {
            out[0] = 0;
            if (image.bitsPerPixel == 24) {
                memcpy(out + 1, in + x * 3, 3);
            } else {
                uint8_t gray = image.bitsPerPixel == 8 ? in[x] : ((in[x / 8] & (0x80 >> (x % 8))) ? 255 : 0);
                out[1] = out[2] = out[3] = gray;
            }
        }
    }

    CGrafPtr savedPort;
    GDHandle savedDevice;
    GetGWorld(&savedPort, &savedDevice);
    SetGWorld(world, NULL);
    OpenCPicParams params;
    memset(&params, 0, sizeof(params));
    params.srcRect = bounds;
    params.hRes = (Fixed)lround(settings.xResolution * 65536.0);
    params.vRes = (Fixed)lround(settings.yResolution * 65536.0);
    params.version = -2;
    PicHandle picture = OpenCPicture(&params);
    if (picture) {
        const BitMap *bits = GetPortBitMapForCopyBits(world);
        // One 32-bit CopyBits of a picture is at most 4095 pixels wide.
        for (int left = 0; left < image.width; left += 4095) {
            int right = left + 4095 < image.width ? left + 4095 : image.width;
            Rect part = { 0, (short)left, (short)image.height, (short)right };
            CopyBits(bits, bits, &part, &part, srcCopy, NULL);
        }
        ClosePicture();
    }
    SetGWorld(savedPort, savedDevice);
    DisposeGWorld(world);
    return picture;
}

static TW_UINT16 nativeTransfer(PicHandle *result)
{
    if (state != 6) {
        return fail(TWCC_SEQERROR);
    }
    if (!result) {
        return fail(TWCC_BADVALUE);
    }
    TW_UINT16 status = readImage();
    if (status != TWRC_XFERDONE) {
        return status;
    }
    PicHandle picture = makePicture();
    releaseImage();
    state = 7;
    if (!picture) {
        return fail(TWCC_LOWMEMORY);
    }
    *result = picture;    // the application disposes of it
    conditionCode = TWCC_SUCCESS;
    return TWRC_XFERDONE;
}
#endif

static TW_UINT16 pendingTransfers(TW_UINT16 MSG, TW_PENDINGXFERS *pending)
{
    if (!pending) {
        return fail(TWCC_BADVALUE);
    }
    switch (MSG) {
        case MSG_GET:
            if (state < 4) {
                return fail(TWCC_SEQERROR);
            }
            pending->Count = state >= 6 ? 1 : 0;
            break;
        case MSG_ENDXFER:
            if (state != 6 && state != 7) {
                return fail(TWCC_SEQERROR);
            }
            SANEHostLibrary()->cancel(device);
            releaseImage();
            pending->Count = 0;
            state = 5;
            break;
        case MSG_RESET:
            if (state != 6) {
                return fail(TWCC_SEQERROR);
            }
            SANEHostLibrary()->cancel(device);
            releaseImage();
            pending->Count = 0;
            state = 5;
            break;
        default:
            return fail(TWCC_BADPROTOCOL);
    }
    pending->Reserved = 0;
    return succeed();
}

#pragma mark Entry point

__attribute__((visibility("default")))
TW_UINT16 DS_Entry(pTW_IDENTITY pOrigin, TW_UINT32 DG, TW_UINT16 DAT, TW_UINT16 MSG, TW_MEMREF pData)
{
    @autoreleasepool {
        if (DG == DG_CONTROL && DAT == DAT_STATUS && MSG == MSG_GET) {
            TW_STATUS *status = (TW_STATUS *)pData;
            if (!status) {
                return fail(TWCC_BADVALUE);
            }
            status->ConditionCode = conditionCode;
            status->Reserved = 0;
            conditionCode = TWCC_SUCCESS;
            return TWRC_SUCCESS;
        }
        if (DG == DG_CONTROL && DAT == DAT_IDENTITY) {
            pTW_IDENTITY identity = (pTW_IDENTITY)pData;
            if (!identity) {
                return fail(TWCC_BADVALUE);
            }
            switch (MSG) {
                case MSG_GET:
                    // Without libsane on the host there is no source to list.
                    if (!SANEHostLibrary()) {
                        return fail(TWCC_NODS);
                    }
                    fillIdentity(identity);
                    return succeed();
                case MSG_OPENDS:
                    return pOrigin ? openSource(pOrigin, identity) : fail(TWCC_BADVALUE);
                case MSG_CLOSEDS:
                    return closeSource();
                default:
                    return fail(TWCC_BADPROTOCOL);
            }
        }
        if (state < 4) {
            return fail(TWCC_SEQERROR);
        }
        if (DG == DG_CONTROL) {
            switch (DAT) {
                case DAT_CAPABILITY:
                    return capabilityOperation(MSG, (TW_CAPABILITY *)pData);
                case DAT_EVENT:
                    return MSG == MSG_PROCESSEVENT ? processEvent((TW_EVENT *)pData) : fail(TWCC_BADPROTOCOL);
                case DAT_USERINTERFACE:
                    return userInterface(MSG, (TW_USERINTERFACE *)pData);
                case DAT_PENDINGXFERS:
                    return pendingTransfers(MSG, (TW_PENDINGXFERS *)pData);
                case DAT_SETUPMEMXFER:
                    return MSG == MSG_GET ? setupMemory((TW_SETUPMEMXFER *)pData) : fail(TWCC_BADPROTOCOL);
                case DAT_XFERGROUP:
                    if (MSG != MSG_GET || !pData) {
                        return fail(TWCC_BADPROTOCOL);
                    }
                    if (state > 6) {
                        return fail(TWCC_SEQERROR);
                    }
                    *(TW_UINT32 *)pData = DG_IMAGE;
                    return succeed();
            }
        } else if (DG == DG_IMAGE) {
            switch (DAT) {
                case DAT_IMAGEINFO:
                    return MSG == MSG_GET ? imageInfo((TW_IMAGEINFO *)pData) : fail(TWCC_BADPROTOCOL);
                case DAT_IMAGELAYOUT:
                    return imageLayout(MSG, (TW_IMAGELAYOUT *)pData);
                case DAT_IMAGEMEMXFER:
                    return MSG == MSG_GET ? memoryTransfer((TW_IMAGEMEMXFER *)pData) : fail(TWCC_BADPROTOCOL);
#ifndef __LP64__
                case DAT_IMAGENATIVEXFER:
                    return MSG == MSG_GET ? nativeTransfer((PicHandle *)pData) : fail(TWCC_BADPROTOCOL);
#endif
            }
        }
        return fail(TWCC_BADPROTOCOL);
    }
}
