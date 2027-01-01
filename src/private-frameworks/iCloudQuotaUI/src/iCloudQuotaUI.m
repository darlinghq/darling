/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <iCloudQuotaUI/iCloudQuotaUI.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "iCloudQuotaUI.m must be compiled with MRC (-fno-objc-arc)"
#endif

ICLOUDQUOTAUI_EXPORT NSString * const AMSMetricsOverlayMTTopicKey = @"mtTopic";
ICLOUDQUOTAUI_EXPORT NSString * const AMSMetricsOverlayMTTopicValue = @"xp_its_main";
ICLOUDQUOTAUI_EXPORT NSString * const ICQAccountManagerKey = @"icloudAccountManager";
ICLOUDQUOTAUI_EXPORT NSString * const ICQBackupInfoDidChangeNotification = @"BackupInfoDidChange";
ICLOUDQUOTAUI_EXPORT NSString * const ICQBundleId = @"com.apple.icq";
ICLOUDQUOTAUI_EXPORT NSString * const ICQCurrentInAppMessageChangedNotification = @"ICQCurrentInAppMessageChangedNotification";
ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppActionButtonTypeBanner = @"banner";
ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppActionButtonTypeKey = @"pointOfUpsell";
ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppActionButtonTypePopover = @"popover";
ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppMessageKey = @"ICQInAppMessage";
ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageBackupIdentifier = @"manageStorageBackup";
ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewHealth = @"healthSettings";
ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewIdentifierKey = @"identifier";
ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewMessages = @"messagesSettings";
ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewSiri = @"afuiSettings";
ICLOUDQUOTAUI_EXPORT NSString * const ICQPrivateRelayFeatureID = @"networking.privacy.subscriber";
ICLOUDQUOTAUI_EXPORT NSString * const ICQQuotaDidChangeNotification = @"QuotaDidChange";
ICLOUDQUOTAUI_EXPORT NSString * const ICQRecommendationsContext = @"iCloudPlusRecommendations";
ICLOUDQUOTAUI_EXPORT NSString * const ICQRecommendationsContextKey = @"context";
ICLOUDQUOTAUI_EXPORT NSString * const ICQSpyglassUniversalURL = @"https://setup.icloud.com/email/prefs/storage?root=APPLE_ACCOUNT";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionInfoKey = @"ACTION_INFO";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionJoinFamilySharing = @"JOIN_FAMILY";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionKey = @"action";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionLeaveFamilySharing = @"LEAVE_FAMILY_SHARING";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionStopFamilySharing = @"STOP_FAMILY_SHARING";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIBackupsBundleID = @"com.apple.__mobilebackup__";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIDrilldownAppInfoKey = @"DRILLDOWN_APP_INFO";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierAirplaneMode = @"AirplaneMode";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierCellularDataOff = @"CellularDataOff";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierServerUnreachable = @"ServerUnreeachable";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierUploadFailure = @"UploadFailure";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonAirplaneModeOn = @"AirplaneModeOn";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonAppSyncDisabled = @"AppSyncDisabled";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonAuthFailure = @"AuthFailure";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonCellularConstraintReached = @"CellularConstraintReached";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonCellularDataOff = @"CellularDataOff";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonLowBatteryModeOn = @"LowBatteryModeOn";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonManageStorageDeleteAlert = @"ManageStorageDeleteAlert";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonServerUnreachable = @"WiFiConnectivityIssues";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonTermsNotAccepted = @"TermsNotAccepted";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonUploadFailure = @"UploadFailure";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasoniCloudAccountMissing = @"iCloudAccountMissing";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasoniCloudAlmostFull = @"iCloudStorageAlmostFull";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasoniCloudFull = @"iCloudStorageFull";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIMessagePlacementInApp = @"InApp";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIMessagePlacementInAppConcise = @"InAppConcise";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIMessagePlacementInSettingsAppDetail = @"InSettingsAppDetail";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathChangeStoragePlan = @"CHANGE_STORAGE_PLAN";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathCurrentDeviceBackup = @"CURRENT_DEVICE_BACKUP";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathDeviceOffers = @"DEVICE_OFFERS";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathManageStorage = @"MANAGE_STORAGE";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathPhotos = @"PHOTOS";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathStorageUpgrade = @"STORAGE_UPGRADE";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPhotosBundleID = @"com.apple.mobileslideshow";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNameDeviceOffers = @"deviceOffers";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNameFramework = @"framework";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNamePath = @"path";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNameRemotePresentation = @"remotePresentation";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamValueFramework = @"dynamicUI";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamValueTrue = @"true";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUISpecifierKeyAccount = @"ICQUISpecifierKeyAccount";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIUpsellTriggerEventAppLaunch = @"AppLaunch";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUIUpsellTriggerEventFlowManagerKey = @"flowManager";
ICLOUDQUOTAUI_EXPORT NSString * const ICQUniversalLinkWithQueryStart = @"icq.icloud.com?";
ICLOUDQUOTAUI_EXPORT NSString * const ICQiCloudSettingsUniversalURL = @"https://setup.icloud.com/email/prefs/storage?root=APPLE_ACCOUNT&path=ICLOUD_SERVICE";

/* GUESS from the name: type and value unknown. */
ICLOUDQUOTAUI_EXPORT const long ICQUIBRCellularConstraintStateDisabled = 0;
ICLOUDQUOTAUI_EXPORT const long ICQUIBRCellularConstraintStateEnabled = 0;

/* GUESS: presence-only stubs. */
ICLOUDQUOTAUI_EXPORT void *ICQInternetPrivacyViewModelStatusDescription(void) { return NULL; }
ICLOUDQUOTAUI_EXPORT void *NSPPrivacyProxyAccountTypeDescription(void) { return NULL; }
ICLOUDQUOTAUI_EXPORT void *NSPPrivacyProxyUserTierDecription(void) { return NULL; }

/* Stub logging must not change the errno the caller sees. */
static void icq_forward(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define ICQ_FWD_CLASS(Cls) \
	ICLOUDQUOTAUI_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		icq_forward(self, inv); \
	} \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s \
	{ \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv \
	{ \
		icq_forward(self, inv); \
	} \
	@end

ICQ_FWD_CLASS(ICQAnalytics) ICQ_FWD_CLASS(ICQDynamicUIPresenter) ICQ_FWD_CLASS(ICQInAppAction)
ICQ_FWD_CLASS(ICQInAppAlert) ICQ_FWD_CLASS(ICQInAppMessage) ICQ_FWD_CLASS(ICQInAppMessaging)
ICQ_FWD_CLASS(ICQInternetPrivacyBannerModel) ICQ_FWD_CLASS(ICQInternetPrivacyPrefPaneViewController)
ICQ_FWD_CLASS(ICQInternetPrivacyQuotaFetcher) ICQ_FWD_CLASS(ICQInternetPrivacyQuotaInfoResponse)
ICQ_FWD_CLASS(ICQInternetPrivacyRestrictions) ICQ_FWD_CLASS(ICQInternetPrivacyViewModel) ICQ_FWD_CLASS(ICQPurchase)
ICQ_FWD_CLASS(ICQUIAOSUISoftLinking) ICQ_FWD_CLASS(ICQUIINDaemonConnectionSoftLinking) ICQ_FWD_CLASS(ICQUIImageLoader)
ICQ_FWD_CLASS(ICQUpgradeFlowManager) ICQ_FWD_CLASS(ICQiCloudPurchaseStorageController)
ICQ_FWD_CLASS(_ICQUIHelperFunctions) ICQ_FWD_CLASS(_TtC13iCloudQuotaUI18ManageStorageModel)
ICQ_FWD_CLASS(_TtC13iCloudQuotaUI25DynamicUIPresenterAdapter)
ICQ_FWD_CLASS(_TtC13iCloudQuotaUI25ICQUISwiftHelperFunctions) ICQ_FWD_CLASS(ICQLinkInAppAction)
