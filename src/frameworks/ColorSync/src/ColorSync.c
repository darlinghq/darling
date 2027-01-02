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
#include <dlfcn.h>
#include <stdint.h>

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

uint32_t ColorSyncAPIVersion(void)
{
    // Public API version observed on macOS 27.3.
    return 0x1b000000;
}

// Private compatibility exports with no verified public contract.
void* CMProfileFromColorSyncProfile(void)
{
    return NULL;
}

void* ColorSyncCodeFragmentGetMD5(void)
{
    return NULL;
}

void* ColorSyncConvertDoubleXYZToD50(void)
{
    return NULL;
}

void* ColorSyncConvertXYZToXYZWithChromaticAdaptationMatrix(void)
{
    return NULL;
}

void* ColorSyncCreateCodeFragmentPriv(void)
{
    return NULL;
}

void* ColorSyncCreateGammaTablesFromVCGT(void)
{
    return NULL;
}

void* ColorSyncCreateInputPoppyProfile(void)
{
    return NULL;
}

void* ColorSyncCreateOutputPoppyProfile(void)
{
    return NULL;
}

void* ColorSyncCreateOutputPoppyProfileForRGBData(void)
{
    return NULL;
}

void* ColorSyncCreateSignatureFromFourCharCode(void)
{
    return NULL;
}

void* ColorSyncDataCanBeIgnoredOnSRGBDevice(void)
{
    return NULL;
}

void* ColorSyncDeviceCopyDeviceRegistrationInfo(void)
{
    return NULL;
}

void* ColorSyncDisplayServicesUpdateProfiles(void)
{
    return NULL;
}

void* ColorSyncGetAdaptationMtx(void)
{
    return NULL;
}

void* ColorSyncGetDisplayTransferFormulaFromVCGT(void)
{
    return NULL;
}

void* ColorSyncGetFourCharCodeFromSignature(void)
{
    return NULL;
}

void* ColorSyncGetMainDisplayID(void)
{
    return NULL;
}

void* ColorSyncGetUInt32FromUUID(void)
{
    return NULL;
}

void* ColorSyncMakeProfile(void)
{
    return NULL;
}

void* ColorSyncMatrixGetFunction(void)
{
    return NULL;
}

void* ColorSyncMatrixGetOptions(void)
{
    return NULL;
}

void* ColorSyncMatrixGetProperties(void)
{
    return NULL;
}

void* ColorSyncMatrixGetRange(void)
{
    return NULL;
}

void* ColorSyncMatrixGetTypeID(void)
{
    return NULL;
}

void* ColorSyncNxMLUTGetFunction(void)
{
    return NULL;
}

void* ColorSyncNxMLUTGetOptions(void)
{
    return NULL;
}

void* ColorSyncNxMLUTGetProperties(void)
{
    return NULL;
}

void* ColorSyncNxMLUTGetRange(void)
{
    return NULL;
}

void* ColorSyncNxMLUTGetTypeID(void)
{
    return NULL;
}

void* ColorSyncProfileCopyASCIIDescriptionString(void)
{
    return NULL;
}

void* ColorSyncProfileCopyLocalizedDescriptionString(void)
{
    return NULL;
}

void* ColorSyncProfileCopyLocalizedStringDictionary(void)
{
    return NULL;
}

void* ColorSyncProfileCreateSanitizedCopy(void)
{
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

void* ColorSyncProfileFromCMProfile(void)
{
    return NULL;
}

void* ColorSyncProfileGetData(void)
{
    return NULL;
}

void* ColorSyncProfileProducesMatrixTransform(void)
{
    return NULL;
}

void* ColorSyncProfileSetDescriptionTag(void)
{
    return NULL;
}

void* ColorSyncProfileSetLocalizedStringDictionary(void)
{
    return NULL;
}

void* ColorSyncProfileSetParametricTRCTag(void)
{
    return NULL;
}

void* ColorSyncProfileStreamPS2Definition(void)
{
    return NULL;
}

void* ColorSyncProfileWriteToFile(void)
{
    return NULL;
}

void* ColorSyncPureGammaOriginalTRC(void)
{
    return NULL;
}

void* ColorSyncSwapProfileHeader(void)
{
    return NULL;
}

void* ColorSyncTRCGetFunction(void)
{
    return NULL;
}

void* ColorSyncTRCGetGammaID(void)
{
    return NULL;
}

void* ColorSyncTRCGetLuminanceScale(void)
{
    return NULL;
}

void* ColorSyncTRCGetOptions(void)
{
    return NULL;
}

void* ColorSyncTRCGetProperties(void)
{
    return NULL;
}

void* ColorSyncTRCGetRange(void)
{
    return NULL;
}

void* ColorSyncTRCGetTypeID(void)
{
    return NULL;
}

void* ColorSyncTransformCreateWithName(void)
{
    return NULL;
}

void* ColorSyncTransformIterate(void)
{
    return NULL;
}

void* ColorSyncVerifyAdobeRGBData(void)
{
    return NULL;
}

void* ColorSyncVerifyDisplayP3Data(void)
{
    return NULL;
}

void* ColorSyncVerifyGenericGrayGamma2_2Data(void)
{
    return NULL;
}

void* ColorSyncVerifyGenericLabData(void)
{
    return NULL;
}

void* ColorSyncVerifySRGBData(void)
{
    return NULL;
}

// stubs with fixed-up declarations

CFUUIDRef ColorSyncCreateUUIDFromUInt32(unsigned int uuid)
{
    (void)uuid;
    return NULL;
}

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
