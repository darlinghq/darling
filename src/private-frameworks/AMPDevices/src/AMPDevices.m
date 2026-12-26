/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AMPDevices/AMPDevices.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "AMPDevices.m must be compiled with MRC (-fno-objc-arc)"
#endif

AMPDEVICES_EXPORT NSString * const AMPDeviceAppsCategoryKey = @"Apps";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserAlertStyleKey = @"AlertStyle";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserCancelButtonTitleKey = @"CancelButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserCheckboxTitleKey = @"CheckboxTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserCheckboxValueKey = @"CheckboxValue";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserExplanationKey = @"Explanation";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserMessageKey = @"Message";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserOKButtonIsDestructiveKey = @"OKButtonIsDestructive";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserOKButtonTitleKey = @"OKButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserOtherButtonShouldDismissKey = @"OtherButtonShouldDismiss";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserOtherButtonTitleKey = @"OtherButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserOtherButtonURLKey = @"OtherButtonURL";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserTimeoutDismissButtonKey = @"TimeoutDismissButton";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserTimeoutExplanationPluralKey = @"TimeoutExplanationPlural";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserTimeoutExplanationSingularKey = @"TimeoutExplanationSingular";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserTimeoutSecondsKey = @"TimeoutSeconds";
AMPDEVICES_EXPORT NSString * const AMPDeviceAskUserUUIDKey = @"UUID";
AMPDEVICES_EXPORT NSString * const AMPDeviceAudioCategoryKey = @"Audio";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupBuildVersionKey = @"Build Version";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupContainsAppDataKey = @"Contains Application Data";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupDeviceNameKey = @"Device Name";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupDisplayNameKey = @"Display Name";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupGUIDKey = @"GUID";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupICCID2Key = @"ICCID 2";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupICCIDKey = @"ICCID";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupIMEI2Key = @"IMEI 2";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupIMEIKey = @"IMEI";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupIsEncryptedKey = @"Is Encrypted";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupLastBackupDateKey = @"Last Backup Date";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupLastBackupSuccessKey = @"Backup Success";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupMEIDKey = @"MEID";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupPathKey = @"Backup Path";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupPhoneNumber2Key = @"Phone Number 2";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupPhoneNumberKey = @"Phone Number";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupProductNameKey = @"Product Name";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupProductTypeKey = @"Product Type";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupProductVersionKey = @"Product Version";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupSerialNumberKey = @"Serial Number";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupSourceIdentifierKey = @"Source Identifier";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupTargetIdentifierKey = @"Target Identifier";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupTargetTypeDevice = @"Device";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupTargetTypeKey = @"Target Type";
AMPDEVICES_EXPORT NSString * const AMPDeviceBackupUniqueIdentifierKey = @"Unique Identifier";
AMPDEVICES_EXPORT NSString * const AMPDeviceBooksCategoryKey = @"Books";
AMPDEVICES_EXPORT NSString * const AMPDeviceCategoriesKey = @"Categories";
AMPDEVICES_EXPORT NSString * const AMPDeviceCategoryBytesKey = @"Bytes";
AMPDEVICES_EXPORT NSString * const AMPDeviceCategoryItemsKey = @"Items";
AMPDEVICES_EXPORT NSString * const AMPDeviceCategorySecondsKey = @"Seconds";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassAppleTV = @"AppleTV";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassAudioAccessory = @"AudioAccessory";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassIBridge = @"iBridge";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassIPad = @"iPad";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassIPhone = @"iPhone";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassIPod = @"iPod";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassMac = @"Mac";
AMPDEVICES_EXPORT NSString * const AMPDeviceClassWatch = @"Watch";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorMoreInfoURLKey = @"AMPDeviceErrorMoreInfoURLKey";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportCancelButtonTitleKey = @"CancelButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportDefaultFileNameKey = @"DefaultFileName";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportErrors = @"Errors";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportHideSaveButtonKey = @"HideSaveButton";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportOKButtonTitleKey = @"OKButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportUUIDKey = @"UUID";
AMPDEVICES_EXPORT NSString * const AMPDeviceErrorReportWindowTitleKey = @"WindowTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceFreeCategoryKey = @"Free";
AMPDEVICES_EXPORT NSString * const AMPDeviceGamesCategoryKey = @"Games";
AMPDEVICES_EXPORT NSString * const AMPDeviceLogsCategoryKey = @"Logs";
AMPDEVICES_EXPORT NSString * const AMPDeviceMobileBackupErrorDomain = @"com.apple.mobile.backup";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectAlbumIDKey = @"AlbumID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectArtistIDKey = @"ArtistID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectBookKitAssetIDKey = @"BookKitAssetID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectLibraryIDKey = @"LibraryID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectPlaylistIDKey = @"PlaylistID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectPlaylistItemIDKey = @"PlaylistItemID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectTrackIDKey = @"TrackID";
AMPDEVICES_EXPORT NSString * const AMPDeviceObjectTrackInstanceIDKey = @"TrackInstanceID";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelAllowedFileTypesKey = @"AllowedFileTypes";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelAllowsMultipleSelectionKey = @"AllowsMultipleSelection";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelCanChooseDirectoriesKey = @"CanChooseDirectories";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelCanChooseFilesKey = @"CanChooseFiles";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelCanCreateDirectoriesKey = @"CanCreateDirectories";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelDirectoryURLKey = @"DirectoryURL";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelExtensionHiddenKey = @"ExtensionHidden";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelPromptKey = @"Prompt";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelTitleKey = @"Title";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelTreatsFilePackagesAsDirectoriesKey = @"TreatsFilePackagesAsDirectories";
AMPDEVICES_EXPORT NSString * const AMPDeviceOpenPanelUUIDKey = @"UUID";
AMPDEVICES_EXPORT NSString * const AMPDeviceOtherCategoryKey = @"Other";
AMPDEVICES_EXPORT NSString * const AMPDevicePhotosCategoryKey = @"Photos";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordCancelButtonTitleKey = @"CancelButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordCheckboxTitleKey = @"CheckboxTitle";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordCheckboxValueKey = @"CheckboxValue";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordDefaultPasswordKey = @"DefaultPassword";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordDefaultUserNameKey = @"DefaultUserName";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordExplanationKey = @"Explanation";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordHideCheckboxKey = @"HideCheckbox";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordHideUserNameKey = @"HideUserName";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordLockUserNameKey = @"LockUserName";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordMessageKey = @"Message";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordOKButtonTitleKey = @"OKButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordPasswordLabelKey = @"PasswordLabel";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordUUIDKey = @"UUID";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordUserNameLabelKey = @"UserNameLabel";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordVerifyLabelKey = @"VerifyLabel";
AMPDEVICES_EXPORT NSString * const AMPDevicePromptForPasswordVerifyPasswordKey = @"VerifyPassword";
AMPDEVICES_EXPORT NSString * const AMPDevicePurgeableCategoryKey = @"Purgeable";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportCancelButtonTitleKey = @"CancelButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportDefaultFileNameKey = @"DefaultFileName";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportHideSaveButtonKey = @"HideSaveButton";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportOKButtonTitleKey = @"OKButtonTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportReportHeightKey = @"ReportHeight";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportReportWidthKey = @"ReportWidth";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportRichTextKey = @"RichText";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportSafetyInfoKey = @"SafetyInfo";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportUUIDKey = @"UUID";
AMPDEVICES_EXPORT NSString * const AMPDeviceReportWindowTitleKey = @"WindowTitle";
AMPDEVICES_EXPORT NSString * const AMPDeviceReservedCategoryKey = @"Reserved";
AMPDEVICES_EXPORT NSString * const AMPDeviceSyncErrorDetailsKey = @"Details";
AMPDEVICES_EXPORT NSString * const AMPDeviceSyncErrorExplanationKey = @"Explanation";
AMPDEVICES_EXPORT NSString * const AMPDeviceSyncErrorLearnMoreURLKey = @"LearnMoreURL";
AMPDEVICES_EXPORT NSString * const AMPDeviceSyncErrorMessageKey = @"Message";
AMPDEVICES_EXPORT NSString * const AMPDeviceSyncErrorOSStatusKey = @"OSStatus";
AMPDEVICES_EXPORT NSString * const AMPDeviceSyncErrorUUIDKey = @"UUID";
AMPDEVICES_EXPORT NSString * const AMPDeviceTotalBytesKey = @"TotalBytes";
AMPDEVICES_EXPORT NSString * const AMPDeviceUserDataCategoryKey = @"UserData";
AMPDEVICES_EXPORT NSString * const AMPDeviceVideoCategoryKey = @"Video";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeActivation = @"Device Activation";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeAudiobooks = @"Audiobooks Mode";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeBooks = @"Books Mode";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeDefault = @"Default";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeDisabled = @"Disabled";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeMovies = @"Movies Mode";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeMusic = @"Music Settings";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModePodcasts = @"Podcasts Mode";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeRecovery = @"Recovery Mode";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeTVShows = @"TV Shows Mode";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeUnpaired = @"Unpaired";
AMPDEVICES_EXPORT NSString * const AMPDeviceViewModeVideo = @"Video Settings";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define AMPDEVICES_STUB_FN(fn) AMPDEVICES_EXPORT void *fn(void) { return NULL; }
AMPDEVICES_STUB_FN(GetNSImageForDeviceProperties)
#undef AMPDEVICES_STUB_FN

static inline void AMPDevicesForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define AMPDEVICES_FWD_CLASS(Cls) \
	AMPDEVICES_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { AMPDevicesForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { AMPDevicesForwardInvocation(self, inv); } \
	@end

AMPDEVICES_FWD_CLASS(AMPDevice)
AMPDEVICES_FWD_CLASS(AMPDeviceAccessibilityPrefs)
AMPDEVICES_FWD_CLASS(AMPDeviceAutoFillPrefs)
AMPDEVICES_FWD_CLASS(AMPDeviceBatteryInfo)
AMPDEVICES_FWD_CLASS(AMPDeviceInfo)
AMPDEVICES_FWD_CLASS(AMPDeviceSetupInfo)
AMPDEVICES_FWD_CLASS(AMPDeviceSoftwareInfo)
AMPDEVICES_FWD_CLASS(AMPDeviceSyncPrefs)
AMPDEVICES_FWD_CLASS(AMPDevicesClient)
AMPDEVICES_FWD_CLASS(AMPPhotoSyncPrefs)
AMPDEVICES_FWD_CLASS(DeviceCollection)
AMPDEVICES_FWD_CLASS(DeviceErrorReportViewController)
AMPDEVICES_FWD_CLASS(DeviceReportViewController)
AMPDEVICES_FWD_CLASS(PlaceholderView)
AMPDEVICES_FWD_CLASS(BluePlaceholderView)
AMPDEVICES_FWD_CLASS(BrownPlaceholderView)
AMPDEVICES_FWD_CLASS(DarkGrayPlaceholderView)
AMPDEVICES_FWD_CLASS(GrayPlaceholderView)
AMPDEVICES_FWD_CLASS(GreenPlaceholderView)
AMPDEVICES_FWD_CLASS(LightGrayPlaceholderView)
AMPDEVICES_FWD_CLASS(PurplePlaceholderView)
AMPDEVICES_FWD_CLASS(RedPlaceholderView)
AMPDEVICES_FWD_CLASS(SystemYellowPlaceholderView)
AMPDEVICES_FWD_CLASS(WhitePlaceholderView)
AMPDEVICES_FWD_CLASS(YellowPlaceholderView)

#undef AMPDEVICES_FWD_CLASS
