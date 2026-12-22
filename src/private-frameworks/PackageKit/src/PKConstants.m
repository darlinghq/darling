/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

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

#import <PackageKit/PKConstants.h>

// INFERENCE: the values of these string constants are not public; each is its own name, the usual
// convention for string keys and notification names. Constants that are really paths or MIME types
// (PKReceipt*ReceiptsPath) are set from a probe below.
NSString * const PKCoreShoveDstAttributesKey = @"PKCoreShoveDstAttributesKey";
NSString * const PKCoreShoveFailingCallKey = @"PKCoreShoveFailingCallKey";
NSString * const PKCoreShoveLineNumberKey = @"PKCoreShoveLineNumberKey";
NSString * const PKCoreShoveProjVersionKey = @"PKCoreShoveProjVersionKey";
NSString * const PKCoreShoveSrcAttributesKey = @"PKCoreShoveSrcAttributesKey";
NSString * const PKCoreShoveSrcPathKey = @"PKCoreShoveSrcPathKey";
NSString * const PKDistributionChoiceChecked = @"PKDistributionChoiceChecked";
NSString * const PKDistributionChoiceChildrenKey = @"PKDistributionChoiceChildrenKey";
NSString * const PKDistributionChoiceCustomLocation = @"PKDistributionChoiceCustomLocation";
NSString * const PKDistributionChoiceCustomLocationAllowAlternateVolumes = @"PKDistributionChoiceCustomLocationAllowAlternateVolumes";
NSString * const PKDistributionChoiceCustomLocationIsSelfContained = @"PKDistributionChoiceCustomLocationIsSelfContained";
NSString * const PKDistributionChoiceDescription = @"PKDistributionChoiceDescription";
NSString * const PKDistributionChoiceDescriptionMIMEType = @"PKDistributionChoiceDescriptionMIMEType";
NSString * const PKDistributionChoiceEnabled = @"PKDistributionChoiceEnabled";
NSString * const PKDistributionChoiceInitialChecked = @"PKDistributionChoiceInitialChecked";
NSString * const PKDistributionChoiceInitialEnabled = @"PKDistributionChoiceInitialEnabled";
NSString * const PKDistributionChoiceInitialVisible = @"PKDistributionChoiceInitialVisible";
NSString * const PKDistributionChoicesDidChangeNotification = @"PKDistributionChoicesDidChangeNotification";
NSString * const PKDistributionChoiceTitle = @"PKDistributionChoiceTitle";
NSString * const PKDistributionChoiceVersion = @"PKDistributionChoiceVersion";
NSString * const PKDistributionChoiceVisible = @"PKDistributionChoiceVisible";
NSString * const PKDistributionLicense = @"PKDistributionLicense";
NSString * const PKDistributionOptionsAllowExternalScripts = @"PKDistributionOptionsAllowExternalScripts";
NSString * const PKDistributionOptionsHostArchitectures = @"PKDistributionOptionsHostArchitectures";
NSString * const PKDistributionOptionsPredicateOnly = @"PKDistributionOptionsPredicateOnly";
NSString * const PKDistributionOptionsRequireJavaScript = @"PKDistributionOptionsRequireJavaScript";
NSString * const PKDistributionOptionsRootVolumeOnly = @"PKDistributionOptionsRootVolumeOnly";
NSString * const PKDistributionOptionsType = @"PKDistributionOptionsType";
NSString * const PKDistributionOptionsTypeConfigData = @"PKDistributionOptionsTypeConfigData";
NSString * const PKDistributionOptionsTypeFirmware = @"PKDistributionOptionsTypeFirmware";
NSString * const PKDistributionPackageActive = @"PKDistributionPackageActive";
NSString * const PKDistributionPackageAuthLevel = @"PKDistributionPackageAuthLevel";
NSString * const PKDistributionPackageInstallEnvironment = @"PKDistributionPackageInstallEnvironment";
NSString * const PKDistributionPackageInstallSize = @"PKDistributionPackageInstallSize";
NSString * const PKDistributionPackageMustCloseAppsKey = @"PKDistributionPackageMustCloseAppsKey";
NSString * const PKDistributionPackageReferencesKey = @"PKDistributionPackageReferencesKey";
NSString * const PKDistributionPackageRestartAction = @"PKDistributionPackageRestartAction";
NSString * const PKDistributionPackageScriptSuffix = @"PKDistributionPackageScriptSuffix";
NSString * const PKDistributionPackageVersion = @"PKDistributionPackageVersion";
NSString * const PKDistributionReadme = @"PKDistributionReadme";
// Observed on a real Mac (runtime probe, macOS 26.1): the value is "mime-type".
NSString * const PKDistributionResourceMIMEType = @"mime-type";
NSString * const PKDownloaderAdditionalReferenceOptionChunklistSize = @"PKDownloaderAdditionalReferenceOptionChunklistSize";
NSString * const PKDownloaderAdditionalReferenceOptionChunklistURL = @"PKDownloaderAdditionalReferenceOptionChunklistURL";
NSString * const PKDownloadError = @"PKDownloadError";
NSString * const PKInstallPackageIdentifierKey = @"PKInstallPackageIdentifierKey";
NSString * const PKInstallRequestItemClientProcessName = @"PKInstallRequestItemClientProcessName";
NSString * const PKInstallRequestItemContentType = @"PKInstallRequestItemContentType";
NSString * const PKInstallRequestItemDisplayName = @"PKInstallRequestItemDisplayName";
NSString * const PKPackageInfoExternalPayloadPath = @"PKPackageInfoExternalPayloadPath";
NSString * const PKPackageInfoPayloadInstallSize = @"PKPackageInfoPayloadInstallSize";
NSString * const PKPackageReferenceAdditionalInfoString = @"PKPackageReferenceAdditionalInfoString";
NSString * const PKPayloadNameLargeAndSegmented = @"PKPayloadNameLargeAndSegmented";
NSString * const PKPayloadNameRegular = @"PKPayloadNameRegular";
NSString * const PKProductNetEnabledType = @"PKProductNetEnabledType";
NSString * const PKProductSecureNetEnabledType = @"PKProductSecureNetEnabledType";
// Observed on macOS 26.1 (X20): relative path, no leading slash.
NSString * const PKReceiptStandardReceiptsPath = @"private/var/db/receipts";
// Observed on macOS 26.1 (X20): relative path, no leading slash.
NSString * const PKReceiptSystemContentReceiptsPath = @"System/Library/Receipts";
// Observed on macOS 26.1 (X20): relative path, no leading slash.
NSString * const PKReceiptSystemDataContentReceiptsPath = @"Library/Apple/System/Library/Receipts";
NSString * const PKURLTransportErrorDomain = @"PKURLTransportErrorDomain";

// Observed on a real Mac (runtime probe, macOS 26.1): a non-object holding the integer 2, so a plain
// integer constant, not an object pointer.
const NSInteger kPackageInfoMaximumSupportedFormatVersion = 2;
