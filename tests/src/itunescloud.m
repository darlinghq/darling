// CFLAGS: -Isrc/private-frameworks/iTunesCloud/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework iTunesCloud -framework ProtocolBuffer -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for iTunesCloud.framework (MRC). */

#if !defined(__LP64__)
#error "itunescloud.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <iTunesCloud/iTunesCloud.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "itunescloud.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/iTunesCloud.framework/Versions/A/iTunesCloud";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_DAAPPinTypeFromICLibraryPinEntityType", "_ICActiveUserIdentityDidChangeNotification", "_ICAgeVerificationStateDidChangeNotification",
	"_ICArtworkInfoKeyArtworkDictionary", "_ICArtworkInfoKeyArtworkDictionaryCoverArtworkJSON", "_ICArtworkInfoKeyArtworkDictionaryCoverURL",
	"_ICArtworkInfoKeyArtworkDictionaryFullToken", "_ICArtworkInfoKeyArtworkDictionaryFullURL", "_ICArtworkInfoKeyArtworkDictionaryFullURL3x4",
	"_ICArtworkInfoKeyArtworkDictionaryOvalToken", "_ICArtworkInfoKeyArtworkDictionaryOvalURL",
	"_ICArtworkInfoKeyArtworkDictionaryTVCoverArtworkTemplateURL", "_ICArtworkInfoKeyArtworkDictionaryTVCoverArtworkToken",
	"_ICArtworkInfoKeyArtworkDictionaryTemplateJSON", "_ICArtworkInfoKeyArtworkDictionaryTemplateSupportsLayeredImage",
	"_ICArtworkInfoKeyArtworkDictionaryTemplateURL", "_ICArtworkInfoKeyPurchaseHistoryID", "_ICArtworkInfoKeySagaID", "_ICArtworkInfoKeyStatus",
	"_ICAuthorizeMachineRequestReasonFamily", "_ICAuthorizeMachineRequestReasonRefetch", "_ICAutomaticDownloadMediaKindMusicVideo",
	"_ICAutomaticDownloadMediaKindSong", "_ICBundleIdentifierForSystemApplicationType", "_ICCDelegationProviderServiceXPCGetInterface",
	"_ICClientInfoDefaultProfileName", "_ICClientInfoDefaultProfileVersion",
	"_ICCloudAvailabilityControllerCanShowCloudDownloadButtonsDidChangeNotification",
	"_ICCloudAvailabilityControllerCanShowCloudTracksDidChangeNotification",
	"_ICCloudAvailabilityControllerHasProperNetworkConditionsToShowCloudMediaDidChangeNotification",
	"_ICCloudAvailabilityControllerIsCellularDataRestrictedDidChangeNotification",
	"_ICCloudAvailabilityControllerNetworkReachabilityDidChangeNotification", "_ICCloudClientActiveUserIdentityDidChangeNotification",
	"_ICCloudClientArtworkDownloadsDidCompleteNotification", "_ICCloudClientCloudAddToPlaylistBehaviorDidChangeNotification",
	"_ICCloudClientCloudFavoriteSongAddToLibraryBehaviorDidChangeNotification", "_ICCloudClientCreateArtworkInfoDictionary",
	"_ICCloudClientEnableCloudLibraryFailureTypeChangedNotification", "_ICCloudClientErrorDomain", "_ICCloudClientGetStringForAddToLibraryBehavior",
	"_ICCloudClientGetStringForAddToPlaylistBehavior", "_ICCloudClientGetStringForRequestReason",
	"_ICCloudClientInitialCloudLibraryImportCompletedNotification", "_ICCloudClientIsAuthenticatedDidChangeNotification",
	"_ICCloudClientIsSagaEnabledInURLBag", "_ICCloudClientLibraryUploadErrorDomain",
	"_ICCloudClientMigrateAllowMatchOnCellularToAllowAutoDownloadOnCellular",
	"_ICCloudClientMigrateStoreAllowAutomaticDownloadsOnCellularToMusicAllowDownloadOnCellular",
	"_ICCloudClientStartingInitialCloudLibraryImportNotification", "_ICCloudServerSupportedServiceForName", "_ICCloudServerSupportedServiceGetName",
	"_ICCloudServiceCapabilitiesGetDescription", "_ICCloudServiceEntitlementStatusAccessExemptedFromUserConsentRequirement",
	"_ICCloudServiceStatusActiveAccountDidChangeNotification", "_ICCloudServiceStatusAuthorizationWasGrantedNotification",
	"_ICCloudServiceStatusCapabilitiesDidChangeNotification", "_ICCloudServiceStatusStorefrontCountryCodeDidChangeNotification",
	"_ICCloudServiceStatusStorefrontIdentifierDidChangeNotification", "_ICCreateLoggableValueForDSID", "_ICCreateLoggableValueForDSIDString",
	"_ICCurrentApplicationIsSystemApp", "_ICDAAPUtilitiesCreateData", "_ICDAAPUtilitiesCreateDataForContainer",
	"_ICDAAPUtilitiesCreateDataForItemKindContainer", "_ICDAAPUtilitiesWriteContainer", "_ICDAAPUtilitiesWriteProperty", "_ICDefaultCacheDirectory",
	"_ICDelegateAccountStoreDidChangeNotification", "_ICDelegateAccountStoreExpiredTokenPruningInterval",
	"_ICDelegateAccountStoreMetadataLastExpirationPruneDate", "_ICDelegateAccountStorePrimaryKeyForUserIdentity",
	"_ICDelegateAccountStoreRaiseInvalidUserIdentityException", "_ICDelegateAccountStoreRaiseOutOfScopeException",
	"_ICDelegateAccountStoreServiceClientGetInterface", "_ICDelegateAccountStoreServiceEntitlement", "_ICDelegateAccountStoreServiceGetInterface",
	"_ICDelegateAccountStoreServiceName", "_ICDelegateTokenPersistentValueForTokenType", "_ICDelegateTokenTypeForPersistentValue",
	"_ICDelegationProviderServiceXPCEntitlement", "_ICDelegationProviderServiceXPCServiceName", "_ICDeviceInfoStoreDemoModeDidChangeNotification",
	"_ICDeviceSystemReleaseTypeCarrier", "_ICDeviceSystemReleaseTypeDesense", "_ICDeviceSystemReleaseTypeDeveloper", "_ICDeviceSystemReleaseTypeInternal",
	"_ICDeviceSystemReleaseTypeLiteInternal", "_ICDeviceSystemReleaseTypeNonUI", "_ICDeviceSystemReleaseTypeRestore", "_ICDeviceSystemReleaseTypeVendor",
	"_ICEnvironmentNetworkLinkQualityDescription", "_ICEnvironmentNetworkLinkQualityIsHigh", "_ICEnvironmentNetworkLinkQualityIsLow",
	"_ICEnvironmentNetworkTypeIsBluetooth", "_ICEnvironmentNetworkTypeIsCellular", "_ICEnvironmentNetworkTypeIsWiFi", "_ICEnvironmentNetworkTypeIsWifi",
	"_ICEnvironmentNetworkTypeIsWired", "_ICEnvironmentSignalStrengthBarsKey", "_ICEnvironmentSignalStrengthMaxBarsKey", "_ICErrorDomain",
	"_ICFairPlayCopyKeyBagSyncData", "_ICFairPlayCopyKeyBagSyncDataWithContextID", "_ICFairPlayErrorDomain", "_ICFairPlayGetContextIdentifier",
	"_ICFairPlayGetContextIdentifierForFolderPath", "_ICFairPlayGetHardwareInfo", "_ICFairPlayGetHardwareInfoFromDeviceUDID",
	"_ICFairPlayImportKeybagData", "_ICFairPlayImportKeybagDataWithContextID", "_ICFileExtensionAppleProtectedAudio", "_ICFileExtensionMPEG4Audio",
	"_ICFileExtensionMoviePackage", "_ICFileURLIsLocalReadable", "_ICFileURLIsLocalWritable", "_ICGetCloudDAAPClientPrefix",
	"_ICHTTPHeaderContentEncodingGZIP", "_ICHTTPHeaderContentTypeJSON", "_ICHTTPHeaderContentTypeXApplePlist",
	"_ICHTTPHeaderContentTypeXMLWithCharsetUTF8", "_ICHTTPHeaderContentTypeXProtobuf", "_ICHTTPHeaderKeyAcceptLanguage", "_ICHTTPHeaderKeyCacheControl",
	"_ICHTTPHeaderKeyContentEncoding", "_ICHTTPHeaderKeyContentRange", "_ICHTTPHeaderKeyContentType", "_ICHTTPHeaderKeyCookie", "_ICHTTPHeaderKeyETag",
	"_ICHTTPHeaderKeyExpires", "_ICHTTPHeaderKeySetCookie", "_ICHTTPHeaderKeyUserAgent", "_ICHTTPHeaderParameterMaxAge",
	"_ICHomeManagerPropertiesDidChangeNotification", "_ICIAMApplicationBadgeReadFrom", "_ICIAMApplicationMessageReadFrom",
	"_ICIAMApplicationMessageSyncCommandReadFrom", "_ICIAMApplicationMessageSyncResponseReadFrom", "_ICIAMImageReadFrom", "_ICIAMImpressionNodeReadFrom",
	"_ICIAMLocalNotificationReadFrom", "_ICIAMLogEventRequestReadFrom", "_ICIAMLogEventResponseReadFrom", "_ICIAMMessageActionReadFrom",
	"_ICIAMMessageContentReadFrom", "_ICIAMMessagePresentationTriggerReadFrom", "_ICIAMMessageRuleReadFrom", "_ICIAMMetricEventReadFrom",
	"_ICIAMParameterReadFrom", "_ICIAMSerialCheckRequestReadFrom", "_ICIAMSerialCheckResponseReadFrom", "_ICIAMSynchronizeMessagesRequestReadFrom",
	"_ICIAMSynchronizeMessagesResponseReadFrom", "_ICIAMTriggerConditionReadFrom", "_ICInAppMessageEntryResourceIdentifierTemplate",
	"_ICInAppMessageEntryResourceIdentifierWebArchive", "_ICInAppMessageManagerServiceXPCEntitlement", "_ICInAppMessageStorePropertyKeyAccountDSID",
	"_ICInAppMessageStorePropertyKeyLastSyncAttempt", "_ICInAppMessageStorePropertyKeyLastSyncedOSVersion",
	"_ICInAppMessageStorePropertyKeyServerRevision", "_ICInAppMessageStorePropertyKeySyncPending", "_ICInAppMessagesDidChangeNotification",
	"_ICKeyServerErrorDomain", "_ICKnownClientVersionForSystemApplication", "_ICKnownProcessNameForSystemApplication",
	"_ICLibraryAuthServiceClientTokenDidChangeNotification", "_ICLiveLinkErrorDomain", "_ICLiveLinkParticipantsDidChangeNotification",
	"_ICLiveLinkServerErrorDomain", "_ICMediaUserStateCenterEntitlementSiri", "_ICMediaUserStateCenterServerStateUpdatedNotification",
	"_ICMediaUserStateCenterUserStatesDidChangeNotification", "_ICMediaUserStateErrorDomain", "_ICMusicAccountNotificationsSettingsSwitchArtistsAndShows",
	"_ICMusicAccountNotificationsSettingsSwitchIdentifierKey", "_ICMusicAccountNotificationsSettingsSwitchIsToggledKey",
	"_ICMusicAccountNotificationsSettingsSwitchShowInLibrary", "_ICMusicKitServerErrorDomain", "_ICMusicSubscriptionCarrierBundlingServerErrorDomain",
	"_ICMusicSubscriptionFairPlayKeyStatusDidChangeNotification", "_ICMusicSubscriptionLeaseSessionLeaseStatusDidChangeNotification",
	"_ICMusicSubscriptionStatusCacheDidChangeNotification", "_ICMusicSubscriptionStatusCacheUnderlyingCachingPropertiesDidChangeNotification",
	"_ICMusicSubscriptionStatusCapabilitiesGetDescription", "_ICMusicSubscriptionStatusDidChangeNotification",
	"_ICMusicSubscriptionStatusReasonTypeGetDescription", "_ICMusicSubscriptionStatusTypeGetDescription",
	"_ICMusicUserStateGroupSessionCapabilityChangedNotification", "_ICNSStringForICMediaContentTaste", "_ICNSStringForICMediaContentTasteItem",
	"_ICNewStatusForMusicSubscriptionStatusDidChangeKey", "_ICOldStatusForMusicSubscriptionStatusDidChangeKey",
	"_ICPlayInfoRequestSubscriptionPlaybackTypeRenew", "_ICPlayInfoRequestSubscriptionPlaybackTypeStart",
	"_ICPlaybackPositionEntityIdentifierForProperties", "_ICPlaybackPositionServiceDomainDefault", "_ICPlaybackPositionServiceDomainExtras",
	"_ICPrivacyIdentifierAppStore", "_ICPrivacyIdentifierBooks", "_ICPrivacyIdentifierFitnessPlus", "_ICPrivacyIdentifierImproveFitnessPlus",
	"_ICPrivacyIdentifierMusic", "_ICPrivacyIdentifierPodcasts", "_ICPrivacyIdentifierTV", "_ICPushNotificationTypeBookkeeper",
	"_ICPushNotificationTypePurchase", "_ICRadioLibraryTrackKindMusicVideo", "_ICRadioLibraryTrackKindSong", "_ICRadioLibraryTrackKindUploadedAudio",
	"_ICRadioLibraryTrackKindUploadedVideo", "_ICRadioServerErrorDomain", "_ICRecentlyPlayedDidChangeNotification", "_ICSAPVersionStore",
	"_ICSDelegationProviderServiceXPCGetInterface", "_ICSQLiteErrorDomain", "_ICSecureKeyDeliveryRequestSupportsAssetResourceLoadingRequest",
	"_ICSecurityInfoFirstUnlockNotification", "_ICSiriGetSharedUserIDs", "_ICSiriPostDynamiteClientStateChangedNotification",
	"_ICStoreArtworkInfoBestArtworkMatchingSize", "_ICStoreArtworkInfoColorKindBackground", "_ICStoreArtworkInfoColorKindText1",
	"_ICStoreArtworkInfoColorKindText2", "_ICStoreArtworkInfoColorKindText3", "_ICStoreArtworkInfoColorKindText4",
	"_ICStoreArtworkInfoCropStyleBoundedBox", "_ICStoreArtworkInfoCropStyleConstrainedHeight", "_ICStoreArtworkInfoCropStyleConstrainedWidth",
	"_ICStoreArtworkInfoCropStyleFCCrop170T100B", "_ICStoreArtworkInfoCropStyleFCCrop270", "_ICStoreArtworkInfoCropStyleFCCrop44",
	"_ICStoreArtworkInfoCropStyleSourceSize", "_ICStoreArtworkInfoCropStyleSpecificRectangle", "_ICStoreArtworkInfoCropStyleSquareCenterCrop",
	"_ICStoreArtworkInfoFlavorMotionDetailTall", "_ICStoreArtworkInfoImageFormatHEIC", "_ICStoreArtworkInfoImageFormatJPEG",
	"_ICStoreArtworkInfoImageFormatPNG", "_ICStoreDialogResponseKeyBiometricAuthAllowed", "_ICStoreDialogResponseKeyButtonActionBuyParams",
	"_ICStoreDialogResponseKeyButtonActionItemName", "_ICStoreDialogResponseKeyButtonActionSubtarget", "_ICStoreDialogResponseKeyButtonActionURL",
	"_ICStoreDialogResponseKeyCancelButtonAction", "_ICStoreDialogResponseKeyCancelButtonTitle", "_ICStoreDialogResponseKeyDefaultButton",
	"_ICStoreDialogResponseKeyExplanation", "_ICStoreDialogResponseKeyInitialCheckboxValue", "_ICStoreDialogResponseKeyIsFree",
	"_ICStoreDialogResponseKeyKind", "_ICStoreDialogResponseKeyMessage", "_ICStoreDialogResponseKeyOKButtonAction",
	"_ICStoreDialogResponseKeyOKButtonTitle", "_ICStoreDialogResponseKeyOtherButtonAction", "_ICStoreDialogResponseKeyOtherButtonTitle",
	"_ICStoreDialogResponseValueAccount", "_ICStoreDialogResponseValueAuthorization", "_ICStoreDialogResponseValueBackground",
	"_ICStoreDialogResponseValueBuy", "_ICStoreDialogResponseValueCancel", "_ICStoreDialogResponseValueGoto", "_ICStoreDialogResponseValueOK",
	"_ICStoreDialogResponseValueOther", "_ICStoreFileAssetFairPlayInfoResponseKeyDPInfo", "_ICStoreFileAssetFairPlayInfoResponseKeyIdentifier",
	"_ICStoreFileAssetFairPlayInfoResponseKeyPinf", "_ICStoreFileAssetFairPlayInfoResponseKeySinf", "_ICStoreFileAssetFairPlayInfoResponseKeySinf2",
	"_ICStoreFinanceItemMetadataMediaTypeFeatureMovie", "_ICStoreFinanceItemMetadataMediaTypeMusicVideo", "_ICStoreFinanceItemMetadataMediaTypeSong",
	"_ICStoreFinanceItemMetadataMediaTypeTVEpisode", "_ICStoreHLSAssetInfoKeyProtocolTypeSimplified", "_ICStoreHLSAssetInfoKeyProtocolTypeStandard",
	"_ICStoreHTTPCookieNameITFE", "_ICStoreHTTPCookieNameITRE", "_ICStoreHTTPCookieNameITRV", "_ICStoreHTTPCookieNameITST",
	"_ICStoreHTTPHeaderKeyICloudDSID", "_ICStoreHTTPHeaderKeyXAppleAMD", "_ICStoreHTTPHeaderKeyXAppleAMDAction", "_ICStoreHTTPHeaderKeyXAppleAMDData",
	"_ICStoreHTTPHeaderKeyXAppleAMDM", "_ICStoreHTTPHeaderKeyXAppleAMDS", "_ICStoreHTTPHeaderKeyXAppleActionSignature",
	"_ICStoreHTTPHeaderKeyXAppleAllowAuthTypes", "_ICStoreHTTPHeaderKeyXAppleApplicationSite", "_ICStoreHTTPHeaderKeyXAppleCachePolicy",
	"_ICStoreHTTPHeaderKeyXAppleClientApplication", "_ICStoreHTTPHeaderKeyXAppleClientTime", "_ICStoreHTTPHeaderKeyXAppleCloudMediaLibraryID",
	"_ICStoreHTTPHeaderKeyXAppleConnectionType", "_ICStoreHTTPHeaderKeyXAppleDeviceModelKey", "_ICStoreHTTPHeaderKeyXAppleEnqueuerPrivateListening",
	"_ICStoreHTTPHeaderKeyXAppleEnqueuerStoreFront", "_ICStoreHTTPHeaderKeyXAppleIssuingProcess", "_ICStoreHTTPHeaderKeyXAppleJingleCorrelationKey",
	"_ICStoreHTTPHeaderKeyXAppleMD", "_ICStoreHTTPHeaderKeyXAppleMDAction", "_ICStoreHTTPHeaderKeyXAppleMDData", "_ICStoreHTTPHeaderKeyXAppleMDM",
	"_ICStoreHTTPHeaderKeyXAppleMDS", "_ICStoreHTTPHeaderKeyXApplePrivateListening", "_ICStoreHTTPHeaderKeyXAppleRequestStoreFront",
	"_ICStoreHTTPHeaderKeyXAppleRequestingBundleID", "_ICStoreHTTPHeaderKeyXAppleRequestingBundleVersion", "_ICStoreHTTPHeaderKeyXAppleRequestingProcess",
	"_ICStoreHTTPHeaderKeyXAppleSetCookie", "_ICStoreHTTPHeaderKeyXAppleSetUserCookie", "_ICStoreHTTPHeaderKeyXAppleStorefront",
	"_ICStoreHTTPHeaderKeyXAppleTimezoneOffset", "_ICStoreHTTPHeaderKeyXAppleTimingApp", "_ICStoreHTTPHeaderKeyXAppleUseAMD",
	"_ICStoreHTTPHeaderKeyXCache", "_ICStoreHTTPHeaderKeyXDAAPClientDebugFeatures", "_ICStoreHTTPHeaderKeyXDAAPClientFeaturesVersion",
	"_ICStoreHTTPHeaderKeyXDAAPSupportedFeatures", "_ICStoreHTTPHeaderKeyXDSID", "_ICStoreHTTPHeaderKeyXEnqueuerDSID", "_ICStoreHTTPHeaderKeyXGUID",
	"_ICStoreHTTPHeaderKeyXRequestTimestamp", "_ICStoreHTTPHeaderKeyXSecureInvalidationDSID", "_ICStoreHTTPHeaderKeyXSetAppleStoreFront",
	"_ICStoreHTTPHeaderKeyXWHAToken", "_ICStorePlatformAudioTraitAtmos", "_ICStorePlatformAudioTraitHiResLossless", "_ICStorePlatformAudioTraitLossless",
	"_ICStorePlatformAudioTraitLossyStereo", "_ICStorePlatformAudioTraitSpatial", "_ICStorePlatformAudioTraitSurround", "_ICStorePlatformKeyProfileLockup",
	"_ICStorePlatformKeyProfilePlay", "_ICStorePlatformKeyProfilePlaylistProduct", "_ICStorePlatformKeyProfileProduct", "_ICStorePlatformKeyProfileURL",
	"_ICStorePlatformMetadataKindAlbum", "_ICStorePlatformMetadataKindArtist", "_ICStorePlatformMetadataKindMovie",
	"_ICStorePlatformMetadataKindMusicVideo", "_ICStorePlatformMetadataKindPlaylist", "_ICStorePlatformMetadataKindRadioStation",
	"_ICStorePlatformMetadataKindSong", "_ICStorePlatformMetadataKindTVEpisode", "_ICStorePlatformMetadataKindTVSeason",
	"_ICStorePlatformMetadataKindUploadedAudio", "_ICStorePlatformMetadataKindUploadedVideo", "_ICStorePlatformOfferTypeBuy",
	"_ICStorePlatformOfferTypeRadio", "_ICStorePlatformOfferTypeRedownload", "_ICStorePlatformOfferTypeSubscription",
	"_ICStorePlatformPlatformIdentifierOmni", "_ICStoreServerErrorDomain", "_ICStoreURLQueryParameterKeyDeviceGUIDQueryParam",
	"_ICStoreURLRequestHTTPStatusCodeUserInfoKey", "_ICStoreURLRequestParsedBodyInfoKey", "_ICStoreVideoArtworkInfoBestSizesForSize",
	"_ICSubscriptionStatusOfferTypeHardware1", "_ICSubscriptionStatusOfferTypeHomePod", "_ICSubscriptionStatusOfferTypeIntro",
	"_ICSubscriptionStatusOfferTypeMintSpecial", "_ICSubscriptionStatusOfferTypeNone", "_ICSubscriptionStatusOfferTypeRetail",
	"_ICSubscriptionStatusOfferTypeStudent1", "_ICSubscriptionStatusOfferTypeWinback1", "_ICSubscriptionStatusOfferTypeWinback2",
	"_ICSubscriptionStatusOfferTypeWinback3", "_ICSystemApplicationIsInstalled", "_ICSystemApplicationTypeForBundleIdentifier", "_ICURLBagKeyAMDDomains",
	"_ICURLBagKeyAMPMusicAPIDomains", "_ICURLBagKeyAMPMusicAPIRegexDomains", "_ICURLBagKeyAMSUIJSURL", "_ICURLBagKeyAMSUISources",
	"_ICURLBagKeyAPSSamplingPercentage", "_ICURLBagKeyAbsintheRequests", "_ICURLBagKeyAddFundsURL", "_ICURLBagKeyAddToSiriTagHistoryBaseURL",
	"_ICURLBagKeyAddToTRHistoryBaseURL", "_ICURLBagKeyAddToWishListURL", "_ICURLBagKeyAppleMusicDeviceOfferDeepLink", "_ICURLBagKeyArtistNewContent",
	"_ICURLBagKeyAuthCanPost", "_ICURLBagKeyAuthorizeMachine", "_ICURLBagKeyAutoEnrollmentPercentage", "_ICURLBagKeyBrowseGroupingURL",
	"_ICURLBagKeyBuyProduct", "_ICURLBagKeyClientIDDomains", "_ICURLBagKeyCloudAddComputer", "_ICURLBagKeyCloudAssetsUpdate",
	"_ICURLBagKeyCloudLibraryOptOutUrl", "_ICURLBagKeyCloudLibraryUpdateCheck", "_ICURLBagKeyCloudLibraryUpdateRequest", "_ICURLBagKeyCloudWelcome",
	"_ICURLBagKeyCommerceApp", "_ICURLBagKeyCommerceAppBaseUrl", "_ICURLBagKeyCommerceAppFallbackUrl", "_ICURLBagKeyCommerceUIURLs",
	"_ICURLBagKeyCountryCode", "_ICURLBagKeyDelegatePlayback", "_ICURLBagKeyDisableSubscription", "_ICURLBagKeyEnableSubscription",
	"_ICURLBagKeyEnhancedAudio", "_ICURLBagKeyExplicitContentAgeVerificationURL", "_ICURLBagKeyExplicitContentRequiresAgeVerification",
	"_ICURLBagKeyExplicitContentTreatment", "_ICURLBagKeyFetchMiniSinfs", "_ICURLBagKeyFinanceApp", "_ICURLBagKeyForYouURL",
	"_ICURLBagKeyFuseCarrierMccMncList", "_ICURLBagKeyFuseHeaderEnrichment", "_ICURLBagKeyFuseHeaderEnrichmentResponse", "_ICURLBagKeyGUIDURLs",
	"_ICURLBagKeyGetMusicSDKAuthorizationsSrv", "_ICURLBagKeyGetPlayInfo", "_ICURLBagKeyGetShareIdentifiers", "_ICURLBagKeyGetSubscriptionOffersSrv",
	"_ICURLBagKeyGetSubscriptionStatus", "_ICURLBagKeyGetSubscriptionStatusSrvURL", "_ICURLBagKeyGetWholeHouseAudioPlayInfo",
	"_ICURLBagKeyHeifFormatRollout", "_ICURLBagKeyIOSAppDownloadRetryCount", "_ICURLBagKeyIOSAppURL", "_ICURLBagKeyImagePreconnectURL",
	"_ICURLBagKeyInAppMessages", "_ICURLBagKeyIsExplicitMusicDisallowed", "_ICURLBagKeyIsMatchServiceEnabled", "_ICURLBagKeyJSAppURL",
	"_ICURLBagKeyKVSRequestURLGet", "_ICURLBagKeyKVSRequestURLGetAll", "_ICURLBagKeyKVSRequestURLPut", "_ICURLBagKeyKVSRequestURLPutAll",
	"_ICURLBagKeyKVSRequestURLSync", "_ICURLBagKeyLanguage", "_ICURLBagKeyLanguageTag", "_ICURLBagKeyLibraryAuthServiceTokenURL",
	"_ICURLBagKeyLibraryDAAP", "_ICURLBagKeyLibraryMatchRules", "_ICURLBagKeyLyricsOnByDefaultDisabled", "_ICURLBagKeyMDDomains",
	"_ICURLBagKeyMachineDataFinishProvisioningURL_1_0", "_ICURLBagKeyMachineDataFinishProvisioningURL_1_5", "_ICURLBagKeyMachineDataSyncURL_1_0",
	"_ICURLBagKeyMachineDataSyncURL_1_5", "_ICURLBagKeyManageAddFundsURL", "_ICURLBagKeyManageSubscriptionsURL", "_ICURLBagKeyManageSubscriptionsV2URL",
	"_ICURLBagKeyMarketingItemDynamicUIUrl", "_ICURLBagKeyMarketingItemMediaAPIPath", "_ICURLBagKeyMarketingItemMediaAPIRealmMappings",
	"_ICURLBagKeyMatchRedownloadURL", "_ICURLBagKeyMatchStatusURL", "_ICURLBagKeyMaxMiniSinfBatchSize", "_ICURLBagKeyMediaContentTastePostURL",
	"_ICURLBagKeyMediaContentTasteRefreshIntervalInMins", "_ICURLBagKeyMescalCertificateURL", "_ICURLBagKeyMescalSetupURL", "_ICURLBagKeyMetrics",
	"_ICURLBagKeyMinArtistUpdatePollingFrequencySecs", "_ICURLBagKeyMinimumCellularQualityForMediaDownloads", "_ICURLBagKeyMobileNetworkConstraints",
	"_ICURLBagKeyModifyAccount", "_ICURLBagKeyMusicCommon", "_ICURLBagKeyMusicConnect", "_ICURLBagKeyMusicFriends", "_ICURLBagKeyMusicMediaAPIHost",
	"_ICURLBagKeyMusicSubscription", "_ICURLBagKeyMusicSubscriptionOffersForStorefront", "_ICURLBagKeyMusicTabs", "_ICURLBagKeyMusicUserToken",
	"_ICURLBagKeyPMFeedbackBaseURL", "_ICURLBagKeyPastisCertificateURL", "_ICURLBagKeyPastisKeyServerURL", "_ICURLBagKeyPersonalizedStorePlatform",
	"_ICURLBagKeyPlayActivityFeedRequestPostURL", "_ICURLBagKeyPlayMoreLikeThisURL", "_ICURLBagKeyPodcastsLicenseOfflineRenew",
	"_ICURLBagKeyPodcastsLicenseOfflineStart", "_ICURLBagKeyPodcastsLicenseOfflineStop", "_ICURLBagKeyPodcastsLicenseOfflineStopNonce",
	"_ICURLBagKeyPodcastsLicenseStreamingRenew", "_ICURLBagKeyPodcastsLicenseStreamingStart", "_ICURLBagKeyPodcastsLicenseStreamingStop",
	"_ICURLBagKeyProcessRedirectURL", "_ICURLBagKeyPurchaseDAAP", "_ICURLBagKeyPurchaseRedownloadURL", "_ICURLBagKeyPushNotificationTypes",
	"_ICURLBagKeyPushNotifications", "_ICURLBagKeyRadioDictionary", "_ICURLBagKeyRadioGroupingURL", "_ICURLBagKeyRadioStreamURL", "_ICURLBagKeyRadioTab",
	"_ICURLBagKeyRatingWarningText", "_ICURLBagKeyRatingWarningThreshold", "_ICURLBagKeyRatingWarningTitle", "_ICURLBagKeyRedeemCodeLanding",
	"_ICURLBagKeyRestoreConfiguration", "_ICURLBagKeyRevokeMusicSDKAuthorizationSrv", "_ICURLBagKeyRevokeMusicUserTokenURL",
	"_ICURLBagKeySetParentalControl", "_ICURLBagKeySharedControls", "_ICURLBagKeySignSAPRequest", "_ICURLBagKeySignSAPResponse",
	"_ICURLBagKeySignedActions", "_ICURLBagKeySongDownloadDoneURL", "_ICURLBagKeyStoreFrontID", "_ICURLBagKeyStorefrontHeaderSuffix",
	"_ICURLBagKeySubscriptionDownload", "_ICURLBagKeySubscriptionStatusRefreshIntervalSeconds", "_ICURLBagKeySubscriptionStorefrontHeaderSuffix",
	"_ICURLBagKeySuzeLeaseRenewURL", "_ICURLBagKeySuzeLeaseStartURL", "_ICURLBagKeySuzeLeaseStopURL", "_ICURLBagKeyTFOSamplingPercentage",
	"_ICURLBagKeyTFOSamplingSessionDuration", "_ICURLBagKeyTLSSamplingPercentage", "_ICURLBagKeyTLSSamplingSessionDuration", "_ICURLBagKeyTrustedDomains",
	"_ICURLBagKeyURLRegexMap", "_ICURLBagKeyUnpersonalizedStorePlatform", "_ICURLBagKeyUseApplePayClassic", "_ICURLBagProviderDidUpdateBagNotification",
	"_ICURLBagProviderDidUpdateBagNotificationRequestContextUserInfoKey", "_ICURLBagProviderDidUpdateBagNotificationURLBagUserInfoKey",
	"_ICURLBagRadioKeyBaseURL", "_ICURLBagRadioKeyLikeEventURL", "_ICURLRequestDidStartNotification", "_ICURLRequestTaskDidCompleteNotification",
	"_ICURLRequestTaskDidReceiveResponseNotification", "_ICURLRequestTaskDidResumeNotification",
	"_ICURLResponseHandlingRetryReasonAuthenticationPerformed", "_ICURLResponseHandlingRetryReasonDialogProcessed",
	"_ICURLResponseHandlingRetryReasonMachineDataActionPerformed", "_ICURLResponseHandlingRetryReasonNone", "_ICURLResponseHandlingRetryReasonOther",
	"_ICURLResponseStatusCodeGetDebuggingDescription", "_ICURLResponseStatusCodeGetDescription", "_ICURLResponseStatusCodeGetExtendedDescription",
	"_ICUserIdentityForMusicSubscriptionStatusDidChangeKey", "_ICUserIdentityStoreDelegateAccountStoreDidChangeNotification",
	"_ICUserIdentityStoreDidChangeNotification", "_ICUserIdentityStoreLocalStoreAccountPropertiesDidChangeNotification", "_ICUserIdentityTimestamp",
	"_ICUserIdentityUnknownPersonID", "_ICUserNotificationGetResponseButton", "_ICUserNotificationSettingsAreAuthorizedUserInfoKey",
	"_ICUserNotificationSettingsDidChangeNotification", "_ICUserVerificationInteractionLevelDescription", "_ICWiFiManagerWiFiDidChangeNotification",
	"_NSStringFromICErrorCode", "_NSStringFromICFairPlayErrorCode", "_NSStringFromICFavoriteMediaEntityType", "_NSStringFromICKeyServerErrorCode",
	"_NSStringFromICLibraryPinAction", "_NSStringFromICLibraryPinEntityType", "_NSStringFromICLiveLinkEventType", "_NSStringFromICMediaUserStateErrorCode",
	"_NSStringFromICMusicKitServerErrorCode", "_NSStringFromICMusicSubscriptionCarrierBundlingServerErrorCode", "_NSStringFromICRadioServerErrorCode",
	"_NSStringFromICSQLiteErrorCode", "_NSStringFromICStoreServerErrorCode", "_OBJC_CLASS_$_ICACAccountVerificationOperation",
	"_OBJC_CLASS_$_ICADIProvisionSession", "_OBJC_CLASS_$_ICADIUtilities", "_OBJC_CLASS_$_ICAMSBagAdapter", "_OBJC_CLASS_$_ICAVAssetDownloadURLSession",
	"_OBJC_CLASS_$_ICAddToWishListRequest", "_OBJC_CLASS_$_ICAddToWishListResponse", "_OBJC_CLASS_$_ICAgeVerificationManager",
	"_OBJC_CLASS_$_ICAgeVerificationState", "_OBJC_CLASS_$_ICAgeVerifier", "_OBJC_CLASS_$_ICAsyncBlockOperation", "_OBJC_CLASS_$_ICAsyncOperation",
	"_OBJC_CLASS_$_ICAuthServiceClientTokenProviderDebugConfiguration", "_OBJC_CLASS_$_ICAuthorizeMachineRequest",
	"_OBJC_CLASS_$_ICAuthorizeMachineResponse", "_OBJC_CLASS_$_ICBGTaskScheduler", "_OBJC_CLASS_$_ICBook", "_OBJC_CLASS_$_ICBuyProductRequest",
	"_OBJC_CLASS_$_ICClientInfo", "_OBJC_CLASS_$_ICCloudAddReferral", "_OBJC_CLASS_$_ICCloudAvailabilityController", "_OBJC_CLASS_$_ICCloudClient",
	"_OBJC_CLASS_$_ICCloudClientAvailabilityService", "_OBJC_CLASS_$_ICCloudClientCollaborationEditParams",
	"_OBJC_CLASS_$_ICCloudContentTasteRequestListener", "_OBJC_CLASS_$_ICCloudItemIDList", "_OBJC_CLASS_$_ICCloudServiceStatusMonitor",
	"_OBJC_CLASS_$_ICCloudServiceStatusRemoteMonitoring", "_OBJC_CLASS_$_ICConnectionConfiguration", "_OBJC_CLASS_$_ICContentKeyNonceRequest",
	"_OBJC_CLASS_$_ICContentKeyNonceResponse", "_OBJC_CLASS_$_ICContentKeySession", "_OBJC_CLASS_$_ICContentKeyStoreEntry", "_OBJC_CLASS_$_ICDefaults",
	"_OBJC_CLASS_$_ICDelegateAccountStore", "_OBJC_CLASS_$_ICDelegateAccountStoreOptions", "_OBJC_CLASS_$_ICDelegateAccountStoreReader",
	"_OBJC_CLASS_$_ICDelegateAccountStoreSQLWriter", "_OBJC_CLASS_$_ICDelegateAccountStoreSchema", "_OBJC_CLASS_$_ICDelegateAccountStoreServiceListener",
	"_OBJC_CLASS_$_ICDelegateToken", "_OBJC_CLASS_$_ICDelegationConsumerService", "_OBJC_CLASS_$_ICDelegationConsumerServiceRequest",
	"_OBJC_CLASS_$_ICDelegationProviderService", "_OBJC_CLASS_$_ICDelegationProviderServiceAssertion", "_OBJC_CLASS_$_ICDeveloperTokenDefaultProvider",
	"_OBJC_CLASS_$_ICDeveloperTokenFetchRequest", "_OBJC_CLASS_$_ICDeviceInfo", "_OBJC_CLASS_$_ICDeviceSetupStatusMonitor", "_OBJC_CLASS_$_ICDispatchOnce",
	"_OBJC_CLASS_$_ICEnvironmentMonitor", "_OBJC_CLASS_$_ICFileContentKeyStore", "_OBJC_CLASS_$_ICHTTPArchive", "_OBJC_CLASS_$_ICHTTPCookieStore",
	"_OBJC_CLASS_$_ICHomeManager", "_OBJC_CLASS_$_ICIAMApplicationBadge", "_OBJC_CLASS_$_ICIAMApplicationMessage",
	"_OBJC_CLASS_$_ICIAMApplicationMessageSyncCommand", "_OBJC_CLASS_$_ICIAMApplicationMessageSyncResponse", "_OBJC_CLASS_$_ICIAMImage",
	"_OBJC_CLASS_$_ICIAMImpressionNode", "_OBJC_CLASS_$_ICIAMLocalNotification", "_OBJC_CLASS_$_ICIAMLogEventRequest",
	"_OBJC_CLASS_$_ICIAMLogEventResponse", "_OBJC_CLASS_$_ICIAMMessageAction", "_OBJC_CLASS_$_ICIAMMessageContent",
	"_OBJC_CLASS_$_ICIAMMessagePresentationTrigger", "_OBJC_CLASS_$_ICIAMMessageRule", "_OBJC_CLASS_$_ICIAMMetricEvent", "_OBJC_CLASS_$_ICIAMParameter",
	"_OBJC_CLASS_$_ICIAMSerialCheckRequest", "_OBJC_CLASS_$_ICIAMSerialCheckResponse", "_OBJC_CLASS_$_ICIAMSynchronizeMessagesRequest",
	"_OBJC_CLASS_$_ICIAMSynchronizeMessagesResponse", "_OBJC_CLASS_$_ICIAMTriggerCondition", "_OBJC_CLASS_$_ICInAppMessageEntry",
	"_OBJC_CLASS_$_ICInAppMessageEventEntry", "_OBJC_CLASS_$_ICInAppMessageManager", "_OBJC_CLASS_$_ICInAppMessageMetadataEntry",
	"_OBJC_CLASS_$_ICInAppMessageStore", "_OBJC_CLASS_$_ICInAppMessageSyncRequest", "_OBJC_CLASS_$_ICInAppMessageUserNotificationCoordinator",
	"_OBJC_CLASS_$_ICJSSign", "_OBJC_CLASS_$_ICJSSignConfiguration", "_OBJC_CLASS_$_ICKeyedSharedInstanceManager",
	"_OBJC_CLASS_$_ICLibraryAuthServiceBulkClientTokenRequest", "_OBJC_CLASS_$_ICLibraryAuthServiceBulkClientTokenResponse",
	"_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenIdentifier", "_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenProvider",
	"_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenRequest", "_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenResponse",
	"_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenResult", "_OBJC_CLASS_$_ICLibraryAuthServiceClientTokenStatus",
	"_OBJC_CLASS_$_ICLightweightMusicSubscriptionStatus", "_OBJC_CLASS_$_ICLightweightMusicSubscriptionStatusRequest",
	"_OBJC_CLASS_$_ICLightweightMusicSubscriptionStatusResponse", "_OBJC_CLASS_$_ICLiveLink", "_OBJC_CLASS_$_ICLiveLinkCustomEvent",
	"_OBJC_CLASS_$_ICLiveLinkEvent", "_OBJC_CLASS_$_ICLiveLinkIdentity", "_OBJC_CLASS_$_ICLiveLinkPlaybackEvent", "_OBJC_CLASS_$_ICLiveLinkQueueEvent",
	"_OBJC_CLASS_$_ICLiveLinkQueueEventContentAdded", "_OBJC_CLASS_$_ICLiveLinkQueueEventContentPlayedNow",
	"_OBJC_CLASS_$_ICLiveLinkQueueEventContentRemoved", "_OBJC_CLASS_$_ICLiveLinkQueueEventContentReordered",
	"_OBJC_CLASS_$_ICLiveLinkQueueEventContentReplaced", "_OBJC_CLASS_$_ICLiveLinkQueueEventContentUpdatedMessage",
	"_OBJC_CLASS_$_ICLiveLinkQueueEventPlaybackModeChanged", "_OBJC_CLASS_$_ICLiveLinkReactionEvent", "_OBJC_CLASS_$_ICLiveLinkSessionEvent",
	"_OBJC_CLASS_$_ICLocalStoreAccountProperties", "_OBJC_CLASS_$_ICMatchRedownloadRequest", "_OBJC_CLASS_$_ICMediaAPIURLMapping",
	"_OBJC_CLASS_$_ICMediaAPIURLMappingProvider", "_OBJC_CLASS_$_ICMediaAPIURLMappingSet", "_OBJC_CLASS_$_ICMediaAssetDownloadRequest",
	"_OBJC_CLASS_$_ICMediaRedownloadRequest", "_OBJC_CLASS_$_ICMediaRedownloadResponse", "_OBJC_CLASS_$_ICMediaUserState",
	"_OBJC_CLASS_$_ICMediaUserStateCenter", "_OBJC_CLASS_$_ICMemoryContentKeyStore", "_OBJC_CLASS_$_ICMonitoredAccountStore",
	"_OBJC_CLASS_$_ICMusicAccountNotificationsSettingsManager", "_OBJC_CLASS_$_ICMusicAccountNotificationsSettingsRequestOperation",
	"_OBJC_CLASS_$_ICMusicAccountNotificationsSettingsResponse", "_OBJC_CLASS_$_ICMusicAccountNotificationsSettingsSwitch",
	"_OBJC_CLASS_$_ICMusicKitRequestContext", "_OBJC_CLASS_$_ICMusicKitTokensResponse", "_OBJC_CLASS_$_ICMusicKitURLRequest",
	"_OBJC_CLASS_$_ICMusicKitURLResponse", "_OBJC_CLASS_$_ICMusicLibraryAuthToken", "_OBJC_CLASS_$_ICMusicLibraryAuthTokenStatus",
	"_OBJC_CLASS_$_ICMusicRestoreRequest", "_OBJC_CLASS_$_ICMusicRestoreRequestParameters", "_OBJC_CLASS_$_ICMusicSocialProfile",
	"_OBJC_CLASS_$_ICMusicSubscriptionAccountlessPlaybackRequest", "_OBJC_CLASS_$_ICMusicSubscriptionFairPlayController",
	"_OBJC_CLASS_$_ICMusicSubscriptionFairPlayKeyStatus", "_OBJC_CLASS_$_ICMusicSubscriptionLeaseController",
	"_OBJC_CLASS_$_ICMusicSubscriptionLeasePlaybackRequest", "_OBJC_CLASS_$_ICMusicSubscriptionLeaseSession",
	"_OBJC_CLASS_$_ICMusicSubscriptionLeaseStatus", "_OBJC_CLASS_$_ICMusicSubscriptionPlaybackResponse",
	"_OBJC_CLASS_$_ICMusicSubscriptionPlaybackResponseItem", "_OBJC_CLASS_$_ICMusicSubscriptionRecommendationsRequest",
	"_OBJC_CLASS_$_ICMusicSubscriptionStatus", "_OBJC_CLASS_$_ICMusicSubscriptionStatusCache", "_OBJC_CLASS_$_ICMusicSubscriptionStatusController",
	"_OBJC_CLASS_$_ICMusicSubscriptionStatusMonitor", "_OBJC_CLASS_$_ICMusicSubscriptionStatusRemoteRequesting",
	"_OBJC_CLASS_$_ICMusicSubscriptionStatusRequest", "_OBJC_CLASS_$_ICMusicSubscriptionStatusRequestOperation",
	"_OBJC_CLASS_$_ICMusicSubscriptionStatusResponse", "_OBJC_CLASS_$_ICMusicSubscriptionStatusTerms", "_OBJC_CLASS_$_ICMusicUserProfile",
	"_OBJC_CLASS_$_ICMusicUserState", "_OBJC_CLASS_$_ICMusicUserStateCookies", "_OBJC_CLASS_$_ICMusicUserTokenFetchRequest",
	"_OBJC_CLASS_$_ICMutableClientInfo", "_OBJC_CLASS_$_ICMutableLocalStoreAccountProperties", "_OBJC_CLASS_$_ICMutableNetworkConstraints",
	"_OBJC_CLASS_$_ICMutablePlayActivityAudioQualityProperties", "_OBJC_CLASS_$_ICMutablePlayActivityEnqueuerProperties",
	"_OBJC_CLASS_$_ICMutablePlayActivityEvent", "_OBJC_CLASS_$_ICMutablePlayActivityEventContainerIDs", "_OBJC_CLASS_$_ICMutablePlayActivityEventItemIDs",
	"_OBJC_CLASS_$_ICMutableUserIdentityProperties", "_OBJC_CLASS_$_ICNanoPairedDeviceStatusMonitor", "_OBJC_CLASS_$_ICNetworkConstraints",
	"_OBJC_CLASS_$_ICPlayActivityAudioQualityProperties", "_OBJC_CLASS_$_ICPlayActivityCenter", "_OBJC_CLASS_$_ICPlayActivityEnqueuerProperties",
	"_OBJC_CLASS_$_ICPlayActivityEvent", "_OBJC_CLASS_$_ICPlayActivityEventContainerIDs", "_OBJC_CLASS_$_ICPlayActivityEventItemIDs",
	"_OBJC_CLASS_$_ICPlayActivityTable", "_OBJC_CLASS_$_ICPlayInfoRequest", "_OBJC_CLASS_$_ICPlayInfoResponse", "_OBJC_CLASS_$_ICPlaybackPositionClient",
	"_OBJC_CLASS_$_ICPlaybackPositionEntity", "_OBJC_CLASS_$_ICPrivacyInfo", "_OBJC_CLASS_$_ICPurchaseRedownloadRequest",
	"_OBJC_CLASS_$_ICPushNotificationMessage", "_OBJC_CLASS_$_ICPushNotificationsDisableTypesRequest",
	"_OBJC_CLASS_$_ICPushNotificationsEnableTypesRequest", "_OBJC_CLASS_$_ICPushNotificationsRegisterAPNSTokenRequest",
	"_OBJC_CLASS_$_ICPushNotificationsResponse", "_OBJC_CLASS_$_ICRadioContentReference", "_OBJC_CLASS_$_ICRadioFetchMetadataRequest",
	"_OBJC_CLASS_$_ICRadioFetchMetadataResponse", "_OBJC_CLASS_$_ICRadioGetTracksRequest", "_OBJC_CLASS_$_ICRadioGetTracksResponse",
	"_OBJC_CLASS_$_ICRadioLibraryAlbumContentReference", "_OBJC_CLASS_$_ICRadioLibraryArtistContentReference",
	"_OBJC_CLASS_$_ICRadioLibraryTrackContentReference", "_OBJC_CLASS_$_ICRadioResponse", "_OBJC_CLASS_$_ICRadioStationMetadata",
	"_OBJC_CLASS_$_ICRadioStationProviderResource", "_OBJC_CLASS_$_ICRadioStationTrack", "_OBJC_CLASS_$_ICRadioStoreContentReference",
	"_OBJC_CLASS_$_ICRadioTrackInfoContentReference", "_OBJC_CLASS_$_ICRemoteRequestOperation", "_OBJC_CLASS_$_ICRemoteRequestOperationExecuting",
	"_OBJC_CLASS_$_ICRemoteRequestOperationExecutionContext", "_OBJC_CLASS_$_ICRemoteRequestOperationExecutionResponse",
	"_OBJC_CLASS_$_ICRemoveMediaDRMOperation", "_OBJC_CLASS_$_ICRequestContext", "_OBJC_CLASS_$_ICRequestOperation", "_OBJC_CLASS_$_ICSAPSession",
	"_OBJC_CLASS_$_ICSagaGetAccountStatusRequest", "_OBJC_CLASS_$_ICSecureKeyDeliveryRequest", "_OBJC_CLASS_$_ICSecureKeyDeliveryResponse",
	"_OBJC_CLASS_$_ICSecurityInfo", "_OBJC_CLASS_$_ICSetParentalControlRequestOperation", "_OBJC_CLASS_$_ICSharedListeningContainer",
	"_OBJC_CLASS_$_ICSharedListeningItem", "_OBJC_CLASS_$_ICSharedListeningQueue", "_OBJC_CLASS_$_ICSharedTracklistPosition",
	"_OBJC_CLASS_$_ICSiriAddToAccousticHistoryRequest", "_OBJC_CLASS_$_ICSongDownloadDoneRequest", "_OBJC_CLASS_$_ICStorageManager",
	"_OBJC_CLASS_$_ICStoreArtworkGradientInfo", "_OBJC_CLASS_$_ICStoreArtworkInfo", "_OBJC_CLASS_$_ICStoreArtworkSizeInfo",
	"_OBJC_CLASS_$_ICStoreDialogResponse", "_OBJC_CLASS_$_ICStoreDialogResponseButton", "_OBJC_CLASS_$_ICStoreDialogResponseButtonAction",
	"_OBJC_CLASS_$_ICStoreDialogResponseHandler", "_OBJC_CLASS_$_ICStoreDialogResponseHandlerConfiguration", "_OBJC_CLASS_$_ICStoreFileAssetFairPlayInfo",
	"_OBJC_CLASS_$_ICStoreFileAssetInfo", "_OBJC_CLASS_$_ICStoreFinanceItemMetadata", "_OBJC_CLASS_$_ICStoreHLSAssetInfo",
	"_OBJC_CLASS_$_ICStoreMediaResponseItem", "_OBJC_CLASS_$_ICStorePlatformMetadata", "_OBJC_CLASS_$_ICStorePlatformOffer",
	"_OBJC_CLASS_$_ICStorePlatformOfferAsset", "_OBJC_CLASS_$_ICStorePlatformRequest", "_OBJC_CLASS_$_ICStorePlatformRequestOperation",
	"_OBJC_CLASS_$_ICStorePlatformResponse", "_OBJC_CLASS_$_ICStoreRadioStreamAssetInfo", "_OBJC_CLASS_$_ICStoreRequestContext",
	"_OBJC_CLASS_$_ICStoreURLRequest", "_OBJC_CLASS_$_ICStoreURLRequestBuilderProperties", "_OBJC_CLASS_$_ICStoreURLResponseAuthenticationProvider",
	"_OBJC_CLASS_$_ICStoreURLResponseHandler", "_OBJC_CLASS_$_ICStoreVideoArtworkInfo", "_OBJC_CLASS_$_ICSubscriptionRedownloadRequest",
	"_OBJC_CLASS_$_ICSuzeLeaseSession", "_OBJC_CLASS_$_ICSuzeLeaseSessionConfiguration", "_OBJC_CLASS_$_ICTVUserState",
	"_OBJC_CLASS_$_ICURLAggregatedPerformanceMetrics", "_OBJC_CLASS_$_ICURLBag", "_OBJC_CLASS_$_ICURLBagEnhancedAudioConfiguration",
	"_OBJC_CLASS_$_ICURLBagLibraryDAAPConfiguration", "_OBJC_CLASS_$_ICURLBagMescalConfiguration", "_OBJC_CLASS_$_ICURLBagMonitor",
	"_OBJC_CLASS_$_ICURLBagProvider", "_OBJC_CLASS_$_ICURLBagRadioConfiguration", "_OBJC_CLASS_$_ICURLPerformanceMetrics", "_OBJC_CLASS_$_ICURLRequest",
	"_OBJC_CLASS_$_ICURLResponse", "_OBJC_CLASS_$_ICURLResponseAuthenticationProvider", "_OBJC_CLASS_$_ICURLResponseHandler", "_OBJC_CLASS_$_ICURLSession",
	"_OBJC_CLASS_$_ICURLSessionManager", "_OBJC_CLASS_$_ICUnfairLock", "_OBJC_CLASS_$_ICUpdateAutomaticDownloadMediaKindsRequest",
	"_OBJC_CLASS_$_ICUserAuthenticationValidationRequest", "_OBJC_CLASS_$_ICUserCredentialProvider", "_OBJC_CLASS_$_ICUserCredentialRequest",
	"_OBJC_CLASS_$_ICUserCredentialResponse", "_OBJC_CLASS_$_ICUserIdentity", "_OBJC_CLASS_$_ICUserIdentityContext",
	"_OBJC_CLASS_$_ICUserIdentityProperties", "_OBJC_CLASS_$_ICUserIdentityStore", "_OBJC_CLASS_$_ICUserIdentityStoreACAccountBackend",
	"_OBJC_CLASS_$_ICUserIdentityStoreTestingBackend", "_OBJC_CLASS_$_ICUserNotificationBuilder", "_OBJC_CLASS_$_ICUserNotificationManager",
	"_OBJC_CLASS_$_ICUserVerificationContext", "_OBJC_CLASS_$_ICUserVerificationOperation", "_OBJC_CLASS_$_ICUserVerificationRequest",
	"_OBJC_CLASS_$_ICValueHistory", "_OBJC_CLASS_$_ICWiFiManager", "_OBJC_METACLASS_$_ICACAccountVerificationOperation",
	"_OBJC_METACLASS_$_ICADIProvisionSession", "_OBJC_METACLASS_$_ICADIUtilities", "_OBJC_METACLASS_$_ICAMSBagAdapter",
	"_OBJC_METACLASS_$_ICAVAssetDownloadURLSession", "_OBJC_METACLASS_$_ICAddToWishListRequest", "_OBJC_METACLASS_$_ICAddToWishListResponse",
	"_OBJC_METACLASS_$_ICAgeVerificationManager", "_OBJC_METACLASS_$_ICAgeVerificationState", "_OBJC_METACLASS_$_ICAgeVerifier",
	"_OBJC_METACLASS_$_ICAsyncBlockOperation", "_OBJC_METACLASS_$_ICAsyncOperation",
	"_OBJC_METACLASS_$_ICAuthServiceClientTokenProviderDebugConfiguration", "_OBJC_METACLASS_$_ICAuthorizeMachineRequest",
	"_OBJC_METACLASS_$_ICAuthorizeMachineResponse", "_OBJC_METACLASS_$_ICBGTaskScheduler", "_OBJC_METACLASS_$_ICBook",
	"_OBJC_METACLASS_$_ICBuyProductRequest", "_OBJC_METACLASS_$_ICClientInfo", "_OBJC_METACLASS_$_ICCloudAddReferral",
	"_OBJC_METACLASS_$_ICCloudAvailabilityController", "_OBJC_METACLASS_$_ICCloudClient", "_OBJC_METACLASS_$_ICCloudClientAvailabilityService",
	"_OBJC_METACLASS_$_ICCloudClientCollaborationEditParams", "_OBJC_METACLASS_$_ICCloudContentTasteRequestListener",
	"_OBJC_METACLASS_$_ICCloudItemIDList", "_OBJC_METACLASS_$_ICCloudServiceStatusMonitor", "_OBJC_METACLASS_$_ICCloudServiceStatusRemoteMonitoring",
	"_OBJC_METACLASS_$_ICConnectionConfiguration", "_OBJC_METACLASS_$_ICContentKeyNonceRequest", "_OBJC_METACLASS_$_ICContentKeyNonceResponse",
	"_OBJC_METACLASS_$_ICContentKeySession", "_OBJC_METACLASS_$_ICContentKeyStoreEntry", "_OBJC_METACLASS_$_ICDefaults",
	"_OBJC_METACLASS_$_ICDelegateAccountStore", "_OBJC_METACLASS_$_ICDelegateAccountStoreOptions", "_OBJC_METACLASS_$_ICDelegateAccountStoreReader",
	"_OBJC_METACLASS_$_ICDelegateAccountStoreSQLWriter", "_OBJC_METACLASS_$_ICDelegateAccountStoreSchema",
	"_OBJC_METACLASS_$_ICDelegateAccountStoreServiceListener", "_OBJC_METACLASS_$_ICDelegateToken", "_OBJC_METACLASS_$_ICDelegationConsumerService",
	"_OBJC_METACLASS_$_ICDelegationConsumerServiceRequest", "_OBJC_METACLASS_$_ICDelegationProviderService",
	"_OBJC_METACLASS_$_ICDelegationProviderServiceAssertion", "_OBJC_METACLASS_$_ICDeveloperTokenDefaultProvider",
	"_OBJC_METACLASS_$_ICDeveloperTokenFetchRequest", "_OBJC_METACLASS_$_ICDeviceInfo", "_OBJC_METACLASS_$_ICDeviceSetupStatusMonitor",
	"_OBJC_METACLASS_$_ICDispatchOnce", "_OBJC_METACLASS_$_ICEnvironmentMonitor", "_OBJC_METACLASS_$_ICFileContentKeyStore",
	"_OBJC_METACLASS_$_ICHTTPArchive", "_OBJC_METACLASS_$_ICHTTPCookieStore", "_OBJC_METACLASS_$_ICHomeManager", "_OBJC_METACLASS_$_ICIAMApplicationBadge",
	"_OBJC_METACLASS_$_ICIAMApplicationMessage", "_OBJC_METACLASS_$_ICIAMApplicationMessageSyncCommand",
	"_OBJC_METACLASS_$_ICIAMApplicationMessageSyncResponse", "_OBJC_METACLASS_$_ICIAMImage", "_OBJC_METACLASS_$_ICIAMImpressionNode",
	"_OBJC_METACLASS_$_ICIAMLocalNotification", "_OBJC_METACLASS_$_ICIAMLogEventRequest", "_OBJC_METACLASS_$_ICIAMLogEventResponse",
	"_OBJC_METACLASS_$_ICIAMMessageAction", "_OBJC_METACLASS_$_ICIAMMessageContent", "_OBJC_METACLASS_$_ICIAMMessagePresentationTrigger",
	"_OBJC_METACLASS_$_ICIAMMessageRule", "_OBJC_METACLASS_$_ICIAMMetricEvent", "_OBJC_METACLASS_$_ICIAMParameter",
	"_OBJC_METACLASS_$_ICIAMSerialCheckRequest", "_OBJC_METACLASS_$_ICIAMSerialCheckResponse", "_OBJC_METACLASS_$_ICIAMSynchronizeMessagesRequest",
	"_OBJC_METACLASS_$_ICIAMSynchronizeMessagesResponse", "_OBJC_METACLASS_$_ICIAMTriggerCondition", "_OBJC_METACLASS_$_ICInAppMessageEntry",
	"_OBJC_METACLASS_$_ICInAppMessageEventEntry", "_OBJC_METACLASS_$_ICInAppMessageManager", "_OBJC_METACLASS_$_ICInAppMessageMetadataEntry",
	"_OBJC_METACLASS_$_ICInAppMessageStore", "_OBJC_METACLASS_$_ICInAppMessageSyncRequest", "_OBJC_METACLASS_$_ICInAppMessageUserNotificationCoordinator",
	"_OBJC_METACLASS_$_ICJSSign", "_OBJC_METACLASS_$_ICJSSignConfiguration", "_OBJC_METACLASS_$_ICKeyedSharedInstanceManager",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceBulkClientTokenRequest", "_OBJC_METACLASS_$_ICLibraryAuthServiceBulkClientTokenResponse",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenIdentifier", "_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenProvider",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenRequest", "_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenResponse",
	"_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenResult", "_OBJC_METACLASS_$_ICLibraryAuthServiceClientTokenStatus",
	"_OBJC_METACLASS_$_ICLightweightMusicSubscriptionStatus", "_OBJC_METACLASS_$_ICLightweightMusicSubscriptionStatusRequest",
	"_OBJC_METACLASS_$_ICLightweightMusicSubscriptionStatusResponse", "_OBJC_METACLASS_$_ICLiveLink", "_OBJC_METACLASS_$_ICLiveLinkCustomEvent",
	"_OBJC_METACLASS_$_ICLiveLinkEvent", "_OBJC_METACLASS_$_ICLiveLinkIdentity", "_OBJC_METACLASS_$_ICLiveLinkPlaybackEvent",
	"_OBJC_METACLASS_$_ICLiveLinkQueueEvent", "_OBJC_METACLASS_$_ICLiveLinkQueueEventContentAdded",
	"_OBJC_METACLASS_$_ICLiveLinkQueueEventContentPlayedNow", "_OBJC_METACLASS_$_ICLiveLinkQueueEventContentRemoved",
	"_OBJC_METACLASS_$_ICLiveLinkQueueEventContentReordered", "_OBJC_METACLASS_$_ICLiveLinkQueueEventContentReplaced",
	"_OBJC_METACLASS_$_ICLiveLinkQueueEventContentUpdatedMessage", "_OBJC_METACLASS_$_ICLiveLinkQueueEventPlaybackModeChanged",
	"_OBJC_METACLASS_$_ICLiveLinkReactionEvent", "_OBJC_METACLASS_$_ICLiveLinkSessionEvent", "_OBJC_METACLASS_$_ICLocalStoreAccountProperties",
	"_OBJC_METACLASS_$_ICMatchRedownloadRequest", "_OBJC_METACLASS_$_ICMediaAPIURLMapping", "_OBJC_METACLASS_$_ICMediaAPIURLMappingProvider",
	"_OBJC_METACLASS_$_ICMediaAPIURLMappingSet", "_OBJC_METACLASS_$_ICMediaAssetDownloadRequest", "_OBJC_METACLASS_$_ICMediaRedownloadRequest",
	"_OBJC_METACLASS_$_ICMediaRedownloadResponse", "_OBJC_METACLASS_$_ICMediaUserState", "_OBJC_METACLASS_$_ICMediaUserStateCenter",
	"_OBJC_METACLASS_$_ICMemoryContentKeyStore", "_OBJC_METACLASS_$_ICMonitoredAccountStore",
	"_OBJC_METACLASS_$_ICMusicAccountNotificationsSettingsManager", "_OBJC_METACLASS_$_ICMusicAccountNotificationsSettingsRequestOperation",
	"_OBJC_METACLASS_$_ICMusicAccountNotificationsSettingsResponse", "_OBJC_METACLASS_$_ICMusicAccountNotificationsSettingsSwitch",
	"_OBJC_METACLASS_$_ICMusicKitRequestContext", "_OBJC_METACLASS_$_ICMusicKitTokensResponse", "_OBJC_METACLASS_$_ICMusicKitURLRequest",
	"_OBJC_METACLASS_$_ICMusicKitURLResponse", "_OBJC_METACLASS_$_ICMusicLibraryAuthToken", "_OBJC_METACLASS_$_ICMusicLibraryAuthTokenStatus",
	"_OBJC_METACLASS_$_ICMusicRestoreRequest", "_OBJC_METACLASS_$_ICMusicRestoreRequestParameters", "_OBJC_METACLASS_$_ICMusicSocialProfile",
	"_OBJC_METACLASS_$_ICMusicSubscriptionAccountlessPlaybackRequest", "_OBJC_METACLASS_$_ICMusicSubscriptionFairPlayController",
	"_OBJC_METACLASS_$_ICMusicSubscriptionFairPlayKeyStatus", "_OBJC_METACLASS_$_ICMusicSubscriptionLeaseController",
	"_OBJC_METACLASS_$_ICMusicSubscriptionLeasePlaybackRequest", "_OBJC_METACLASS_$_ICMusicSubscriptionLeaseSession",
	"_OBJC_METACLASS_$_ICMusicSubscriptionLeaseStatus", "_OBJC_METACLASS_$_ICMusicSubscriptionPlaybackResponse",
	"_OBJC_METACLASS_$_ICMusicSubscriptionPlaybackResponseItem", "_OBJC_METACLASS_$_ICMusicSubscriptionRecommendationsRequest",
	"_OBJC_METACLASS_$_ICMusicSubscriptionStatus", "_OBJC_METACLASS_$_ICMusicSubscriptionStatusCache",
	"_OBJC_METACLASS_$_ICMusicSubscriptionStatusController", "_OBJC_METACLASS_$_ICMusicSubscriptionStatusMonitor",
	"_OBJC_METACLASS_$_ICMusicSubscriptionStatusRemoteRequesting", "_OBJC_METACLASS_$_ICMusicSubscriptionStatusRequest",
	"_OBJC_METACLASS_$_ICMusicSubscriptionStatusRequestOperation", "_OBJC_METACLASS_$_ICMusicSubscriptionStatusResponse",
	"_OBJC_METACLASS_$_ICMusicSubscriptionStatusTerms", "_OBJC_METACLASS_$_ICMusicUserProfile", "_OBJC_METACLASS_$_ICMusicUserState",
	"_OBJC_METACLASS_$_ICMusicUserStateCookies", "_OBJC_METACLASS_$_ICMusicUserTokenFetchRequest", "_OBJC_METACLASS_$_ICMutableClientInfo",
	"_OBJC_METACLASS_$_ICMutableLocalStoreAccountProperties", "_OBJC_METACLASS_$_ICMutableNetworkConstraints",
	"_OBJC_METACLASS_$_ICMutablePlayActivityAudioQualityProperties", "_OBJC_METACLASS_$_ICMutablePlayActivityEnqueuerProperties",
	"_OBJC_METACLASS_$_ICMutablePlayActivityEvent", "_OBJC_METACLASS_$_ICMutablePlayActivityEventContainerIDs",
	"_OBJC_METACLASS_$_ICMutablePlayActivityEventItemIDs", "_OBJC_METACLASS_$_ICMutableUserIdentityProperties",
	"_OBJC_METACLASS_$_ICNanoPairedDeviceStatusMonitor", "_OBJC_METACLASS_$_ICNetworkConstraints",
	"_OBJC_METACLASS_$_ICPlayActivityAudioQualityProperties", "_OBJC_METACLASS_$_ICPlayActivityCenter",
	"_OBJC_METACLASS_$_ICPlayActivityEnqueuerProperties", "_OBJC_METACLASS_$_ICPlayActivityEvent", "_OBJC_METACLASS_$_ICPlayActivityEventContainerIDs",
	"_OBJC_METACLASS_$_ICPlayActivityEventItemIDs", "_OBJC_METACLASS_$_ICPlayActivityTable", "_OBJC_METACLASS_$_ICPlayInfoRequest",
	"_OBJC_METACLASS_$_ICPlayInfoResponse", "_OBJC_METACLASS_$_ICPlaybackPositionClient", "_OBJC_METACLASS_$_ICPlaybackPositionEntity",
	"_OBJC_METACLASS_$_ICPrivacyInfo", "_OBJC_METACLASS_$_ICPurchaseRedownloadRequest", "_OBJC_METACLASS_$_ICPushNotificationMessage",
	"_OBJC_METACLASS_$_ICPushNotificationsDisableTypesRequest", "_OBJC_METACLASS_$_ICPushNotificationsEnableTypesRequest",
	"_OBJC_METACLASS_$_ICPushNotificationsRegisterAPNSTokenRequest", "_OBJC_METACLASS_$_ICPushNotificationsResponse",
	"_OBJC_METACLASS_$_ICRadioContentReference", "_OBJC_METACLASS_$_ICRadioFetchMetadataRequest", "_OBJC_METACLASS_$_ICRadioFetchMetadataResponse",
	"_OBJC_METACLASS_$_ICRadioGetTracksRequest", "_OBJC_METACLASS_$_ICRadioGetTracksResponse", "_OBJC_METACLASS_$_ICRadioLibraryAlbumContentReference",
	"_OBJC_METACLASS_$_ICRadioLibraryArtistContentReference", "_OBJC_METACLASS_$_ICRadioLibraryTrackContentReference", "_OBJC_METACLASS_$_ICRadioResponse",
	"_OBJC_METACLASS_$_ICRadioStationMetadata", "_OBJC_METACLASS_$_ICRadioStationProviderResource", "_OBJC_METACLASS_$_ICRadioStationTrack",
	"_OBJC_METACLASS_$_ICRadioStoreContentReference", "_OBJC_METACLASS_$_ICRadioTrackInfoContentReference", "_OBJC_METACLASS_$_ICRemoteRequestOperation",
	"_OBJC_METACLASS_$_ICRemoteRequestOperationExecuting", "_OBJC_METACLASS_$_ICRemoteRequestOperationExecutionContext",
	"_OBJC_METACLASS_$_ICRemoteRequestOperationExecutionResponse", "_OBJC_METACLASS_$_ICRemoveMediaDRMOperation", "_OBJC_METACLASS_$_ICRequestContext",
	"_OBJC_METACLASS_$_ICRequestOperation", "_OBJC_METACLASS_$_ICSAPSession", "_OBJC_METACLASS_$_ICSagaGetAccountStatusRequest",
	"_OBJC_METACLASS_$_ICSecureKeyDeliveryRequest", "_OBJC_METACLASS_$_ICSecureKeyDeliveryResponse", "_OBJC_METACLASS_$_ICSecurityInfo",
	"_OBJC_METACLASS_$_ICSetParentalControlRequestOperation", "_OBJC_METACLASS_$_ICSharedListeningContainer", "_OBJC_METACLASS_$_ICSharedListeningItem",
	"_OBJC_METACLASS_$_ICSharedListeningQueue", "_OBJC_METACLASS_$_ICSharedTracklistPosition", "_OBJC_METACLASS_$_ICSiriAddToAccousticHistoryRequest",
	"_OBJC_METACLASS_$_ICSongDownloadDoneRequest", "_OBJC_METACLASS_$_ICStorageManager", "_OBJC_METACLASS_$_ICStoreArtworkGradientInfo",
	"_OBJC_METACLASS_$_ICStoreArtworkInfo", "_OBJC_METACLASS_$_ICStoreArtworkSizeInfo", "_OBJC_METACLASS_$_ICStoreDialogResponse",
	"_OBJC_METACLASS_$_ICStoreDialogResponseButton", "_OBJC_METACLASS_$_ICStoreDialogResponseButtonAction",
	"_OBJC_METACLASS_$_ICStoreDialogResponseHandler", "_OBJC_METACLASS_$_ICStoreDialogResponseHandlerConfiguration",
	"_OBJC_METACLASS_$_ICStoreFileAssetFairPlayInfo", "_OBJC_METACLASS_$_ICStoreFileAssetInfo", "_OBJC_METACLASS_$_ICStoreFinanceItemMetadata",
	"_OBJC_METACLASS_$_ICStoreHLSAssetInfo", "_OBJC_METACLASS_$_ICStoreMediaResponseItem", "_OBJC_METACLASS_$_ICStorePlatformMetadata",
	"_OBJC_METACLASS_$_ICStorePlatformOffer", "_OBJC_METACLASS_$_ICStorePlatformOfferAsset", "_OBJC_METACLASS_$_ICStorePlatformRequest",
	"_OBJC_METACLASS_$_ICStorePlatformRequestOperation", "_OBJC_METACLASS_$_ICStorePlatformResponse", "_OBJC_METACLASS_$_ICStoreRadioStreamAssetInfo",
	"_OBJC_METACLASS_$_ICStoreRequestContext", "_OBJC_METACLASS_$_ICStoreURLRequest", "_OBJC_METACLASS_$_ICStoreURLRequestBuilderProperties",
	"_OBJC_METACLASS_$_ICStoreURLResponseAuthenticationProvider", "_OBJC_METACLASS_$_ICStoreURLResponseHandler",
	"_OBJC_METACLASS_$_ICStoreVideoArtworkInfo", "_OBJC_METACLASS_$_ICSubscriptionRedownloadRequest", "_OBJC_METACLASS_$_ICSuzeLeaseSession",
	"_OBJC_METACLASS_$_ICSuzeLeaseSessionConfiguration", "_OBJC_METACLASS_$_ICTVUserState", "_OBJC_METACLASS_$_ICURLAggregatedPerformanceMetrics",
	"_OBJC_METACLASS_$_ICURLBag", "_OBJC_METACLASS_$_ICURLBagEnhancedAudioConfiguration", "_OBJC_METACLASS_$_ICURLBagLibraryDAAPConfiguration",
	"_OBJC_METACLASS_$_ICURLBagMescalConfiguration", "_OBJC_METACLASS_$_ICURLBagMonitor", "_OBJC_METACLASS_$_ICURLBagProvider",
	"_OBJC_METACLASS_$_ICURLBagRadioConfiguration", "_OBJC_METACLASS_$_ICURLPerformanceMetrics", "_OBJC_METACLASS_$_ICURLRequest",
	"_OBJC_METACLASS_$_ICURLResponse", "_OBJC_METACLASS_$_ICURLResponseAuthenticationProvider", "_OBJC_METACLASS_$_ICURLResponseHandler",
	"_OBJC_METACLASS_$_ICURLSession", "_OBJC_METACLASS_$_ICURLSessionManager", "_OBJC_METACLASS_$_ICUnfairLock",
	"_OBJC_METACLASS_$_ICUpdateAutomaticDownloadMediaKindsRequest", "_OBJC_METACLASS_$_ICUserAuthenticationValidationRequest",
	"_OBJC_METACLASS_$_ICUserCredentialProvider", "_OBJC_METACLASS_$_ICUserCredentialRequest", "_OBJC_METACLASS_$_ICUserCredentialResponse",
	"_OBJC_METACLASS_$_ICUserIdentity", "_OBJC_METACLASS_$_ICUserIdentityContext", "_OBJC_METACLASS_$_ICUserIdentityProperties",
	"_OBJC_METACLASS_$_ICUserIdentityStore", "_OBJC_METACLASS_$_ICUserIdentityStoreACAccountBackend",
	"_OBJC_METACLASS_$_ICUserIdentityStoreTestingBackend", "_OBJC_METACLASS_$_ICUserNotificationBuilder", "_OBJC_METACLASS_$_ICUserNotificationManager",
	"_OBJC_METACLASS_$_ICUserVerificationContext", "_OBJC_METACLASS_$_ICUserVerificationOperation", "_OBJC_METACLASS_$_ICUserVerificationRequest",
	"_OBJC_METACLASS_$_ICValueHistory", "_OBJC_METACLASS_$_ICWiFiManager", "_kICStorePlatformRequestMaximumBatchSize",
	"_kICStorePlatformRequestMaximumLargeProfileBatchSize",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"ICActiveUserIdentityDidChangeNotification", "ICActiveUserIdentityDidChangeNotification"},
	{"ICAgeVerificationStateDidChangeNotification", "ICAgeVerificationStateDidChangeNotification"},
	{"ICArtworkInfoKeyArtworkDictionary", "dmap.dictionary"}, {"ICArtworkInfoKeyArtworkDictionaryCoverArtworkJSON", "cover-artwork-json"},
	{"ICArtworkInfoKeyArtworkDictionaryCoverURL", "cover-url"}, {"ICArtworkInfoKeyArtworkDictionaryFullToken", "full-token"},
	{"ICArtworkInfoKeyArtworkDictionaryFullURL", "full-url"}, {"ICArtworkInfoKeyArtworkDictionaryFullURL3x4", "full-url-3x4"},
	{"ICArtworkInfoKeyArtworkDictionaryOvalToken", "oval-token"}, {"ICArtworkInfoKeyArtworkDictionaryOvalURL", "oval-url"},
	{"ICArtworkInfoKeyArtworkDictionaryTVCoverArtworkTemplateURL", "tv-cover-artwork-template-url"},
	{"ICArtworkInfoKeyArtworkDictionaryTVCoverArtworkToken", "tv-cover-artwork-token"},
	{"ICArtworkInfoKeyArtworkDictionaryTemplateJSON", "template-artwork-json"},
	{"ICArtworkInfoKeyArtworkDictionaryTemplateSupportsLayeredImage", "supports-layered-image"},
	{"ICArtworkInfoKeyArtworkDictionaryTemplateURL", "template-url"}, {"ICArtworkInfoKeyPurchaseHistoryID", "dmap.longitemid"},
	{"ICArtworkInfoKeySagaID", "dmap.itemid"}, {"ICArtworkInfoKeyStatus", "dmap.status"}, {"ICAuthorizeMachineRequestReasonFamily", "family"},
	{"ICAuthorizeMachineRequestReasonRefetch", "refetch"}, {"ICAutomaticDownloadMediaKindMusicVideo", "music-video"},
	{"ICAutomaticDownloadMediaKindSong", "song"}, {"ICClientInfoDefaultProfileName", "itunescloudd"}, {"ICClientInfoDefaultProfileVersion", "1"},
	{"ICCloudAvailabilityControllerCanShowCloudDownloadButtonsDidChangeNotification", "HSCloudAvailabilityControllerCanShowCloudDownloadButtonsDidChangeNotification"},
	{"ICCloudAvailabilityControllerCanShowCloudTracksDidChangeNotification", "HSCloudAvailabilityControllerCanShowCloudTracksDidChangeNotification"},
	{"ICCloudAvailabilityControllerHasProperNetworkConditionsToShowCloudMediaDidChangeNotification", "HSCloudAvailabilityControllerHasProperNetworkConditionsToShowCloudMediaDidChangeNotification"},
	{"ICCloudAvailabilityControllerIsCellularDataRestrictedDidChangeNotification", "HSCloudAvailabilityControllerIsCellularDataRestrictedDidChangeNotification"},
	{"ICCloudAvailabilityControllerNetworkReachabilityDidChangeNotification", "HSCloudAvailabilityControllerNetworkReachabilityDidChangeNotification"},
	{"ICCloudClientActiveUserIdentityDidChangeNotification", "com.apple.itunescloudd.activeUserIdentityDidChangeNotification"},
	{"ICCloudClientArtworkDownloadsDidCompleteNotification", "com.apple.itunescloudd.artworkDownloadsDidCompleteNotification"},
	{"ICCloudClientCloudAddToPlaylistBehaviorDidChangeNotification", "com.apple.itunescloudd.cloudAddToPlaylistBehaviorDidChangeNotification"},
	{"ICCloudClientCloudFavoriteSongAddToLibraryBehaviorDidChangeNotification", "com.apple.itunescloudd.cloudFavoriteSongAddToLibraryBehaviorDidChangeNotification"},
	{"ICCloudClientEnableCloudLibraryFailureTypeChangedNotification", "com.apple.itunescloudd.enableCloudLibraryFailureTypeChangedNotification"},
	{"ICCloudClientErrorDomain", "ICCloudClientErrorDomain"},
	{"ICCloudClientInitialCloudLibraryImportCompletedNotification", "com.apple.itunescloudd.initialCloudLibraryImportCompletedNotification"},
	{"ICCloudClientIsAuthenticatedDidChangeNotification", "com.apple.itunescloudd.isAuthenticatedDidChangeNotification"},
	{"ICCloudClientLibraryUploadErrorDomain", "ICCloudClientLibraryUploadErrorDomain"},
	{"ICCloudClientStartingInitialCloudLibraryImportNotification", "com.apple.itunescloudd.startingInitialImportNotification"},
	{"ICCloudServiceEntitlementStatusAccessExemptedFromUserConsentRequirement", "com.apple.storekit.cloud-service-exempted-from-tcc-access"},
	{"ICCloudServiceStatusActiveAccountDidChangeNotification", "ICCloudServiceStatusActiveAccountDidChangeNotification"},
	{"ICCloudServiceStatusAuthorizationWasGrantedNotification", "ICCloudServiceStatusAuthorizationWasGrantedNotification"},
	{"ICCloudServiceStatusCapabilitiesDidChangeNotification", "ICCloudServiceStatusCapabilitiesDidChangeNotification"},
	{"ICCloudServiceStatusStorefrontCountryCodeDidChangeNotification", "ICCloudServiceStatusStorefrontCountryCodeDidChangeNotification"},
	{"ICCloudServiceStatusStorefrontIdentifierDidChangeNotification", "ICCloudServiceStatusStorefrontIdentifierDidChangeNotification"},
	{"ICDelegateAccountStoreDidChangeNotification", "ICDelegateAccountStoreDidChangeNotification"},
	{"ICDelegateAccountStoreMetadataLastExpirationPruneDate", "expiration_prune"},
	{"ICDelegateAccountStoreServiceEntitlement", "com.apple.itunescloud.delegate-account-store"},
	{"ICDelegateAccountStoreServiceName", "com.apple.itunescloud.delegate-account-store"},
	{"ICDelegationProviderServiceXPCEntitlement", "com.apple.itunescloud.delegation-provider"},
	{"ICDelegationProviderServiceXPCServiceName", "com.apple.itunescloud.delegation-provider"},
	{"ICDeviceInfoStoreDemoModeDidChangeNotification", "ICDeviceInfoStoreDemoModeDidChangeNotification"}, {"ICDeviceSystemReleaseTypeCarrier", "Carrier"},
	{"ICDeviceSystemReleaseTypeDesense", "Desense"}, {"ICDeviceSystemReleaseTypeDeveloper", "Beta"}, {"ICDeviceSystemReleaseTypeInternal", "Internal"},
	{"ICDeviceSystemReleaseTypeLiteInternal", "Lite Internal"}, {"ICDeviceSystemReleaseTypeNonUI", "NonUI"},
	{"ICDeviceSystemReleaseTypeRestore", "Restore"}, {"ICDeviceSystemReleaseTypeVendor", "Vendor"}, {"ICEnvironmentSignalStrengthBarsKey", "signal-bars"},
	{"ICEnvironmentSignalStrengthMaxBarsKey", "signal-bars-max"}, {"ICErrorDomain", "ICError"}, {"ICFairPlayErrorDomain", "ICFairPlayError"},
	{"ICFileExtensionAppleProtectedAudio", "m4p"}, {"ICFileExtensionMPEG4Audio", "m4a"}, {"ICFileExtensionMoviePackage", "movpkg"},
	{"ICHTTPHeaderContentEncodingGZIP", "gzip"}, {"ICHTTPHeaderContentTypeJSON", "application/json"},
	{"ICHTTPHeaderContentTypeXApplePlist", "application/x-apple-plist"}, {"ICHTTPHeaderContentTypeXMLWithCharsetUTF8", "text/xml; charset=utf-8"},
	{"ICHTTPHeaderContentTypeXProtobuf", "application/x-protobuf"}, {"ICHTTPHeaderKeyAcceptLanguage", "Accept-Language"},
	{"ICHTTPHeaderKeyCacheControl", "Cache-Control"}, {"ICHTTPHeaderKeyContentEncoding", "Content-Encoding"},
	{"ICHTTPHeaderKeyContentRange", "Content-Range"}, {"ICHTTPHeaderKeyContentType", "Content-Type"}, {"ICHTTPHeaderKeyCookie", "Cookie"},
	{"ICHTTPHeaderKeyETag", "ETag"}, {"ICHTTPHeaderKeyExpires", "Expires"}, {"ICHTTPHeaderKeySetCookie", "Set-Cookie"},
	{"ICHTTPHeaderKeyUserAgent", "User-Agent"}, {"ICHTTPHeaderParameterMaxAge", "max-age"},
	{"ICHomeManagerPropertiesDidChangeNotification", "com.apple.iTunesCloud.ICHomeManager.ICHomeManagerPropertiesDidChangeNotification"},
	{"ICInAppMessageEntryResourceIdentifierTemplate", "ICInAppMessageEntryResourceIdentifierTemplate"},
	{"ICInAppMessageEntryResourceIdentifierWebArchive", "ICInAppMessageEntryResourceIdentifierWebArchive"},
	{"ICInAppMessageManagerServiceXPCEntitlement", "com.apple.itunescloud.in-app-message-service"},
	{"ICInAppMessageStorePropertyKeyAccountDSID", "accountDSID"}, {"ICInAppMessageStorePropertyKeyLastSyncAttempt", "lastSyncAttempt"},
	{"ICInAppMessageStorePropertyKeyLastSyncedOSVersion", "lastSyncedOSVersion"}, {"ICInAppMessageStorePropertyKeyServerRevision", "serverRevision"},
	{"ICInAppMessageStorePropertyKeySyncPending", "syncPending"}, {"ICInAppMessagesDidChangeNotification", "ICInAppMessagesDidChangeNotification"},
	{"ICKeyServerErrorDomain", "ICKeyServerError"},
	{"ICLibraryAuthServiceClientTokenDidChangeNotification", "ICLibraryAuthServiceClientTokenDidChangeNotification"},
	{"ICLiveLinkErrorDomain", "ICLiveLinkErrorDomain"}, {"ICLiveLinkParticipantsDidChangeNotification", "ICLiveLinkParticipantsDidChangeNotification"},
	{"ICLiveLinkServerErrorDomain", "ICLiveLinkServerErrorDomain"},
	{"ICMediaUserStateCenterEntitlementSiri", "com.apple.private.itunescloud.ICUserStateCenter.siri"},
	{"ICMediaUserStateCenterServerStateUpdatedNotification", "ICMediaUserStateCenterServerStateUpdatedNotification"},
	{"ICMediaUserStateCenterUserStatesDidChangeNotification", "ICMediaUserStateCenterUserStatesDidChangeNotification"},
	{"ICMediaUserStateErrorDomain", "ICMediaUserStateError"},
	{"ICMusicAccountNotificationsSettingsSwitchArtistsAndShows", "notifications.music.account.artistsAndShows"},
	{"ICMusicAccountNotificationsSettingsSwitchIdentifierKey", "settingId"}, {"ICMusicAccountNotificationsSettingsSwitchIsToggledKey", "data"},
	{"ICMusicAccountNotificationsSettingsSwitchShowInLibrary", "notifications.music.account.showInLibrary"},
	{"ICMusicKitServerErrorDomain", "ICMusicKitServerError"},
	{"ICMusicSubscriptionCarrierBundlingServerErrorDomain", "ICMusicSubscriptionCarrierBundlingServerError"},
	{"ICMusicSubscriptionFairPlayKeyStatusDidChangeNotification", "ICMusicSubscriptionFairPlayKeyStatusDidChangeNotification"},
	{"ICMusicSubscriptionLeaseSessionLeaseStatusDidChangeNotification", "ICMusicSubscriptionLeaseSessionLeaseStatusDidChangeNotification"},
	{"ICMusicSubscriptionStatusCacheDidChangeNotification", "ICMusicSubscriptionStatusCacheDidChangeNotification"},
	{"ICMusicSubscriptionStatusCacheUnderlyingCachingPropertiesDidChangeNotification", "ICMusicSubscriptionStatusCacheUnderlyingCachingPropertiesDidChangeNotification"},
	{"ICMusicSubscriptionStatusDidChangeNotification", "ICMusicSubscriptionStatusDidChangeNotification"},
	{"ICMusicUserStateGroupSessionCapabilityChangedNotification", "ICMusicUserStateGroupSessionCapabilityChangedNotification"},
	{"ICNewStatusForMusicSubscriptionStatusDidChangeKey", "ICNewStatusForMusicSubscriptionStatusDidChangeKey"},
	{"ICOldStatusForMusicSubscriptionStatusDidChangeKey", "ICOldStatusForMusicSubscriptionStatusDidChangeKey"},
	{"ICPlayInfoRequestSubscriptionPlaybackTypeRenew", "lease-renew"}, {"ICPlayInfoRequestSubscriptionPlaybackTypeStart", "lease-start"},
	{"ICPlaybackPositionServiceDomainDefault", "com.apple.upp"}, {"ICPlaybackPositionServiceDomainExtras", "com.apple.upp-extras"},
	{"ICPrivacyIdentifierAppStore", "AppStore"}, {"ICPrivacyIdentifierBooks", "Books"}, {"ICPrivacyIdentifierFitnessPlus", "FitnessPlus"},
	{"ICPrivacyIdentifierImproveFitnessPlus", "ImproveFitnessPlus"}, {"ICPrivacyIdentifierMusic", "Music"}, {"ICPrivacyIdentifierPodcasts", "Podcasts"},
	{"ICPrivacyIdentifierTV", "TV"}, {"ICPushNotificationTypeBookkeeper", "mzbookkeeper"}, {"ICPushNotificationTypePurchase", "purchase"},
	{"ICRadioLibraryTrackKindMusicVideo", "music-video"}, {"ICRadioLibraryTrackKindSong", "song"},
	{"ICRadioLibraryTrackKindUploadedAudio", "uploaded-audio"}, {"ICRadioLibraryTrackKindUploadedVideo", "uploaded-video"},
	{"ICRadioServerErrorDomain", "ICRadioServerError"}, {"ICRecentlyPlayedDidChangeNotification", "com.apple.itunescloud.RecentlyPlayedDidChange"},
	{"ICSQLiteErrorDomain", "ICSQLiteError"}, {"ICSecurityInfoFirstUnlockNotification", "ICSecurityInfoFirstUnlockNotification"},
	{"ICStoreArtworkInfoColorKindBackground", "bgColor"}, {"ICStoreArtworkInfoColorKindText1", "textColor1"},
	{"ICStoreArtworkInfoColorKindText2", "textColor2"}, {"ICStoreArtworkInfoColorKindText3", "textColor3"},
	{"ICStoreArtworkInfoColorKindText4", "textColor4"}, {"ICStoreArtworkInfoCropStyleBoundedBox", "bb"},
	{"ICStoreArtworkInfoCropStyleConstrainedHeight", "h"}, {"ICStoreArtworkInfoCropStyleConstrainedWidth", "w"},
	{"ICStoreArtworkInfoCropStyleFCCrop170T100B", "fc"}, {"ICStoreArtworkInfoCropStyleFCCrop270", "fa"}, {"ICStoreArtworkInfoCropStyleFCCrop44", "fb"},
	{"ICStoreArtworkInfoCropStyleSourceSize", "ss"}, {"ICStoreArtworkInfoCropStyleSpecificRectangle", "sr"},
	{"ICStoreArtworkInfoCropStyleSquareCenterCrop", "cc"}, {"ICStoreArtworkInfoFlavorMotionDetailTall", "motionDetailTall"},
	{"ICStoreArtworkInfoImageFormatHEIC", "heic"}, {"ICStoreArtworkInfoImageFormatJPEG", "jpg"}, {"ICStoreArtworkInfoImageFormatPNG", "png"},
	{"ICStoreDialogResponseKeyBiometricAuthAllowed", "m-allowed"}, {"ICStoreDialogResponseKeyButtonActionBuyParams", "buyParams"},
	{"ICStoreDialogResponseKeyButtonActionItemName", "itemName"}, {"ICStoreDialogResponseKeyButtonActionSubtarget", "subtarget"},
	{"ICStoreDialogResponseKeyButtonActionURL", "url"}, {"ICStoreDialogResponseKeyCancelButtonAction", "cancelButtonAction"},
	{"ICStoreDialogResponseKeyCancelButtonTitle", "cancelButtonString"}, {"ICStoreDialogResponseKeyDefaultButton", "defaultButton"},
	{"ICStoreDialogResponseKeyExplanation", "explanation"}, {"ICStoreDialogResponseKeyInitialCheckboxValue", "initialCheckboxValue"},
	{"ICStoreDialogResponseKeyIsFree", "isFree"}, {"ICStoreDialogResponseKeyKind", "kind"}, {"ICStoreDialogResponseKeyMessage", "message"},
	{"ICStoreDialogResponseKeyOKButtonAction", "okButtonAction"}, {"ICStoreDialogResponseKeyOKButtonTitle", "okButtonString"},
	{"ICStoreDialogResponseKeyOtherButtonAction", "otherButtonAction"}, {"ICStoreDialogResponseKeyOtherButtonTitle", "otherButtonString"},
	{"ICStoreDialogResponseValueAccount", "account"}, {"ICStoreDialogResponseValueAuthorization", "authorization"},
	{"ICStoreDialogResponseValueBackground", "background"}, {"ICStoreDialogResponseValueBuy", "Buy"}, {"ICStoreDialogResponseValueCancel", "cancel"},
	{"ICStoreDialogResponseValueGoto", "Goto"}, {"ICStoreDialogResponseValueOK", "ok"}, {"ICStoreDialogResponseValueOther", "other"},
	{"ICStoreFileAssetFairPlayInfoResponseKeyDPInfo", "dpInfo"}, {"ICStoreFileAssetFairPlayInfoResponseKeyIdentifier", "id"},
	{"ICStoreFileAssetFairPlayInfoResponseKeyPinf", "pinf"}, {"ICStoreFileAssetFairPlayInfoResponseKeySinf", "sinf"},
	{"ICStoreFileAssetFairPlayInfoResponseKeySinf2", "sinf2"}, {"ICStoreFinanceItemMetadataMediaTypeFeatureMovie", "feature-movie"},
	{"ICStoreFinanceItemMetadataMediaTypeMusicVideo", "music-video"}, {"ICStoreFinanceItemMetadataMediaTypeSong", "song"},
	{"ICStoreFinanceItemMetadataMediaTypeTVEpisode", "tv-episode"}, {"ICStoreHLSAssetInfoKeyProtocolTypeSimplified", "simplified"},
	{"ICStoreHLSAssetInfoKeyProtocolTypeStandard", "standard"}, {"ICStoreHTTPCookieNameITFE", "itfe"}, {"ICStoreHTTPCookieNameITRE", "itre"},
	{"ICStoreHTTPCookieNameITRV", "itrv"}, {"ICStoreHTTPCookieNameITST", "itst"}, {"ICStoreHTTPHeaderKeyICloudDSID", "iCloud-DSID"},
	{"ICStoreHTTPHeaderKeyXAppleAMD", "X-Apple-AMD"}, {"ICStoreHTTPHeaderKeyXAppleAMDAction", "X-Apple-AMD-Action"},
	{"ICStoreHTTPHeaderKeyXAppleAMDData", "X-Apple-AMD-Data"}, {"ICStoreHTTPHeaderKeyXAppleAMDM", "X-Apple-AMD-M"},
	{"ICStoreHTTPHeaderKeyXAppleAMDS", "X-Apple-AMD-S"}, {"ICStoreHTTPHeaderKeyXAppleActionSignature", "X-Apple-ActionSignature"},
	{"ICStoreHTTPHeaderKeyXAppleAllowAuthTypes", "X-Apple-Allow-Auth-Types"}, {"ICStoreHTTPHeaderKeyXAppleApplicationSite", "X-Apple-Application-Site"},
	{"ICStoreHTTPHeaderKeyXAppleCachePolicy", "X-Apple-NSURLCachePolicy"}, {"ICStoreHTTPHeaderKeyXAppleClientApplication", "X-Mme-Client-Application"},
	{"ICStoreHTTPHeaderKeyXAppleClientTime", "X-Apple-I-Client-Time"}, {"ICStoreHTTPHeaderKeyXAppleCloudMediaLibraryID", "X-Apple-Cuid"},
	{"ICStoreHTTPHeaderKeyXAppleConnectionType", "X-Apple-Connection-Type"}, {"ICStoreHTTPHeaderKeyXAppleDeviceModelKey", "X-Apple-Device-Model"},
	{"ICStoreHTTPHeaderKeyXAppleEnqueuerPrivateListening", "X-Apple-Enqueuer-Private-Listening"},
	{"ICStoreHTTPHeaderKeyXAppleEnqueuerStoreFront", "X-Apple-Enqueuer-Store-Front"},
	{"ICStoreHTTPHeaderKeyXAppleIssuingProcess", "X-Apple-Issuing-Process"},
	{"ICStoreHTTPHeaderKeyXAppleJingleCorrelationKey", "x-apple-jingle-correlation-key"}, {"ICStoreHTTPHeaderKeyXAppleMD", "X-Apple-MD"},
	{"ICStoreHTTPHeaderKeyXAppleMDAction", "X-Apple-MD-Action"}, {"ICStoreHTTPHeaderKeyXAppleMDData", "X-Apple-MD-Data"},
	{"ICStoreHTTPHeaderKeyXAppleMDM", "X-Apple-MD-M"}, {"ICStoreHTTPHeaderKeyXAppleMDS", "X-Apple-MD-S"},
	{"ICStoreHTTPHeaderKeyXApplePrivateListening", "X-Apple-Private-Listening"},
	{"ICStoreHTTPHeaderKeyXAppleRequestStoreFront", "X-Apple-Request-Store-Front"},
	{"ICStoreHTTPHeaderKeyXAppleRequestingBundleID", "X-Apple-Requesting-Bundle-Id"},
	{"ICStoreHTTPHeaderKeyXAppleRequestingBundleVersion", "X-Apple-Requesting-Bundle-Version"},
	{"ICStoreHTTPHeaderKeyXAppleRequestingProcess", "X-Apple-Requesting-Process"}, {"ICStoreHTTPHeaderKeyXAppleSetCookie", "X-Apple-Set-Cookie"},
	{"ICStoreHTTPHeaderKeyXAppleSetUserCookie", "X-Apple-Set-User-Cookie"}, {"ICStoreHTTPHeaderKeyXAppleStorefront", "X-Apple-Store-Front"},
	{"ICStoreHTTPHeaderKeyXAppleTimezoneOffset", "X-Apple-Tz"}, {"ICStoreHTTPHeaderKeyXAppleTimingApp", "apple-timing-app"},
	{"ICStoreHTTPHeaderKeyXAppleUseAMD", "x-apple-use-amd"}, {"ICStoreHTTPHeaderKeyXCache", "X-Cache"},
	{"ICStoreHTTPHeaderKeyXDAAPClientDebugFeatures", "X-DAAP-debug-features"},
	{"ICStoreHTTPHeaderKeyXDAAPClientFeaturesVersion", "X-DAAP-Client-Features-Versions"},
	{"ICStoreHTTPHeaderKeyXDAAPSupportedFeatures", "X-DAAP-Supported-Features"}, {"ICStoreHTTPHeaderKeyXDSID", "X-Dsid"},
	{"ICStoreHTTPHeaderKeyXEnqueuerDSID", "X-Enqueuer-DSID"}, {"ICStoreHTTPHeaderKeyXGUID", "X-Guid"},
	{"ICStoreHTTPHeaderKeyXRequestTimestamp", "X-Request-TimeStamp"}, {"ICStoreHTTPHeaderKeyXSecureInvalidationDSID", "X-Secure-Invalidation-Dsid"},
	{"ICStoreHTTPHeaderKeyXSetAppleStoreFront", "X-Set-Apple-Store-Front"}, {"ICStoreHTTPHeaderKeyXWHAToken", "X-WHA-Token"},
	{"ICStorePlatformAudioTraitAtmos", "atmos"}, {"ICStorePlatformAudioTraitHiResLossless", "hi-res-lossless"},
	{"ICStorePlatformAudioTraitLossless", "lossless"}, {"ICStorePlatformAudioTraitLossyStereo", "lossy-stereo"},
	{"ICStorePlatformAudioTraitSpatial", "spatial"}, {"ICStorePlatformAudioTraitSurround", "surround"}, {"ICStorePlatformKeyProfileLockup", "lockup"},
	{"ICStorePlatformKeyProfilePlay", "play"}, {"ICStorePlatformKeyProfilePlaylistProduct", "playlist-product"},
	{"ICStorePlatformKeyProfileProduct", "product"}, {"ICStorePlatformKeyProfileURL", "url"}, {"ICStorePlatformMetadataKindAlbum", "album"},
	{"ICStorePlatformMetadataKindArtist", "artist"}, {"ICStorePlatformMetadataKindMovie", "movie"},
	{"ICStorePlatformMetadataKindMusicVideo", "musicVideo"}, {"ICStorePlatformMetadataKindPlaylist", "playlist"},
	{"ICStorePlatformMetadataKindRadioStation", "radioStation"}, {"ICStorePlatformMetadataKindSong", "song"},
	{"ICStorePlatformMetadataKindTVEpisode", "tvEpisode"}, {"ICStorePlatformMetadataKindTVSeason", "tvSeason"},
	{"ICStorePlatformMetadataKindUploadedAudio", "uploadedAudio"}, {"ICStorePlatformMetadataKindUploadedVideo", "uploadedVideo"},
	{"ICStorePlatformOfferTypeBuy", "buy"}, {"ICStorePlatformOfferTypeRadio", "radio"}, {"ICStorePlatformOfferTypeRedownload", "redownload"},
	{"ICStorePlatformOfferTypeSubscription", "subscription"}, {"ICStorePlatformPlatformIdentifierOmni", "omni"},
	{"ICStoreServerErrorDomain", "ICStoreServerError"}, {"ICStoreURLQueryParameterKeyDeviceGUIDQueryParam", "guid"},
	{"ICStoreURLRequestHTTPStatusCodeUserInfoKey", "ICStoreURLRequestHTTPStatusCodeUserInfoKey"},
	{"ICStoreURLRequestParsedBodyInfoKey", "ICStoreURLRequestParsedBodyInfoKey"}, {"ICSubscriptionStatusOfferTypeHardware1", "HARDWARE_1"},
	{"ICSubscriptionStatusOfferTypeHomePod", "HOME_POD"}, {"ICSubscriptionStatusOfferTypeIntro", "INTRO"},
	{"ICSubscriptionStatusOfferTypeMintSpecial", "MINT_SPECIAL"}, {"ICSubscriptionStatusOfferTypeNone", "NONE"},
	{"ICSubscriptionStatusOfferTypeRetail", "RETAIL"}, {"ICSubscriptionStatusOfferTypeStudent1", "STUDENT_1"},
	{"ICSubscriptionStatusOfferTypeWinback1", "WIN_BACK_1"}, {"ICSubscriptionStatusOfferTypeWinback2", "WIN_BACK_2"},
	{"ICSubscriptionStatusOfferTypeWinback3", "WIN_BACK_3"}, {"ICURLBagKeyAMDDomains", "amd-domains"},
	{"ICURLBagKeyAMPMusicAPIDomains", "ampMusicAPIDomains"}, {"ICURLBagKeyAMPMusicAPIRegexDomains", "ampMusicAPIRegexDomains"},
	{"ICURLBagKeyAMSUIJSURL", "musicui-js-url"}, {"ICURLBagKeyAMSUISources", "amsui-sources"},
	{"ICURLBagKeyAPSSamplingPercentage", "aps-sampling-percentage"}, {"ICURLBagKeyAbsintheRequests", "absinthe-requests"},
	{"ICURLBagKeyAddFundsURL", "AddFundsUrl"}, {"ICURLBagKeyAddToSiriTagHistoryBaseURL", "addToSiriTagHistoryBaseUrl"},
	{"ICURLBagKeyAddToTRHistoryBaseURL", "addToTRHistoryBaseUrl"}, {"ICURLBagKeyAddToWishListURL", "addToWishlistBaseUrl"},
	{"ICURLBagKeyAppleMusicDeviceOfferDeepLink", "appleMusicDeviceOfferDeepLink"}, {"ICURLBagKeyArtistNewContent", "artist-new-content"},
	{"ICURLBagKeyAuthCanPost", "auth-can-post"}, {"ICURLBagKeyAuthorizeMachine", "authorizeMachine"},
	{"ICURLBagKeyAutoEnrollmentPercentage", "auto-enrollment-percentage"}, {"ICURLBagKeyBrowseGroupingURL", "browse"},
	{"ICURLBagKeyBuyProduct", "buyProduct"}, {"ICURLBagKeyClientIDDomains", "clientIDDomains"}, {"ICURLBagKeyCloudAddComputer", "cloud-add-computer"},
	{"ICURLBagKeyCloudAssetsUpdate", "cloud-assets-update"}, {"ICURLBagKeyCloudLibraryOptOutUrl", "cloud-library-opt-out-url"},
	{"ICURLBagKeyCloudLibraryUpdateCheck", "cloud-library-update-check"}, {"ICURLBagKeyCloudLibraryUpdateRequest", "cloud-library-update-request"},
	{"ICURLBagKeyCloudWelcome", "cloud-welcome"}, {"ICURLBagKeyCommerceApp", "commerceApp"}, {"ICURLBagKeyCommerceAppBaseUrl", "commerceAppBaseUrl"},
	{"ICURLBagKeyCommerceAppFallbackUrl", "commerceAppFallbackUrl"}, {"ICURLBagKeyCommerceUIURLs", "commerce-ui-urls"},
	{"ICURLBagKeyCountryCode", "countryCode"}, {"ICURLBagKeyDelegatePlayback", "delegatePlayback"},
	{"ICURLBagKeyDisableSubscription", "disableSubscrption"}, {"ICURLBagKeyEnableSubscription", "enableSubscription"},
	{"ICURLBagKeyEnhancedAudio", "enhanced-audio"}, {"ICURLBagKeyExplicitContentAgeVerificationURL", "korAgeVerificationUrl"},
	{"ICURLBagKeyExplicitContentRequiresAgeVerification", "isExplicitContentAgeVerificationRequired"},
	{"ICURLBagKeyExplicitContentTreatment", "ExplicitContentBadgeTreatment"}, {"ICURLBagKeyFetchMiniSinfs", "fetchSinfs"},
	{"ICURLBagKeyFinanceApp", "financeApp"}, {"ICURLBagKeyForYouURL", "musicForYou"}, {"ICURLBagKeyFuseCarrierMccMncList", "fuseCarrierMccMncList"},
	{"ICURLBagKeyFuseHeaderEnrichment", "fuseHeaderEnrichment"}, {"ICURLBagKeyFuseHeaderEnrichmentResponse", "fuseHeaderEnrichmentResponse"},
	{"ICURLBagKeyGUIDURLs", "guid-urls"}, {"ICURLBagKeyGetMusicSDKAuthorizationsSrv", "getMusicSDKAuthorizationsSrv"},
	{"ICURLBagKeyGetPlayInfo", "get-play-info"}, {"ICURLBagKeyGetShareIdentifiers", "getShareIdentifiers"},
	{"ICURLBagKeyGetSubscriptionOffersSrv", "getSubscriptionOffersSrv"}, {"ICURLBagKeyGetSubscriptionStatus", "getSubscriptionStatus"},
	{"ICURLBagKeyGetSubscriptionStatusSrvURL", "getSubscriptionStatusSrv"}, {"ICURLBagKeyGetWholeHouseAudioPlayInfo", "getWholeHouseAudioPlayInfo"},
	{"ICURLBagKeyHeifFormatRollout", "heif-format-rollout"}, {"ICURLBagKeyIOSAppDownloadRetryCount", "ios-app-download-retry-count"},
	{"ICURLBagKeyIOSAppURL", "ios-app-url"}, {"ICURLBagKeyImagePreconnectURL", "ImagePreconnectUrl"}, {"ICURLBagKeyInAppMessages", "inAppMessages"},
	{"ICURLBagKeyIsExplicitMusicDisallowed", "isExplicitMusicDisallowed"}, {"ICURLBagKeyIsMatchServiceEnabled", "isMatchServiceEnabled"},
	{"ICURLBagKeyJSAppURL", "js-app-url"}, {"ICURLBagKeyKVSRequestURLGet", "kvs-get"}, {"ICURLBagKeyKVSRequestURLGetAll", "kvs-getall"},
	{"ICURLBagKeyKVSRequestURLPut", "kvs-put"}, {"ICURLBagKeyKVSRequestURLPutAll", "kvs-putall"}, {"ICURLBagKeyKVSRequestURLSync", "kvs-sync"},
	{"ICURLBagKeyLanguage", "language"}, {"ICURLBagKeyLanguageTag", "language-tag"},
	{"ICURLBagKeyLibraryAuthServiceTokenURL", "library-auth-service-token-url"}, {"ICURLBagKeyLibraryDAAP", "library-daap"},
	{"ICURLBagKeyLibraryMatchRules", "library-match-rules"}, {"ICURLBagKeyLyricsOnByDefaultDisabled", "lyricsOnByDefaultDisabled"},
	{"ICURLBagKeyMDDomains", "md-domains"}, {"ICURLBagKeyMachineDataFinishProvisioningURL_1_0", "md-finish-provisioning"},
	{"ICURLBagKeyMachineDataFinishProvisioningURL_1_5", "amd-finish-provisioning"}, {"ICURLBagKeyMachineDataSyncURL_1_0", "md-sync-machine"},
	{"ICURLBagKeyMachineDataSyncURL_1_5", "amd-sync-machine"}, {"ICURLBagKeyManageAddFundsURL", "AddFundsUrl"},
	{"ICURLBagKeyManageSubscriptionsURL", "manageSubscriptionsUrl"}, {"ICURLBagKeyManageSubscriptionsV2URL", "manageSubscriptionsV2Url"},
	{"ICURLBagKeyMarketingItemDynamicUIUrl", "marketingItemDynamicUIUrl"}, {"ICURLBagKeyMarketingItemMediaAPIPath", "marketing-item-media-api-path"},
	{"ICURLBagKeyMarketingItemMediaAPIRealmMappings", "marketing-item-media-api-realm-mappings"},
	{"ICURLBagKeyMatchRedownloadURL", "paidRedownloadProduct"}, {"ICURLBagKeyMatchStatusURL", "getMatchStatusSrv"},
	{"ICURLBagKeyMaxMiniSinfBatchSize", "max-mini-sinf-batch-size"}, {"ICURLBagKeyMediaContentTastePostURL", "preference-service-sync-url"},
	{"ICURLBagKeyMediaContentTasteRefreshIntervalInMins", "preference-service-scheduled-sync-period-in-minutes"},
	{"ICURLBagKeyMescalCertificateURL", "sign-sap-setup-cert"}, {"ICURLBagKeyMescalSetupURL", "sign-sap-setup"}, {"ICURLBagKeyMetrics", "metrics"},
	{"ICURLBagKeyMinArtistUpdatePollingFrequencySecs", "min-artist-update-polling-frequency-secs"},
	{"ICURLBagKeyMinimumCellularQualityForMediaDownloads", "minimumCellularQualityForMediaDownloads"},
	{"ICURLBagKeyMobileNetworkConstraints", "mobile-network-constraints"}, {"ICURLBagKeyModifyAccount", "modifyAccount"},
	{"ICURLBagKeyMusicCommon", "musicCommon"}, {"ICURLBagKeyMusicConnect", "musicConnect"}, {"ICURLBagKeyMusicFriends", "musicFriends"},
	{"ICURLBagKeyMusicMediaAPIHost", "music-media-api-host"}, {"ICURLBagKeyMusicSubscription", "musicSubscription"},
	{"ICURLBagKeyMusicSubscriptionOffersForStorefront", "musicSubscriptionOffersForStorefront"}, {"ICURLBagKeyMusicTabs", "musicTabs"},
	{"ICURLBagKeyMusicUserToken", "createMusicToken"}, {"ICURLBagKeyPMFeedbackBaseURL", "pm-feedback-base-url"},
	{"ICURLBagKeyPastisCertificateURL", "fps-cert"}, {"ICURLBagKeyPastisKeyServerURL", "fps-request"},
	{"ICURLBagKeyPersonalizedStorePlatform", "storeplatform-lookup-url"},
	{"ICURLBagKeyPlayActivityFeedRequestPostURL", "play-activity-feed-request-post-url"}, {"ICURLBagKeyPlayMoreLikeThisURL", "pmlt-url"},
	{"ICURLBagKeyPodcastsLicenseOfflineRenew", "podcasts-license-offline-renew"},
	{"ICURLBagKeyPodcastsLicenseOfflineStart", "podcasts-license-offline-start"},
	{"ICURLBagKeyPodcastsLicenseOfflineStop", "podcasts-license-offline-stop"},
	{"ICURLBagKeyPodcastsLicenseOfflineStopNonce", "podcasts-license-offline-stop-nonce"},
	{"ICURLBagKeyPodcastsLicenseStreamingRenew", "podcasts-license-streaming-renew"},
	{"ICURLBagKeyPodcastsLicenseStreamingStart", "podcasts-license-streaming-start"},
	{"ICURLBagKeyPodcastsLicenseStreamingStop", "podcasts-license-streaming-stop"}, {"ICURLBagKeyProcessRedirectURL", "processRedirectUrl"},
	{"ICURLBagKeyPurchaseDAAP", "purchase-daap"}, {"ICURLBagKeyPurchaseRedownloadURL", "redownloadProduct"},
	{"ICURLBagKeyPushNotificationTypes", "push-notification-types"}, {"ICURLBagKeyPushNotifications", "push-notifications"},
	{"ICURLBagKeyRadioDictionary", "radio"}, {"ICURLBagKeyRadioGroupingURL", "grouping"}, {"ICURLBagKeyRadioStreamURL", "sRdnld"},
	{"ICURLBagKeyRadioTab", "radioTab"}, {"ICURLBagKeyRatingWarningText", "ratingWarningText"},
	{"ICURLBagKeyRatingWarningThreshold", "ratingWarningThreshold"}, {"ICURLBagKeyRatingWarningTitle", "ratingWarningTitle"},
	{"ICURLBagKeyRedeemCodeLanding", "redeemCodeLanding"}, {"ICURLBagKeyRestoreConfiguration", "p2-content-restore"},
	{"ICURLBagKeyRevokeMusicSDKAuthorizationSrv", "revokeMusicSDKAuthorizationSrv"}, {"ICURLBagKeyRevokeMusicUserTokenURL", "revokeMusicToken"},
	{"ICURLBagKeySetParentalControl", "push-notification-allowexplicit"}, {"ICURLBagKeySharedControls", "sharedControls"},
	{"ICURLBagKeySignSAPRequest", "sign-sap-request"}, {"ICURLBagKeySignSAPResponse", "sign-sap-response"}, {"ICURLBagKeySignedActions", "signed-actions"},
	{"ICURLBagKeySongDownloadDoneURL", "songDownloadDone"}, {"ICURLBagKeyStoreFrontID", "storeFrontId"},
	{"ICURLBagKeyStorefrontHeaderSuffix", "storefront-header-suffix"}, {"ICURLBagKeySubscriptionDownload", "subDownload"},
	{"ICURLBagKeySubscriptionStatusRefreshIntervalSeconds", "subscription-status-refresh-interval-in-seconds"},
	{"ICURLBagKeySubscriptionStorefrontHeaderSuffix", "subscription-storefront-header-suffix"}, {"ICURLBagKeySuzeLeaseRenewURL", "lease-renew"},
	{"ICURLBagKeySuzeLeaseStartURL", "lease-start"}, {"ICURLBagKeySuzeLeaseStopURL", "lease-stop"},
	{"ICURLBagKeyTFOSamplingPercentage", "TFOSamplingPercentage"}, {"ICURLBagKeyTFOSamplingSessionDuration", "TFOSamplingSessionDuration"},
	{"ICURLBagKeyTLSSamplingPercentage", "TLSSamplingPercentage"}, {"ICURLBagKeyTLSSamplingSessionDuration", "TLSSamplingSessionDuration"},
	{"ICURLBagKeyTrustedDomains", "trustedDomains"}, {"ICURLBagKeyURLRegexMap", "url-regex-map"},
	{"ICURLBagKeyUnpersonalizedStorePlatform", "storeplatform-lookup-url-unpersonalized"}, {"ICURLBagKeyUseApplePayClassic", "use-apple-pay-classic"},
	{"ICURLBagProviderDidUpdateBagNotification", "ICURLBagProviderDidUpdateBagNotification"},
	{"ICURLBagProviderDidUpdateBagNotificationRequestContextUserInfoKey", "request_context"},
	{"ICURLBagProviderDidUpdateBagNotificationURLBagUserInfoKey", "url_bag"}, {"ICURLBagRadioKeyBaseURL", "base-url"},
	{"ICURLBagRadioKeyLikeEventURL", "like-event-url"}, {"ICURLRequestDidStartNotification", "ICURLRequestDidStartNotification"},
	{"ICURLRequestTaskDidCompleteNotification", "ICURLRequestTaskDidCompleteNotification"},
	{"ICURLRequestTaskDidReceiveResponseNotification", "ICURLRequestTaskDidReceiveResponseNotification"},
	{"ICURLRequestTaskDidResumeNotification", "ICURLRequestTaskDidResumeNotification"},
	{"ICURLResponseHandlingRetryReasonAuthenticationPerformed", "authentication-performed"},
	{"ICURLResponseHandlingRetryReasonDialogProcessed", "dialog-processed"},
	{"ICURLResponseHandlingRetryReasonMachineDataActionPerformed", "machine-data-action-performed"}, {"ICURLResponseHandlingRetryReasonOther", "other"},
	{"ICUserIdentityForMusicSubscriptionStatusDidChangeKey", "ICUserIdentityForMusicSubscriptionStatusDidChangeKey"},
	{"ICUserIdentityStoreDelegateAccountStoreDidChangeNotification", "ICUserIdentityStoreDelegateAccountStoreDidChangeNotification"},
	{"ICUserIdentityStoreDidChangeNotification", "ICUserIdentityStoreDidChangeNotification"},
	{"ICUserIdentityStoreLocalStoreAccountPropertiesDidChangeNotification", "ICUserIdentityStoreLocalStoreAccountPropertiesDidChangeNotification"},
	{"ICUserIdentityUnknownPersonID", "Unknown-PersonID"},
	{"ICUserNotificationSettingsAreAuthorizedUserInfoKey", "com.apple.itunescloud.ICUserNotificationSettingsAreAuthorizedUserInfoKey"},
	{"ICUserNotificationSettingsDidChangeNotification", "com.apple.itunescloud.ICUserNotificationSettingsDidChangeNotification"},
	{"ICWiFiManagerWiFiDidChangeNotification", "ICWiFiManagerWiFiDidChangeNotification"},
};

static const char *const kFunctions[] = {
	"DAAPPinTypeFromICLibraryPinEntityType", "ICBundleIdentifierForSystemApplicationType", "ICCDelegationProviderServiceXPCGetInterface",
	"ICCloudClientCreateArtworkInfoDictionary", "ICCloudClientGetStringForAddToLibraryBehavior", "ICCloudClientGetStringForAddToPlaylistBehavior",
	"ICCloudClientGetStringForRequestReason", "ICCloudClientIsSagaEnabledInURLBag",
	"ICCloudClientMigrateAllowMatchOnCellularToAllowAutoDownloadOnCellular",
	"ICCloudClientMigrateStoreAllowAutomaticDownloadsOnCellularToMusicAllowDownloadOnCellular", "ICCloudServerSupportedServiceForName",
	"ICCloudServerSupportedServiceGetName", "ICCloudServiceCapabilitiesGetDescription", "ICCreateLoggableValueForDSID",
	"ICCreateLoggableValueForDSIDString", "ICCurrentApplicationIsSystemApp", "ICDAAPUtilitiesCreateData", "ICDAAPUtilitiesCreateDataForContainer",
	"ICDAAPUtilitiesCreateDataForItemKindContainer", "ICDAAPUtilitiesWriteContainer", "ICDAAPUtilitiesWriteProperty", "ICDefaultCacheDirectory",
	"ICDelegateAccountStorePrimaryKeyForUserIdentity", "ICDelegateAccountStoreRaiseInvalidUserIdentityException",
	"ICDelegateAccountStoreRaiseOutOfScopeException", "ICDelegateAccountStoreServiceClientGetInterface", "ICDelegateAccountStoreServiceGetInterface",
	"ICDelegateTokenPersistentValueForTokenType", "ICDelegateTokenTypeForPersistentValue", "ICEnvironmentNetworkLinkQualityDescription",
	"ICEnvironmentNetworkLinkQualityIsHigh", "ICEnvironmentNetworkLinkQualityIsLow", "ICEnvironmentNetworkTypeIsBluetooth",
	"ICEnvironmentNetworkTypeIsCellular", "ICEnvironmentNetworkTypeIsWiFi", "ICEnvironmentNetworkTypeIsWifi", "ICEnvironmentNetworkTypeIsWired",
	"ICFairPlayCopyKeyBagSyncData", "ICFairPlayCopyKeyBagSyncDataWithContextID", "ICFairPlayGetContextIdentifier",
	"ICFairPlayGetContextIdentifierForFolderPath", "ICFairPlayGetHardwareInfo", "ICFairPlayGetHardwareInfoFromDeviceUDID", "ICFairPlayImportKeybagData",
	"ICFairPlayImportKeybagDataWithContextID", "ICFileURLIsLocalReadable", "ICFileURLIsLocalWritable", "ICGetCloudDAAPClientPrefix",
	"ICIAMApplicationBadgeReadFrom", "ICIAMApplicationMessageReadFrom", "ICIAMApplicationMessageSyncCommandReadFrom",
	"ICIAMApplicationMessageSyncResponseReadFrom", "ICIAMImageReadFrom", "ICIAMImpressionNodeReadFrom", "ICIAMLocalNotificationReadFrom",
	"ICIAMLogEventRequestReadFrom", "ICIAMLogEventResponseReadFrom", "ICIAMMessageActionReadFrom", "ICIAMMessageContentReadFrom",
	"ICIAMMessagePresentationTriggerReadFrom", "ICIAMMessageRuleReadFrom", "ICIAMMetricEventReadFrom", "ICIAMParameterReadFrom",
	"ICIAMSerialCheckRequestReadFrom", "ICIAMSerialCheckResponseReadFrom", "ICIAMSynchronizeMessagesRequestReadFrom",
	"ICIAMSynchronizeMessagesResponseReadFrom", "ICIAMTriggerConditionReadFrom", "ICKnownClientVersionForSystemApplication",
	"ICKnownProcessNameForSystemApplication", "ICMusicSubscriptionStatusCapabilitiesGetDescription", "ICMusicSubscriptionStatusReasonTypeGetDescription",
	"ICMusicSubscriptionStatusTypeGetDescription", "ICNSStringForICMediaContentTaste", "ICNSStringForICMediaContentTasteItem",
	"ICPlaybackPositionEntityIdentifierForProperties", "ICSDelegationProviderServiceXPCGetInterface",
	"ICSecureKeyDeliveryRequestSupportsAssetResourceLoadingRequest", "ICSiriGetSharedUserIDs", "ICSiriPostDynamiteClientStateChangedNotification",
	"ICStoreArtworkInfoBestArtworkMatchingSize", "ICStoreVideoArtworkInfoBestSizesForSize", "ICSystemApplicationIsInstalled",
	"ICSystemApplicationTypeForBundleIdentifier", "ICURLResponseStatusCodeGetDebuggingDescription", "ICURLResponseStatusCodeGetDescription",
	"ICURLResponseStatusCodeGetExtendedDescription", "ICUserIdentityTimestamp", "ICUserNotificationGetResponseButton",
	"ICUserVerificationInteractionLevelDescription", "NSStringFromICErrorCode", "NSStringFromICFairPlayErrorCode", "NSStringFromICFavoriteMediaEntityType",
	"NSStringFromICKeyServerErrorCode", "NSStringFromICLibraryPinAction", "NSStringFromICLibraryPinEntityType", "NSStringFromICLiveLinkEventType",
	"NSStringFromICMediaUserStateErrorCode", "NSStringFromICMusicKitServerErrorCode", "NSStringFromICMusicSubscriptionCarrierBundlingServerErrorCode",
	"NSStringFromICRadioServerErrorCode", "NSStringFromICSQLiteErrorCode", "NSStringFromICStoreServerErrorCode",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 286,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/ProtocolBuffer.framework/") && ends_with(nm, "/ProtocolBuffer")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 4 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"ICACAccountVerificationOperation", "ICUserVerificationOperation"},
	{"ICAVAssetDownloadURLSession", "ICURLSession"},
	{"ICAddToWishListRequest", "ICRequestOperation"},
	{"ICAsyncBlockOperation", "ICAsyncOperation"},
	{"ICAsyncOperation", "NSOperation"},
	{"ICBuyProductRequest", "ICRequestOperation"},
	{"ICContentKeyNonceRequest", "ICRequestOperation"},
	{"ICDeveloperTokenFetchRequest", "ICRemoteRequestOperation"},
	{"ICIAMApplicationBadge", "PBCodable"},
	{"ICIAMApplicationMessage", "PBCodable"},
	{"ICIAMApplicationMessageSyncCommand", "PBCodable"},
	{"ICIAMApplicationMessageSyncResponse", "PBCodable"},
	{"ICIAMImage", "PBCodable"},
	{"ICIAMImpressionNode", "PBCodable"},
	{"ICIAMLocalNotification", "PBCodable"},
	{"ICIAMLogEventRequest", "PBRequest"},
	{"ICIAMLogEventResponse", "PBCodable"},
	{"ICIAMMessageAction", "PBCodable"},
	{"ICIAMMessageContent", "PBCodable"},
	{"ICIAMMessagePresentationTrigger", "PBCodable"},
	{"ICIAMMessageRule", "PBCodable"},
	{"ICIAMMetricEvent", "PBCodable"},
	{"ICIAMParameter", "PBCodable"},
	{"ICIAMSerialCheckRequest", "PBRequest"},
	{"ICIAMSerialCheckResponse", "PBCodable"},
	{"ICIAMSynchronizeMessagesRequest", "PBRequest"},
	{"ICIAMSynchronizeMessagesResponse", "PBCodable"},
	{"ICIAMTriggerCondition", "PBCodable"},
	{"ICInAppMessageSyncRequest", "ICRequestOperation"},
	{"ICLibraryAuthServiceBulkClientTokenRequest", "ICRequestOperation"},
	{"ICLibraryAuthServiceClientTokenRequest", "ICRequestOperation"},
	{"ICLightweightMusicSubscriptionStatusRequest", "ICRequestOperation"},
	{"ICMatchRedownloadRequest", "ICMediaRedownloadRequest"},
	{"ICMediaAssetDownloadRequest", "ICRequestOperation"},
	{"ICMediaRedownloadRequest", "ICRequestOperation"},
	{"ICMusicAccountNotificationsSettingsRequestOperation", "ICRequestOperation"},
	{"ICMusicKitRequestContext", "ICStoreRequestContext"},
	{"ICMusicKitURLRequest", "ICURLRequest"},
	{"ICMusicKitURLResponse", "ICURLResponse"},
	{"ICMusicRestoreRequest", "ICRequestOperation"},
	{"ICMusicSubscriptionRecommendationsRequest", "ICRequestOperation"},
	{"ICMusicSubscriptionStatusRequestOperation", "ICAsyncOperation"},
	{"ICMusicUserTokenFetchRequest", "ICRemoteRequestOperation"},
	{"ICMutableClientInfo", "ICClientInfo"},
	{"ICMutableLocalStoreAccountProperties", "ICLocalStoreAccountProperties"},
	{"ICMutableNetworkConstraints", "ICNetworkConstraints"},
	{"ICMutablePlayActivityAudioQualityProperties", "ICPlayActivityAudioQualityProperties"},
	{"ICMutablePlayActivityEnqueuerProperties", "ICPlayActivityEnqueuerProperties"},
	{"ICMutablePlayActivityEvent", "ICPlayActivityEvent"},
	{"ICMutablePlayActivityEventContainerIDs", "ICPlayActivityEventContainerIDs"},
	{"ICMutablePlayActivityEventItemIDs", "ICPlayActivityEventItemIDs"},
	{"ICMutableUserIdentityProperties", "ICUserIdentityProperties"},
	{"ICPlayInfoRequest", "ICRequestOperation"},
	{"ICPurchaseRedownloadRequest", "ICMediaRedownloadRequest"},
	{"ICPushNotificationsDisableTypesRequest", "ICRequestOperation"},
	{"ICPushNotificationsEnableTypesRequest", "ICRequestOperation"},
	{"ICPushNotificationsRegisterAPNSTokenRequest", "ICRequestOperation"},
	{"ICRadioFetchMetadataResponse", "ICRadioResponse"},
	{"ICRadioGetTracksResponse", "ICRadioResponse"},
	{"ICRadioLibraryAlbumContentReference", "ICRadioContentReference"},
	{"ICRadioLibraryArtistContentReference", "ICRadioContentReference"},
	{"ICRadioLibraryTrackContentReference", "ICRadioContentReference"},
	{"ICRadioStoreContentReference", "ICRadioContentReference"},
	{"ICRadioTrackInfoContentReference", "ICRadioStoreContentReference"},
	{"ICRemoteRequestOperation", "ICRequestOperation"},
	{"ICRemoveMediaDRMOperation", "ICRequestOperation"},
	{"ICRequestOperation", "ICAsyncOperation"},
	{"ICSagaGetAccountStatusRequest", "ICRequestOperation"},
	{"ICSetParentalControlRequestOperation", "ICRequestOperation"},
	{"ICSiriAddToAccousticHistoryRequest", "ICRequestOperation"},
	{"ICSongDownloadDoneRequest", "ICRequestOperation"},
	{"ICStorePlatformRequestOperation", "ICAsyncOperation"},
	{"ICStoreRequestContext", "ICRequestContext"},
	{"ICStoreURLRequest", "ICURLRequest"},
	{"ICStoreURLResponseAuthenticationProvider", "ICURLResponseAuthenticationProvider"},
	{"ICStoreURLResponseHandler", "ICURLResponseHandler"},
	{"ICSubscriptionRedownloadRequest", "ICMediaRedownloadRequest"},
	{"ICUpdateAutomaticDownloadMediaKindsRequest", "ICRequestOperation"},
	{"ICUserVerificationOperation", "ICAsyncOperation"},
};

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"icPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"icPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"icPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"icPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"icClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"icClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"icClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"icClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL itunescloud_test: %d\n", f); return 1; }
		printf("PASS: itunescloud_test\n");
		return 0;
	}
}
