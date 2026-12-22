// ColorSync device dictionary keys, device classes, profile keys and transform option
// keys regression test. Expected values are those observed on macOS (see the commit message), except those of
// kColorSyncBadDescription, kColorSyncMissingDescription and kColorSyncDoNotValidateProfiles: a program run in a
// Darling guest read these three from the macOS 26.6.2 (25G83) shared cache.
// Build as a C/Objective-C executable linked against CoreFoundation and ColorSync:
//   clang -framework CoreFoundation -framework ColorSync tests/colorsync-device-constants.m -o /tmp/colorsync-test
// Run it with `darling shell`. Exits non-zero on failure.
#include <CoreFoundation/CoreFoundation.h>
#include <ColorSync/ColorSync.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    char buf[128];
    int failures = 0;

    struct {
        const char *name;
        const CFStringRef *val;
        const char *expected;
    } checks[] = {
        { "kColorSyncDeviceProfileURL", &kColorSyncDeviceProfileURL, "DeviceProfileURL" },
        { "kColorSyncDeviceModeDescriptions", &kColorSyncDeviceModeDescriptions, "DeviceModeDescriptions" },
        { "kColorSyncDeviceDefaultProfileID", &kColorSyncDeviceDefaultProfileID, "DeviceDefaultProfileID" },
        { "kColorSyncDeviceDescriptions", &kColorSyncDeviceDescriptions, "DeviceDescriptions" },
        { "kColorSyncFactoryProfiles", &kColorSyncFactoryProfiles, "FactoryProfiles" },
        { "kColorSyncDeviceUserScope", &kColorSyncDeviceUserScope, "DeviceUserScope" },
        { "kColorSyncDeviceHostScope", &kColorSyncDeviceHostScope, "DeviceHostScope" },
        { "kColorSyncPrinterDeviceClass", &kColorSyncPrinterDeviceClass, "prtr" },
        { "kColorSyncCustomProfiles", &kColorSyncCustomProfiles, "CustomProfiles" },
        { "kColorSyncDisplayDeviceClass", &kColorSyncDisplayDeviceClass, "mntr" },
        { "kColorSyncGenericGrayGamma22Profile", &kColorSyncGenericGrayGamma22Profile, "com.apple.ColorSync.GenericGrayGamma2.2" },
        { "kColorSyncGenericLabProfile", &kColorSyncGenericLabProfile, "com.apple.ColorSync.GenericLab" },
        { "kColorSyncGenericXYZProfile", &kColorSyncGenericXYZProfile, "com.apple.ColorSync.GenericXYZ" },
        { "kColorSyncGenericCMYKProfile", &kColorSyncGenericCMYKProfile, "com.apple.ColorSync.GenericCMYK" },
        { "kColorSyncSRGBProfile", &kColorSyncSRGBProfile, "com.apple.ColorSync.sRGB" },
        { "kColorSyncAdobeRGB1998Profile", &kColorSyncAdobeRGB1998Profile, "com.apple.ColorSync.AdobeRGB1998" },
        { "kColorSyncITUR2020Profile", &kColorSyncITUR2020Profile, "com.apple.ColorSync.ITUR2020" },
        { "kColorSyncProfileHeader", &kColorSyncProfileHeader, "com.apple.ColorSync.ProfileHeader" },
        { "kColorSyncProfileDescription", &kColorSyncProfileDescription, "com.apple.ColorSync.ProfileDescription" },
        { "kColorSyncProfileURL", &kColorSyncProfileURL, "com.apple.ColorSync.ProfileURL" },
        { "kColorSyncProfileMD5Digest", &kColorSyncProfileMD5Digest, "com.apple.ColorSync.ProfileMD5Digest" },
        { "kColorSyncProfile", &kColorSyncProfile, "ColorSyncProfile" },
        { "kColorSyncRenderingIntent", &kColorSyncRenderingIntent, "ColorSyncRenderingIntent" },
        { "kColorSyncTransformTag", &kColorSyncTransformTag, "ColorSyncTransformTag" },
        { "kColorSyncTransformSimplifiedConversionData", &kColorSyncTransformSimplifiedConversionData, "com.apple.cmm.SimplifiedConversion" },
        { "kColorSyncConversion3DLut", &kColorSyncConversion3DLut, "com.apple.cmm.3D-LUT" },
        { "kColorSyncConversionGridPoints", &kColorSyncConversionGridPoints, "com.apple.cmm.GridPointCount" },
        { "kColorSyncBlackPointCompensation", &kColorSyncBlackPointCompensation, "ColorSyncBlackPointCompensation" },
        { "kColorSyncExtendedRange", &kColorSyncExtendedRange, "com.apple.cmm.ExtendedRange" },
        { "kColorSyncDoNotSubstituteProfiles", &kColorSyncDoNotSubstituteProfiles, "com.apple.ColorSync.DoNotSubstituteProfiles" },
        { "kColorSyncWaitForCacheReply", &kColorSyncWaitForCacheReply, "com.apple.ColorSync.WaitForCacheReply" },
        { "kColorSyncGainMapBaselineHeadroom", &kColorSyncGainMapBaselineHeadroom, "com.apple.ColorSync.GainMapBaselineHeadroom" },
        { "kColorSyncMonoGainMapParams", &kColorSyncMonoGainMapParams, "com.apple.ColorSync.MonoGainMapParams" },
        { "kColorSyncACESCGLinearProfile", &kColorSyncACESCGLinearProfile, "com.apple.ColorSync.ACESCGLinear" },
        { "kColorSyncBestQuality", &kColorSyncBestQuality, "ColorSyncBestQuality" },
        { "kColorSyncCameraDeviceClass", &kColorSyncCameraDeviceClass, "cmra" },
        { "kColorSyncConversion1DLut", &kColorSyncConversion1DLut, "com.apple.cmm.1D-LUT" },
        { "kColorSyncConversionBPC", &kColorSyncConversionBPC, "com.apple.cmm.BPC" },
        { "kColorSyncConversionChannelID", &kColorSyncConversionChannelID, "com.apple.cmm.ChannelID" },
        { "kColorSyncConversionInpChan", &kColorSyncConversionInpChan, "com.apple.cmm.InputChannels" },
        { "kColorSyncConversionMatrix", &kColorSyncConversionMatrix, "com.apple.cmm.Matrix" },
        { "kColorSyncConversionNDLut", &kColorSyncConversionNDLut, "com.apple.cmm.ND-LUT" },
        { "kColorSyncConversionOutChan", &kColorSyncConversionOutChan, "com.apple.cmm.OutputChannels" },
        { "kColorSyncConversionParamCurve0", &kColorSyncConversionParamCurve0, "com.apple.cmm.ParamCurve0" },
        { "kColorSyncConversionParamCurve1", &kColorSyncConversionParamCurve1, "com.apple.cmm.ParamCurve1" },
        { "kColorSyncConversionParamCurve2", &kColorSyncConversionParamCurve2, "com.apple.cmm.ParamCurve2" },
        { "kColorSyncConversionParamCurve3", &kColorSyncConversionParamCurve3, "com.apple.cmm.ParamCurve3" },
        { "kColorSyncConversionParamCurve4", &kColorSyncConversionParamCurve4, "com.apple.cmm.ParamCurve4" },
        { "kColorSyncConvertQuality", &kColorSyncConvertQuality, "ColorSyncConvertQuality" },
        { "kColorSyncConvertUseExtendedRange", &kColorSyncConvertUseExtendedRange, "ColorSyncConvertUseExtendedRange" },
        { "kColorSyncDCIP3Profile", &kColorSyncDCIP3Profile, "com.apple.ColorSync.DCIP3" },
        { "kColorSyncDeviceClass", &kColorSyncDeviceClass, "DeviceClass" },
        { "kColorSyncDeviceDescription", &kColorSyncDeviceDescription, "DeviceDescription" },
        { "kColorSyncDeviceID", &kColorSyncDeviceID, "DeviceID" },
        { "kColorSyncDeviceModeDescription", &kColorSyncDeviceModeDescription, "DeviceModeDescription" },
        { "kColorSyncDeviceProfileID", &kColorSyncDeviceProfileID, "DeviceProfileID" },
        { "kColorSyncDeviceProfileIsCurrent", &kColorSyncDeviceProfileIsCurrent, "DeviceProfileIsCurrent" },
        { "kColorSyncDeviceProfileIsDefault", &kColorSyncDeviceProfileIsDefault, "DeviceProfileIsDefault" },
        { "kColorSyncDeviceProfileIsFactory", &kColorSyncDeviceProfileIsFactory, "DeviceProfileIsFactory" },
        { "kColorSyncDeviceProfilesNotification", &kColorSyncDeviceProfilesNotification, "com.apple.ColorSync.DeviceProfilesNotification" },
        { "kColorSyncDeviceRegisteredNotification", &kColorSyncDeviceRegisteredNotification, "com.apple.ColorSync.DeviceRegisteredNotification" },
        { "kColorSyncDeviceUnregisteredNotification", &kColorSyncDeviceUnregisteredNotification, "com.apple.ColorSync.DeviceUnregisteredNotification" },
        { "kColorSyncDisplayDeviceProfilesNotification", &kColorSyncDisplayDeviceProfilesNotification, "com.apple.ColorSync.DisplayProfileNotification" },
        { "kColorSyncDisplayP3Profile", &kColorSyncDisplayP3Profile, "com.apple.ColorSync.DisplayP3" },
        { "kColorSyncDraftQuality", &kColorSyncDraftQuality, "ColorSyncDraftQuality" },
        { "kColorSyncFixedPointRange", &kColorSyncFixedPointRange, "com.apple.cmm.FixedPointRange" },
        { "kColorSyncHDRDerivative", &kColorSyncHDRDerivative, "com.apple.cmm.HDRDerivative" },
        { "kColorSyncHLGDerivative", &kColorSyncHLGDerivative, "com.apple.cmm.HLGDerivative" },
        { "kColorSyncITUR709Profile", &kColorSyncITUR709Profile, "com.apple.ColorSync.ITUR709" },
        { "kColorSyncNormalQuality", &kColorSyncNormalQuality, "ColorSyncNormalQuality" },
        { "kColorSyncPQDerivative", &kColorSyncPQDerivative, "com.apple.cmm.PQDerivative" },
        { "kColorSyncPreferredCMM", &kColorSyncPreferredCMM, "ColorSyncPreferredCMM" },
        { "kColorSyncProfileCacheSeed", &kColorSyncProfileCacheSeed, "com.apple.ColorSync.ProfileCacheSeed" },
        { "kColorSyncProfileClass", &kColorSyncProfileClass, "com.apple.ColorSync.ProfileClass" },
        { "kColorSyncProfileColorSpace", &kColorSyncProfileColorSpace, "com.apple.ColorSync.ProfileColorSpace" },
        { "kColorSyncProfileComputerDomain", &kColorSyncProfileComputerDomain, "com.apple.ColorSync.ProfileDomain.Computer" },
        { "kColorSyncProfileHostScope", &kColorSyncProfileHostScope, "ProfileHostScope" },
        { "kColorSyncProfileIsValid", &kColorSyncProfileIsValid, "com.apple.ColorSync.ProfileIsValid" },
        { "kColorSyncProfilePCS", &kColorSyncProfilePCS, "com.apple.ColorSync.PCS" },
        { "kColorSyncProfileRepositoryChangeNotification", &kColorSyncProfileRepositoryChangeNotification, "com.apple.ColorSync.ProfileRepositoryChangeNotification" },
        { "kColorSyncProfileUserDomain", &kColorSyncProfileUserDomain, "com.apple.ColorSync.ProfileDomain.User" },
        { "kColorSyncProfileUserScope", &kColorSyncProfileUserScope, "ProfileUserScope" },
        { "kColorSyncROMMRGBProfile", &kColorSyncROMMRGBProfile, "com.apple.ColorSync.ROMMRGB" },
        { "kColorSyncRegistrationUpdateWindowServer", &kColorSyncRegistrationUpdateWindowServer, "com.apple.ColorSync.kColorSyncRegistrationUpdateWindowServer" },
        { "kColorSyncScannerDeviceClass", &kColorSyncScannerDeviceClass, "scnr" },
        { "kColorSyncSigAToB0Tag", &kColorSyncSigAToB0Tag, "A2B0" },
        { "kColorSyncSigAToB1Tag", &kColorSyncSigAToB1Tag, "A2B1" },
        { "kColorSyncSigAToB2Tag", &kColorSyncSigAToB2Tag, "A2B2" },
        { "kColorSyncSigAbstractClass", &kColorSyncSigAbstractClass, "abst" },
        { "kColorSyncSigBToA0Tag", &kColorSyncSigBToA0Tag, "B2A0" },
        { "kColorSyncSigBToA1Tag", &kColorSyncSigBToA1Tag, "B2A1" },
        { "kColorSyncSigBToA2Tag", &kColorSyncSigBToA2Tag, "B2A2" },
        { "kColorSyncSigBlueColorantTag", &kColorSyncSigBlueColorantTag, "bXYZ" },
        { "kColorSyncSigBlueTRCTag", &kColorSyncSigBlueTRCTag, "bTRC" },
        { "kColorSyncSigCmykData", &kColorSyncSigCmykData, "CMYK" },
        { "kColorSyncSigColorSpaceClass", &kColorSyncSigColorSpaceClass, "spac" },
        { "kColorSyncSigCopyrightTag", &kColorSyncSigCopyrightTag, "cprt" },
        { "kColorSyncSigDeviceMfgDescTag", &kColorSyncSigDeviceMfgDescTag, "dmnd" },
        { "kColorSyncSigDeviceModelDescTag", &kColorSyncSigDeviceModelDescTag, "dmdd" },
        { "kColorSyncSigDisplayClass", &kColorSyncSigDisplayClass, "mntr" },
        { "kColorSyncSigGamutTag", &kColorSyncSigGamutTag, "gamt" },
        { "kColorSyncSigGrayData", &kColorSyncSigGrayData, "GRAY" },
        { "kColorSyncSigGrayTRCTag", &kColorSyncSigGrayTRCTag, "kTRC" },
        { "kColorSyncSigGreenColorantTag", &kColorSyncSigGreenColorantTag, "gXYZ" },
        { "kColorSyncSigGreenTRCTag", &kColorSyncSigGreenTRCTag, "gTRC" },
        { "kColorSyncSigInputClass", &kColorSyncSigInputClass, "scnr" },
        { "kColorSyncSigLabData", &kColorSyncSigLabData, "Lab " },
        { "kColorSyncSigLinkClass", &kColorSyncSigLinkClass, "link" },
        { "kColorSyncSigMediaBlackPointTag", &kColorSyncSigMediaBlackPointTag, "bkpt" },
        { "kColorSyncSigMediaWhitePointTag", &kColorSyncSigMediaWhitePointTag, "wtpt" },
        { "kColorSyncSigNamedColor2Tag", &kColorSyncSigNamedColor2Tag, "ncl2" },
        { "kColorSyncSigNamedColorClass", &kColorSyncSigNamedColorClass, "nmcl" },
        { "kColorSyncSigOutputClass", &kColorSyncSigOutputClass, "prtr" },
        { "kColorSyncSigPreview0Tag", &kColorSyncSigPreview0Tag, "pre0" },
        { "kColorSyncSigPreview1Tag", &kColorSyncSigPreview1Tag, "pre1" },
        { "kColorSyncSigPreview2Tag", &kColorSyncSigPreview2Tag, "pre2" },
        { "kColorSyncSigProfileDescriptionTag", &kColorSyncSigProfileDescriptionTag, "desc" },
        { "kColorSyncSigProfileSequenceDescTag", &kColorSyncSigProfileSequenceDescTag, "pseq" },
        { "kColorSyncSigRedColorantTag", &kColorSyncSigRedColorantTag, "rXYZ" },
        { "kColorSyncSigRedTRCTag", &kColorSyncSigRedTRCTag, "rTRC" },
        { "kColorSyncSigRgbData", &kColorSyncSigRgbData, "RGB " },
        { "kColorSyncSigTechnologyTag", &kColorSyncSigTechnologyTag, "tech" },
        { "kColorSyncSigViewingCondDescTag", &kColorSyncSigViewingCondDescTag, "vued" },
        { "kColorSyncSigViewingConditionsTag", &kColorSyncSigViewingConditionsTag, "view" },
        { "kColorSyncSigXYZData", &kColorSyncSigXYZData, "XYZ " },
        { "kColorSyncTransformCodeFragmentMD5", &kColorSyncTransformCodeFragmentMD5, "com.apple.cmm.CodeFragmentMD5" },
        { "kColorSyncTransformCodeFragmentType", &kColorSyncTransformCodeFragmentType, "com.apple.cmm.CodeFragmentType" },
        { "kColorSyncTransformCreator", &kColorSyncTransformCreator, "ColorSyncTransformCreator" },
        { "kColorSyncTransformDeviceToDevice", &kColorSyncTransformDeviceToDevice, "ColorSyncTransformDeviceToDevice" },
        { "kColorSyncTransformDstSpace", &kColorSyncTransformDstSpace, "ColorSyncTransformDestinationSpace" },
        { "kColorSyncTransformFullConversionData", &kColorSyncTransformFullConversionData, "com.apple.cmm.FullConversion" },
        { "kColorSyncTransformInfo", &kColorSyncTransformInfo, "ColorSyncTransformInfo" },
        { "kColorSyncTransformParametricConversionData", &kColorSyncTransformParametricConversionData, "com.apple.cmm.ParametricConversion" },
        { "kColorSyncTransformProfileSequnce", &kColorSyncTransformProfileSequnce, "com.apple.cmm.ProfileSequnce" },
        { "kColorSyncTransformSrcSpace", &kColorSyncTransformSrcSpace, "ColorSyncTransformSourceSpace" },
        { "kColorSyncTransformUseITU709OETF", &kColorSyncTransformUseITU709OETF, "com.apple.cmm.TransformUseITU709OETF" },
        { "kColorSyncWebSafeColorsProfile", &kColorSyncWebSafeColorsProfile, "com.apple.ColorSync.WebSafeColors" },
        { "kColorSyncBadDescription", &kColorSyncBadDescription, "This profile has a bad description tag" },
        { "kColorSyncMissingDescription", &kColorSyncMissingDescription, "This profile has no description tag" },
        { "kColorSyncDoNotValidateProfiles", &kColorSyncDoNotValidateProfiles, "com.apple.ColorSync.DoNotValidateProfiles" },
    };

    int n = sizeof(checks) / sizeof(checks[0]);
    for (int i = 0; i < n; i++) {
        if (!checks[i].val || !*checks[i].val) {
            printf("FAIL: %s is NULL\n", checks[i].name);
            failures++;
            continue;
        }
        if (!CFStringGetCString(*checks[i].val, buf, sizeof(buf), kCFStringEncodingUTF8)) {
            printf("FAIL: %s could not be converted to C string\n", checks[i].name);
            failures++;
            continue;
        }
        if (strcmp(buf, checks[i].expected) != 0) {
            printf("FAIL: %s is '%s', expected '%s'\n", checks[i].name, buf, checks[i].expected);
            failures++;
            continue;
        }
    }

    if (failures == 0) {
        printf("PASS: %d ColorSync device constants verified\n", n);
    } else {
        printf("FAIL: %d/%d ColorSync device constants failed\n", failures, n);
    }
    return failures != 0;
}
