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


#ifndef _ColorSync_H_
#define _ColorSync_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

// ColorSyncDevice.h: the UUID of a display and the display of a UUID
CFUUIDRef CGDisplayCreateUUIDFromDisplayID(uint32_t displayID);
uint32_t CGDisplayGetDisplayIDFromUUID(CFUUIDRef uuid);
void* CMProfileFromColorSyncProfile(void);
void* ColorSyncCMMCopyCMMIdentifier(void);
void* ColorSyncCMMCopyLocalizedName(void);
void* ColorSyncCMMCreate(void);
void* ColorSyncCMMGetBundle(void);
void* ColorSyncCMMGetTypeID(void);
void* ColorSyncCodeFragmentGetMD5(void);
void* ColorSyncConvertDoubleXYZToD50(void);
void* ColorSyncConvertXYZToXYZWithChromaticAdaptationMatrix(void);
void* ColorSyncCreateCodeFragment(void);
void* ColorSyncCreateCodeFragmentPriv(void);
void* ColorSyncCreateGammaTablesFromVCGT(void);
void* ColorSyncCreateInputPoppyProfile(void);
void* ColorSyncCreateOutputPoppyProfile(void);
void* ColorSyncCreateOutputPoppyProfileForRGBData(void);
void* ColorSyncCreateSignatureFromFourCharCode(void);
void* ColorSyncDataCanBeIgnoredOnSRGBDevice(void);
void* ColorSyncDeviceCopyDeviceInfo(void);
void* ColorSyncDeviceCopyDeviceRegistrationInfo(void);
void* ColorSyncDeviceSetCustomProfiles(void);
void* ColorSyncDisplayServicesUpdateProfiles(void);
void* ColorSyncGetAdaptationMtx(void);
void* ColorSyncGetDisplayTransferFormulaFromVCGT(void);
void* ColorSyncGetFourCharCodeFromSignature(void);
void* ColorSyncGetMainDisplayID(void);
void* ColorSyncGetUInt32FromUUID(void);
void* ColorSyncIterateDeviceProfiles(void);
void* ColorSyncIterateInstalledCMMs(void);
void* ColorSyncMakeProfile(void);
void* ColorSyncMatrixGetFunction(void);
void* ColorSyncMatrixGetOptions(void);
void* ColorSyncMatrixGetProperties(void);
void* ColorSyncMatrixGetRange(void);
void* ColorSyncMatrixGetTypeID(void);
void* ColorSyncNxMLUTGetFunction(void);
void* ColorSyncNxMLUTGetOptions(void);
void* ColorSyncNxMLUTGetProperties(void);
void* ColorSyncNxMLUTGetRange(void);
void* ColorSyncNxMLUTGetTypeID(void);
void* ColorSyncProfileCopyASCIIDescriptionString(void);
void* ColorSyncProfileCopyLocalizedDescriptionString(void);
void* ColorSyncProfileCopyLocalizedStringDictionary(void);
void* ColorSyncProfileCreateDeviceProfile(void);
void* ColorSyncProfileCreateDisplayTransferTablesFromVCGT(void);
void* ColorSyncProfileCreateLink(void);
void* ColorSyncProfileCreateMutable(void);
void* ColorSyncProfileCreateSanitizedCopy(void);
void* ColorSyncProfileEstimateGamma(void);
void* ColorSyncProfileEstimateGammaWithDisplayID(void);
void* ColorSyncProfileFromCMProfile(void);
void* ColorSyncProfileGetData(void);
void* ColorSyncProfileGetDisplayTransferFormulaFromVCGT(void);
void* ColorSyncProfileInstall(void);
void* ColorSyncProfileIsWideGamut(void);
void* ColorSyncProfileProducesMatrixTransform(void);
void* ColorSyncProfileRemoveTag(void);
void* ColorSyncProfileSetDescriptionTag(void);
void* ColorSyncProfileSetLocalizedStringDictionary(void);
void* ColorSyncProfileSetParametricTRCTag(void);
void* ColorSyncProfileSetTag(void);
void* ColorSyncProfileStreamPS2Definition(void);
void* ColorSyncProfileUninstall(void);
void* ColorSyncProfileVerify(void);
void* ColorSyncProfileWriteToFile(void);
void* ColorSyncPureGammaOriginalTRC(void);
void* ColorSyncSwapProfileHeader(void);
void* ColorSyncTRCGetFunction(void);
void* ColorSyncTRCGetGammaID(void);
void* ColorSyncTRCGetLuminanceScale(void);
void* ColorSyncTRCGetOptions(void);
void* ColorSyncTRCGetProperties(void);
void* ColorSyncTRCGetRange(void);
void* ColorSyncTRCGetTypeID(void);
void* ColorSyncTransformConvert(void);
void* ColorSyncTransformCopyProperty(void);
void* ColorSyncTransformCreate(void);
void* ColorSyncTransformCreateWithName(void);
void* ColorSyncTransformGetTypeID(void);
void* ColorSyncTransformIterate(void);
void* ColorSyncTransformSetProperty(void);
void* ColorSyncVerifyAdobeRGBData(void);
void* ColorSyncVerifyDisplayP3Data(void);
void* ColorSyncVerifyGenericGrayGamma2_2Data(void);
void* ColorSyncVerifyGenericLabData(void);
void* ColorSyncVerifySRGBData(void);

// fixed-up declarations

// GUESS: the pages name ColorSyncProfileRef but not its struct tag or constness; this is a plain pointer to an
// opaque struct.
typedef struct __ColorSyncProfile* ColorSyncProfileRef;

// The public ColorSyncProfile.h of the MacOSX10.15 SDK (github.com/phracker/MacOSX-SDKs) declares the mutable reference
// as a pointer to the same struct as the profile reference, without the const: a mutable profile is a profile with a flag.
typedef struct __ColorSyncProfile* ColorSyncMutableProfileRef;

CFTypeID ColorSyncProfileGetTypeID(void);

// As the public ColorSyncProfile.h of the MacOSX10.15 SDK declares them (github.com/phracker/MacOSX-SDKs): the length is
// 16 and the digest type is an unnamed struct of that many bytes.
#define COLORSYNC_MD5_LENGTH 16

typedef struct {
	uint8_t digest[COLORSYNC_MD5_LENGTH];
} ColorSyncMD5;

ColorSyncMD5 ColorSyncProfileGetMD5(ColorSyncProfileRef prof);

ColorSyncProfileRef ColorSyncProfileCreate(CFDataRef data, CFErrorRef* error);
CFDataRef ColorSyncProfileCopyData(ColorSyncProfileRef prof, CFErrorRef* error);
ColorSyncProfileRef ColorSyncProfileCreateWithName(CFStringRef name);
bool ColorSyncProfileContainsTag(ColorSyncProfileRef prof, CFStringRef signature);
CFDataRef ColorSyncProfileCopyTag(ColorSyncProfileRef prof, CFStringRef signature);
CFStringRef ColorSyncProfileCopyDescriptionString(ColorSyncProfileRef prof);
CFArrayRef ColorSyncProfileCopyTagSignatures(ColorSyncProfileRef prof);
bool ColorSyncProfileIsMatrixBased(ColorSyncProfileRef prof);
ColorSyncProfileRef ColorSyncProfileCreateWithDisplayID(uint32_t displayID);
ColorSyncProfileRef ColorSyncProfileCreateWithURL(CFURLRef url, CFErrorRef* error);
CFURLRef ColorSyncProfileGetURL(ColorSyncProfileRef prof, CFErrorRef* error);
ColorSyncMutableProfileRef ColorSyncProfileCreateMutableCopy(ColorSyncProfileRef prof);
CFDataRef ColorSyncProfileCopyHeader(ColorSyncProfileRef prof);
void ColorSyncProfileSetHeader(ColorSyncMutableProfileRef prof, CFDataRef header);

// As declared in the public ColorSyncProfile.h of the MacOSX SDK: the callback gets a dictionary per profile and stops the
// iteration by returning false.
typedef bool (*ColorSyncProfileIterateCallback)(CFDictionaryRef profileInfo, void* userInfo);
void ColorSyncIterateInstalledProfiles(ColorSyncProfileIterateCallback callBack, uint32_t* seed, void* userInfo, CFErrorRef* error);
void ColorSyncIterateInstalledProfilesWithOptions(ColorSyncProfileIterateCallback callBack, uint32_t* seed, void* userInfo, CFDictionaryRef options, CFErrorRef* error);

CFUUIDRef ColorSyncCreateUUIDFromUInt32(unsigned int uuid);
bool ColorSyncRegisterDevice(CFStringRef deviceClass, CFUUIDRef uuid, CFDictionaryRef info);
bool ColorSyncUnregisterDevice(CFStringRef deviceClass, CFUUIDRef uuid);

extern CFStringRef kColorSyncDeviceProfileURL;
extern CFStringRef kColorSyncDeviceModeDescriptions;
extern CFStringRef kColorSyncDeviceDefaultProfileID;
extern CFStringRef kColorSyncDeviceDescriptions;
extern CFStringRef kColorSyncFactoryProfiles;
extern CFStringRef kColorSyncDeviceUserScope;
extern CFStringRef kColorSyncDeviceHostScope;
extern CFStringRef kColorSyncPrinterDeviceClass;
extern CFStringRef kColorSyncCustomProfiles;
extern CFStringRef kColorSyncDisplayDeviceClass;

void* ColorSyncProfileCreateWithURLAndOptions(void);
void* ColorSyncProfileCopyFlexGTCInfo(void);
void* ColorSyncProfileCreateFlexGTCLookupData(void);

extern CFStringRef kColorSyncGenericGrayProfile;
extern CFStringRef kColorSyncGenericRGBProfile;
extern CFStringRef kColorSyncGenericGrayGamma22Profile;
extern CFStringRef kColorSyncGenericLabProfile;
extern CFStringRef kColorSyncGenericXYZProfile;
extern CFStringRef kColorSyncGenericCMYKProfile;
extern CFStringRef kColorSyncSRGBProfile;
extern CFStringRef kColorSyncAdobeRGB1998Profile;
extern CFStringRef kColorSyncITUR2020Profile;

extern CFStringRef kColorSyncProfileHeader;
extern CFStringRef kColorSyncProfileDescription;
extern CFStringRef kColorSyncProfileURL;
extern CFStringRef kColorSyncProfileMD5Digest;

extern CFStringRef kColorSyncBadDescription;
extern CFStringRef kColorSyncMissingDescription;
extern CFStringRef kColorSyncDoNotValidateProfiles;

extern CFStringRef kColorSyncProfile;
extern CFStringRef kColorSyncRenderingIntent;
extern CFStringRef kColorSyncRenderingIntentUseProfileHeader;
extern CFStringRef kColorSyncRenderingIntentPerceptual;
extern CFStringRef kColorSyncRenderingIntentRelative;
extern CFStringRef kColorSyncRenderingIntentSaturation;
extern CFStringRef kColorSyncRenderingIntentAbsolute;
extern CFStringRef kColorSyncTransformTag;
extern CFStringRef kColorSyncTransformDeviceToPCS;
extern CFStringRef kColorSyncTransformPCSToPCS;
extern CFStringRef kColorSyncTransformPCSToDevice;
extern CFStringRef kColorSyncTransformGamutCheck;
extern CFStringRef kColorSyncTransformSimplifiedConversionData;
extern CFStringRef kColorSyncConversion3DLut;
extern CFStringRef kColorSyncConversionGridPoints;
extern CFStringRef kColorSyncBlackPointCompensation;
extern CFStringRef kColorSyncExtendedRange;
extern CFStringRef kColorSyncDoNotSubstituteProfiles;
extern CFStringRef kColorSyncWaitForCacheReply;
extern CFStringRef kColorSyncGainMapBaselineHeadroom;
extern CFStringRef kColorSyncMonoGainMapParams;

extern CFStringRef kColorSyncACESCGLinearProfile;
extern CFStringRef kColorSyncBestQuality;
extern CFStringRef kColorSyncCameraDeviceClass;
extern CFStringRef kColorSyncConversion1DLut;
extern CFStringRef kColorSyncConversionBPC;
extern CFStringRef kColorSyncConversionChannelID;
extern CFStringRef kColorSyncConversionInpChan;
extern CFStringRef kColorSyncConversionMatrix;
extern CFStringRef kColorSyncConversionNDLut;
extern CFStringRef kColorSyncConversionOutChan;
extern CFStringRef kColorSyncConversionParamCurve0;
extern CFStringRef kColorSyncConversionParamCurve1;
extern CFStringRef kColorSyncConversionParamCurve2;
extern CFStringRef kColorSyncConversionParamCurve3;
extern CFStringRef kColorSyncConversionParamCurve4;
extern CFStringRef kColorSyncConvertQuality;
extern CFStringRef kColorSyncConvertUseExtendedRange;
extern CFStringRef kColorSyncDCIP3Profile;
extern CFStringRef kColorSyncDeviceClass;
extern CFStringRef kColorSyncDeviceDescription;
extern CFStringRef kColorSyncDeviceID;
extern CFStringRef kColorSyncDeviceModeDescription;
extern CFStringRef kColorSyncDeviceProfileID;
extern CFStringRef kColorSyncDeviceProfileIsCurrent;
extern CFStringRef kColorSyncDeviceProfileIsDefault;
extern CFStringRef kColorSyncDeviceProfileIsFactory;
extern CFStringRef kColorSyncDeviceProfilesNotification;
extern CFStringRef kColorSyncDeviceRegisteredNotification;
extern CFStringRef kColorSyncDeviceUnregisteredNotification;
extern CFStringRef kColorSyncDisplayDeviceProfilesNotification;
extern CFStringRef kColorSyncDisplayP3Profile;
extern CFStringRef kColorSyncDraftQuality;
extern CFStringRef kColorSyncFixedPointRange;
extern CFStringRef kColorSyncHDRDerivative;
extern CFStringRef kColorSyncHLGDerivative;
extern CFStringRef kColorSyncITUR709Profile;
extern CFStringRef kColorSyncNormalQuality;
extern CFStringRef kColorSyncPQDerivative;
extern CFStringRef kColorSyncPreferredCMM;
extern CFStringRef kColorSyncProfileCacheSeed;
extern CFStringRef kColorSyncProfileClass;
extern CFStringRef kColorSyncProfileColorSpace;
extern CFStringRef kColorSyncProfileComputerDomain;
extern CFStringRef kColorSyncProfileHostScope;
extern CFStringRef kColorSyncProfileIsValid;
extern CFStringRef kColorSyncProfilePCS;
extern CFStringRef kColorSyncProfileRepositoryChangeNotification;
extern CFStringRef kColorSyncProfileUserDomain;
extern CFStringRef kColorSyncProfileUserScope;
extern CFStringRef kColorSyncROMMRGBProfile;
extern CFStringRef kColorSyncRegistrationUpdateWindowServer;
extern CFStringRef kColorSyncScannerDeviceClass;
extern CFStringRef kColorSyncSigAToB0Tag;
extern CFStringRef kColorSyncSigAToB1Tag;
extern CFStringRef kColorSyncSigAToB2Tag;
extern CFStringRef kColorSyncSigAbstractClass;
extern CFStringRef kColorSyncSigBToA0Tag;
extern CFStringRef kColorSyncSigBToA1Tag;
extern CFStringRef kColorSyncSigBToA2Tag;
extern CFStringRef kColorSyncSigBlueColorantTag;
extern CFStringRef kColorSyncSigBlueTRCTag;
extern CFStringRef kColorSyncSigCmykData;
extern CFStringRef kColorSyncSigColorSpaceClass;
extern CFStringRef kColorSyncSigCopyrightTag;
extern CFStringRef kColorSyncSigDeviceMfgDescTag;
extern CFStringRef kColorSyncSigDeviceModelDescTag;
extern CFStringRef kColorSyncSigDisplayClass;
extern CFStringRef kColorSyncSigGamutTag;
extern CFStringRef kColorSyncSigGrayData;
extern CFStringRef kColorSyncSigGrayTRCTag;
extern CFStringRef kColorSyncSigGreenColorantTag;
extern CFStringRef kColorSyncSigGreenTRCTag;
extern CFStringRef kColorSyncSigInputClass;
extern CFStringRef kColorSyncSigLabData;
extern CFStringRef kColorSyncSigLinkClass;
extern CFStringRef kColorSyncSigMediaBlackPointTag;
extern CFStringRef kColorSyncSigMediaWhitePointTag;
extern CFStringRef kColorSyncSigNamedColor2Tag;
extern CFStringRef kColorSyncSigNamedColorClass;
extern CFStringRef kColorSyncSigOutputClass;
extern CFStringRef kColorSyncSigPreview0Tag;
extern CFStringRef kColorSyncSigPreview1Tag;
extern CFStringRef kColorSyncSigPreview2Tag;
extern CFStringRef kColorSyncSigProfileDescriptionTag;
extern CFStringRef kColorSyncSigProfileSequenceDescTag;
extern CFStringRef kColorSyncSigRedColorantTag;
extern CFStringRef kColorSyncSigRedTRCTag;
extern CFStringRef kColorSyncSigRgbData;
extern CFStringRef kColorSyncSigTechnologyTag;
extern CFStringRef kColorSyncSigViewingCondDescTag;
extern CFStringRef kColorSyncSigViewingConditionsTag;
extern CFStringRef kColorSyncSigXYZData;
extern CFStringRef kColorSyncTransformCodeFragmentMD5;
extern CFStringRef kColorSyncTransformCodeFragmentType;
extern CFStringRef kColorSyncTransformCreator;
extern CFStringRef kColorSyncTransformDeviceToDevice;
extern CFStringRef kColorSyncTransformDstSpace;
extern CFStringRef kColorSyncTransformFullConversionData;
extern CFStringRef kColorSyncTransformInfo;
extern CFStringRef kColorSyncTransformParametricConversionData;
extern CFStringRef kColorSyncTransformProfileSequnce;
extern CFStringRef kColorSyncTransformSrcSpace;
extern CFStringRef kColorSyncTransformUseITU709OETF;
extern CFStringRef kColorSyncWebSafeColorsProfile;

#ifdef __cplusplus
};
#endif

#endif
