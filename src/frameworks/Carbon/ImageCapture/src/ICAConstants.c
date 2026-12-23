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

// The exported string constants of the ICA API. The documentation gives no values; these are what the constants hold
// on Mac OS X 10.14.4 (black-box observation through dlsym), which exports all of these names; the ones that macOS
// 26.7.3 still exports hold the same values there.
// Test: tests/src/imagecapture_ica_scan.c

#include <CoreFoundation/CoreFoundation.h>

#define CONSTANT(name, value) __attribute__((visibility("default"))) const CFStringRef name = CFSTR(value)

CONSTANT(kICAAddMetaDataToFinderCommentKey, "addMetaDataToFinderComment");
CONSTANT(kICAAdjustCreationDateKey, "adjustCreationDate");
CONSTANT(kICAAudioCodecsKey, "audioCodecs");
CONSTANT(kICABIPVersionKey, "bipVersion");
CONSTANT(kICABluetoothAddressKey, "bluetoothAddress");
CONSTANT(kICABluetoothTransportType, "Bluetooth");
CONSTANT(kICABonjourServiceNameKey, "ICABonjourServiceNameKey");
CONSTANT(kICABonjourServiceTypeKey, "ICABonjourServiceTypeKey");
CONSTANT(kICABonjourTXTRecordKey, "ICABonjourTXTRecordKey");
CONSTANT(kICACreateCustomIconKey, "createCustomIcon");
CONSTANT(kICACreationDateStringKey, "creationDate");
CONSTANT(kICADataPropertyKey, "dataProperty");
CONSTANT(kICADataSizeKey, "dataSize");
CONSTANT(kICADataTypeKey, "dataType");
CONSTANT(kICADeleteAfterDownloadKey, "deleteAfterDownload");
CONSTANT(kICADeviceBrowserDeviceRefKey, "ICADeviceBrowserDeviceRefKey");
CONSTANT(kICADeviceCapabilitiesKey, "deviceCapabilities");
CONSTANT(kICADeviceDatabaseKey, "deviceDatabase");
CONSTANT(kICADeviceIconPathKey, "deviceIconPath");
CONSTANT(kICADeviceModulePathKey, "deviceModulePath");
CONSTANT(kICADeviceNameKey, "deviceName");
CONSTANT(kICADevicePropArtist, "ICADevicePropArtist");
CONSTANT(kICADevicePropBatteryLevel, "ICADevicePropBatteryLevel");
CONSTANT(kICADevicePropBurstInterval, "ICADevicePropBurstInterval");
CONSTANT(kICADevicePropBurstNumber, "ICADevicePropBurstNumber");
CONSTANT(kICADevicePropCaptureDelay, "ICADevicePropCaptureDelay");
CONSTANT(kICADevicePropCompressionSetting, "ICADevicePropCompressionSetting");
CONSTANT(kICADevicePropContrast, "ICADevicePropContrast");
CONSTANT(kICADevicePropCopyrightInfo, "ICADevicePropCopyrightInfo");
CONSTANT(kICADevicePropDateTime, "ICADevicePropDateTime");
CONSTANT(kICADevicePropDigitalZoom, "ICADevicePropDigitalZoom");
CONSTANT(kICADevicePropEffectMode, "ICADevicePropEffectMode");
CONSTANT(kICADevicePropExposureBiasCompensation, "ICADevicePropExposureBiasCompensation");
CONSTANT(kICADevicePropExposureIndex, "ICADevicePropExposureIndex");
CONSTANT(kICADevicePropExposureMeteringMode, "ICADevicePropExposureMeteringMode");
CONSTANT(kICADevicePropExposureProgramMode, "ICADevicePropExposureProgramMode");
CONSTANT(kICADevicePropExposureTime, "ICADevicePropExposureTime");
CONSTANT(kICADevicePropFlashMode, "ICADevicePropFlashMode");
CONSTANT(kICADevicePropFNumber, "ICADevicePropFNumber");
CONSTANT(kICADevicePropFocalLength, "ICADevicePropFocalLength");
CONSTANT(kICADevicePropFocusDistance, "ICADevicePropFocusDistance");
CONSTANT(kICADevicePropFocusMeteringMode, "ICADevicePropFocusMeteringMode");
CONSTANT(kICADevicePropFocusMode, "ICADevicePropExposureFocusMode");
CONSTANT(kICADevicePropFunctionalMode, "ICADevicePropFunctionalMode");
CONSTANT(kICADevicePropImageSize, "ICADevicePropImageSize");
CONSTANT(kICADevicePropRGBGain, "ICADevicePropRGBGain");
CONSTANT(kICADevicePropSharpness, "ICADevicePropSharpness");
CONSTANT(kICADevicePropStillCaptureMode, "ICADevicePropStillCaptureMode");
CONSTANT(kICADevicePropTimelapseInterval, "ICADevicePropTimelapseInterval");
CONSTANT(kICADevicePropTimelapseNumber, "ICADevicePropTimelapseNumber");
CONSTANT(kICADevicePropUndefined, "ICADevicePropUndefined");
CONSTANT(kICADevicePropUploadURL, "ICADevicePropUploadURL");
CONSTANT(kICADevicePropWhiteBalance, "ICADevicePropWhiteBalance");
CONSTANT(kICADevicesArrayKey, "devices");
CONSTANT(kICADeviceSharedKey, "shared");
CONSTANT(kICADeviceTypeCamera, "camera");
CONSTANT(kICADeviceTypeKey, "deviceType");
CONSTANT(kICADeviceTypeScanner, "scanner");
CONSTANT(kICADeviceUsedKey, "used");
CONSTANT(kICADeviceWebSharedKey, "webShared");
CONSTANT(kICADirPathKey, "dirPath");
CONSTANT(kICADisplayNameKey, "displayName");
CONSTANT(kICADontEmbedColorSyncProfileKey, "dontEmbedColorSyncProfile");
CONSTANT(kICAErrorKey, "ICAErrorKey");
CONSTANT(kICAExecutableArchitectureKey, "ICAExecutableArchitectureKey");
CONSTANT(kICAFileCreatorKey, "fileCreator");
CONSTANT(kICAFileTypeKey, "fileType");
CONSTANT(kICAFileUTTypeKey, "fileUTType");
CONSTANT(kICAFireWireGUIDKey, "firewireGUID");
CONSTANT(kICAFireWireTransportType, "FireWire");
CONSTANT(kICAIconFilePathKey, "iconFile");
CONSTANT(kICAInstancesKey, "instances");
CONSTANT(kICAIOServicePathKey, "ioServicePath");
CONSTANT(kICAIPAddressKey, "ipAddress");
CONSTANT(kICAIPGUIDKey, "ipGUID");
CONSTANT(kICAIPNameKey, "ipName");
CONSTANT(kICAIPPortKey, "ipPort");
CONSTANT(kICAKeywordsKey, "keywords");
CONSTANT(kICALockStatusKey, "lockStatus");
CONSTANT(kICAManualConnectDeviceRefKey, "manualConnectDeviceRef");
CONSTANT(kICAMediaDurationInSecondsKey, "ICAMediaDurationInSecondsKey");
CONSTANT(kICAMediaFormatsKey, "mediaFormats");
CONSTANT(kICAMediaHeightKey, "height");
CONSTANT(kICAMediaMaxDurationKey, "maxDuration");
CONSTANT(kICAMediaSizesKey, "sizes");
CONSTANT(kICAMediaWidthKey, "width");
CONSTANT(kICAModelNameKey, "modelName");
CONSTANT(kICAModificationDateStringKey, "modificationDate");
CONSTANT(kICANotificationClassKey, "ICANotificationClassKey");
CONSTANT(kICANotificationClassProprietary, "ICANotificationClassProprietary");
CONSTANT(kICANotificationClassPTPStandard, "ICANotificationClassPTPStandard");
CONSTANT(kICANotificationClassPTPVendor, "ICANotificationClassPTPVendor");
CONSTANT(kICANotificationDataCookieKey, "ICANotificationDataCookieKey");
CONSTANT(kICANotificationDataKey, "ICANotificationDataKey");
CONSTANT(kICANotificationDataSizeKey, "ICANotificationDataSizeKey");
CONSTANT(kICANotificationDeviceICAObjectKey, "ICANotificationDeviceICAObjectKey");
CONSTANT(kICANotificationDeviceListICAObjectKey, "ICANotificationDeviceListICAObjectKey");
CONSTANT(kICANotificationICAObjectKey, "ICANotificationICAObjectKey");
CONSTANT(kICANotificationImageBytesPerRowKey, "ICANotificationImageBytesPerRowKey");
CONSTANT(kICANotificationImageDataKey, "ICANotificationImageDataKey");
CONSTANT(kICANotificationImageDataSizeKey, "ICANotificationImageDataSizeKey");
CONSTANT(kICANotificationImageHeightKey, "ICANotificationImageHeightKey");
CONSTANT(kICANotificationImageKey, "ICANotificationImageKey");
CONSTANT(kICANotificationImageNumberOfRowsKey, "ICANotificationImageNumberOfRowsKey");
CONSTANT(kICANotificationImageStartRowKey, "ICANotificationImageStartRowKey");
CONSTANT(kICANotificationImageWidthKey, "ICANotificationImageWidthKey");
CONSTANT(kICANotificationNumerOfImagesRemainingKey, "ICANotificationNumerOfImagesRemainingKey");
CONSTANT(kICANotificationPercentDownloadedKey, "ICANotificationPercentDownloadedKey");
CONSTANT(kICANotificationRawEventKey, "ICANotificationRawEventKey");
CONSTANT(kICANotificationScannerButtonTypeKey, "ICANotificationScannerButtonTypeKey");
CONSTANT(kICANotificationScannerDocumentNameKey, "ICANotificationScannerDocumentNameKey");
CONSTANT(kICANotificationSubTypeDocumentLoaded, "ICANotificationSubTypeDocumentLoaded");
CONSTANT(kICANotificationSubTypeDocumentNotLoaded, "ICANotificationSubTypeDocumentNotLoaded");
CONSTANT(kICANotificationSubTypeKey, "ICANotificationSubTypeKey");
CONSTANT(kICANotificationSubTypePerformOverviewScan, "ICANotificationSubTypePerformOverviewScan");
CONSTANT(kICANotificationSubTypeWarmUpDone, "ICANotificationSubTypeWarmUpDone");
CONSTANT(kICANotificationSubTypeWarmUpStarted, "ICANotificationSubTypeWarmUpStarted");
CONSTANT(kICANotificationTypeCaptureComplete, "ICANotificationTypeCaptureComplete");
CONSTANT(kICANotificationTypeDeviceAdded, "ICANotificationTypeDeviceAdded");
CONSTANT(kICANotificationTypeDeviceConnectionProgress, "ICANotificationTypeDeviceConnectionProgress");
CONSTANT(kICANotificationTypeDeviceInfoChanged, "ICANotificationTypeDeviceInfoChanged");
CONSTANT(kICANotificationTypeDevicePropertyChanged, "ICANotificationTypeDevicePropertyChanged");
CONSTANT(kICANotificationTypeDeviceRemoved, "ICANotificationTypeDeviceRemoved");
CONSTANT(kICANotificationTypeDeviceStatusError, "ICANotificationTypeDeviceStatusError");
CONSTANT(kICANotificationTypeDeviceStatusInfo, "ICANotificationTypeDeviceStatusInfo");
CONSTANT(kICANotificationTypeDeviceWasReset, "ICANotificationTypeDeviceWasReset");
CONSTANT(kICANotificationTypeDownloadProgressStatus, "ICANotificationTypeDownloadProgressStatus");
CONSTANT(kICANotificationTypeKey, "ICANotificationTypeKey");
CONSTANT(kICANotificationTypeObjectAdded, "ICANotificationTypeObjectAdded");
CONSTANT(kICANotificationTypeObjectInfoChanged, "ICANotificationTypeObjectInfoChanged");
CONSTANT(kICANotificationTypeObjectRemoved, "ICANotificationTypeObjectRemoved");
CONSTANT(kICANotificationTypeProprietary, "ICANotificationTypeProprietary");
CONSTANT(kICANotificationTypeRequestObjectTransfer, "ICANotificationTypeRequestObjectTransfer");
CONSTANT(kICANotificationTypeScannerButtonPressed, "ICANotificationTypeScannerButtonPressed");
CONSTANT(kICANotificationTypeScannerOverviewOverlayAvailable, "ICANotificationTypeScannerOverviewOverlayAvailable");
CONSTANT(kICANotificationTypeScannerPageDone, "ICANotificationTypeScannerPageDone");
CONSTANT(kICANotificationTypeScannerScanDone, "ICANotificationTypeScannerScanDone");
CONSTANT(kICANotificationTypeScannerSessionClosed, "ICANotificationTypeScannerSessionClosed");
CONSTANT(kICANotificationTypeScanProgressStatus, "ICANotificationTypeScanProgressStatus");
CONSTANT(kICANotificationTypeStoreAdded, "ICANotificationTypeStoreAdded");
CONSTANT(kICANotificationTypeStoreFull, "ICANotificationTypeStoreFull");
CONSTANT(kICANotificationTypeStoreInfoChanged, "ICANotificationTypeStoreInfoChanged");
CONSTANT(kICANotificationTypeStoreRemoved, "ICANotificationTypeStoreRemoved");
CONSTANT(kICANotificationTypeTransactionCanceled, "ICANotificationTypeTransactionCanceled");
CONSTANT(kICANotificationTypeUnreportedStatus, "ICANotificationTypeUnreportedStatus");
CONSTANT(kICANotificationVendorErrorCodeKey, "ICANotificationVendorErrorCodeKey");
CONSTANT(kICAOBEXVersionKey, "obexVersion");
CONSTANT(kICAObjectKey, "objectID");
CONSTANT(kICAObjectNameKey, "name");
CONSTANT(kICAOrientationKey, "orientation");
CONSTANT(kICAOverwriteKey, "overwrite");
CONSTANT(kICAPhysicalTransportsKey, "physicalTransports");
CONSTANT(kICAPictureFolderKey, "pictureFolder");
CONSTANT(kICAProtocolKey, "protocol");
CONSTANT(kICARawKey, "raw");
CONSTANT(kICARefconKey, "ICARefconKey");
CONSTANT(kICARemoteDeviceKey, "remote");
CONSTANT(kICASaveAsFilenameKey, "saveAsFilename");
CONSTANT(kICASavedFilenameKey, "savedFilename");
CONSTANT(kICAScreenHeightKey, "screenHeight");
CONSTANT(kICAScreenWidthKey, "screenWidth");
CONSTANT(kICASCSITransportType, "SCSI");
CONSTANT(kICASoundFolderKey, "soundFolder");
CONSTANT(kICAStarRatingKey, "starRating");
CONSTANT(kICASupportedFeaturesKey, "supportedFeatures");
CONSTANT(kICASupportingSoftwaresKey, "supportingSoftwares");
CONSTANT(kICATCPIPTransportType, "TCP/IP");
CONSTANT(kICATelephoneNetworksKey, "telephoneNetworks");
CONSTANT(kICAThumbnailPropertyKey, "thumbnailProperty");
CONSTANT(kICAThumbnailSizeKey, "thumbnailSize");
CONSTANT(kICATransportTypeKey, "transportType");
CONSTANT(kICATWAINDSPathKey, "twainDSPath");
CONSTANT(kICATWAINTransportType, "TWAIN");
CONSTANT(kICAUSBLocationIDKey, "usbLocationID");
CONSTANT(kICAUSBProductIDKey, "productID");
CONSTANT(kICAUSBTransportType, "USB");
CONSTANT(kICAUSBVendorIDKey, "vendorID");
CONSTANT(kICAUserAssignedDeviceNameKey, "ICAUserAssignedDeviceNameKey");
CONSTANT(kICAVendorNameKey, "vendorName");
CONSTANT(kICAVideoCodecsKey, "videoCodecs");
CONSTANT(kICAVideoFolderKey, "videoFolder");
CONSTANT(kICAWMCVersionKey, "wmcVersion");
CONSTANT(kMetaDataDictionaryKey, "metadata");
