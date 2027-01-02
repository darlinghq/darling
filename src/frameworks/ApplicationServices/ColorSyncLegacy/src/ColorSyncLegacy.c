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


#include <ColorSyncLegacy/ColorSyncLegacy.h>
#include <CoreServices/FileManager.h>
#include <CarbonCore/MixedModeCallable.h>
#include <limits.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// The profile functions of the legacy API work on the ColorSync profile objects of the ColorSync
// framework. A reference is one reference count of the object.
extern CFTypeID ColorSyncProfileGetTypeID(void);
extern CFTypeRef ColorSyncProfileCreate(CFDataRef data, CFErrorRef* error);
extern CFTypeRef ColorSyncProfileCreateWithURL(CFURLRef url, CFErrorRef* error);
extern CFTypeRef ColorSyncProfileCreateWithDisplayID(UInt32 displayID);
extern CFURLRef ColorSyncProfileGetURL(CFTypeRef prof, CFErrorRef* error);

static int verbose = 0;

// The answer of the calls that return a CMError and are not implemented: an error, not a success without a result
#define NOT_HERE ((void*) (intptr_t) cmMethodNotFound)


__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

void* CMConvertDoubleXYZToD50(void)
{
    if (verbose) puts("STUB: CMConvertDoubleXYZToD50 called");
    return NULL;
}

void* CMConvertRGBFloatBitmap(void)
{
    if (verbose) puts("STUB: CMConvertRGBFloatBitmap called");
    return NULL;
}

void* CMConvertXYZFloatBitmap(void)
{
    if (verbose) puts("STUB: CMConvertXYZFloatBitmap called");
    return NULL;
}

void* CMCopyProfile(void)
{
    if (verbose) puts("STUB: CMCopyProfile called");
    return NOT_HERE;
}

void* CMCopyProfileDescriptionString(void)
{
    if (verbose) puts("STUB: CMCopyProfileDescriptionString called");
    return NULL;
}

void* CMCopyProfileLocalizedString(void)
{
    if (verbose) puts("STUB: CMCopyProfileLocalizedString called");
    return NOT_HERE;
}

void* CMCopyProfileLocalizedStringDictionary(void)
{
    if (verbose) puts("STUB: CMCopyProfileLocalizedStringDictionary called");
    return NOT_HERE;
}

void* CMCountProfileElements(void)
{
    if (verbose) puts("STUB: CMCountProfileElements called");
    return NOT_HERE;
}

void* CMFloatBitmapMakeChunky(void)
{
    if (verbose) puts("STUB: CMFloatBitmapMakeChunky called");
    return NULL;
}

void* CMGetColorSyncVersion(void)
{
    if (verbose) puts("STUB: CMGetColorSyncVersion called");
    return NOT_HERE;
}

void* CMGetDefaultDevice(void)
{
    if (verbose) puts("STUB: CMGetDefaultDevice called");
    return NULL;
}



void* CMGetDeviceDefaultProfileID(void)
{
    if (verbose) puts("STUB: CMGetDeviceDefaultProfileID called");
    return NULL;
}

void* CMGetDeviceFactoryProfiles(void)
{
    if (verbose) puts("STUB: CMGetDeviceFactoryProfiles called");
    return NULL;
}

void* CMGetDeviceInfo(void)
{
    if (verbose) puts("STUB: CMGetDeviceInfo called");
    return NULL;
}

void* CMGetDeviceProfile(void)
{
    if (verbose) puts("STUB: CMGetDeviceProfile called");
    return NULL;
}

void* CMGetDeviceState(void)
{
    if (verbose) puts("STUB: CMGetDeviceState called");
    return NULL;
}

void* CMGetDeviceTrackingByUse(void)
{
    if (verbose) puts("STUB: CMGetDeviceTrackingByUse called");
    return NULL;
}

void* CMGetGammaByAVID(void)
{
    if (verbose) puts("STUB: CMGetGammaByAVID called");
    return NOT_HERE;
}

void* CMGetIndNamedColorValue(void)
{
    if (verbose) puts("STUB: CMGetIndNamedColorValue called");
    return NOT_HERE;
}

void* CMGetIndProfileElement(void)
{
    if (verbose) puts("STUB: CMGetIndProfileElement called");
    return NOT_HERE;
}

void* CMGetIndProfileElementInfo(void)
{
    if (verbose) puts("STUB: CMGetIndProfileElementInfo called");
    return NOT_HERE;
}

void* CMGetNamedColorIndex(void)
{
    if (verbose) puts("STUB: CMGetNamedColorIndex called");
    return NOT_HERE;
}

void* CMGetNamedColorInfo(void)
{
    if (verbose) puts("STUB: CMGetNamedColorInfo called");
    return NOT_HERE;
}

void* CMGetNamedColorName(void)
{
    if (verbose) puts("STUB: CMGetNamedColorName called");
    return NOT_HERE;
}

void* CMGetNamedColorValue(void)
{
    if (verbose) puts("STUB: CMGetNamedColorValue called");
    return NOT_HERE;
}

void* CMGetPS2ColorRendering(void)
{
    if (verbose) puts("STUB: CMGetPS2ColorRendering called");
    return NOT_HERE;
}

void* CMGetPS2ColorRenderingIntent(void)
{
    if (verbose) puts("STUB: CMGetPS2ColorRenderingIntent called");
    return NOT_HERE;
}

void* CMGetPS2ColorRenderingVMSize(void)
{
    if (verbose) puts("STUB: CMGetPS2ColorRenderingVMSize called");
    return NOT_HERE;
}

void* CMGetPS2ColorSpace(void)
{
    if (verbose) puts("STUB: CMGetPS2ColorSpace called");
    return NOT_HERE;
}

void* CMGetPartialProfileElement(void)
{
    if (verbose) puts("STUB: CMGetPartialProfileElement called");
    return NOT_HERE;
}

void* CMGetProfileDescriptions(void)
{
    if (verbose) puts("STUB: CMGetProfileDescriptions called");
    return NOT_HERE;
}

void* CMGetProfileElement(void)
{
    if (verbose) puts("STUB: CMGetProfileElement called");
    return NOT_HERE;
}

void* CMGetProfileGamma(void)
{
    if (verbose) puts("STUB: CMGetProfileGamma called");
    return NULL;
}

void* CMGetProfileHeader(void)
{
    if (verbose) puts("STUB: CMGetProfileHeader called");
    return NOT_HERE;
}

void* CMGetProfileLocation(void)
{
    if (verbose) puts("STUB: CMGetProfileLocation called");
    return NOT_HERE;
}

void* CMGetProfileMD5(void)
{
    if (verbose) puts("STUB: CMGetProfileMD5 called");
    return NULL;
}

void* CMGetProfileRefCount(void)
{
    if (verbose) puts("STUB: CMGetProfileRefCount called");
    return NOT_HERE;
}

void* CMGetProfileTransformInfo(void)
{
    if (verbose) puts("STUB: CMGetProfileTransformInfo called");
    return NULL;
}


void* CMGetSystemProfileAVID(void)
{
    if (verbose) puts("STUB: CMGetSystemProfileAVID called");
    return NULL;
}

void* CMGetSystemProfilePriv(void)
{
    if (verbose) puts("STUB: CMGetSystemProfilePriv called");
    return NULL;
}

void* CMIterateCMMInfo(void)
{
    if (verbose) puts("STUB: CMIterateCMMInfo called");
    return NOT_HERE;
}

void* CMIterateColorDevices(void)
{
    if (verbose) puts("STUB: CMIterateColorDevices called");
    return NULL;
}

void* CMIterateColorSyncFolder(void)
{
    if (verbose) puts("STUB: CMIterateColorSyncFolder called");
    return NOT_HERE;
}

void* CMIterateDeviceProfiles(void)
{
    if (verbose) puts("STUB: CMIterateDeviceProfiles called");
    return NULL;
}

void* CMLaunchControlPanel(void)
{
    if (verbose) puts("STUB: CMLaunchControlPanel called");
    return NOT_HERE;
}

void* CMMakeProfile(void)
{
    if (verbose) puts("STUB: CMMakeProfile called");
    return NULL;
}

void* CMMatchFloatBitmap(void)
{
    if (verbose) puts("STUB: CMMatchFloatBitmap called");
    return NULL;
}

void* CMNewProfile(void)
{
    if (verbose) puts("STUB: CMNewProfile called");
    return NOT_HERE;
}

void* CMPostLegacyDeviceNotification(void)
{
    if (verbose) puts("STUB: CMPostLegacyDeviceNotification called");
    return NULL;
}

void* CMProfileCopyICCData(void)
{
    if (verbose) puts("STUB: CMProfileCopyICCData called");
    return NULL;
}

void* CMProfileElementExists(void)
{
    if (verbose) puts("STUB: CMProfileElementExists called");
    return NOT_HERE;
}

void* CMProfileModified(void)
{
    if (verbose) puts("STUB: CMProfileModified called");
    return NOT_HERE;
}

void* CMProfileWriteToFile(void)
{
    if (verbose) puts("STUB: CMProfileWriteToFile called");
    return NULL;
}

void* CMRegisterColorDevice(void)
{
    if (verbose) puts("STUB: CMRegisterColorDevice called");
    return NULL;
}

void* CMRemoveProfileElement(void)
{
    if (verbose) puts("STUB: CMRemoveProfileElement called");
    return NOT_HERE;
}

void* CMSetDefaultDevice(void)
{
    if (verbose) puts("STUB: CMSetDefaultDevice called");
    return NULL;
}

void* CMSetDeviceDefaultProfileID(void)
{
    if (verbose) puts("STUB: CMSetDeviceDefaultProfileID called");
    return NULL;
}

void* CMSetDeviceFactoryProfiles(void)
{
    if (verbose) puts("STUB: CMSetDeviceFactoryProfiles called");
    return NULL;
}

void* CMSetDeviceProfile(void)
{
    if (verbose) puts("STUB: CMSetDeviceProfile called");
    return NULL;
}

void* CMSetDeviceState(void)
{
    if (verbose) puts("STUB: CMSetDeviceState called");
    return NULL;
}

void* CMSetDeviceTrackingByUse(void)
{
    if (verbose) puts("STUB: CMSetDeviceTrackingByUse called");
    return NULL;
}

void* CMSetGammaByAVID(void)
{
    if (verbose) puts("STUB: CMSetGammaByAVID called");
    return NOT_HERE;
}

void* CMSetPartialProfileElement(void)
{
    if (verbose) puts("STUB: CMSetPartialProfileElement called");
    return NOT_HERE;
}

void* CMSetProfileByAVID(void)
{
    if (verbose) puts("STUB: CMSetProfileByAVID called");
    return NOT_HERE;
}

void* CMSetProfileDescriptions(void)
{
    if (verbose) puts("STUB: CMSetProfileDescriptions called");
    return NOT_HERE;
}

void* CMSetProfileElement(void)
{
    if (verbose) puts("STUB: CMSetProfileElement called");
    return NOT_HERE;
}

void* CMSetProfileElementReference(void)
{
    if (verbose) puts("STUB: CMSetProfileElementReference called");
    return NOT_HERE;
}

void* CMSetProfileElementSize(void)
{
    if (verbose) puts("STUB: CMSetProfileElementSize called");
    return NOT_HERE;
}

void* CMSetProfileHeader(void)
{
    if (verbose) puts("STUB: CMSetProfileHeader called");
    return NOT_HERE;
}

void* CMSetProfileLocalizedStringDictionary(void)
{
    if (verbose) puts("STUB: CMSetProfileLocalizedStringDictionary called");
    return NOT_HERE;
}

void* CMSetSystemProfile(void)
{
    if (verbose) puts("STUB: CMSetSystemProfile called");
    return NOT_HERE;
}

void* CMSetSystemProfileAVID(void)
{
    if (verbose) puts("STUB: CMSetSystemProfileAVID called");
    return NULL;
}

void* CMUnregisterColorDevice(void)
{
    if (verbose) puts("STUB: CMUnregisterColorDevice called");
    return NULL;
}

void* CMUpdateProfile(void)
{
    if (verbose) puts("STUB: CMUpdateProfile called");
    return NOT_HERE;
}

void* CMValidateProfile(void)
{
    if (verbose) puts("STUB: CMValidateProfile called");
    return NOT_HERE;
}



void* CWColorWorldGetProperty(void)
{
    if (verbose) puts("STUB: CWColorWorldGetProperty called");
    return NULL;
}

void* CWColorWorldSetProperty(void)
{
    if (verbose) puts("STUB: CWColorWorldSetProperty called");
    return NULL;
}



void* CWFillLookupTexture(void)
{
    if (verbose) puts("STUB: CWFillLookupTexture called");
    return NULL;
}

void* CWGetCMMSignature(void)
{
    if (verbose) puts("STUB: CWGetCMMSignature called");
    return NULL;
}



void* CWNewLinkProfile(void)
{
    if (verbose) puts("STUB: CWNewLinkProfile called");
    return NOT_HERE;
}

void* CreateCMProfileFromColorSyncProfile(void)
{
    if (verbose) puts("STUB: CreateCMProfileFromColorSyncProfile called");
    return NULL;
}

void* CreateColorSyncProfileFromCMProfile(void)
{
    if (verbose) puts("STUB: CreateColorSyncProfileFromCMProfile called");
    return NULL;
}




void* DisposeCMMIterateUPP(void)
{
    if (verbose) puts("STUB: DisposeCMMIterateUPP called");
    return NULL;
}


void* DisposeCMProfileIterateUPP(void)
{
    if (verbose) puts("STUB: DisposeCMProfileIterateUPP called");
    return NULL;
}




void* InvokeCMMIterateUPP(void)
{
    if (verbose) puts("STUB: InvokeCMMIterateUPP called");
    return NULL;
}


void* InvokeCMProfileIterateUPP(void)
{
    if (verbose) puts("STUB: InvokeCMProfileIterateUPP called");
    return NULL;
}

void* NCMGetProfileLocation(void)
{
    if (verbose) puts("STUB: NCMGetProfileLocation called");
    return NOT_HERE;
}

void* NCWConcatColorWorld(void)
{
    if (verbose) puts("STUB: NCWConcatColorWorld called");
    return NOT_HERE;
}


void* NCWNewLinkProfile(void)
{
    if (verbose) puts("STUB: NCWNewLinkProfile called");
    return NOT_HERE;
}




void* NewCMMIterateUPP(void)
{
    if (verbose) puts("STUB: NewCMMIterateUPP called");
    return NULL;
}


void* NewCMProfileIterateUPP(void)
{
    if (verbose) puts("STUB: NewCMProfileIterateUPP called");
    return NULL;
}

void* _CMGetProfileOfSuite(void)
{
    if (verbose) puts("STUB: _CMGetProfileOfSuite called");
    return NULL;
}

void* _CMLoadProfileLutsByAVID(void)
{
    if (verbose) puts("STUB: _CMLoadProfileLutsByAVID called");
    return NULL;
}

void* _CMProfileGetProperty(void)
{
    if (verbose) puts("STUB: _CMProfileGetProperty called");
    return NULL;
}

void* _CMProfileSetProperty(void)
{
    if (verbose) puts("STUB: _CMProfileSetProperty called");
    return NULL;
}

void* _CWColorWorldGetProperty(void)
{
    if (verbose) puts("STUB: _CWColorWorldGetProperty called");
    return NULL;
}

void* _CWColorWorldSetProperty(void)
{
    if (verbose) puts("STUB: _CWColorWorldSetProperty called");
    return NULL;
}

#ifdef __LP64__
// The 32-bit slices implement these; the 64-bit ones keep exporting them as before
void* CMGetDefaultProfileBySpace(void)
{
    if (verbose) puts("STUB: CMGetDefaultProfileBySpace called");
    return NOT_HERE;
}

void* CMGetDefaultProfileByUse(void)
{
    if (verbose) puts("STUB: CMGetDefaultProfileByUse called");
    return NOT_HERE;
}

void* CMGetSystemProfile(void)
{
    if (verbose) puts("STUB: CMGetSystemProfile called");
    return NOT_HERE;
}

void* CWCheckBitmap(void)
{
    if (verbose) puts("STUB: CWCheckBitmap called");
    return NOT_HERE;
}

void* CWCheckColors(void)
{
    if (verbose) puts("STUB: CWCheckColors called");
    return NOT_HERE;
}

void* CWConcatColorWorld(void)
{
    if (verbose) puts("STUB: CWConcatColorWorld called");
    return NOT_HERE;
}

void* CWDisposeColorWorld(void)
{
    if (verbose) puts("STUB: CWDisposeColorWorld called");
    return NULL;
}

void* CWMatchBitmap(void)
{
    if (verbose) puts("STUB: CWMatchBitmap called");
    return NOT_HERE;
}

void* CWMatchColors(void)
{
    if (verbose) puts("STUB: CWMatchColors called");
    return NOT_HERE;
}

void* DisposeCMBitmapCallBackUPP(void)
{
    if (verbose) puts("STUB: DisposeCMBitmapCallBackUPP called");
    return NULL;
}

void* DisposeCMConcatCallBackUPP(void)
{
    if (verbose) puts("STUB: DisposeCMConcatCallBackUPP called");
    return NULL;
}

void* DisposeCMFlattenUPP(void)
{
    if (verbose) puts("STUB: DisposeCMFlattenUPP called");
    return NULL;
}

void* DisposeCMProfileAccessUPP(void)
{
    if (verbose) puts("STUB: DisposeCMProfileAccessUPP called");
    return NULL;
}

void* InvokeCMBitmapCallBackUPP(void)
{
    if (verbose) puts("STUB: InvokeCMBitmapCallBackUPP called");
    return NULL;
}

void* InvokeCMConcatCallBackUPP(void)
{
    if (verbose) puts("STUB: InvokeCMConcatCallBackUPP called");
    return NULL;
}

void* InvokeCMFlattenUPP(void)
{
    if (verbose) puts("STUB: InvokeCMFlattenUPP called");
    return NULL;
}

void* InvokeCMProfileAccessUPP(void)
{
    if (verbose) puts("STUB: InvokeCMProfileAccessUPP called");
    return NULL;
}

void* NCWNewColorWorld(void)
{
    if (verbose) puts("STUB: NCWNewColorWorld called");
    return NOT_HERE;
}

void* NewCMBitmapCallBackUPP(void)
{
    if (verbose) puts("STUB: NewCMBitmapCallBackUPP called");
    return NULL;
}

void* NewCMConcatCallBackUPP(void)
{
    if (verbose) puts("STUB: NewCMConcatCallBackUPP called");
    return NULL;
}

void* NewCMFlattenUPP(void)
{
    if (verbose) puts("STUB: NewCMFlattenUPP called");
    return NULL;
}

void* NewCMProfileAccessUPP(void)
{
    if (verbose) puts("STUB: NewCMProfileAccessUPP called");
    return NULL;
}
#endif

Boolean _CMIsProfile(const void* prof)
{
    return prof != NULL && CFGetTypeID(prof) == ColorSyncProfileGetTypeID();
}

// QUIRK: the open fails with fnfErr for a file that is not there, cmInvalidProfile (-4204) for
// a location type that is not supported (and for closing something that is not a profile), and paramErr for a NULL argument; the reference is set to NULL
// whenever the call fails. Undocumented. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2).
// Test: tests/src/colorsync_legacy_profiles.c
OSErr CMOpenProfile(CMProfileRef* prof, const CMProfileLocation* theProfile)
{
    CFTypeRef profile = NULL;

    if (prof == NULL || theProfile == NULL)
        return paramErr;
    *prof = NULL;

#ifndef __LP64__
    if (theProfile->locType == cmFileBasedProfile) {
        FSRef ref;
        if (FSpMakeFSRef(&theProfile->u.fileLoc.spec, &ref) != noErr)
            return fnfErr;
        CFURLRef url = CFURLCreateFromFSRef(NULL, &ref);
        if (!url)
            return cmInvalidProfileLocation;
        profile = ColorSyncProfileCreateWithURL(url, NULL);
        CFRelease(url);
        if (!profile)
            return cmInvalidProfile;
        *prof = (CMProfileRef) profile;
        return noErr;
    }
    if (theProfile->locType == cmProcedureBasedProfile) {
        const CMProcedureLocation *location = &theProfile->u.procLoc;
        if (!location->proc)
            return paramErr;
        CMProfileAccessProcPtr access = _MixedModeCallableProc(location->proc);
        long size = 0;
        OSErr status = access(cmOpenReadAccess, 0, &size, NULL, location->refCon);
        if (status != noErr)
            return status;
        UInt8 bytes[4096];
        size = 4;
        status = access(cmReadAccess, 0, &size, bytes, location->refCon);
        UInt32 total = size == 4 ? (UInt32) bytes[0] << 24 | (UInt32) bytes[1] << 16 |
            (UInt32) bytes[2] << 8 | bytes[3] : 0;
        CFMutableDataRef data = NULL;
        if (status == noErr && total >= 128 && total <= INT_MAX)
            data = CFDataCreateMutable(NULL, 0);
        if (status == noErr)
            status = data ? noErr : cmInvalidProfile;
        if (data) {
            CFDataAppendBytes(data, bytes, size);
            while (status == noErr && (UInt32) CFDataGetLength(data) != total) {
                long offset = CFDataGetLength(data);
                long requested = total - offset;
                if (requested > (long) sizeof(bytes))
                    requested = sizeof(bytes);
                size = requested;
                status = access(cmReadAccess, offset, &size, bytes, location->refCon);
                if (status == noErr) {
                    if (size <= 0 || size > requested)
                        status = cmInvalidProfile;
                    else
                        CFDataAppendBytes(data, bytes, size);
                }
            }
        }
        size = 0;
        OSErr closed = access(cmCloseAccess, 0, &size, NULL, location->refCon);
        if (status == noErr)
            status = closed;
        if (status == noErr) {
            profile = ColorSyncProfileCreate(data, NULL);
            status = profile ? noErr : cmInvalidProfile;
        }
        if (data)
            CFRelease(data);
        *prof = (CMProfileRef) profile;
        return status;
    }
    if (theProfile->locType == cmHandleBasedProfile || theProfile->locType == cmPtrBasedProfile) {
        CMProfileLocation memory = { .locType = cmBufferBasedProfile };
        if (theProfile->locType == cmHandleBasedProfile) {
            Handle handle = theProfile->u.handleLoc.h;
            if (!handle || !*handle || GetHandleSize(handle) < 128)
                return cmInvalidProfile;
            memory.u.bufferLoc.buffer = *handle;
            memory.u.bufferLoc.size = GetHandleSize(handle);
        } else {
            const UInt8 *bytes = (const UInt8 *) theProfile->u.ptrLoc.p;
            if (!bytes)
                return cmInvalidProfile;
            memory.u.bufferLoc.buffer = (void *) bytes;
            memory.u.bufferLoc.size = ((UInt32) bytes[0] << 24) | ((UInt32) bytes[1] << 16) |
                ((UInt32) bytes[2] << 8) | bytes[3];
        }
        return CMOpenProfile(prof, &memory);
    }
#endif
    switch (theProfile->locType)
    {
        case cmPathBasedProfile:
        {
            CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8*) theProfile->u.pathLoc.path,
                strnlen(theProfile->u.pathLoc.path, sizeof(theProfile->u.pathLoc.path)), false);

            if (url == NULL)
                return fnfErr;
            profile = ColorSyncProfileCreateWithURL(url, NULL);
            CFRelease(url);
            if (profile == NULL)
                return fnfErr;
            break;
        }
        case cmBufferBasedProfile:
        {
            if (!theProfile->u.bufferLoc.buffer || theProfile->u.bufferLoc.size < 128 ||
                theProfile->u.bufferLoc.size > INT_MAX)
                return cmInvalidProfile;
            CFDataRef data = CFDataCreate(NULL, theProfile->u.bufferLoc.buffer, theProfile->u.bufferLoc.size);

            if (data == NULL)
                return cmInvalidProfile;
            profile = ColorSyncProfileCreate(data, NULL);
            CFRelease(data);
            if (profile == NULL)
                return cmInvalidProfile;
            break;
        }
        default:
            return cmInvalidProfile;
    }
    *prof = (CMProfileRef) profile;
    return noErr;
}

OSErr CMCloseProfile(CMProfileRef prof)
{
    if (!_CMIsProfile(prof))
        return cmInvalidProfile;
    CFRelease(prof);
    return noErr;
}

void CMCloneProfileRef(CMProfileRef prof)
{
    if (_CMIsProfile(prof))
        CFRetain(prof);
}

extern void ColorSyncIterateInstalledProfiles(bool (*callBack)(CFDictionaryRef, void*), uint32_t* seed, void* userInfo,
    CFErrorRef* error);
extern CFDataRef ColorSyncProfileCopyHeader(CFTypeRef prof);
extern CFStringRef kColorSyncProfile;

struct OpaqueCMProfileSearchRef
{
    CMSearchRecord spec;
    CFArrayRef found;
    CFDataRef retainedContext;
};

struct profileSearch
{
    const CMSearchRecord* spec;
    void* refCon;
    CFMutableArrayRef found;
};

static Boolean headerMatches(const UInt8* header, const CMSearchRecord* spec)
{
    // The offsets of the fields in the ICC profile header (ICC.1, section 7.2); ColorSyncProfileCopyHeader() gives the
    // header with its numbers in the byte order of the host
    static const struct { UInt32 bit; size_t offset; size_t field; } fields[] = {
        { cmMatchProfileCMMType, 4, offsetof(CMSearchRecord, CMMType) },
        { cmMatchProfileClass, 12, offsetof(CMSearchRecord, profileClass) },
        { cmMatchDataColorSpace, 16, offsetof(CMSearchRecord, dataColorSpace) },
        { cmMatchProfileConnectionSpace, 20, offsetof(CMSearchRecord, profileConnectionSpace) },
        { cmMatchProfileFlags, 44, offsetof(CMSearchRecord, profileFlags) },
        { cmMatchManufacturer, 48, offsetof(CMSearchRecord, deviceManufacturer) },
        { cmMatchModel, 52, offsetof(CMSearchRecord, deviceModel) },
        { cmMatchAttributes, 56, offsetof(CMSearchRecord, deviceAttributes) },
        { cmMatchAttributes, 60, offsetof(CMSearchRecord, deviceAttributes) + 4 },
    };

    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
    {
        UInt32 value, wanted;

        memcpy(&value, header + fields[i].offset, sizeof(value));
        memcpy(&wanted, (const UInt8*) spec + fields[i].field, sizeof(wanted));
        if ((spec->searchMask & fields[i].bit) && value != wanted)
            return false;
    }
    return true;
}

static bool addIfMatching(CFDictionaryRef info, void* userInfo)
{
    struct profileSearch* search = userInfo;
    CFTypeRef profile = CFDictionaryGetValue(info, kColorSyncProfile);

    if (profile == NULL)
        return true;

    CFDataRef header = ColorSyncProfileCopyHeader(profile);

    if (header != NULL && CFDataGetLength(header) >= 128 && headerMatches(CFDataGetBytePtr(header), search->spec)
        && !(search->spec->filter != NULL && _MixedModeCallableProc(search->spec->filter)((CMProfileRef) profile, search->refCon)))
        CFArrayAppendValue(search->found, profile);
    if (header != NULL)
        CFRelease(header);
    return true;
}

static CFArrayRef copyMatchingProfiles(const CMSearchRecord* spec, void* refCon)
{
    CFMutableArrayRef found = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    if (!found)
        return NULL;
    struct profileSearch search = { spec, refCon, found };
    ColorSyncIterateInstalledProfiles(addIfMatching, NULL, &search, NULL);
    return found;
}

OSErr CMNewProfileSearch(CMSearchRecordPtr searchSpec, void* refCon, UInt32* count, CMProfileSearchRef* searchResult)
{
    if (!searchSpec || !count || !searchResult)
        return paramErr;
    *count = 0;
    *searchResult = NULL;
    CMProfileSearchRef result = malloc(sizeof(*result));
    if (!result)
        return memFullErr;
    result->spec = *searchSpec;
    result->retainedContext = NULL;
    result->found = copyMatchingProfiles(&result->spec, refCon);
    if (!result->found) {
        free(result);
        return memFullErr;
    }
    *count = (UInt32) CFArrayGetCount(result->found);
    *searchResult = result;
    return noErr;
}

// QUIRK: an index of 0 or past the last profile gives -4201. Undocumented. Evidence: black-box observation on macOS
// 10.14.4 i386 (tier 2). Test: tests/src/colorsync_legacy_search.c
OSErr CMSearchGetIndProfile(CMProfileSearchRef search, UInt32 index, CMProfileRef* prof)
{
    if (!search || !prof)
        return paramErr;
    *prof = NULL;
    if (index < 1 || index > (UInt32) CFArrayGetCount(search->found))
        return -4201;
    *prof = (CMProfileRef) CFRetain(CFArrayGetValueAtIndex(search->found, index - 1));
    return noErr;
}

void CMDisposeProfileSearch(CMProfileSearchRef search)
{
    if (search) {
        CFRelease(search->found);
        if (search->retainedContext)
            CFRelease(search->retainedContext);
        free(search);
    }
}

#ifndef __LP64__
__attribute__((visibility("hidden"))) void _CMSetProfileSearchContext(CMProfileSearchRef search, CFDataRef context)
{
    search->retainedContext = CFRetain(context);
}

CMError CMUpdateProfileSearch(CMProfileSearchRef search, void* refCon, UInt32* count)
{
    if (!search || !count)
        return paramErr;
    void *context = search->retainedContext ? (void *) CFDataGetBytePtr(search->retainedContext) : refCon;
    CFArrayRef found = copyMatchingProfiles(&search->spec, context);
    if (!found)
        return memFullErr;
    CFRelease(search->found);
    search->found = found;
    *count = (UInt32) CFArrayGetCount(found);
    return noErr;
}

CMError CMSearchGetIndProfileFileSpec(CMProfileSearchRef search, UInt32 index, FSSpec* profileFile)
{
    if (!profileFile)
        return paramErr;
    CMProfileRef profile;
    OSErr status = CMSearchGetIndProfile(search, index, &profile);
    if (status != noErr)
        return status;

    UInt8 path[PATH_MAX];
    CFURLRef url = ColorSyncProfileGetURL(profile, NULL);
    if (url && CFURLGetFileSystemRepresentation(url, true, path, sizeof(path))) {
        FSRef ref;
        status = FSPathMakeRef(path, &ref, NULL);
        if (status == noErr)
            status = FSGetCatalogInfo(&ref, kFSCatInfoNone, NULL, NULL, profileFile, NULL);
    } else {
        status = cmInvalidProfileLocation;
    }
    CMCloseProfile(profile);
    return status;
}

CMProfileFilterUPP NewCMProfileFilterUPP(CMProfileFilterProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeCMProfileFilterUPP(CMProfileFilterUPP userUPP) { }

Boolean InvokeCMProfileFilterUPP(CMProfileRef prof, void *refCon, CMProfileFilterUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(prof, refCon);
}
#endif

extern CFStringRef ColorSyncProfileCopyDescriptionString(CFTypeRef prof);
extern CFDataRef ColorSyncProfileCopyData(CFTypeRef prof, CFErrorRef* error);

OSErr CMGetScriptProfileDescription(CMProfileRef prof, Str255 name, ScriptCode* code)
{
    if (!_CMIsProfile(prof))
        return cmInvalidProfile;
    if (name == NULL || code == NULL)
        return paramErr;

    CFStringRef description = ColorSyncProfileCopyDescriptionString(prof);

    name[0] = 0;
    *code = 0; // smRoman
    if (description != NULL)
    {
        CFIndex length = 0;

        CFStringGetBytes(description, CFRangeMake(0, CFStringGetLength(description)), kCFStringEncodingMacRoman, '?',
            false, name + 1, 255, &length);
        name[0] = (unsigned char) length;
        CFRelease(description);
    }
    return noErr;
}

OSErr CMFlattenProfile(CMProfileRef prof, UInt32 flags, CMFlattenUPP proc, void* refCon, Boolean* cmmNotFound)
{
    if (!_CMIsProfile(prof))
        return cmInvalidProfile;
    if (proc == NULL)
        return paramErr;
    if (cmmNotFound != NULL)
        *cmmNotFound = false;

    CFDataRef data = ColorSyncProfileCopyData(prof, NULL);

    if (data == NULL)
        return cmInvalidProfile;

    SInt32 size = CFDataGetLength(data);
    OSErr err = _MixedModeCallableProc(proc)(cmOpenWriteSpool, &size, NULL, refCon);

    if (err == noErr)
    {
        err = _MixedModeCallableProc(proc)(cmWriteSpool, &size, (void*) CFDataGetBytePtr(data), refCon);

        OSErr closed = _MixedModeCallableProc(proc)(cmCloseSpool, &size, NULL, refCon);

        if (err == noErr)
            err = closed;
    }
    CFRelease(data);
    return err;
}

// The current profile of a display is the ColorSync profile that ColorSync has for it. The reference documents the
// result as a CMError and says nothing of a display that has no profile; cmNoCurrentProfile (no current profile) is
// the documented code that says it, and the reference is set to NULL whenever the call fails, as in CMOpenProfile.
OSErr CMGetProfileByAVID(CMDisplayIDType theID, CMProfileRef* prof)
{
    if (prof == NULL)
        return paramErr;

    CFTypeRef profile = ColorSyncProfileCreateWithDisplayID(theID);

    *prof = (CMProfileRef) profile;
    return profile != NULL ? noErr : cmNoCurrentProfile;
}
