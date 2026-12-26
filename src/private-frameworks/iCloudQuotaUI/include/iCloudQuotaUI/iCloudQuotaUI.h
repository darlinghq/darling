/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ICLOUDQUOTAUI_H
#define ICLOUDQUOTAUI_H

#import <AppKit/AppKit.h>
#import <AppleAccount/AAQuotaInfoResponse.h>

#ifndef ICLOUDQUOTAUI_EXPORT
#define ICLOUDQUOTAUI_EXPORT __attribute__((visibility("default")))
#endif

extern ICLOUDQUOTAUI_EXPORT NSString * const AMSMetricsOverlayMTTopicKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const AMSMetricsOverlayMTTopicValue;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQAccountManagerKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQBackupInfoDidChangeNotification;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQBundleId;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQCurrentInAppMessageChangedNotification;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppActionButtonTypeBanner;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppActionButtonTypeKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppActionButtonTypePopover;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQInAppMessageKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageBackupIdentifier;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewHealth;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewIdentifierKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewMessages;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQManageStorageNativeViewSiri;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQPrivateRelayFeatureID;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQQuotaDidChangeNotification;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQRecommendationsContext;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQRecommendationsContextKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQSpyglassUniversalURL;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionInfoKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionJoinFamilySharing;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionLeaveFamilySharing;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIActionStopFamilySharing;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIBackupsBundleID;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIDrilldownAppInfoKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierAirplaneMode;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierCellularDataOff;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierServerUnreachable;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageIdentifierUploadFailure;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonAirplaneModeOn;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonAppSyncDisabled;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonAuthFailure;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonCellularConstraintReached;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonCellularDataOff;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonLowBatteryModeOn;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonManageStorageDeleteAlert;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonServerUnreachable;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonTermsNotAccepted;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasonUploadFailure;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasoniCloudAccountMissing;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasoniCloudAlmostFull;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIInAppMessageReasoniCloudFull;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIMessagePlacementInApp;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIMessagePlacementInAppConcise;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIMessagePlacementInSettingsAppDetail;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathChangeStoragePlan;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathCurrentDeviceBackup;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathDeviceOffers;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathManageStorage;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathPhotos;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPathStorageUpgrade;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIPhotosBundleID;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNameDeviceOffers;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNameFramework;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNamePath;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamNameRemotePresentation;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamValueFramework;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIQueryParamValueTrue;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUISpecifierKeyAccount;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIUpsellTriggerEventAppLaunch;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUIUpsellTriggerEventFlowManagerKey;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQUniversalLinkWithQueryStart;
extern ICLOUDQUOTAUI_EXPORT NSString * const ICQiCloudSettingsUniversalURL;

/* GUESS from the name: type and value unknown. */
extern ICLOUDQUOTAUI_EXPORT const long ICQUIBRCellularConstraintStateDisabled;
extern ICLOUDQUOTAUI_EXPORT const long ICQUIBRCellularConstraintStateEnabled;

/* GUESS: presence-only stubs (signatures and behaviors unknown). */
ICLOUDQUOTAUI_EXPORT void *ICQInternetPrivacyViewModelStatusDescription(void);
ICLOUDQUOTAUI_EXPORT void *NSPPrivacyProxyAccountTypeDescription(void);
ICLOUDQUOTAUI_EXPORT void *NSPPrivacyProxyUserTierDecription(void);

#define ICQ_CLASS(Cls, Super) ICLOUDQUOTAUI_EXPORT @interface Cls : Super @end
ICQ_CLASS(ICQAnalytics, NSObject) ICQ_CLASS(ICQDynamicUIPresenter, NSObject) ICQ_CLASS(ICQInAppAction, NSObject)
ICQ_CLASS(ICQInAppAlert, NSObject) ICQ_CLASS(ICQInAppMessage, NSObject) ICQ_CLASS(ICQInAppMessaging, NSObject)
ICQ_CLASS(ICQInternetPrivacyBannerModel, NSObject) ICQ_CLASS(ICQInternetPrivacyPrefPaneViewController, NSViewController)
ICQ_CLASS(ICQInternetPrivacyQuotaFetcher, NSObject) ICQ_CLASS(ICQInternetPrivacyQuotaInfoResponse, AAQuotaInfoResponse)
ICQ_CLASS(ICQInternetPrivacyRestrictions, NSObject) ICQ_CLASS(ICQInternetPrivacyViewModel, NSObject)
ICQ_CLASS(ICQPurchase, NSObject) ICQ_CLASS(ICQUIAOSUISoftLinking, NSObject)
ICQ_CLASS(ICQUIINDaemonConnectionSoftLinking, NSObject) ICQ_CLASS(ICQUIImageLoader, NSObject)
ICQ_CLASS(ICQUpgradeFlowManager, NSObject) ICQ_CLASS(ICQiCloudPurchaseStorageController, NSObject)
ICQ_CLASS(_ICQUIHelperFunctions, NSObject) ICQ_CLASS(_TtC13iCloudQuotaUI18ManageStorageModel, NSObject)
ICQ_CLASS(_TtC13iCloudQuotaUI25DynamicUIPresenterAdapter, NSObject)
ICQ_CLASS(_TtC13iCloudQuotaUI25ICQUISwiftHelperFunctions, NSObject) ICQ_CLASS(ICQLinkInAppAction, ICQInAppAction)

#endif
