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

// The scanner part of the ICA API of Mac OS X (parameter blocks, completion routines and notifications).

#ifndef __ICAAPPLICATION__
#define __ICAAPPLICATION__

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma pack(push, 2)

typedef OSErr ICAError;
typedef UInt32 ICAObject;
typedef UInt32 ICASessionID;
typedef ICASessionID ICAScannerSessionID;

enum {
    kICACommunicationErr                = -9900,
    kICADeviceNotFoundErr               = -9901,
    kICADeviceNotOpenErr                = -9902,
    kICAFileCorruptedErr                = -9903,
    kICAIOPendingErr                    = -9904,
    kICAInvalidObjectErr                = -9905,
    kICAInvalidPropertyErr              = -9906,
    kICAIndexOutOfRangeErr              = -9907,
    kICAPropertyTypeNotFoundErr         = -9908,
    kICACannotYieldDevice               = -9909,
    kICADataTypeNotFoundErr             = -9910,
    kICADeviceMemoryAllocationErr       = -9911,
    kICADeviceInternalErr               = -9912,
    kICADeviceInvalidParamErr           = -9913,
    kICADeviceAlreadyOpenErr            = -9914,
    kICADeviceLocationIDNotFoundErr     = -9915,
    kICADeviceGUIDNotFoundErr           = -9916,
    kICADeviceIOServicePathNotFoundErr  = -9917,
    kICADeviceUnsupportedErr            = -9918,
    kICAFrameworkInternalErr            = -9919,
    kICAExtensionInternalErr            = -9920,
    kICAInvalidSessionErr               = -9921,
    kICASandboxViolation                = -9922,
    kICASecureSessionRequired           = -9923,
};

typedef struct ICAHeader {
    ICAError err;
    unsigned long refcon;
} ICAHeader;

// The pb argument is the parameter block that was passed to the call.
typedef void (*ICACompletion)(ICAHeader *pb);
typedef void (*ICANotification)(CFStringRef notificationType, CFDictionaryRef notificationDictionary);

typedef struct ICAGetDeviceListPB {
    ICAHeader header;
    ICAObject object;
} ICAGetDeviceListPB;

typedef struct ICACopyObjectPropertyDictionaryPB {
    ICAHeader header;
    ICAObject object;
    CFDictionaryRef *theDict;
} ICACopyObjectPropertyDictionaryPB;

typedef struct ICARegisterForEventNotificationPB {
    ICAHeader header;
    ICAObject objectOfInterest;
    CFArrayRef eventsOfInterest;
    ICANotification notificationProc;
    CFDictionaryRef options;
} ICARegisterForEventNotificationPB;

typedef struct ICAScannerOpenSessionPB {
    ICAHeader header;
    ICAObject object;
    ICAScannerSessionID sessionID;
} ICAScannerOpenSessionPB;

typedef struct ICAScannerCloseSessionPB {
    ICAHeader header;
    ICAScannerSessionID sessionID;
} ICAScannerCloseSessionPB;

typedef struct ICAScannerInitializePB {
    ICAHeader header;
    ICAScannerSessionID sessionID;
} ICAScannerInitializePB;

typedef struct ICAScannerGetParametersPB {
    ICAHeader header;
    ICAScannerSessionID sessionID;
    CFMutableDictionaryRef theDict;
} ICAScannerGetParametersPB;

typedef struct ICAScannerSetParametersPB {
    ICAHeader header;
    ICAScannerSessionID sessionID;
    CFMutableDictionaryRef theDict;
} ICAScannerSetParametersPB;

typedef struct ICAScannerStatusPB {
    ICAHeader header;
    ICAScannerSessionID sessionID;
    UInt32 status;
} ICAScannerStatusPB;

typedef struct ICAScannerStartPB {
    ICAHeader header;
    ICAScannerSessionID sessionID;
} ICAScannerStartPB;

#pragma pack(pop)

// With a NULL completion routine a call is synchronous.
extern ICAError ICAGetDeviceList(ICAGetDeviceListPB *pb, ICACompletion completion);
extern ICAError ICACopyObjectPropertyDictionary(ICACopyObjectPropertyDictionaryPB *pb, ICACompletion completion);
extern ICAError ICARegisterForEventNotification(ICARegisterForEventNotificationPB *pb, ICACompletion completion);
extern ICAError ICAScannerOpenSession(ICAScannerOpenSessionPB *pb, ICACompletion completion);
extern ICAError ICAScannerCloseSession(ICAScannerCloseSessionPB *pb, ICACompletion completion);
extern ICAError ICAScannerInitialize(ICAScannerInitializePB *pb, ICACompletion completion);
extern ICAError ICAScannerGetParameters(ICAScannerGetParametersPB *pb, ICACompletion completion);
extern ICAError ICAScannerSetParameters(ICAScannerSetParametersPB *pb, ICACompletion completion);
extern ICAError ICAScannerStatus(ICAScannerStatusPB *pb, ICACompletion completion);
extern ICAError ICAScannerStart(ICAScannerStartPB *pb, ICACompletion completion);

extern const CFStringRef kICADevicesArrayKey;
extern const CFStringRef kICAObjectKey;
extern const CFStringRef kICAObjectNameKey;
extern const CFStringRef kICAUSBVendorIDKey;
extern const CFStringRef kICAUSBProductIDKey;
extern const CFStringRef kICADeviceTypeKey;
extern const CFStringRef kICAExecutableArchitectureKey;
extern const CFStringRef kICARemoteDeviceKey;
extern const CFStringRef kICADeviceSharedKey;
extern const CFStringRef kICADeviceWebSharedKey;
extern const CFStringRef kICADeviceUsedKey;
extern const CFStringRef kICABonjourServiceTypeKey;
extern const CFStringRef kICABonjourServiceNameKey;
extern const CFStringRef kICABonjourTXTRecordKey;
extern const CFStringRef kICADeviceCapabilitiesKey;
extern const CFStringRef kICALockStatusKey;
extern const CFStringRef kICADataPropertyKey;
extern const CFStringRef kICADataTypeKey;
extern const CFStringRef kICADataSizeKey;
extern const CFStringRef kICAThumbnailPropertyKey;
extern const CFStringRef kICAThumbnailSizeKey;
extern const CFStringRef kICARawKey;
extern const CFStringRef kICAMediaHeightKey;
extern const CFStringRef kICAMediaWidthKey;
extern const CFStringRef kICACreationDateStringKey;
extern const CFStringRef kICAModificationDateStringKey;
extern const CFStringRef kMetaDataDictionaryKey;
extern const CFStringRef kICAMediaDurationInSecondsKey;
extern const CFStringRef kICADeviceTypeCamera;
extern const CFStringRef kICADeviceTypeScanner;
extern const CFStringRef kICAUSBTransportType;
extern const CFStringRef kICAFireWireTransportType;
extern const CFStringRef kICABluetoothTransportType;
extern const CFStringRef kICATCPIPTransportType;
extern const CFStringRef kICASCSITransportType;
extern const CFStringRef kICATWAINTransportType;
extern const CFStringRef kICADeviceBrowserDeviceRefKey;
extern const CFStringRef kICADeviceModulePathKey;
extern const CFStringRef kICADeviceIconPathKey;
extern const CFStringRef kICATransportTypeKey;
extern const CFStringRef kICABluetoothAddressKey;
extern const CFStringRef kICAUSBLocationIDKey;
extern const CFStringRef kICAFireWireGUIDKey;
extern const CFStringRef kICAIOServicePathKey;
extern const CFStringRef kICAIPAddressKey;
extern const CFStringRef kICAIPPortKey;
extern const CFStringRef kICAIPNameKey;
extern const CFStringRef kICAIPGUIDKey;
extern const CFStringRef kICATWAINDSPathKey;
extern const CFStringRef kICAUserAssignedDeviceNameKey;
extern const CFStringRef kICANotificationTypeObjectAdded;
extern const CFStringRef kICANotificationTypeObjectRemoved;
extern const CFStringRef kICANotificationTypeObjectInfoChanged;
extern const CFStringRef kICANotificationTypeStoreAdded;
extern const CFStringRef kICANotificationTypeStoreRemoved;
extern const CFStringRef kICANotificationTypeStoreFull;
extern const CFStringRef kICANotificationTypeStoreInfoChanged;
extern const CFStringRef kICANotificationTypeDeviceAdded;
extern const CFStringRef kICANotificationTypeDeviceRemoved;
extern const CFStringRef kICANotificationTypeDeviceInfoChanged;
extern const CFStringRef kICANotificationTypeDevicePropertyChanged;
extern const CFStringRef kICANotificationTypeDeviceWasReset;
extern const CFStringRef kICANotificationTypeDeviceStatusInfo;
extern const CFStringRef kICANotificationTypeDeviceStatusError;
extern const CFStringRef kICANotificationTypeCaptureComplete;
extern const CFStringRef kICANotificationTypeRequestObjectTransfer;
extern const CFStringRef kICANotificationTypeTransactionCanceled;
extern const CFStringRef kICANotificationTypeUnreportedStatus;
extern const CFStringRef kICANotificationTypeProprietary;
extern const CFStringRef kICANotificationTypeDeviceConnectionProgress;
extern const CFStringRef kICANotificationTypeDownloadProgressStatus;
extern const CFStringRef kICANotificationTypeScanProgressStatus;
extern const CFStringRef kICANotificationTypeScannerSessionClosed;
extern const CFStringRef kICANotificationTypeScannerScanDone;
extern const CFStringRef kICANotificationTypeScannerPageDone;
extern const CFStringRef kICANotificationTypeScannerButtonPressed;
extern const CFStringRef kICANotificationTypeScannerOverviewOverlayAvailable;
extern const CFStringRef kICAErrorKey;
extern const CFStringRef kICARefconKey;
extern const CFStringRef kICANotificationICAObjectKey;
extern const CFStringRef kICANotificationDeviceICAObjectKey;
extern const CFStringRef kICANotificationDeviceListICAObjectKey;
extern const CFStringRef kICANotificationClassKey;
extern const CFStringRef kICANotificationTypeKey;
extern const CFStringRef kICANotificationRawEventKey;
extern const CFStringRef kICANotificationDataKey;
extern const CFStringRef kICANotificationDataSizeKey;
extern const CFStringRef kICANotificationDataCookieKey;
extern const CFStringRef kICANotificationImageKey;
extern const CFStringRef kICANotificationImageWidthKey;
extern const CFStringRef kICANotificationImageHeightKey;
extern const CFStringRef kICANotificationImageBytesPerRowKey;
extern const CFStringRef kICANotificationImageStartRowKey;
extern const CFStringRef kICANotificationImageNumberOfRowsKey;
extern const CFStringRef kICANotificationImageDataKey;
extern const CFStringRef kICANotificationImageDataSizeKey;
extern const CFStringRef kICANotificationDataIsBigEndianKey;
extern const CFStringRef kICANotificationScannerDocumentNameKey;
extern const CFStringRef kICANotificationScannerButtonTypeKey;
extern const CFStringRef kICANotificationNumerOfImagesRemainingKey;
extern const CFStringRef kICANotificationPercentDownloadedKey;
extern const CFStringRef kICANotificationSubTypeKey;
extern const CFStringRef kICANotificationSubTypeWarmUpStarted;
extern const CFStringRef kICANotificationSubTypeWarmUpDone;
extern const CFStringRef kICANotificationVendorErrorCodeKey;
extern const CFStringRef kICANotificationSubTypePerformOverviewScan;
extern const CFStringRef kICANotificationSubTypeDocumentLoaded;
extern const CFStringRef kICANotificationSubTypeDocumentNotLoaded;
extern const CFStringRef kICANotificationClassPTPStandard;
extern const CFStringRef kICANotificationClassPTPVendor;
extern const CFStringRef kICANotificationClassProprietary;
extern const CFStringRef kICADevicePropUndefined;
extern const CFStringRef kICADevicePropBatteryLevel;
extern const CFStringRef kICADevicePropFunctionalMode;
extern const CFStringRef kICADevicePropImageSize;
extern const CFStringRef kICADevicePropCompressionSetting;
extern const CFStringRef kICADevicePropWhiteBalance;
extern const CFStringRef kICADevicePropRGBGain;
extern const CFStringRef kICADevicePropFNumber;
extern const CFStringRef kICADevicePropFocalLength;
extern const CFStringRef kICADevicePropFocusDistance;
extern const CFStringRef kICADevicePropFocusMode;
extern const CFStringRef kICADevicePropExposureMeteringMode;
extern const CFStringRef kICADevicePropFlashMode;
extern const CFStringRef kICADevicePropExposureTime;
extern const CFStringRef kICADevicePropExposureProgramMode;
extern const CFStringRef kICADevicePropExposureIndex;
extern const CFStringRef kICADevicePropExposureBiasCompensation;
extern const CFStringRef kICADevicePropDateTime;
extern const CFStringRef kICADevicePropCaptureDelay;
extern const CFStringRef kICADevicePropStillCaptureMode;
extern const CFStringRef kICADevicePropContrast;
extern const CFStringRef kICADevicePropSharpness;
extern const CFStringRef kICADevicePropDigitalZoom;
extern const CFStringRef kICADevicePropEffectMode;
extern const CFStringRef kICADevicePropBurstNumber;
extern const CFStringRef kICADevicePropBurstInterval;
extern const CFStringRef kICADevicePropTimelapseNumber;
extern const CFStringRef kICADevicePropTimelapseInterval;
extern const CFStringRef kICADevicePropFocusMeteringMode;
extern const CFStringRef kICADevicePropUploadURL;
extern const CFStringRef kICADevicePropArtist;
extern const CFStringRef kICADevicePropCopyrightInfo;

#ifdef __cplusplus
}
#endif

#endif
