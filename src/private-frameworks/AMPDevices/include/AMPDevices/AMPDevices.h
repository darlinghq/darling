/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef AMPDEVICES_H
#define AMPDEVICES_H

#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>

#ifndef AMPDEVICES_EXPORT
#define AMPDEVICES_EXPORT __attribute__((visibility("default")))
#endif

AMPDEVICES_EXPORT extern NSString * const AMPDeviceAppsCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserAlertStyleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserCancelButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserCheckboxTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserCheckboxValueKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserExplanationKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserMessageKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserOKButtonIsDestructiveKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserOKButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserOtherButtonShouldDismissKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserOtherButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserOtherButtonURLKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserTimeoutDismissButtonKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserTimeoutExplanationPluralKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserTimeoutExplanationSingularKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserTimeoutSecondsKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAskUserUUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceAudioCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupBuildVersionKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupContainsAppDataKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupDeviceNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupDisplayNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupGUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupICCID2Key;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupICCIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupIMEI2Key;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupIMEIKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupIsEncryptedKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupLastBackupDateKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupLastBackupSuccessKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupMEIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupPathKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupPhoneNumber2Key;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupPhoneNumberKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupProductNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupProductTypeKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupProductVersionKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupSerialNumberKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupSourceIdentifierKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupTargetIdentifierKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupTargetTypeDevice;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupTargetTypeKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBackupUniqueIdentifierKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceBooksCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceCategoriesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceCategoryBytesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceCategoryItemsKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceCategorySecondsKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassAppleTV;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassAudioAccessory;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassIBridge;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassIPad;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassIPhone;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassIPod;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassMac;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceClassWatch;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorMoreInfoURLKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportCancelButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportDefaultFileNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportErrors;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportHideSaveButtonKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportOKButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportUUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceErrorReportWindowTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceFreeCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceGamesCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceLogsCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceMobileBackupErrorDomain;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectAlbumIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectArtistIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectBookKitAssetIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectLibraryIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectPlaylistIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectPlaylistItemIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectTrackIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceObjectTrackInstanceIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelAllowedFileTypesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelAllowsMultipleSelectionKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelCanChooseDirectoriesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelCanChooseFilesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelCanCreateDirectoriesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelDirectoryURLKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelExtensionHiddenKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelPromptKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelTreatsFilePackagesAsDirectoriesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOpenPanelUUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceOtherCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePhotosCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordCancelButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordCheckboxTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordCheckboxValueKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordDefaultPasswordKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordDefaultUserNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordExplanationKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordHideCheckboxKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordHideUserNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordLockUserNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordMessageKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordOKButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordPasswordLabelKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordUUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordUserNameLabelKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordVerifyLabelKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePromptForPasswordVerifyPasswordKey;
AMPDEVICES_EXPORT extern NSString * const AMPDevicePurgeableCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportCancelButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportDefaultFileNameKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportHideSaveButtonKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportOKButtonTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportReportHeightKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportReportWidthKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportRichTextKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportSafetyInfoKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportUUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReportWindowTitleKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceReservedCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceSyncErrorDetailsKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceSyncErrorExplanationKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceSyncErrorLearnMoreURLKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceSyncErrorMessageKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceSyncErrorOSStatusKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceSyncErrorUUIDKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceTotalBytesKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceUserDataCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceVideoCategoryKey;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeActivation;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeAudiobooks;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeBooks;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeDefault;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeDisabled;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeMovies;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeMusic;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModePodcasts;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeRecovery;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeTVShows;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeUnpaired;
AMPDEVICES_EXPORT extern NSString * const AMPDeviceViewModeVideo;

/* GUESS: signatures unknown. */
AMPDEVICES_EXPORT void *GetNSImageForDeviceProperties(void);

AMPDEVICES_EXPORT @interface AMPDevice : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceAccessibilityPrefs : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceAutoFillPrefs : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceBatteryInfo : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceInfo : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceSetupInfo : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceSoftwareInfo : NSObject @end
AMPDEVICES_EXPORT @interface AMPDeviceSyncPrefs : NSObject @end
AMPDEVICES_EXPORT @interface AMPDevicesClient : NSObject @end
AMPDEVICES_EXPORT @interface AMPPhotoSyncPrefs : NSObject @end
AMPDEVICES_EXPORT @interface DeviceCollection : NSObject @end
AMPDEVICES_EXPORT @interface DeviceErrorReportViewController : NSViewController @end
AMPDEVICES_EXPORT @interface DeviceReportViewController : NSViewController @end
AMPDEVICES_EXPORT @interface PlaceholderView : NSView @end
AMPDEVICES_EXPORT @interface BluePlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface BrownPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface DarkGrayPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface GrayPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface GreenPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface LightGrayPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface PurplePlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface RedPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface SystemYellowPlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface WhitePlaceholderView : PlaceholderView @end
AMPDEVICES_EXPORT @interface YellowPlaceholderView : PlaceholderView @end

#endif
