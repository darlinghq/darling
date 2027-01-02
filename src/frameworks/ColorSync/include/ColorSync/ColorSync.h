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

#if defined(__clang__)
#define CS_NULLABLE _Nullable
#define CS_NONNULL _Nonnull
#else
#define CS_NULLABLE
#define CS_NONNULL
#endif

// ColorSyncDevice.h: the UUID of a display and the display of a UUID
CFUUIDRef CS_NULLABLE CGDisplayCreateUUIDFromDisplayID(uint32_t displayID);
uint32_t CGDisplayGetDisplayIDFromUUID(CFUUIDRef CS_NONNULL uuid);

typedef struct __ColorSyncProfile* ColorSyncProfileRef;
typedef struct __ColorSyncProfile* ColorSyncMutableProfileRef;
typedef struct __ColorSyncTransform* ColorSyncTransformRef;
typedef struct __ColorSyncCMM* ColorSyncCMMRef;

typedef bool (*ColorSyncCMMIterateCallback)(ColorSyncCMMRef CS_NONNULL cmm, void* CS_NULLABLE userInfo);
typedef bool (*ColorSyncDeviceProfileIterateCallback)(CFDictionaryRef CS_NONNULL profileInfo, void* CS_NULLABLE userInfo);
typedef bool (*ColorSyncProfileIterateCallback)(CFDictionaryRef CS_NONNULL profileInfo, void* CS_NULLABLE userInfo);

#define COLORSYNC_MD5_LENGTH 16
typedef struct {
	uint8_t digest[COLORSYNC_MD5_LENGTH];
} ColorSyncMD5;

typedef uint32_t ColorSyncDataDepth;
enum {
	kColorSync1BitGamut = 1,
	kColorSync8BitInteger = 2,
	kColorSync16BitInteger = 3,
	kColorSync16BitFloat = 4,
	kColorSync32BitInteger = 5,
	kColorSync32BitFloat = 7,
	kColorSync10BitInteger = 8
};

typedef uint32_t ColorSyncDataLayout;
enum {
	kColorSyncAlphaNone = 0,
	kColorSyncAlphaPremultipliedLast = 1,
	kColorSyncAlphaPremultipliedFirst = 2,
	kColorSyncAlphaLast = 3,
	kColorSyncAlphaFirst = 4,
	kColorSyncAlphaNoneSkipLast = 5,
	kColorSyncAlphaNoneSkipFirst = 6,
	kColorSyncAlphaInfoMask = 0x1f,
	kColorSyncByteOrderDefault = 0,
	kColorSyncByteOrder16Little = 1 << 12,
	kColorSyncByteOrder32Little = 2 << 12,
	kColorSyncByteOrder16Big = 3 << 12,
	kColorSyncByteOrder32Big = 4 << 12,
	kColorSyncByteOrderMask = 7 << 12
};

uint32_t ColorSyncAPIVersion(void);
CFStringRef CS_NULLABLE ColorSyncCMMCopyCMMIdentifier(ColorSyncCMMRef CS_NONNULL cmm);
CFStringRef CS_NULLABLE ColorSyncCMMCopyLocalizedName(ColorSyncCMMRef CS_NONNULL cmm);
ColorSyncCMMRef CS_NULLABLE ColorSyncCMMCreate(CFBundleRef CS_NONNULL cmmBundle);
CFBundleRef CS_NULLABLE ColorSyncCMMGetBundle(ColorSyncCMMRef CS_NONNULL cmm);
CFTypeID ColorSyncCMMGetTypeID(void);

CFTypeRef CS_NONNULL ColorSyncCreateCodeFragment(CFArrayRef CS_NONNULL operations,
	CFDictionaryRef CS_NONNULL options);
CFDictionaryRef CS_NULLABLE ColorSyncDeviceCopyDeviceInfo(CFStringRef CS_NONNULL deviceClass,
	CFUUIDRef CS_NONNULL deviceID);
bool ColorSyncDeviceSetCustomProfiles(CFStringRef CS_NONNULL deviceClass, CFUUIDRef CS_NONNULL deviceID,
	CFDictionaryRef CS_NONNULL profileInfo);

void ColorSyncIterateDeviceProfiles(ColorSyncDeviceProfileIterateCallback CS_NONNULL callback,
	void * CS_NULLABLE userInfo);
void ColorSyncIterateInstalledCMMs(ColorSyncCMMIterateCallback CS_NONNULL callback, void * CS_NULLABLE userInfo);
void ColorSyncIterateInstalledProfiles(ColorSyncProfileIterateCallback CS_NULLABLE callBack,
	uint32_t * CS_NULLABLE seed, void * CS_NULLABLE userInfo, CFErrorRef CS_NULLABLE * CS_NULLABLE error);
void ColorSyncIterateInstalledProfilesWithOptions(ColorSyncProfileIterateCallback CS_NULLABLE callBack,
	uint32_t * CS_NULLABLE seed, void * CS_NULLABLE userInfo, CFDictionaryRef CS_NULLABLE options,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);

bool ColorSyncProfileContainsHeadroomAdaptiveGainCurve(ColorSyncProfileRef CS_NONNULL prof);
bool ColorSyncProfileContainsTag(ColorSyncProfileRef CS_NONNULL prof, CFStringRef CS_NONNULL signature);
CFDataRef CS_NONNULL ColorSyncProfileCopyData(ColorSyncProfileRef CS_NONNULL prof,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);
CFStringRef CS_NULLABLE ColorSyncProfileCopyDescriptionString(ColorSyncProfileRef CS_NONNULL prof);
CFDataRef CS_NONNULL ColorSyncProfileCopyHeader(ColorSyncProfileRef CS_NONNULL prof);
CFDictionaryRef CS_NULLABLE ColorSyncProfileCopyHeadroomAdaptiveGainCurveInfoDictionary(ColorSyncProfileRef CS_NONNULL prof);
CFDataRef CS_NULLABLE ColorSyncProfileCopyHeadroomAdaptiveGainCurveMetadata(ColorSyncProfileRef CS_NONNULL prof);
CFDataRef CS_NULLABLE ColorSyncProfileCopyTag(ColorSyncProfileRef CS_NONNULL prof,
	CFStringRef CS_NONNULL signature);
CFArrayRef CS_NULLABLE ColorSyncProfileCopyTagSignatures(ColorSyncProfileRef CS_NONNULL prof);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreate(CFDataRef CS_NONNULL data,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateCopyWithHeadroomAdaptiveGainCurveInfoDictionary(ColorSyncProfileRef CS_NONNULL prof,
	CFDictionaryRef CS_NONNULL info);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateCopyWithHeadroomAdaptiveGainCurveMetadata(ColorSyncProfileRef CS_NONNULL prof,
	CFDataRef CS_NONNULL metadata, CFDictionaryRef CS_NULLABLE options);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateDeviceProfile(CFStringRef CS_NONNULL deviceClass,
	CFUUIDRef CS_NONNULL deviceID, CFTypeRef CS_NONNULL profileID);
CFDataRef CS_NULLABLE ColorSyncProfileCreateDisplayTransferTablesFromVCGT(ColorSyncProfileRef CS_NONNULL prof,
	size_t * CS_NONNULL nSamples);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateLink(CFArrayRef CS_NONNULL profileInfo,
	CFDictionaryRef CS_NULLABLE options);
ColorSyncMutableProfileRef CS_NULLABLE ColorSyncProfileCreateMutable(void);
ColorSyncMutableProfileRef CS_NULLABLE ColorSyncProfileCreateMutableCopy(ColorSyncProfileRef CS_NONNULL prof);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateWithDisplayID(uint32_t displayID);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateWithName(CFStringRef CS_NONNULL name);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateWithURL(CFURLRef CS_NONNULL url,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);
ColorSyncProfileRef CS_NULLABLE ColorSyncProfileCreateWithURLAndOptions(CFURLRef CS_NONNULL url,
	CFDictionaryRef CS_NULLABLE options, CFErrorRef CS_NULLABLE * CS_NULLABLE error);
float ColorSyncProfileEstimateGamma(ColorSyncProfileRef CS_NONNULL prof,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);
float ColorSyncProfileEstimateGammaWithDisplayID(const int32_t displayID,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);
bool ColorSyncProfileGetDisplayTransferFormulaFromVCGT(ColorSyncProfileRef CS_NONNULL prof,
	float * CS_NONNULL redMin, float * CS_NONNULL redMax, float * CS_NONNULL redGamma, float * CS_NONNULL greenMin,
	float * CS_NONNULL greenMax, float * CS_NONNULL greenGamma, float * CS_NONNULL blueMin,
	float * CS_NONNULL blueMax, float * CS_NONNULL blueGamma);
ColorSyncMD5 ColorSyncProfileGetMD5(ColorSyncProfileRef CS_NONNULL prof);
CFTypeID ColorSyncProfileGetTypeID(void);
CFURLRef CS_NONNULL ColorSyncProfileGetURL(ColorSyncProfileRef CS_NONNULL prof,
	CFErrorRef CS_NULLABLE * CS_NULLABLE error);
bool ColorSyncProfileInstall(ColorSyncProfileRef CS_NONNULL prof, CFStringRef CS_NONNULL domain,
	CFStringRef CS_NONNULL subpath, CFErrorRef CS_NULLABLE * CS_NULLABLE error);
bool ColorSyncProfileIsHLGBased(ColorSyncProfileRef CS_NONNULL prof);
bool ColorSyncProfileIsMatrixBased(ColorSyncProfileRef CS_NONNULL prof);
bool ColorSyncProfileIsPQBased(ColorSyncProfileRef CS_NONNULL prof);
bool ColorSyncProfileIsWideGamut(ColorSyncProfileRef CS_NONNULL prof);
void ColorSyncProfileRemoveTag(ColorSyncMutableProfileRef CS_NONNULL prof, CFStringRef CS_NONNULL signature);
void ColorSyncProfileSetHeader(ColorSyncMutableProfileRef CS_NONNULL prof, CFDataRef CS_NONNULL header);
void ColorSyncProfileSetTag(ColorSyncMutableProfileRef CS_NONNULL prof, CFStringRef CS_NONNULL signature,
	CFDataRef CS_NONNULL data);
bool ColorSyncProfileUninstall(ColorSyncProfileRef CS_NONNULL prof, CFErrorRef CS_NULLABLE * CS_NULLABLE error);
bool ColorSyncProfileVerify(ColorSyncProfileRef CS_NONNULL prof, CFErrorRef CS_NULLABLE * CS_NULLABLE errors,
	CFErrorRef CS_NULLABLE * CS_NULLABLE warnings);

bool ColorSyncRegisterDevice(CFStringRef CS_NONNULL deviceClass, CFUUIDRef CS_NONNULL uuid,
	CFDictionaryRef CS_NONNULL info);

bool ColorSyncTransformConvert(ColorSyncTransformRef CS_NONNULL transform, size_t width, size_t height,
	void * CS_NONNULL dst, ColorSyncDataDepth dstDepth, ColorSyncDataLayout dstLayout, size_t dstBytesPerRow,
	const void * CS_NONNULL src, ColorSyncDataDepth srcDepth, ColorSyncDataLayout srcLayout, size_t srcBytesPerRow,
	CFDictionaryRef CS_NULLABLE options);
CFTypeRef CS_NULLABLE ColorSyncTransformCopyProperty(ColorSyncTransformRef CS_NONNULL transform,
	CFTypeRef CS_NONNULL key, CFDictionaryRef CS_NULLABLE options);
ColorSyncTransformRef CS_NULLABLE ColorSyncTransformCreate(CFArrayRef CS_NULLABLE profileSequence,
	CFDictionaryRef CS_NULLABLE options);
CFArrayRef CS_NULLABLE ColorSyncTransformGetProfileSequence(ColorSyncTransformRef CS_NONNULL transform);
CFTypeID ColorSyncTransformGetTypeID(void);
void ColorSyncTransformSetProperty(ColorSyncTransformRef CS_NONNULL transform, CFTypeRef CS_NONNULL key,
	CFTypeRef CS_NULLABLE value);

bool ColorSyncUnregisterDevice(CFStringRef CS_NONNULL deviceClass, CFUUIDRef CS_NONNULL uuid);


extern CFStringRef CS_NONNULL kColorSyncDeviceProfileURL;
extern CFStringRef CS_NONNULL kColorSyncDeviceModeDescriptions;
extern CFStringRef CS_NONNULL kColorSyncDeviceDefaultProfileID;
extern CFStringRef CS_NONNULL kColorSyncDeviceDescriptions;
extern CFStringRef CS_NONNULL kColorSyncFactoryProfiles;
extern CFStringRef CS_NONNULL kColorSyncDeviceUserScope;
extern CFStringRef CS_NONNULL kColorSyncDeviceHostScope;
extern CFStringRef CS_NONNULL kColorSyncPrinterDeviceClass;
extern CFStringRef CS_NONNULL kColorSyncCustomProfiles;
extern CFStringRef CS_NONNULL kColorSyncDisplayDeviceClass;


extern CFStringRef CS_NONNULL kColorSyncGenericGrayProfile;
extern CFStringRef CS_NONNULL kColorSyncGenericRGBProfile;
extern CFStringRef CS_NONNULL kColorSyncGenericGrayGamma22Profile;
extern CFStringRef CS_NONNULL kColorSyncGenericLabProfile;
extern CFStringRef CS_NONNULL kColorSyncGenericXYZProfile;
extern CFStringRef CS_NONNULL kColorSyncGenericCMYKProfile;
extern CFStringRef CS_NONNULL kColorSyncSRGBProfile;
extern CFStringRef CS_NONNULL kColorSyncAdobeRGB1998Profile;
extern CFStringRef CS_NONNULL kColorSyncITUR2020Profile;

extern CFStringRef CS_NONNULL kColorSyncProfileHeader;
extern CFStringRef CS_NONNULL kColorSyncProfileDescription;
extern CFStringRef CS_NONNULL kColorSyncProfileURL;
extern CFStringRef CS_NONNULL kColorSyncProfileMD5Digest;

extern CFStringRef CS_NONNULL kColorSyncBadDescription;
extern CFStringRef CS_NONNULL kColorSyncMissingDescription;
extern CFStringRef CS_NONNULL kColorSyncDoNotValidateProfiles;

extern CFStringRef CS_NONNULL kColorSyncProfile;
extern CFStringRef CS_NONNULL kColorSyncRenderingIntent;
extern CFStringRef CS_NONNULL kColorSyncRenderingIntentUseProfileHeader;
extern CFStringRef CS_NONNULL kColorSyncRenderingIntentPerceptual;
extern CFStringRef CS_NONNULL kColorSyncRenderingIntentRelative;
extern CFStringRef CS_NONNULL kColorSyncRenderingIntentSaturation;
extern CFStringRef CS_NONNULL kColorSyncRenderingIntentAbsolute;
extern CFStringRef CS_NONNULL kColorSyncTransformTag;
extern CFStringRef CS_NONNULL kColorSyncTransformDeviceToPCS;
extern CFStringRef CS_NONNULL kColorSyncTransformPCSToPCS;
extern CFStringRef CS_NONNULL kColorSyncTransformPCSToDevice;
extern CFStringRef CS_NONNULL kColorSyncTransformGamutCheck;
extern CFStringRef CS_NONNULL kColorSyncTransformSimplifiedConversionData;
extern CFStringRef CS_NONNULL kColorSyncConversion3DLut;
extern CFStringRef CS_NONNULL kColorSyncConversionGridPoints;
extern CFStringRef CS_NONNULL kColorSyncBlackPointCompensation;
extern CFStringRef CS_NONNULL kColorSyncExtendedRange;
extern CFStringRef CS_NONNULL kColorSyncDoNotSubstituteProfiles;
extern CFStringRef CS_NONNULL kColorSyncWaitForCacheReply;
extern CFStringRef CS_NONNULL kColorSyncGainMapBaselineHeadroom;
extern CFStringRef CS_NONNULL kColorSyncMonoGainMapParams;

extern CFStringRef CS_NONNULL kColorSyncACESCGLinearProfile;
extern CFStringRef CS_NONNULL kColorSyncBestQuality;
extern CFStringRef CS_NONNULL kColorSyncCameraDeviceClass;
extern CFStringRef CS_NONNULL kColorSyncConversion1DLut;
extern CFStringRef CS_NONNULL kColorSyncConversionBPC;
extern CFStringRef CS_NONNULL kColorSyncConversionChannelID;
extern CFStringRef CS_NONNULL kColorSyncConversionInpChan;
extern CFStringRef CS_NONNULL kColorSyncConversionMatrix;
extern CFStringRef CS_NONNULL kColorSyncConversionNDLut;
extern CFStringRef CS_NONNULL kColorSyncConversionOutChan;
extern CFStringRef CS_NONNULL kColorSyncConversionParamCurve0;
extern CFStringRef CS_NONNULL kColorSyncConversionParamCurve1;
extern CFStringRef CS_NONNULL kColorSyncConversionParamCurve2;
extern CFStringRef CS_NONNULL kColorSyncConversionParamCurve3;
extern CFStringRef CS_NONNULL kColorSyncConversionParamCurve4;
extern CFStringRef CS_NONNULL kColorSyncConvertQuality;
extern CFStringRef CS_NONNULL kColorSyncConvertUseExtendedRange;
extern CFStringRef CS_NONNULL kColorSyncDCIP3Profile;
extern CFStringRef CS_NONNULL kColorSyncDeviceClass;
extern CFStringRef CS_NONNULL kColorSyncDeviceDescription;
extern CFStringRef CS_NONNULL kColorSyncDeviceID;
extern CFStringRef CS_NONNULL kColorSyncDeviceModeDescription;
extern CFStringRef CS_NONNULL kColorSyncDeviceProfileID;
extern CFStringRef CS_NONNULL kColorSyncDeviceProfileIsCurrent;
extern CFStringRef CS_NONNULL kColorSyncDeviceProfileIsDefault;
extern CFStringRef CS_NONNULL kColorSyncDeviceProfileIsFactory;
extern CFStringRef CS_NONNULL kColorSyncDeviceProfilesNotification;
extern CFStringRef CS_NONNULL kColorSyncDeviceRegisteredNotification;
extern CFStringRef CS_NONNULL kColorSyncDeviceUnregisteredNotification;
extern CFStringRef CS_NONNULL kColorSyncDisplayDeviceProfilesNotification;
extern CFStringRef CS_NONNULL kColorSyncDisplayP3Profile;
extern CFStringRef CS_NONNULL kColorSyncDraftQuality;
extern CFStringRef CS_NONNULL kColorSyncFixedPointRange;
extern CFStringRef CS_NONNULL kColorSyncHDRDerivative;
extern CFStringRef CS_NONNULL kColorSyncHLGDerivative;
extern CFStringRef CS_NONNULL kColorSyncITUR709Profile;
extern CFStringRef CS_NONNULL kColorSyncNormalQuality;
extern CFStringRef CS_NONNULL kColorSyncPQDerivative;
extern CFStringRef CS_NONNULL kColorSyncPreferredCMM;
extern CFStringRef CS_NONNULL kColorSyncProfileCacheSeed;
extern CFStringRef CS_NONNULL kColorSyncProfileClass;
extern CFStringRef CS_NONNULL kColorSyncProfileColorSpace;
extern CFStringRef CS_NONNULL kColorSyncProfileComputerDomain;
extern CFStringRef CS_NONNULL kColorSyncProfileHostScope;
extern CFStringRef CS_NONNULL kColorSyncProfileIsValid;
extern CFStringRef CS_NONNULL kColorSyncProfilePCS;
extern CFStringRef CS_NONNULL kColorSyncProfileRepositoryChangeNotification;
extern CFStringRef CS_NONNULL kColorSyncProfileUserDomain;
extern CFStringRef CS_NONNULL kColorSyncProfileUserScope;
extern CFStringRef CS_NONNULL kColorSyncROMMRGBProfile;
extern CFStringRef CS_NONNULL kColorSyncRegistrationUpdateWindowServer;
extern CFStringRef CS_NONNULL kColorSyncScannerDeviceClass;
extern CFStringRef CS_NONNULL kColorSyncSigAToB0Tag;
extern CFStringRef CS_NONNULL kColorSyncSigAToB1Tag;
extern CFStringRef CS_NONNULL kColorSyncSigAToB2Tag;
extern CFStringRef CS_NONNULL kColorSyncSigAbstractClass;
extern CFStringRef CS_NONNULL kColorSyncSigBToA0Tag;
extern CFStringRef CS_NONNULL kColorSyncSigBToA1Tag;
extern CFStringRef CS_NONNULL kColorSyncSigBToA2Tag;
extern CFStringRef CS_NONNULL kColorSyncSigBlueColorantTag;
extern CFStringRef CS_NONNULL kColorSyncSigBlueTRCTag;
extern CFStringRef CS_NONNULL kColorSyncSigCmykData;
extern CFStringRef CS_NONNULL kColorSyncSigColorSpaceClass;
extern CFStringRef CS_NONNULL kColorSyncSigCopyrightTag;
extern CFStringRef CS_NONNULL kColorSyncSigDeviceMfgDescTag;
extern CFStringRef CS_NONNULL kColorSyncSigDeviceModelDescTag;
extern CFStringRef CS_NONNULL kColorSyncSigDisplayClass;
extern CFStringRef CS_NONNULL kColorSyncSigGamutTag;
extern CFStringRef CS_NONNULL kColorSyncSigGrayData;
extern CFStringRef CS_NONNULL kColorSyncSigGrayTRCTag;
extern CFStringRef CS_NONNULL kColorSyncSigGreenColorantTag;
extern CFStringRef CS_NONNULL kColorSyncSigGreenTRCTag;
extern CFStringRef CS_NONNULL kColorSyncSigInputClass;
extern CFStringRef CS_NONNULL kColorSyncSigLabData;
extern CFStringRef CS_NONNULL kColorSyncSigLinkClass;
extern CFStringRef CS_NONNULL kColorSyncSigMediaBlackPointTag;
extern CFStringRef CS_NONNULL kColorSyncSigMediaWhitePointTag;
extern CFStringRef CS_NONNULL kColorSyncSigNamedColor2Tag;
extern CFStringRef CS_NONNULL kColorSyncSigNamedColorClass;
extern CFStringRef CS_NONNULL kColorSyncSigOutputClass;
extern CFStringRef CS_NONNULL kColorSyncSigPreview0Tag;
extern CFStringRef CS_NONNULL kColorSyncSigPreview1Tag;
extern CFStringRef CS_NONNULL kColorSyncSigPreview2Tag;
extern CFStringRef CS_NONNULL kColorSyncSigProfileDescriptionTag;
extern CFStringRef CS_NONNULL kColorSyncSigProfileSequenceDescTag;
extern CFStringRef CS_NONNULL kColorSyncSigRedColorantTag;
extern CFStringRef CS_NONNULL kColorSyncSigRedTRCTag;
extern CFStringRef CS_NONNULL kColorSyncSigRgbData;
extern CFStringRef CS_NONNULL kColorSyncSigTechnologyTag;
extern CFStringRef CS_NONNULL kColorSyncSigViewingCondDescTag;
extern CFStringRef CS_NONNULL kColorSyncSigViewingConditionsTag;
extern CFStringRef CS_NONNULL kColorSyncSigXYZData;
extern CFStringRef CS_NONNULL kColorSyncTransformCodeFragmentMD5;
extern CFStringRef CS_NONNULL kColorSyncTransformCodeFragmentType;
extern CFStringRef CS_NONNULL kColorSyncTransformCreator;
extern CFStringRef CS_NONNULL kColorSyncTransformDeviceToDevice;
extern CFStringRef CS_NONNULL kColorSyncTransformDstSpace;
extern CFStringRef CS_NONNULL kColorSyncTransformFullConversionData;
extern CFStringRef CS_NONNULL kColorSyncTransformInfo;
extern CFStringRef CS_NONNULL kColorSyncTransformParametricConversionData;
extern CFStringRef CS_NONNULL kColorSyncTransformProfileSequnce;
extern CFStringRef CS_NONNULL kColorSyncTransformSrcSpace;
extern CFStringRef CS_NONNULL kColorSyncTransformUseITU709OETF;
extern CFStringRef CS_NONNULL kColorSyncWebSafeColorsProfile;

#undef CS_NULLABLE
#undef CS_NONNULL

#ifdef __cplusplus
};
#endif

#endif
