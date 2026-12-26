// CFLAGS: -framework CoreFoundation
// Copyright (C) 2026 Darling Developers
//
// Guest test verifying CMCaptureDevice.framework exports all 170 symbols:
// 157 CFStringRef constants, kCMCaptureDeviceSCMVersion pointer, and 12 Fig* stubs.
#include <CoreFoundation/CoreFoundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

static const char kFrameworkPath[] = "/System/Library/PrivateFrameworks/CMCaptureDevice.framework/Versions/A/CMCaptureDevice";

static const struct {
    const char *name;
    const char *value;
} kExpectedStrings[] = {
    { "kFigCaptureAddAttachmentsOptionsKey_SelectedAttachmentKeys", "SelectedAttachmentKeys" },
    { "kFigCaptureDeviceNotificationPayloadKey_ErrorStatus", "ErrorStatus" },
    { "kFigCaptureDeviceNotificationPayloadKey_UniqueID", "UniqueID" },
    { "kFigCaptureDeviceNotificationPayloadKey_Value", "Value" },
    { "kFigCaptureDeviceNotification_BatteryLevelChanged", "BatteryLevelChanged" },
    { "kFigCaptureDeviceNotification_BatteryStateChanged", "BatteryStateChanged" },
    { "kFigCaptureDeviceNotification_CMIODeviceTrackingActiveChanged", "DeviceTrackingActiveChanged" },
    { "kFigCaptureDeviceNotification_DeviceNoLongerAvailable", "DeviceNoLongerAvailable" },
    { "kFigCaptureDeviceNotification_HiddenStateChanged", "HiddenStateChanged" },
    { "kFigCaptureDeviceNotification_ReadyToUnhideChanged", "ReadyToUnhideChanged" },
    { "kFigCaptureDeviceNotification_SensorAccessRevoked", "SensorAccessRevoked" },
    { "kFigCaptureDeviceNotification_StreamArrayChanged", "StreamArrayChanged" },
    { "kFigCaptureDeviceNotification_UnrecoverableError", "UnrecoverableError" },
    { "kFigCaptureDeviceProperty_BatteryLevel", "BatteryLevel" },
    { "kFigCaptureDeviceProperty_BatteryState", "BatteryState" },
    { "kFigCaptureDeviceProperty_CMIODockedTrackingActive", "DockedTrackingActive" },
    { "kFigCaptureDeviceProperty_CMIOExtensionDeviceID", "CMIOExtensionDeviceID" },
    { "kFigCaptureDeviceProperty_CMIOExtensionPropertyArray", "CMIOExtensionPropertyArray" },
    { "kFigCaptureDeviceProperty_Clock", "Clock" },
    { "kFigCaptureDeviceProperty_ContinuityDeviceUniqueID", "ContinuityDeviceUniqueID" },
    { "kFigCaptureDeviceProperty_Hidden", "Hidden" },
    { "kFigCaptureDeviceProperty_ReadyToUnhide", "ReadyToUnhide" },
    { "kFigCaptureDeviceProperty_StreamArray", "StreamArray" },
    { "kFigCaptureDeviceRequestControlOfStreamsOptionsKey_ClientPriority", "ClientPriority" },
    { "kFigCaptureDeviceRequestControlOfStreamsOptionsKey_DefaultFormatIndexDisabled", "DefaultFormatIndexDisabled" },
    { "kFigCaptureISPProcessingSessionConfigurationKey_SessionType", "SessionType" },
    { "kFigCaptureISPProcessingSessionInputID_ImageBuffer", "SessionInputImageBuffer" },
    { "kFigCaptureISPProcessingSessionInputID_StyleEngineCoefficients", "StyleEngineCoefficients" },
    { "kFigCaptureISPProcessingSessionInputID_StyleEngineWeightSegmentMap", "StyleEngineWeightSegmentMap" },
    { "kFigCaptureISPProcessingSessionInputID_StyleSpotlightTargetThumbnail", "SpotlightTargetThumbnail" },
    { "kFigCaptureISPProcessingSessionOutputID_IntermediateTap", "IntermediateTap" },
    { "kFigCaptureISPProcessingSessionOutputID_PrimaryScaler", "PrimaryScaler" },
    { "kFigCaptureISPProcessingSessionOutputID_PrimaryScalerLowRes", "PrimaryScalerLowRes" },
    { "kFigCaptureISPProcessingSessionOutputID_SecondaryScaler", "SecondaryScaler" },
    { "kFigCaptureISPProcessingSessionOutputID_SpotlightMatrix", "SpotlightMatrix" },
    { "kFigCaptureISPProcessingSessionOutputID_Vision", "Vision" },
    { "kFigCaptureISPProcessingSessionOutputParameterKey_InputCropRect", "InputCropRect" },
    { "kFigCaptureISPProcessingSessionParameterKey_MetadataDictionary", "MetadataDictionary" },
    { "kFigCaptureISPProcessingSessionParameterKey_OutputParameters", "OutputParameters" },
    { "kFigCaptureISPProcessingSessionParameterKey_SessionTypeSpecificParameters", "SessionTypeSpecificParameters" },
    { "kFigCaptureISPProcessingSessionProperty_DefaultProcessingParameters", "DefaultProcessingParameters" },
    { "kFigCaptureISPProcessingSessionProperty_DeferAdditionOfAttachments", "DeferAdditionOfAttachments" },
    { "kFigCaptureISPProcessingSessionProperty_InputPixelBufferAttributes", "InputPixelBufferAttributes" },
    { "kFigCaptureISPProcessingSessionProperty_OutputHandler", "OutputHandler" },
    { "kFigCaptureISPProcessingSessionProperty_OutputPixelBufferAttributes", "OutputPixelBufferAttributes" },
    { "kFigCaptureISPProcessingSessionProperty_SupportedInputs", "SupportedInputs" },
    { "kFigCaptureISPProcessingSessionProperty_SupportedOutputs", "SupportedOutputs" },
    { "kFigCapturePropertyReadWriteStatusKey", "ReadWriteStatus" },
    { "kFigCapturePropertyReadWriteStatus_ReadOnly", "ReadOnly" },
    { "kFigCapturePropertyReadWriteStatus_ReadWrite", "ReadWrite" },
    { "kFigCapturePropertyReadWriteStatus_WriteOnly", "WriteOnly" },
    { "kFigCapturePropertyShouldBeSerializedKey", "ShouldBeSerialized" },
    { "kFigCapturePropertyTypeKey", "PropertyType" },
    { "kFigCapturePropertyType_Allocator", "Allocator" },
    { "kFigCapturePropertyType_Boolean", "Boolean" },
    { "kFigCapturePropertyType_BufferQueue", "BufferQueue" },
    { "kFigCapturePropertyType_Clock", "Clock" },
    { "kFigCapturePropertyType_Collection", "Collection" },
    { "kFigCapturePropertyType_Data", "Data" },
    { "kFigCapturePropertyType_Enumeration", "Enumeration" },
    { "kFigCapturePropertyType_FormatDescription", "FormatDescription" },
    { "kFigCapturePropertyType_Number", "Number" },
    { "kFigCapturePropertyType_PixelBuffer", "PixelBuffer" },
    { "kFigCapturePropertyType_String", "String" },
    { "kFigCapturePropertyType_Unused", "Unused" },
    { "kFigCaptureProperty_SupportedPropertiesDictionary", "SupportedPropertiesDictionary" },
    { "kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Attribute_MaxValue", "CMIOExtensionPropertyAttributeMaxValue" },
    { "kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Attribute_MinValue", "CMIOExtensionPropertyAttributeMinValue" },
    { "kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Attribute_Settable", "CMIOExtensionPropertyAttributeSettable" },
    { "kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Name", "CMIOExtensionPropertyName" },
    { "kFigCaptureStreamNotificationCMIOExtensionPropertyKey_UniqueID", "UniqueID" },
    { "kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Value", "CMIOExtensionPropertyValue" },
    { "kFigCaptureStreamNotificationPayloadKey_EventTimeStamp", "EventTimeStamp" },
    { "kFigCaptureStreamNotification_CMIOCenterStageFramingModeChanged", "CMIOCenterStageFramingModeChanged" },
    { "kFigCaptureStreamNotification_CMIOCenterStageRectOfInterestChanged", "CMIOCenterStageRectOfInterestChanged" },
    { "kFigCaptureStreamNotification_CMIOExtensionPropertyChanged", "CMIOExtensionPropertyChanged" },
    { "kFigCaptureStreamNotification_CMIOVideoZoomFactorChanged", "CMIOVideoZoomFactorChanged" },
    { "kFigCaptureStreamNotification_Discontinuity", "Discontinuity" },
    { "kFigCaptureStreamNotification_InUseByAnotherApplication", "InUseByAnotherApplication" },
    { "kFigCaptureStreamNotification_OverflowDetected", "OverflowDetected" },
    { "kFigCaptureStreamNotification_ResumedByUser", "ResumedByUser" },
    { "kFigCaptureStreamNotification_StreamControlRelinquishedByAnotherClient", "StreamControlRelinquishedByAnotherClient" },
    { "kFigCaptureStreamNotification_StreamControlTakenByAnotherClient", "StreamControlTakenByAnotherClient" },
    { "kFigCaptureStreamNotification_StreamInterruption_InterruptionEnded", "StreamInterruption_InterruptionEnded" },
    { "kFigCaptureStreamNotification_StreamInterruption_StopNow", "StreamInterruption_StopNow" },
    { "kFigCaptureStreamNotification_StreamStarted", "StreamStarted" },
    { "kFigCaptureStreamNotification_StreamStopped", "StreamStopped" },
    { "kFigCaptureStreamNotification_SuspendedByUser", "SuspendedByUser" },
    { "kFigCaptureStreamProperty_AutoAENow", "AutoAENow" },
    { "kFigCaptureStreamProperty_AutoFocusNow", "AutoFocusNow" },
    { "kFigCaptureStreamProperty_BackgroundBlurSupported", "BackgroundBlurSupported" },
    { "kFigCaptureStreamProperty_BackgroundReplacementSupported", "BackgroundReplacementSupported" },
    { "kFigCaptureStreamProperty_BufferQueue", "BufferQueue" },
    { "kFigCaptureStreamProperty_CMIOBackgroundBlurAperture", "CMIOBackgroundBlurAperture" },
    { "kFigCaptureStreamProperty_CMIOBackgroundBlurEnabled", "CMIOBackgroundBlurEnabled" },
    { "kFigCaptureStreamProperty_CMIOBackgroundReplacementEnabled", "CMIOBackgroundReplacementEnabled" },
    { "kFigCaptureStreamProperty_CMIOBackgroundReplacementPixelBuffer", "CMIOBackgroundReplacementPixelBuffer" },
    { "kFigCaptureStreamProperty_CMIOCenterStageFramingMode", "CMIOCenterStageFramingMode" },
    { "kFigCaptureStreamProperty_CMIOCenterStageRectOfInterest", "CMIOCenterStageRectOfInterest" },
    { "kFigCaptureStreamProperty_CMIOCinematicFramingEnabled", "CMIOCinematicFramingEnabled" },
    { "kFigCaptureStreamProperty_CMIOCompanionDeskViewDeviceUUID", "CMIOCompanionDeskViewDeviceUUID" },
    { "kFigCaptureStreamProperty_CMIOCreatorID", "CMIOCreatorID" },
    { "kFigCaptureStreamProperty_CMIODeviceHasUltraWideCamera", "DeviceHasUltraWideCamera" },
    { "kFigCaptureStreamProperty_CMIODeviceHasWideCamera", "DeviceHasWideCamera" },
    { "kFigCaptureStreamProperty_CMIODeviceID", "CMIODeviceID" },
    { "kFigCaptureStreamProperty_CMIOFlashSupported", "CMIOFlashSupported" },
    { "kFigCaptureStreamProperty_CMIOGesturesEnabled", "CMIOGesturesEnabled" },
    { "kFigCaptureStreamProperty_CMIOLocation", "CMIOLocation" },
    { "kFigCaptureStreamProperty_CMIOManualFramingSupported", "CMIOManualFramingSupported" },
    { "kFigCaptureStreamProperty_CMIOReactionEffectsEnabled", "CMIOReactionEffectsEnabled" },
    { "kFigCaptureStreamProperty_CMIOSpecialDeviceType", "CMIOSpecialDeviceType" },
    { "kFigCaptureStreamProperty_CMIOStillImageMaxQualityPrioritization", "CMIOStillImageMaxQualityPrioritization" },
    { "kFigCaptureStreamProperty_CMIOStreamID", "CMIOStreamID" },
    { "kFigCaptureStreamProperty_CMIOStudioLightingEnabled", "CMIOStudioLightingEnabled" },
    { "kFigCaptureStreamProperty_CMIOStudioLightingIntensity", "CMIOStudioLightingIntensity" },
    { "kFigCaptureStreamProperty_CMIOSuppressedGesturesEnabled", "CMIOSuppressedGesturesEnabled" },
    { "kFigCaptureStreamProperty_CMIOTransportType", "CMIOTransportType" },
    { "kFigCaptureStreamProperty_CMIOVideoZoomFactor", "CMIOVideoZoomFactor" },
    { "kFigCaptureStreamProperty_ClientUIDeviceOrientation", "ClientUIDeviceOrientation" },
    { "kFigCaptureStreamProperty_Clock", "Clock" },
    { "kFigCaptureStreamProperty_CompressedStillImageCaptureSupported", "CompressedStillImageCaptureSupported" },
    { "kFigCaptureStreamProperty_DeferAdditionOfAttachments", "DeferAdditionOfAttachments" },
    { "kFigCaptureStreamProperty_FormatDescription", "FormatDescription" },
    { "kFigCaptureStreamProperty_FormatIndex", "FormatIndex" },
    { "kFigCaptureStreamProperty_InUseByAnotherApplication", "InUseByAnotherApplication" },
    { "kFigCaptureStreamProperty_LocalizedName", "LocalizedName" },
    { "kFigCaptureStreamProperty_ManualFramingDeviceType", "ManualFramingDeviceType" },
    { "kFigCaptureStreamProperty_Manufacturer", "Manufacturer" },
    { "kFigCaptureStreamProperty_MaximumAllowedFrameRate", "MaximumAllowedFrameRate" },
    { "kFigCaptureStreamProperty_MaximumFrameRate", "MaximumFrameRate" },
    { "kFigCaptureStreamProperty_MinimumFrameRate", "MinimumFrameRate" },
    { "kFigCaptureStreamProperty_ModelID", "ModelID" },
    { "kFigCaptureStreamProperty_NonLocalizedName", "NonLocalizedName" },
    { "kFigCaptureStreamProperty_ObjectsDetectionSupportedConfigurationKeys", "ObjectsDetectionSupportedConfigurationKeys" },
    { "kFigCaptureStreamProperty_ReactionEffectsSupported", "ReactionEffectsSupported" },
    { "kFigCaptureStreamProperty_StillImageBufferQueue", "StillImageBufferQueue" },
    { "kFigCaptureStreamProperty_StillImageCaptureNow", "StillImageCaptureNow" },
    { "kFigCaptureStreamProperty_StudioLightingSupported", "StudioLightingSupported" },
    { "kFigCaptureStreamProperty_SupportedFormatsArray", "SupportedFormatsArray" },
    { "kFigCaptureStreamProperty_SuspendedByUser", "SuspendedByUser" },
    { "kFigCaptureStreamProperty_UniqueID", "UniqueID" },
    { "kFigCaptureStreamStillImageCaptureNowKey_CMIOCompressedFormat", "CMIOCompressedFormat" },
    { "kFigCaptureStreamStillImageCaptureNowKey_CMIOFlashMode", "CMIOFlashMode" },
    { "kFigCaptureStreamStillImageCaptureNowKey_CMIOHighResolutionPhotoEnabled", "CMIOHighResolutionPhotoEnabled" },
    { "kFigCaptureStreamStillImageCaptureNowKey_CMIOMaxPhotoDimensionsHeight", "CMIOMaxPhotoDimensionsHeight" },
    { "kFigCaptureStreamStillImageCaptureNowKey_CMIOMaxPhotoDimensionsWidth", "CMIOMaxPhotoDimensionsWidth" },
    { "kFigCaptureStreamStillImageCaptureNowKey_CMIOQualityPrioritization", "CMIOQualityPrioritization" },
    { "kFigSupportedFormat_AudioMaxSampleRate", "AudioMaxSampleRate" },
    { "kFigSupportedFormat_AudioMinSampleRate", "AudioMinSampleRate" },
    { "kFigSupportedFormat_Experimental", "Experimental" },
    { "kFigSupportedFormat_FormatDescription", "FormatDescription" },
    { "kFigSupportedFormat_VideoBinningFactorHorizontal", "VideoBinningFactorHorizontal" },
    { "kFigSupportedFormat_VideoBinningFactorVertical", "VideoBinningFactorVertical" },
    { "kFigSupportedFormat_VideoIsBinned", "VideoIsBinned" },
    { "kFigSupportedFormat_VideoMaxFrameRate", "VideoMaxFrameRate" },
    { "kFigSupportedFormat_VideoMinFrameRate", "VideoMinFrameRate" },
    { "kFigSupportedFormat_VideoScaleFactor", "VideoScaleFactor" },
};

static const char *const kExpectedFuncs[] = {
    "FigCaptureDeviceGetClassID",
    "FigCaptureDeviceGetFigBaseObject",
    "FigCaptureDeviceGetNotificationCenter",
    "FigCaptureDeviceGetTypeID",
    "FigCaptureISPProcessingSessionGetClassID",
    "FigCaptureISPProcessingSessionGetTypeID",
    "FigCaptureStreamGetClassID",
    "FigCaptureStreamGetFigBaseObject",
    "FigCaptureStreamGetTypeID",
    "FigCaptureSynchronizedStreamsGroupGetClassID",
    "FigCaptureSynchronizedStreamsGroupGetFigBaseObject",
    "FigCaptureSynchronizedStreamsGroupGetTypeID",
};

int main(void) {
    void *h = dlopen(kFrameworkPath, RTLD_NOW);
    if (!h) {
        fprintf(stderr, "FAIL: dlopen(%s): %s\n", kFrameworkPath, dlerror());
        return 1;
    }
    int failures = 0;
    int total = 0;

    for (size_t i = 0; i < sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0]); i++) {
        total++;
        const CFStringRef *sym = (const CFStringRef *)dlsym(h, kExpectedStrings[i].name);
        if (!sym || !*sym) {
            fprintf(stderr, "FAIL: missing or NULL CFString %s\n", kExpectedStrings[i].name);
            failures++;
            continue;
        }
        char buf[512];
        if (!CFStringGetCString(*sym, buf, sizeof(buf), kCFStringEncodingUTF8)) {
            fprintf(stderr, "FAIL: CFStringGetCString failed for %s\n", kExpectedStrings[i].name);
            failures++;
            continue;
        }
        CFIndex used = 0;
        CFStringGetBytes(*sym, CFRangeMake(0, CFStringGetLength(*sym)), kCFStringEncodingUTF8, 0, false, NULL, 0, &used);
        if ((size_t)used != strlen(kExpectedStrings[i].value) || strcmp(buf, kExpectedStrings[i].value) != 0) {
            fprintf(stderr, "FAIL: %s got \"%s\" (len %ld), expected \"%s\"\n",
                    kExpectedStrings[i].name, buf, (long)used, kExpectedStrings[i].value);
            failures++;
        }
    }

    total++;
    const char *const *ver = (const char *const *)dlsym(h, "kCMCaptureDeviceSCMVersion");
    if (!ver || !*ver) {
        fprintf(stderr, "FAIL: missing or NULL kCMCaptureDeviceSCMVersion\n");
        failures++;
    }

    for (size_t i = 0; i < sizeof(kExpectedFuncs) / sizeof(kExpectedFuncs[0]); i++) {
        total++;
        void *(*fn)(void) = (void *(*)(void))dlsym(h, kExpectedFuncs[i]);
        if (!fn) {
            fprintf(stderr, "FAIL: missing function %s\n", kExpectedFuncs[i]);
            failures++;
            continue;
        }
        if (fn() != NULL || fn() != NULL) {
            fprintf(stderr, "FAIL: stub %s returned non-NULL\n", kExpectedFuncs[i]);
            failures++;
        }
    }

    if (failures != 0) {
        fprintf(stderr, "FAIL: %d/%d checks failed\n", failures, total);
        return 1;
    }
    printf("PASS: verified %d CMCaptureDevice symbols\n", total);
    return 0;
}
