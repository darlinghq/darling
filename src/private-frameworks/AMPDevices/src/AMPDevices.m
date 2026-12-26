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
