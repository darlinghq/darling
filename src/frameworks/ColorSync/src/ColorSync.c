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


#include <pthread.h>
#include <ColorSync/ColorSync.h>
#include <stdlib.h>
#include <stdio.h>
#include <dlfcn.h>
#include <stdint.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

// CoreGraphics knows the displays and makes their UUIDs, as on macOS, where ColorSync asks CoreGraphics. Here
// CoreGraphics links ColorSync, so it is loaded when a display is first asked about.
static void *coreGraphicsSymbol(const char *name)
{
    static void *coreGraphics;
    if (coreGraphics == NULL)
        coreGraphics = dlopen("/System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics", RTLD_LAZY);
    return coreGraphics != NULL ? dlsym(coreGraphics, name) : NULL;
}

// QUIRK: the display ID 0 (kCGNullDirectDisplay) gives the UUID of the main display. Not documented. Evidence:
// black-box observation on macOS 26.7.3 and 27.3 (tier 2). NULL for any other ID that is not a display.
// Test: tests/src/colorsync_display_uuid.m.
CFUUIDRef CGDisplayCreateUUIDFromDisplayID(uint32_t displayID)
{
    CFUUIDRef (*copyUUID)(uint32_t) = coreGraphicsSymbol("_CGSDisplayCopyUUID");
    uint32_t (*mainDisplay)(void) = coreGraphicsSymbol("CGMainDisplayID");
    if (copyUUID == NULL || mainDisplay == NULL)
        return NULL;
    return copyUUID(displayID != 0 ? displayID : mainDisplay());
}

// 0 for a UUID of no display. macOS crashes on NULL; here it is one of those.
uint32_t CGDisplayGetDisplayIDFromUUID(CFUUIDRef uuid)
{
    uint32_t (*displayForUUID)(CFUUIDRef) = coreGraphicsSymbol("_CGSDisplayForUUID");
    return displayForUUID != NULL ? displayForUUID(uuid) : 0;
}

void* CMProfileFromColorSyncProfile(void)
{
    if (verbose) puts("STUB: CMProfileFromColorSyncProfile called");
    return NULL;
}

void* ColorSyncCMMCopyCMMIdentifier(void)
{
    if (verbose) puts("STUB: ColorSyncCMMCopyCMMIdentifier called");
    return NULL;
}

void* ColorSyncCMMCopyLocalizedName(void)
{
    if (verbose) puts("STUB: ColorSyncCMMCopyLocalizedName called");
    return NULL;
}

void* ColorSyncCMMCreate(void)
{
    if (verbose) puts("STUB: ColorSyncCMMCreate called");
    return NULL;
}

void* ColorSyncCMMGetBundle(void)
{
    if (verbose) puts("STUB: ColorSyncCMMGetBundle called");
    return NULL;
}

void* ColorSyncCMMGetTypeID(void)
{
    if (verbose) puts("STUB: ColorSyncCMMGetTypeID called");
    return NULL;
}

void* ColorSyncCodeFragmentGetMD5(void)
{
    if (verbose) puts("STUB: ColorSyncCodeFragmentGetMD5 called");
    return NULL;
}

void* ColorSyncConvertDoubleXYZToD50(void)
{
    if (verbose) puts("STUB: ColorSyncConvertDoubleXYZToD50 called");
    return NULL;
}

void* ColorSyncConvertXYZToXYZWithChromaticAdaptationMatrix(void)
{
    if (verbose) puts("STUB: ColorSyncConvertXYZToXYZWithChromaticAdaptationMatrix called");
    return NULL;
}

void* ColorSyncCreateCodeFragment(void)
{
    if (verbose) puts("STUB: ColorSyncCreateCodeFragment called");
    return NULL;
}

void* ColorSyncCreateCodeFragmentPriv(void)
{
    if (verbose) puts("STUB: ColorSyncCreateCodeFragmentPriv called");
    return NULL;
}

void* ColorSyncCreateGammaTablesFromVCGT(void)
{
    if (verbose) puts("STUB: ColorSyncCreateGammaTablesFromVCGT called");
    return NULL;
}

void* ColorSyncCreateInputPoppyProfile(void)
{
    if (verbose) puts("STUB: ColorSyncCreateInputPoppyProfile called");
    return NULL;
}

void* ColorSyncCreateOutputPoppyProfile(void)
{
    if (verbose) puts("STUB: ColorSyncCreateOutputPoppyProfile called");
    return NULL;
}

void* ColorSyncCreateOutputPoppyProfileForRGBData(void)
{
    if (verbose) puts("STUB: ColorSyncCreateOutputPoppyProfileForRGBData called");
    return NULL;
}

void* ColorSyncCreateSignatureFromFourCharCode(void)
{
    if (verbose) puts("STUB: ColorSyncCreateSignatureFromFourCharCode called");
    return NULL;
}

void* ColorSyncDataCanBeIgnoredOnSRGBDevice(void)
{
    if (verbose) puts("STUB: ColorSyncDataCanBeIgnoredOnSRGBDevice called");
    return NULL;
}

void* ColorSyncDeviceCopyDeviceInfo(void)
{
    if (verbose) puts("STUB: ColorSyncDeviceCopyDeviceInfo called");
    return NULL;
}

void* ColorSyncDeviceCopyDeviceRegistrationInfo(void)
{
    if (verbose) puts("STUB: ColorSyncDeviceCopyDeviceRegistrationInfo called");
    return NULL;
}

void* ColorSyncDeviceSetCustomProfiles(void)
{
    if (verbose) puts("STUB: ColorSyncDeviceSetCustomProfiles called");
    return NULL;
}

void* ColorSyncDisplayServicesUpdateProfiles(void)
{
    if (verbose) puts("STUB: ColorSyncDisplayServicesUpdateProfiles called");
    return NULL;
}

void* ColorSyncGetAdaptationMtx(void)
{
    if (verbose) puts("STUB: ColorSyncGetAdaptationMtx called");
    return NULL;
}

void* ColorSyncGetDisplayTransferFormulaFromVCGT(void)
{
    if (verbose) puts("STUB: ColorSyncGetDisplayTransferFormulaFromVCGT called");
    return NULL;
}

void* ColorSyncGetFourCharCodeFromSignature(void)
{
    if (verbose) puts("STUB: ColorSyncGetFourCharCodeFromSignature called");
    return NULL;
}

void* ColorSyncGetMainDisplayID(void)
{
    if (verbose) puts("STUB: ColorSyncGetMainDisplayID called");
    return NULL;
}

void* ColorSyncGetUInt32FromUUID(void)
{
    if (verbose) puts("STUB: ColorSyncGetUInt32FromUUID called");
    return NULL;
}

void* ColorSyncIterateDeviceProfiles(void)
{
    if (verbose) puts("STUB: ColorSyncIterateDeviceProfiles called");
    return NULL;
}

void* ColorSyncIterateInstalledCMMs(void)
{
    if (verbose) puts("STUB: ColorSyncIterateInstalledCMMs called");
    return NULL;
}

void* ColorSyncMakeProfile(void)
{
    if (verbose) puts("STUB: ColorSyncMakeProfile called");
    return NULL;
}

void* ColorSyncMatrixGetFunction(void)
{
    if (verbose) puts("STUB: ColorSyncMatrixGetFunction called");
    return NULL;
}

void* ColorSyncMatrixGetOptions(void)
{
    if (verbose) puts("STUB: ColorSyncMatrixGetOptions called");
    return NULL;
}

void* ColorSyncMatrixGetProperties(void)
{
    if (verbose) puts("STUB: ColorSyncMatrixGetProperties called");
    return NULL;
}

void* ColorSyncMatrixGetRange(void)
{
    if (verbose) puts("STUB: ColorSyncMatrixGetRange called");
    return NULL;
}

void* ColorSyncMatrixGetTypeID(void)
{
    if (verbose) puts("STUB: ColorSyncMatrixGetTypeID called");
    return NULL;
}

void* ColorSyncNxMLUTGetFunction(void)
{
    if (verbose) puts("STUB: ColorSyncNxMLUTGetFunction called");
    return NULL;
}

void* ColorSyncNxMLUTGetOptions(void)
{
    if (verbose) puts("STUB: ColorSyncNxMLUTGetOptions called");
    return NULL;
}

void* ColorSyncNxMLUTGetProperties(void)
{
    if (verbose) puts("STUB: ColorSyncNxMLUTGetProperties called");
    return NULL;
}

void* ColorSyncNxMLUTGetRange(void)
{
    if (verbose) puts("STUB: ColorSyncNxMLUTGetRange called");
    return NULL;
}

void* ColorSyncNxMLUTGetTypeID(void)
{
    if (verbose) puts("STUB: ColorSyncNxMLUTGetTypeID called");
    return NULL;
}

void* ColorSyncProfileCopyASCIIDescriptionString(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCopyASCIIDescriptionString called");
    return NULL;
}

void* ColorSyncProfileCopyLocalizedDescriptionString(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCopyLocalizedDescriptionString called");
    return NULL;
}

void* ColorSyncProfileCopyLocalizedStringDictionary(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCopyLocalizedStringDictionary called");
    return NULL;
}

void* ColorSyncProfileCreateDeviceProfile(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCreateDeviceProfile called");
    return NULL;
}

void* ColorSyncProfileCreateDisplayTransferTablesFromVCGT(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCreateDisplayTransferTablesFromVCGT called");
    return NULL;
}

void* ColorSyncProfileCreateLink(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCreateLink called");
    return NULL;
}

void* ColorSyncProfileCreateMutable(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCreateMutable called");
    return NULL;
}

void* ColorSyncProfileCreateSanitizedCopy(void)
{
    if (verbose) puts("STUB: ColorSyncProfileCreateSanitizedCopy called");
    return NULL;
}

static pthread_mutex_t displayProfilesLock = PTHREAD_MUTEX_INITIALIZER;
static CFMutableDictionaryRef displayProfiles;

static CFNumberRef displayKey(uint32_t display)
{
    int64_t key = display;
    return CFNumberCreate(NULL, kCFNumberSInt64Type, &key);
}

bool _ColorSyncSetDisplayProfile(uint32_t display, ColorSyncProfileRef profile)
{
    if (!display || (profile && CFGetTypeID(profile) != ColorSyncProfileGetTypeID()))
        return false;
    CFNumberRef key = displayKey(display);
    if (!key)
        return false;
    pthread_mutex_lock(&displayProfilesLock);
    if (!displayProfiles && profile)
        displayProfiles = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    bool result = !profile || displayProfiles != NULL;
    if (displayProfiles) {
        if (profile)
            CFDictionarySetValue(displayProfiles, key, profile);
        else
            CFDictionaryRemoveValue(displayProfiles, key);
    }
    pthread_mutex_unlock(&displayProfilesLock);
    CFRelease(key);
    return result;
}

ColorSyncProfileRef ColorSyncProfileCreateWithDisplayID(uint32_t display)
{
    CFUUIDRef uuid = CGDisplayCreateUUIDFromDisplayID(display);
    if (!uuid)
        return NULL;
    display = CGDisplayGetDisplayIDFromUUID(uuid);
    CFRelease(uuid);
    if (!display)
        return NULL;
    CFNumberRef key = displayKey(display);
    ColorSyncProfileRef profile = NULL;
    if (key) {
        pthread_mutex_lock(&displayProfilesLock);
        if (displayProfiles) {
            profile = (ColorSyncProfileRef) CFDictionaryGetValue(displayProfiles, key);
            if (profile)
                CFRetain(profile);
        }
        pthread_mutex_unlock(&displayProfilesLock);
        CFRelease(key);
    }
    if (profile)
        return profile;
    // The Quartz display backend supplies an ICC backing when one is available.
    CFTypeRef (*copySpace)(uint32_t) = coreGraphicsSymbol("CGDisplayCopyColorSpace");
    CFDataRef (*copyICC)(CFTypeRef) = coreGraphicsSymbol("CGColorSpaceCopyICCData");
    CFTypeRef space = copySpace && copyICC ? copySpace(display) : NULL;
    if (space) {
        CFDataRef data = copyICC(space);
        if (data) {
            profile = ColorSyncProfileCreate(data, NULL);
            CFRelease(data);
        }
        CFRelease(space);
    }
    return profile;
}

void* ColorSyncProfileEstimateGamma(void)
{
    if (verbose) puts("STUB: ColorSyncProfileEstimateGamma called");
    return NULL;
}

void* ColorSyncProfileEstimateGammaWithDisplayID(void)
{
    if (verbose) puts("STUB: ColorSyncProfileEstimateGammaWithDisplayID called");
    return NULL;
}

void* ColorSyncProfileFromCMProfile(void)
{
    if (verbose) puts("STUB: ColorSyncProfileFromCMProfile called");
    return NULL;
}

void* ColorSyncProfileGetData(void)
{
    if (verbose) puts("STUB: ColorSyncProfileGetData called");
    return NULL;
}

void* ColorSyncProfileGetDisplayTransferFormulaFromVCGT(void)
{
    if (verbose) puts("STUB: ColorSyncProfileGetDisplayTransferFormulaFromVCGT called");
    return NULL;
}

void* ColorSyncProfileInstall(void)
{
    if (verbose) puts("STUB: ColorSyncProfileInstall called");
    return NULL;
}

void* ColorSyncProfileIsWideGamut(void)
{
    if (verbose) puts("STUB: ColorSyncProfileIsWideGamut called");
    return NULL;
}

void* ColorSyncProfileProducesMatrixTransform(void)
{
    if (verbose) puts("STUB: ColorSyncProfileProducesMatrixTransform called");
    return NULL;
}

void* ColorSyncProfileRemoveTag(void)
{
    if (verbose) puts("STUB: ColorSyncProfileRemoveTag called");
    return NULL;
}

void* ColorSyncProfileSetDescriptionTag(void)
{
    if (verbose) puts("STUB: ColorSyncProfileSetDescriptionTag called");
    return NULL;
}

void* ColorSyncProfileSetLocalizedStringDictionary(void)
{
    if (verbose) puts("STUB: ColorSyncProfileSetLocalizedStringDictionary called");
    return NULL;
}

void* ColorSyncProfileSetParametricTRCTag(void)
{
    if (verbose) puts("STUB: ColorSyncProfileSetParametricTRCTag called");
    return NULL;
}

void* ColorSyncProfileSetTag(void)
{
    if (verbose) puts("STUB: ColorSyncProfileSetTag called");
    return NULL;
}

void* ColorSyncProfileStreamPS2Definition(void)
{
    if (verbose) puts("STUB: ColorSyncProfileStreamPS2Definition called");
    return NULL;
}

void* ColorSyncProfileUninstall(void)
{
    if (verbose) puts("STUB: ColorSyncProfileUninstall called");
    return NULL;
}

void* ColorSyncProfileVerify(void)
{
    if (verbose) puts("STUB: ColorSyncProfileVerify called");
    return NULL;
}

void* ColorSyncProfileWriteToFile(void)
{
    if (verbose) puts("STUB: ColorSyncProfileWriteToFile called");
    return NULL;
}

void* ColorSyncPureGammaOriginalTRC(void)
{
    if (verbose) puts("STUB: ColorSyncPureGammaOriginalTRC called");
    return NULL;
}

void* ColorSyncSwapProfileHeader(void)
{
    if (verbose) puts("STUB: ColorSyncSwapProfileHeader called");
    return NULL;
}

void* ColorSyncTRCGetFunction(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetFunction called");
    return NULL;
}

void* ColorSyncTRCGetGammaID(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetGammaID called");
    return NULL;
}

void* ColorSyncTRCGetLuminanceScale(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetLuminanceScale called");
    return NULL;
}

void* ColorSyncTRCGetOptions(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetOptions called");
    return NULL;
}

void* ColorSyncTRCGetProperties(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetProperties called");
    return NULL;
}

void* ColorSyncTRCGetRange(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetRange called");
    return NULL;
}

void* ColorSyncTRCGetTypeID(void)
{
    if (verbose) puts("STUB: ColorSyncTRCGetTypeID called");
    return NULL;
}

void* ColorSyncTransformConvert(void)
{
    if (verbose) puts("STUB: ColorSyncTransformConvert called");
    return NULL;
}

void* ColorSyncTransformCopyProperty(void)
{
    if (verbose) puts("STUB: ColorSyncTransformCopyProperty called");
    return NULL;
}

void* ColorSyncTransformCreate(void)
{
    if (verbose) puts("STUB: ColorSyncTransformCreate called");
    return NULL;
}

void* ColorSyncTransformCreateWithName(void)
{
    if (verbose) puts("STUB: ColorSyncTransformCreateWithName called");
    return NULL;
}

void* ColorSyncTransformGetTypeID(void)
{
    if (verbose) puts("STUB: ColorSyncTransformGetTypeID called");
    return NULL;
}

void* ColorSyncTransformIterate(void)
{
    if (verbose) puts("STUB: ColorSyncTransformIterate called");
    return NULL;
}

void* ColorSyncTransformSetProperty(void)
{
    if (verbose) puts("STUB: ColorSyncTransformSetProperty called");
    return NULL;
}

void* ColorSyncVerifyAdobeRGBData(void)
{
    if (verbose) puts("STUB: ColorSyncVerifyAdobeRGBData called");
    return NULL;
}

void* ColorSyncVerifyDisplayP3Data(void)
{
    if (verbose) puts("STUB: ColorSyncVerifyDisplayP3Data called");
    return NULL;
}

void* ColorSyncVerifyGenericGrayGamma2_2Data(void)
{
    if (verbose) puts("STUB: ColorSyncVerifyGenericGrayGamma2_2Data called");
    return NULL;
}

void* ColorSyncVerifyGenericLabData(void)
{
    if (verbose) puts("STUB: ColorSyncVerifyGenericLabData called");
    return NULL;
}

void* ColorSyncVerifySRGBData(void)
{
    if (verbose) puts("STUB: ColorSyncVerifySRGBData called");
    return NULL;
}

// stubs with fixed-up declarations

CFUUIDRef ColorSyncCreateUUIDFromUInt32(unsigned int uuid) {
    if (verbose) puts("STUB: ColorSyncCreateUUIDFromUInt32 called");
    return NULL;
};

bool ColorSyncRegisterDevice(CFStringRef class, CFUUIDRef uuid, CFDictionaryRef info) {
    if (verbose) puts("STUB: ColorSyncRegisterDevice called");
    return 0;
};

bool ColorSyncUnregisterDevice(CFStringRef class, CFUUIDRef uuid) {
    if (verbose) puts("STUB: ColorSyncUnregisterDevice called");
    return 0;
};

// Device-info dictionary keys and device classes.
// Keys do not carry the "ColorSync" prefix; device classes are classic four-character OSType codes.
CFStringRef kColorSyncDeviceProfileURL       = CFSTR("DeviceProfileURL");
CFStringRef kColorSyncDeviceModeDescriptions = CFSTR("DeviceModeDescriptions");
CFStringRef kColorSyncDeviceDefaultProfileID = CFSTR("DeviceDefaultProfileID");
CFStringRef kColorSyncDeviceDescriptions     = CFSTR("DeviceDescriptions");
CFStringRef kColorSyncFactoryProfiles        = CFSTR("FactoryProfiles");
CFStringRef kColorSyncDeviceUserScope        = CFSTR("DeviceUserScope");
CFStringRef kColorSyncDeviceHostScope        = CFSTR("DeviceHostScope");
CFStringRef kColorSyncPrinterDeviceClass     = CFSTR("prtr");

// Key of the per-mode custom-profile override map inside a device-info
// dictionary. Despite the name it is a key, not the map itself: the value it
// selects is a CFDictionary mapping a profile ID to a CFURL.
CFStringRef kColorSyncCustomProfiles         = CFSTR("CustomProfiles");

// Value, not a key: the ColorSync device class of a display, the classic
// four-character code.
CFStringRef kColorSyncDisplayDeviceClass     = CFSTR("mntr");

void* ColorSyncProfileCreateWithURLAndOptions(void)
{
    return NULL;
}

void* ColorSyncProfileCopyFlexGTCInfo(void)
{
    return NULL;
}

void* ColorSyncProfileCreateFlexGTCLookupData(void)
{
    return NULL;
}

CFStringRef kColorSyncGenericGrayProfile        = CFSTR("com.apple.ColorSync.GenericGray");
CFStringRef kColorSyncGenericRGBProfile         = CFSTR("com.apple.ColorSync.GenericRGB");
CFStringRef kColorSyncGenericGrayGamma22Profile = CFSTR("com.apple.ColorSync.GenericGrayGamma2.2");
CFStringRef kColorSyncGenericLabProfile         = CFSTR("com.apple.ColorSync.GenericLab");
CFStringRef kColorSyncGenericXYZProfile         = CFSTR("com.apple.ColorSync.GenericXYZ");
CFStringRef kColorSyncGenericCMYKProfile        = CFSTR("com.apple.ColorSync.GenericCMYK");
CFStringRef kColorSyncSRGBProfile               = CFSTR("com.apple.ColorSync.sRGB");
CFStringRef kColorSyncAdobeRGB1998Profile       = CFSTR("com.apple.ColorSync.AdobeRGB1998");
CFStringRef kColorSyncITUR2020Profile           = CFSTR("com.apple.ColorSync.ITUR2020");

CFStringRef kColorSyncProfileHeader      = CFSTR("com.apple.ColorSync.ProfileHeader");
CFStringRef kColorSyncProfileDescription = CFSTR("com.apple.ColorSync.ProfileDescription");
CFStringRef kColorSyncProfileURL         = CFSTR("com.apple.ColorSync.ProfileURL");
CFStringRef kColorSyncProfileMD5Digest   = CFSTR("com.apple.ColorSync.ProfileMD5Digest");

// Printed by a program run in a Darling guest that loaded Apple's ColorSync from the macOS 26.6.2 (25G83) shared
// cache; not checked on 27.0.1.
CFStringRef kColorSyncBadDescription         = CFSTR("This profile has a bad description tag");
CFStringRef kColorSyncMissingDescription     = CFSTR("This profile has no description tag");
CFStringRef kColorSyncDoNotValidateProfiles  = CFSTR("com.apple.ColorSync.DoNotValidateProfiles");

CFStringRef kColorSyncProfile                           = CFSTR("ColorSyncProfile");
CFStringRef kColorSyncRenderingIntent                   = CFSTR("ColorSyncRenderingIntent");
CFStringRef kColorSyncRenderingIntentUseProfileHeader   = CFSTR("ColorSyncRenderingIntentUseProfileHeader");
CFStringRef kColorSyncRenderingIntentPerceptual         = CFSTR("ColorSyncRenderingIntentPerceptual");
CFStringRef kColorSyncRenderingIntentRelative           = CFSTR("ColorSyncRenderingIntentRelative");
CFStringRef kColorSyncRenderingIntentSaturation         = CFSTR("ColorSyncRenderingIntentSaturation");
CFStringRef kColorSyncRenderingIntentAbsolute           = CFSTR("ColorSyncRenderingIntentAbsolute");
CFStringRef kColorSyncTransformTag                      = CFSTR("ColorSyncTransformTag");
CFStringRef kColorSyncTransformDeviceToPCS              = CFSTR("ColorSyncTransformDeviceToPCS");
CFStringRef kColorSyncTransformPCSToPCS                 = CFSTR("ColorSyncTransformPCSToPCS");
CFStringRef kColorSyncTransformPCSToDevice              = CFSTR("ColorSyncTransformPCSToDevice");
CFStringRef kColorSyncTransformGamutCheck               = CFSTR("ColorSyncTransformGamutCheck");
CFStringRef kColorSyncTransformSimplifiedConversionData = CFSTR("com.apple.cmm.SimplifiedConversion");
CFStringRef kColorSyncConversion3DLut                   = CFSTR("com.apple.cmm.3D-LUT");
CFStringRef kColorSyncConversionGridPoints              = CFSTR("com.apple.cmm.GridPointCount");
CFStringRef kColorSyncBlackPointCompensation            = CFSTR("ColorSyncBlackPointCompensation");
CFStringRef kColorSyncExtendedRange                     = CFSTR("com.apple.cmm.ExtendedRange");
CFStringRef kColorSyncDoNotSubstituteProfiles           = CFSTR("com.apple.ColorSync.DoNotSubstituteProfiles");
CFStringRef kColorSyncWaitForCacheReply                 = CFSTR("com.apple.ColorSync.WaitForCacheReply");
CFStringRef kColorSyncGainMapBaselineHeadroom           = CFSTR("com.apple.ColorSync.GainMapBaselineHeadroom");
CFStringRef kColorSyncMonoGainMapParams                 = CFSTR("com.apple.ColorSync.MonoGainMapParams");

// Values observed on macOS (Mac probe; see the commit message).
CFStringRef kColorSyncACESCGLinearProfile                 = CFSTR("com.apple.ColorSync.ACESCGLinear");
CFStringRef kColorSyncBestQuality                         = CFSTR("ColorSyncBestQuality");
CFStringRef kColorSyncCameraDeviceClass                   = CFSTR("cmra");
CFStringRef kColorSyncConversion1DLut                     = CFSTR("com.apple.cmm.1D-LUT");
CFStringRef kColorSyncConversionBPC                       = CFSTR("com.apple.cmm.BPC");
CFStringRef kColorSyncConversionChannelID                 = CFSTR("com.apple.cmm.ChannelID");
CFStringRef kColorSyncConversionInpChan                   = CFSTR("com.apple.cmm.InputChannels");
CFStringRef kColorSyncConversionMatrix                    = CFSTR("com.apple.cmm.Matrix");
CFStringRef kColorSyncConversionNDLut                     = CFSTR("com.apple.cmm.ND-LUT");
CFStringRef kColorSyncConversionOutChan                   = CFSTR("com.apple.cmm.OutputChannels");
CFStringRef kColorSyncConversionParamCurve0               = CFSTR("com.apple.cmm.ParamCurve0");
CFStringRef kColorSyncConversionParamCurve1               = CFSTR("com.apple.cmm.ParamCurve1");
CFStringRef kColorSyncConversionParamCurve2               = CFSTR("com.apple.cmm.ParamCurve2");
CFStringRef kColorSyncConversionParamCurve3               = CFSTR("com.apple.cmm.ParamCurve3");
CFStringRef kColorSyncConversionParamCurve4               = CFSTR("com.apple.cmm.ParamCurve4");
CFStringRef kColorSyncConvertQuality                      = CFSTR("ColorSyncConvertQuality");
CFStringRef kColorSyncConvertUseExtendedRange             = CFSTR("ColorSyncConvertUseExtendedRange");
CFStringRef kColorSyncDCIP3Profile                        = CFSTR("com.apple.ColorSync.DCIP3");
CFStringRef kColorSyncDeviceClass                         = CFSTR("DeviceClass");
CFStringRef kColorSyncDeviceDescription                   = CFSTR("DeviceDescription");
CFStringRef kColorSyncDeviceID                            = CFSTR("DeviceID");
CFStringRef kColorSyncDeviceModeDescription               = CFSTR("DeviceModeDescription");
CFStringRef kColorSyncDeviceProfileID                     = CFSTR("DeviceProfileID");
CFStringRef kColorSyncDeviceProfileIsCurrent              = CFSTR("DeviceProfileIsCurrent");
CFStringRef kColorSyncDeviceProfileIsDefault              = CFSTR("DeviceProfileIsDefault");
CFStringRef kColorSyncDeviceProfileIsFactory              = CFSTR("DeviceProfileIsFactory");
CFStringRef kColorSyncDeviceProfilesNotification          = CFSTR("com.apple.ColorSync.DeviceProfilesNotification");
CFStringRef kColorSyncDeviceRegisteredNotification        = CFSTR("com.apple.ColorSync.DeviceRegisteredNotification");
CFStringRef kColorSyncDeviceUnregisteredNotification      = CFSTR("com.apple.ColorSync.DeviceUnregisteredNotification");
CFStringRef kColorSyncDisplayDeviceProfilesNotification   = CFSTR("com.apple.ColorSync.DisplayProfileNotification");
CFStringRef kColorSyncDisplayP3Profile                    = CFSTR("com.apple.ColorSync.DisplayP3");
CFStringRef kColorSyncDraftQuality                        = CFSTR("ColorSyncDraftQuality");
CFStringRef kColorSyncFixedPointRange                     = CFSTR("com.apple.cmm.FixedPointRange");
CFStringRef kColorSyncHDRDerivative                       = CFSTR("com.apple.cmm.HDRDerivative");
CFStringRef kColorSyncHLGDerivative                       = CFSTR("com.apple.cmm.HLGDerivative");
CFStringRef kColorSyncITUR709Profile                      = CFSTR("com.apple.ColorSync.ITUR709");
CFStringRef kColorSyncNormalQuality                       = CFSTR("ColorSyncNormalQuality");
CFStringRef kColorSyncPQDerivative                        = CFSTR("com.apple.cmm.PQDerivative");
CFStringRef kColorSyncPreferredCMM                        = CFSTR("ColorSyncPreferredCMM");
CFStringRef kColorSyncProfileCacheSeed                    = CFSTR("com.apple.ColorSync.ProfileCacheSeed");
CFStringRef kColorSyncProfileClass                        = CFSTR("com.apple.ColorSync.ProfileClass");
CFStringRef kColorSyncProfileColorSpace                   = CFSTR("com.apple.ColorSync.ProfileColorSpace");
CFStringRef kColorSyncProfileComputerDomain               = CFSTR("com.apple.ColorSync.ProfileDomain.Computer");
CFStringRef kColorSyncProfileHostScope                    = CFSTR("ProfileHostScope");
CFStringRef kColorSyncProfileIsValid                      = CFSTR("com.apple.ColorSync.ProfileIsValid");
CFStringRef kColorSyncProfilePCS                          = CFSTR("com.apple.ColorSync.PCS");
CFStringRef kColorSyncProfileRepositoryChangeNotification = CFSTR("com.apple.ColorSync.ProfileRepositoryChangeNotification");
CFStringRef kColorSyncProfileUserDomain                   = CFSTR("com.apple.ColorSync.ProfileDomain.User");
CFStringRef kColorSyncProfileUserScope                    = CFSTR("ProfileUserScope");
CFStringRef kColorSyncROMMRGBProfile                      = CFSTR("com.apple.ColorSync.ROMMRGB");
CFStringRef kColorSyncRegistrationUpdateWindowServer      = CFSTR("com.apple.ColorSync.kColorSyncRegistrationUpdateWindowServer");
CFStringRef kColorSyncScannerDeviceClass                  = CFSTR("scnr");
CFStringRef kColorSyncSigAToB0Tag                         = CFSTR("A2B0");
CFStringRef kColorSyncSigAToB1Tag                         = CFSTR("A2B1");
CFStringRef kColorSyncSigAToB2Tag                         = CFSTR("A2B2");
CFStringRef kColorSyncSigAbstractClass                    = CFSTR("abst");
CFStringRef kColorSyncSigBToA0Tag                         = CFSTR("B2A0");
CFStringRef kColorSyncSigBToA1Tag                         = CFSTR("B2A1");
CFStringRef kColorSyncSigBToA2Tag                         = CFSTR("B2A2");
CFStringRef kColorSyncSigBlueColorantTag                  = CFSTR("bXYZ");
CFStringRef kColorSyncSigBlueTRCTag                       = CFSTR("bTRC");
CFStringRef kColorSyncSigCmykData                         = CFSTR("CMYK");
CFStringRef kColorSyncSigColorSpaceClass                  = CFSTR("spac");
CFStringRef kColorSyncSigCopyrightTag                     = CFSTR("cprt");
CFStringRef kColorSyncSigDeviceMfgDescTag                 = CFSTR("dmnd");
CFStringRef kColorSyncSigDeviceModelDescTag               = CFSTR("dmdd");
CFStringRef kColorSyncSigDisplayClass                     = CFSTR("mntr");
CFStringRef kColorSyncSigGamutTag                         = CFSTR("gamt");
CFStringRef kColorSyncSigGrayData                         = CFSTR("GRAY");
CFStringRef kColorSyncSigGrayTRCTag                       = CFSTR("kTRC");
CFStringRef kColorSyncSigGreenColorantTag                 = CFSTR("gXYZ");
CFStringRef kColorSyncSigGreenTRCTag                      = CFSTR("gTRC");
CFStringRef kColorSyncSigInputClass                       = CFSTR("scnr");
CFStringRef kColorSyncSigLabData                          = CFSTR("Lab ");
CFStringRef kColorSyncSigLinkClass                        = CFSTR("link");
CFStringRef kColorSyncSigMediaBlackPointTag               = CFSTR("bkpt");
CFStringRef kColorSyncSigMediaWhitePointTag               = CFSTR("wtpt");
CFStringRef kColorSyncSigNamedColor2Tag                   = CFSTR("ncl2");
CFStringRef kColorSyncSigNamedColorClass                  = CFSTR("nmcl");
CFStringRef kColorSyncSigOutputClass                      = CFSTR("prtr");
CFStringRef kColorSyncSigPreview0Tag                      = CFSTR("pre0");
CFStringRef kColorSyncSigPreview1Tag                      = CFSTR("pre1");
CFStringRef kColorSyncSigPreview2Tag                      = CFSTR("pre2");
CFStringRef kColorSyncSigProfileDescriptionTag            = CFSTR("desc");
CFStringRef kColorSyncSigProfileSequenceDescTag           = CFSTR("pseq");
CFStringRef kColorSyncSigRedColorantTag                   = CFSTR("rXYZ");
CFStringRef kColorSyncSigRedTRCTag                        = CFSTR("rTRC");
CFStringRef kColorSyncSigRgbData                          = CFSTR("RGB ");
CFStringRef kColorSyncSigTechnologyTag                    = CFSTR("tech");
CFStringRef kColorSyncSigViewingCondDescTag               = CFSTR("vued");
CFStringRef kColorSyncSigViewingConditionsTag             = CFSTR("view");
CFStringRef kColorSyncSigXYZData                          = CFSTR("XYZ ");
CFStringRef kColorSyncTransformCodeFragmentMD5            = CFSTR("com.apple.cmm.CodeFragmentMD5");
CFStringRef kColorSyncTransformCodeFragmentType           = CFSTR("com.apple.cmm.CodeFragmentType");
CFStringRef kColorSyncTransformCreator                    = CFSTR("ColorSyncTransformCreator");
CFStringRef kColorSyncTransformDeviceToDevice             = CFSTR("ColorSyncTransformDeviceToDevice");
CFStringRef kColorSyncTransformDstSpace                   = CFSTR("ColorSyncTransformDestinationSpace");
CFStringRef kColorSyncTransformFullConversionData         = CFSTR("com.apple.cmm.FullConversion");
CFStringRef kColorSyncTransformInfo                       = CFSTR("ColorSyncTransformInfo");
CFStringRef kColorSyncTransformParametricConversionData   = CFSTR("com.apple.cmm.ParametricConversion");
CFStringRef kColorSyncTransformProfileSequnce             = CFSTR("com.apple.cmm.ProfileSequnce");
CFStringRef kColorSyncTransformSrcSpace                   = CFSTR("ColorSyncTransformSourceSpace");
CFStringRef kColorSyncTransformUseITU709OETF              = CFSTR("com.apple.cmm.TransformUseITU709OETF");
CFStringRef kColorSyncWebSafeColorsProfile                = CFSTR("com.apple.ColorSync.WebSafeColors");
// Private transfer-function option key. GUESS: self-named CFString, not observed on macOS;
// nothing in Darling reads it yet.
CFStringRef kColorSyncUseBT1886ForCoreVideoGamma          = CFSTR("ColorSyncUseBT1886ForCoreVideoGamma");
