/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>

static int verbose = 0;

__attribute__((constructor))
static void initme(void) {
    verbose = getenv("STUB_VERBOSE") != NULL;
}

#define CMCAPTURE_STUB_ONCE(name) do { \
    static int logged = 0; \
    if (verbose && !__atomic_load_n(&logged, __ATOMIC_RELAXED) \
            && !__atomic_exchange_n(&logged, 1, __ATOMIC_RELAXED)) { \
        fprintf(stderr, "STUB: %s called\n", name); \
    } \
} while (0)

// Exported as a non-CFString pointer observed at the API boundary; target was not read.
const char *const kCMCaptureDeviceSCMVersion = "";

const CFStringRef kFigCaptureAddAttachmentsOptionsKey_SelectedAttachmentKeys = CFSTR("SelectedAttachmentKeys");
const CFStringRef kFigCaptureDeviceNotificationPayloadKey_ErrorStatus = CFSTR("ErrorStatus");
const CFStringRef kFigCaptureDeviceNotificationPayloadKey_UniqueID = CFSTR("UniqueID");
const CFStringRef kFigCaptureDeviceNotificationPayloadKey_Value = CFSTR("Value");
const CFStringRef kFigCaptureDeviceNotification_BatteryLevelChanged = CFSTR("BatteryLevelChanged");
const CFStringRef kFigCaptureDeviceNotification_BatteryStateChanged = CFSTR("BatteryStateChanged");
const CFStringRef kFigCaptureDeviceNotification_CMIODeviceTrackingActiveChanged = CFSTR("DeviceTrackingActiveChanged");
const CFStringRef kFigCaptureDeviceNotification_DeviceNoLongerAvailable = CFSTR("DeviceNoLongerAvailable");
const CFStringRef kFigCaptureDeviceNotification_HiddenStateChanged = CFSTR("HiddenStateChanged");
const CFStringRef kFigCaptureDeviceNotification_ReadyToUnhideChanged = CFSTR("ReadyToUnhideChanged");
const CFStringRef kFigCaptureDeviceNotification_SensorAccessRevoked = CFSTR("SensorAccessRevoked");
const CFStringRef kFigCaptureDeviceNotification_StreamArrayChanged = CFSTR("StreamArrayChanged");
const CFStringRef kFigCaptureDeviceNotification_UnrecoverableError = CFSTR("UnrecoverableError");
const CFStringRef kFigCaptureDeviceProperty_BatteryLevel = CFSTR("BatteryLevel");
const CFStringRef kFigCaptureDeviceProperty_BatteryState = CFSTR("BatteryState");
const CFStringRef kFigCaptureDeviceProperty_CMIODockedTrackingActive = CFSTR("DockedTrackingActive");
const CFStringRef kFigCaptureDeviceProperty_CMIOExtensionDeviceID = CFSTR("CMIOExtensionDeviceID");
const CFStringRef kFigCaptureDeviceProperty_CMIOExtensionPropertyArray = CFSTR("CMIOExtensionPropertyArray");
const CFStringRef kFigCaptureDeviceProperty_Clock = CFSTR("Clock");
const CFStringRef kFigCaptureDeviceProperty_ContinuityDeviceUniqueID = CFSTR("ContinuityDeviceUniqueID");
const CFStringRef kFigCaptureDeviceProperty_Hidden = CFSTR("Hidden");
const CFStringRef kFigCaptureDeviceProperty_ReadyToUnhide = CFSTR("ReadyToUnhide");
const CFStringRef kFigCaptureDeviceProperty_StreamArray = CFSTR("StreamArray");
const CFStringRef kFigCaptureDeviceRequestControlOfStreamsOptionsKey_ClientPriority = CFSTR("ClientPriority");
const CFStringRef kFigCaptureDeviceRequestControlOfStreamsOptionsKey_DefaultFormatIndexDisabled = CFSTR("DefaultFormatIndexDisabled");
const CFStringRef kFigCaptureISPProcessingSessionConfigurationKey_SessionType = CFSTR("SessionType");
const CFStringRef kFigCaptureISPProcessingSessionInputID_ImageBuffer = CFSTR("SessionInputImageBuffer");
const CFStringRef kFigCaptureISPProcessingSessionInputID_StyleEngineCoefficients = CFSTR("StyleEngineCoefficients");
const CFStringRef kFigCaptureISPProcessingSessionInputID_StyleEngineWeightSegmentMap = CFSTR("StyleEngineWeightSegmentMap");
const CFStringRef kFigCaptureISPProcessingSessionInputID_StyleSpotlightTargetThumbnail = CFSTR("SpotlightTargetThumbnail");
const CFStringRef kFigCaptureISPProcessingSessionOutputID_IntermediateTap = CFSTR("IntermediateTap");
const CFStringRef kFigCaptureISPProcessingSessionOutputID_PrimaryScaler = CFSTR("PrimaryScaler");
const CFStringRef kFigCaptureISPProcessingSessionOutputID_PrimaryScalerLowRes = CFSTR("PrimaryScalerLowRes");
const CFStringRef kFigCaptureISPProcessingSessionOutputID_SecondaryScaler = CFSTR("SecondaryScaler");
const CFStringRef kFigCaptureISPProcessingSessionOutputID_SpotlightMatrix = CFSTR("SpotlightMatrix");
const CFStringRef kFigCaptureISPProcessingSessionOutputID_Vision = CFSTR("Vision");
const CFStringRef kFigCaptureISPProcessingSessionOutputParameterKey_InputCropRect = CFSTR("InputCropRect");
const CFStringRef kFigCaptureISPProcessingSessionParameterKey_MetadataDictionary = CFSTR("MetadataDictionary");
const CFStringRef kFigCaptureISPProcessingSessionParameterKey_OutputParameters = CFSTR("OutputParameters");
const CFStringRef kFigCaptureISPProcessingSessionParameterKey_SessionTypeSpecificParameters = CFSTR("SessionTypeSpecificParameters");
const CFStringRef kFigCaptureISPProcessingSessionProperty_DefaultProcessingParameters = CFSTR("DefaultProcessingParameters");
const CFStringRef kFigCaptureISPProcessingSessionProperty_DeferAdditionOfAttachments = CFSTR("DeferAdditionOfAttachments");
const CFStringRef kFigCaptureISPProcessingSessionProperty_InputPixelBufferAttributes = CFSTR("InputPixelBufferAttributes");
const CFStringRef kFigCaptureISPProcessingSessionProperty_OutputHandler = CFSTR("OutputHandler");
const CFStringRef kFigCaptureISPProcessingSessionProperty_OutputPixelBufferAttributes = CFSTR("OutputPixelBufferAttributes");
const CFStringRef kFigCaptureISPProcessingSessionProperty_SupportedInputs = CFSTR("SupportedInputs");
const CFStringRef kFigCaptureISPProcessingSessionProperty_SupportedOutputs = CFSTR("SupportedOutputs");
const CFStringRef kFigCapturePropertyReadWriteStatusKey = CFSTR("ReadWriteStatus");
const CFStringRef kFigCapturePropertyReadWriteStatus_ReadOnly = CFSTR("ReadOnly");
const CFStringRef kFigCapturePropertyReadWriteStatus_ReadWrite = CFSTR("ReadWrite");
const CFStringRef kFigCapturePropertyReadWriteStatus_WriteOnly = CFSTR("WriteOnly");
const CFStringRef kFigCapturePropertyShouldBeSerializedKey = CFSTR("ShouldBeSerialized");
const CFStringRef kFigCapturePropertyTypeKey = CFSTR("PropertyType");
const CFStringRef kFigCapturePropertyType_Allocator = CFSTR("Allocator");
const CFStringRef kFigCapturePropertyType_Boolean = CFSTR("Boolean");
const CFStringRef kFigCapturePropertyType_BufferQueue = CFSTR("BufferQueue");
const CFStringRef kFigCapturePropertyType_Clock = CFSTR("Clock");
const CFStringRef kFigCapturePropertyType_Collection = CFSTR("Collection");
const CFStringRef kFigCapturePropertyType_Data = CFSTR("Data");
const CFStringRef kFigCapturePropertyType_Enumeration = CFSTR("Enumeration");
const CFStringRef kFigCapturePropertyType_FormatDescription = CFSTR("FormatDescription");
const CFStringRef kFigCapturePropertyType_Number = CFSTR("Number");
const CFStringRef kFigCapturePropertyType_PixelBuffer = CFSTR("PixelBuffer");
const CFStringRef kFigCapturePropertyType_String = CFSTR("String");
const CFStringRef kFigCapturePropertyType_Unused = CFSTR("Unused");
const CFStringRef kFigCaptureProperty_SupportedPropertiesDictionary = CFSTR("SupportedPropertiesDictionary");
const CFStringRef kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Attribute_MaxValue = CFSTR("CMIOExtensionPropertyAttributeMaxValue");
const CFStringRef kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Attribute_MinValue = CFSTR("CMIOExtensionPropertyAttributeMinValue");
const CFStringRef kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Attribute_Settable = CFSTR("CMIOExtensionPropertyAttributeSettable");
const CFStringRef kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Name = CFSTR("CMIOExtensionPropertyName");
const CFStringRef kFigCaptureStreamNotificationCMIOExtensionPropertyKey_UniqueID = CFSTR("UniqueID");
const CFStringRef kFigCaptureStreamNotificationCMIOExtensionPropertyKey_Value = CFSTR("CMIOExtensionPropertyValue");
const CFStringRef kFigCaptureStreamNotificationPayloadKey_EventTimeStamp = CFSTR("EventTimeStamp");
const CFStringRef kFigCaptureStreamNotification_CMIOCenterStageFramingModeChanged = CFSTR("CMIOCenterStageFramingModeChanged");
const CFStringRef kFigCaptureStreamNotification_CMIOCenterStageRectOfInterestChanged = CFSTR("CMIOCenterStageRectOfInterestChanged");
const CFStringRef kFigCaptureStreamNotification_CMIOExtensionPropertyChanged = CFSTR("CMIOExtensionPropertyChanged");
const CFStringRef kFigCaptureStreamNotification_CMIOVideoZoomFactorChanged = CFSTR("CMIOVideoZoomFactorChanged");
const CFStringRef kFigCaptureStreamNotification_Discontinuity = CFSTR("Discontinuity");
const CFStringRef kFigCaptureStreamNotification_InUseByAnotherApplication = CFSTR("InUseByAnotherApplication");
const CFStringRef kFigCaptureStreamNotification_OverflowDetected = CFSTR("OverflowDetected");
const CFStringRef kFigCaptureStreamNotification_ResumedByUser = CFSTR("ResumedByUser");
const CFStringRef kFigCaptureStreamNotification_StreamControlRelinquishedByAnotherClient = CFSTR("StreamControlRelinquishedByAnotherClient");
const CFStringRef kFigCaptureStreamNotification_StreamControlTakenByAnotherClient = CFSTR("StreamControlTakenByAnotherClient");
const CFStringRef kFigCaptureStreamNotification_StreamInterruption_InterruptionEnded = CFSTR("StreamInterruption_InterruptionEnded");
const CFStringRef kFigCaptureStreamNotification_StreamInterruption_StopNow = CFSTR("StreamInterruption_StopNow");
const CFStringRef kFigCaptureStreamNotification_StreamStarted = CFSTR("StreamStarted");
const CFStringRef kFigCaptureStreamNotification_StreamStopped = CFSTR("StreamStopped");
const CFStringRef kFigCaptureStreamNotification_SuspendedByUser = CFSTR("SuspendedByUser");
const CFStringRef kFigCaptureStreamProperty_AutoAENow = CFSTR("AutoAENow");
const CFStringRef kFigCaptureStreamProperty_AutoFocusNow = CFSTR("AutoFocusNow");
const CFStringRef kFigCaptureStreamProperty_BackgroundBlurSupported = CFSTR("BackgroundBlurSupported");
const CFStringRef kFigCaptureStreamProperty_BackgroundReplacementSupported = CFSTR("BackgroundReplacementSupported");
const CFStringRef kFigCaptureStreamProperty_BufferQueue = CFSTR("BufferQueue");
const CFStringRef kFigCaptureStreamProperty_CMIOBackgroundBlurAperture = CFSTR("CMIOBackgroundBlurAperture");
const CFStringRef kFigCaptureStreamProperty_CMIOBackgroundBlurEnabled = CFSTR("CMIOBackgroundBlurEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOBackgroundReplacementEnabled = CFSTR("CMIOBackgroundReplacementEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOBackgroundReplacementPixelBuffer = CFSTR("CMIOBackgroundReplacementPixelBuffer");
const CFStringRef kFigCaptureStreamProperty_CMIOCenterStageFramingMode = CFSTR("CMIOCenterStageFramingMode");
const CFStringRef kFigCaptureStreamProperty_CMIOCenterStageRectOfInterest = CFSTR("CMIOCenterStageRectOfInterest");
const CFStringRef kFigCaptureStreamProperty_CMIOCinematicFramingEnabled = CFSTR("CMIOCinematicFramingEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOCompanionDeskViewDeviceUUID = CFSTR("CMIOCompanionDeskViewDeviceUUID");
const CFStringRef kFigCaptureStreamProperty_CMIOCreatorID = CFSTR("CMIOCreatorID");
const CFStringRef kFigCaptureStreamProperty_CMIODeviceHasUltraWideCamera = CFSTR("DeviceHasUltraWideCamera");
const CFStringRef kFigCaptureStreamProperty_CMIODeviceHasWideCamera = CFSTR("DeviceHasWideCamera");
const CFStringRef kFigCaptureStreamProperty_CMIODeviceID = CFSTR("CMIODeviceID");
const CFStringRef kFigCaptureStreamProperty_CMIOFlashSupported = CFSTR("CMIOFlashSupported");
const CFStringRef kFigCaptureStreamProperty_CMIOGesturesEnabled = CFSTR("CMIOGesturesEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOLocation = CFSTR("CMIOLocation");
const CFStringRef kFigCaptureStreamProperty_CMIOManualFramingSupported = CFSTR("CMIOManualFramingSupported");
const CFStringRef kFigCaptureStreamProperty_CMIOReactionEffectsEnabled = CFSTR("CMIOReactionEffectsEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOSpecialDeviceType = CFSTR("CMIOSpecialDeviceType");
const CFStringRef kFigCaptureStreamProperty_CMIOStillImageMaxQualityPrioritization = CFSTR("CMIOStillImageMaxQualityPrioritization");
const CFStringRef kFigCaptureStreamProperty_CMIOStreamID = CFSTR("CMIOStreamID");
const CFStringRef kFigCaptureStreamProperty_CMIOStudioLightingEnabled = CFSTR("CMIOStudioLightingEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOStudioLightingIntensity = CFSTR("CMIOStudioLightingIntensity");
const CFStringRef kFigCaptureStreamProperty_CMIOSuppressedGesturesEnabled = CFSTR("CMIOSuppressedGesturesEnabled");
const CFStringRef kFigCaptureStreamProperty_CMIOTransportType = CFSTR("CMIOTransportType");
const CFStringRef kFigCaptureStreamProperty_CMIOVideoZoomFactor = CFSTR("CMIOVideoZoomFactor");
const CFStringRef kFigCaptureStreamProperty_ClientUIDeviceOrientation = CFSTR("ClientUIDeviceOrientation");
const CFStringRef kFigCaptureStreamProperty_Clock = CFSTR("Clock");
const CFStringRef kFigCaptureStreamProperty_CompressedStillImageCaptureSupported = CFSTR("CompressedStillImageCaptureSupported");
const CFStringRef kFigCaptureStreamProperty_DeferAdditionOfAttachments = CFSTR("DeferAdditionOfAttachments");
const CFStringRef kFigCaptureStreamProperty_FormatDescription = CFSTR("FormatDescription");
const CFStringRef kFigCaptureStreamProperty_FormatIndex = CFSTR("FormatIndex");
const CFStringRef kFigCaptureStreamProperty_InUseByAnotherApplication = CFSTR("InUseByAnotherApplication");
const CFStringRef kFigCaptureStreamProperty_LocalizedName = CFSTR("LocalizedName");
const CFStringRef kFigCaptureStreamProperty_ManualFramingDeviceType = CFSTR("ManualFramingDeviceType");
const CFStringRef kFigCaptureStreamProperty_Manufacturer = CFSTR("Manufacturer");
const CFStringRef kFigCaptureStreamProperty_MaximumAllowedFrameRate = CFSTR("MaximumAllowedFrameRate");
const CFStringRef kFigCaptureStreamProperty_MaximumFrameRate = CFSTR("MaximumFrameRate");
const CFStringRef kFigCaptureStreamProperty_MinimumFrameRate = CFSTR("MinimumFrameRate");
const CFStringRef kFigCaptureStreamProperty_ModelID = CFSTR("ModelID");
const CFStringRef kFigCaptureStreamProperty_NonLocalizedName = CFSTR("NonLocalizedName");
const CFStringRef kFigCaptureStreamProperty_ObjectsDetectionSupportedConfigurationKeys = CFSTR("ObjectsDetectionSupportedConfigurationKeys");
const CFStringRef kFigCaptureStreamProperty_ReactionEffectsSupported = CFSTR("ReactionEffectsSupported");
const CFStringRef kFigCaptureStreamProperty_StillImageBufferQueue = CFSTR("StillImageBufferQueue");
const CFStringRef kFigCaptureStreamProperty_StillImageCaptureNow = CFSTR("StillImageCaptureNow");
const CFStringRef kFigCaptureStreamProperty_StudioLightingSupported = CFSTR("StudioLightingSupported");
const CFStringRef kFigCaptureStreamProperty_SupportedFormatsArray = CFSTR("SupportedFormatsArray");
const CFStringRef kFigCaptureStreamProperty_SuspendedByUser = CFSTR("SuspendedByUser");
const CFStringRef kFigCaptureStreamProperty_UniqueID = CFSTR("UniqueID");
const CFStringRef kFigCaptureStreamStillImageCaptureNowKey_CMIOCompressedFormat = CFSTR("CMIOCompressedFormat");
const CFStringRef kFigCaptureStreamStillImageCaptureNowKey_CMIOFlashMode = CFSTR("CMIOFlashMode");
const CFStringRef kFigCaptureStreamStillImageCaptureNowKey_CMIOHighResolutionPhotoEnabled = CFSTR("CMIOHighResolutionPhotoEnabled");
const CFStringRef kFigCaptureStreamStillImageCaptureNowKey_CMIOMaxPhotoDimensionsHeight = CFSTR("CMIOMaxPhotoDimensionsHeight");
const CFStringRef kFigCaptureStreamStillImageCaptureNowKey_CMIOMaxPhotoDimensionsWidth = CFSTR("CMIOMaxPhotoDimensionsWidth");
const CFStringRef kFigCaptureStreamStillImageCaptureNowKey_CMIOQualityPrioritization = CFSTR("CMIOQualityPrioritization");
const CFStringRef kFigSupportedFormat_AudioMaxSampleRate = CFSTR("AudioMaxSampleRate");
const CFStringRef kFigSupportedFormat_AudioMinSampleRate = CFSTR("AudioMinSampleRate");
const CFStringRef kFigSupportedFormat_Experimental = CFSTR("Experimental");
const CFStringRef kFigSupportedFormat_FormatDescription = CFSTR("FormatDescription");
const CFStringRef kFigSupportedFormat_VideoBinningFactorHorizontal = CFSTR("VideoBinningFactorHorizontal");
const CFStringRef kFigSupportedFormat_VideoBinningFactorVertical = CFSTR("VideoBinningFactorVertical");
const CFStringRef kFigSupportedFormat_VideoIsBinned = CFSTR("VideoIsBinned");
const CFStringRef kFigSupportedFormat_VideoMaxFrameRate = CFSTR("VideoMaxFrameRate");
const CFStringRef kFigSupportedFormat_VideoMinFrameRate = CFSTR("VideoMinFrameRate");
const CFStringRef kFigSupportedFormat_VideoScaleFactor = CFSTR("VideoScaleFactor");

void *FigCaptureDeviceGetClassID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureDeviceGetClassID");
    return NULL;
}

void *FigCaptureDeviceGetFigBaseObject(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureDeviceGetFigBaseObject");
    return NULL;
}

void *FigCaptureDeviceGetNotificationCenter(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureDeviceGetNotificationCenter");
    return NULL;
}

void *FigCaptureDeviceGetTypeID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureDeviceGetTypeID");
    return NULL;
}

void *FigCaptureISPProcessingSessionGetClassID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureISPProcessingSessionGetClassID");
    return NULL;
}

void *FigCaptureISPProcessingSessionGetTypeID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureISPProcessingSessionGetTypeID");
    return NULL;
}

void *FigCaptureStreamGetClassID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureStreamGetClassID");
    return NULL;
}

void *FigCaptureStreamGetFigBaseObject(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureStreamGetFigBaseObject");
    return NULL;
}

void *FigCaptureStreamGetTypeID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureStreamGetTypeID");
    return NULL;
}

void *FigCaptureSynchronizedStreamsGroupGetClassID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureSynchronizedStreamsGroupGetClassID");
    return NULL;
}

void *FigCaptureSynchronizedStreamsGroupGetFigBaseObject(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureSynchronizedStreamsGroupGetFigBaseObject");
    return NULL;
}

void *FigCaptureSynchronizedStreamsGroupGetTypeID(void) {
    CMCAPTURE_STUB_ONCE("FigCaptureSynchronizedStreamsGroupGetTypeID");
    return NULL;
}
