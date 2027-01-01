/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <iTunesCloud/iTunesCloud.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "iTunesCloud.m must be compiled with MRC (-fno-objc-arc)"
#endif

ITUNESCLOUD_EXPORT NSString * const ICActiveUserIdentityDidChangeNotification = @"ICActiveUserIdentityDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICAgeVerificationStateDidChangeNotification = @"ICAgeVerificationStateDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionary = @"dmap.dictionary";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryCoverArtworkJSON = @"cover-artwork-json";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryCoverURL = @"cover-url";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryFullToken = @"full-token";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryFullURL = @"full-url";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryFullURL3x4 = @"full-url-3x4";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryOvalToken = @"oval-token";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryOvalURL = @"oval-url";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryTVCoverArtworkTemplateURL = @"tv-cover-artwork-template-url";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryTVCoverArtworkToken = @"tv-cover-artwork-token";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryTemplateJSON = @"template-artwork-json";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryTemplateSupportsLayeredImage = @"supports-layered-image";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyArtworkDictionaryTemplateURL = @"template-url";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyPurchaseHistoryID = @"dmap.longitemid";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeySagaID = @"dmap.itemid";
ITUNESCLOUD_EXPORT NSString * const ICArtworkInfoKeyStatus = @"dmap.status";
ITUNESCLOUD_EXPORT NSString * const ICAuthorizeMachineRequestReasonFamily = @"family";
ITUNESCLOUD_EXPORT NSString * const ICAuthorizeMachineRequestReasonRefetch = @"refetch";
ITUNESCLOUD_EXPORT NSString * const ICAutomaticDownloadMediaKindMusicVideo = @"music-video";
ITUNESCLOUD_EXPORT NSString * const ICAutomaticDownloadMediaKindSong = @"song";
ITUNESCLOUD_EXPORT NSString * const ICClientInfoDefaultProfileName = @"itunescloudd";
ITUNESCLOUD_EXPORT NSString * const ICClientInfoDefaultProfileVersion = @"1";
ITUNESCLOUD_EXPORT NSString * const ICCloudAvailabilityControllerCanShowCloudDownloadButtonsDidChangeNotification = @"HSCloudAvailabilityControllerCanShowCloudDownloadButtonsDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudAvailabilityControllerCanShowCloudTracksDidChangeNotification = @"HSCloudAvailabilityControllerCanShowCloudTracksDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudAvailabilityControllerHasProperNetworkConditionsToShowCloudMediaDidChangeNotification = @"HSCloudAvailabilityControllerHasProperNetworkConditionsToShowCloudMediaDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudAvailabilityControllerIsCellularDataRestrictedDidChangeNotification = @"HSCloudAvailabilityControllerIsCellularDataRestrictedDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudAvailabilityControllerNetworkReachabilityDidChangeNotification = @"HSCloudAvailabilityControllerNetworkReachabilityDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientActiveUserIdentityDidChangeNotification = @"com.apple.itunescloudd.activeUserIdentityDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientArtworkDownloadsDidCompleteNotification = @"com.apple.itunescloudd.artworkDownloadsDidCompleteNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientCloudAddToPlaylistBehaviorDidChangeNotification = @"com.apple.itunescloudd.cloudAddToPlaylistBehaviorDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientCloudFavoriteSongAddToLibraryBehaviorDidChangeNotification = @"com.apple.itunescloudd.cloudFavoriteSongAddToLibraryBehaviorDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientEnableCloudLibraryFailureTypeChangedNotification = @"com.apple.itunescloudd.enableCloudLibraryFailureTypeChangedNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientErrorDomain = @"ICCloudClientErrorDomain";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientInitialCloudLibraryImportCompletedNotification = @"com.apple.itunescloudd.initialCloudLibraryImportCompletedNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientIsAuthenticatedDidChangeNotification = @"com.apple.itunescloudd.isAuthenticatedDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientLibraryUploadErrorDomain = @"ICCloudClientLibraryUploadErrorDomain";
ITUNESCLOUD_EXPORT NSString * const ICCloudClientStartingInitialCloudLibraryImportNotification = @"com.apple.itunescloudd.startingInitialImportNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudServiceEntitlementStatusAccessExemptedFromUserConsentRequirement = @"com.apple.storekit.cloud-service-exempted-from-tcc-access";
ITUNESCLOUD_EXPORT NSString * const ICCloudServiceStatusActiveAccountDidChangeNotification = @"ICCloudServiceStatusActiveAccountDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudServiceStatusAuthorizationWasGrantedNotification = @"ICCloudServiceStatusAuthorizationWasGrantedNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudServiceStatusCapabilitiesDidChangeNotification = @"ICCloudServiceStatusCapabilitiesDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudServiceStatusStorefrontCountryCodeDidChangeNotification = @"ICCloudServiceStatusStorefrontCountryCodeDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICCloudServiceStatusStorefrontIdentifierDidChangeNotification = @"ICCloudServiceStatusStorefrontIdentifierDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICDelegateAccountStoreDidChangeNotification = @"ICDelegateAccountStoreDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICDelegateAccountStoreMetadataLastExpirationPruneDate = @"expiration_prune";
ITUNESCLOUD_EXPORT NSString * const ICDelegateAccountStoreServiceEntitlement = @"com.apple.itunescloud.delegate-account-store";
ITUNESCLOUD_EXPORT NSString * const ICDelegateAccountStoreServiceName = @"com.apple.itunescloud.delegate-account-store";
ITUNESCLOUD_EXPORT NSString * const ICDelegationProviderServiceXPCEntitlement = @"com.apple.itunescloud.delegation-provider";
ITUNESCLOUD_EXPORT NSString * const ICDelegationProviderServiceXPCServiceName = @"com.apple.itunescloud.delegation-provider";
ITUNESCLOUD_EXPORT NSString * const ICDeviceInfoStoreDemoModeDidChangeNotification = @"ICDeviceInfoStoreDemoModeDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeCarrier = @"Carrier";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeDesense = @"Desense";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeDeveloper = @"Beta";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeInternal = @"Internal";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeLiteInternal = @"Lite Internal";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeNonUI = @"NonUI";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeRestore = @"Restore";
ITUNESCLOUD_EXPORT NSString * const ICDeviceSystemReleaseTypeVendor = @"Vendor";
ITUNESCLOUD_EXPORT NSString * const ICEnvironmentSignalStrengthBarsKey = @"signal-bars";
ITUNESCLOUD_EXPORT NSString * const ICEnvironmentSignalStrengthMaxBarsKey = @"signal-bars-max";
ITUNESCLOUD_EXPORT NSString * const ICErrorDomain = @"ICError";
ITUNESCLOUD_EXPORT NSString * const ICFairPlayErrorDomain = @"ICFairPlayError";
ITUNESCLOUD_EXPORT NSString * const ICFileExtensionAppleProtectedAudio = @"m4p";
ITUNESCLOUD_EXPORT NSString * const ICFileExtensionMPEG4Audio = @"m4a";
ITUNESCLOUD_EXPORT NSString * const ICFileExtensionMoviePackage = @"movpkg";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderContentEncodingGZIP = @"gzip";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderContentTypeJSON = @"application/json";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderContentTypeXApplePlist = @"application/x-apple-plist";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderContentTypeXMLWithCharsetUTF8 = @"text/xml; charset=utf-8";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderContentTypeXProtobuf = @"application/x-protobuf";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyAcceptLanguage = @"Accept-Language";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyCacheControl = @"Cache-Control";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyContentEncoding = @"Content-Encoding";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyContentRange = @"Content-Range";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyContentType = @"Content-Type";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyCookie = @"Cookie";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyETag = @"ETag";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyExpires = @"Expires";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeySetCookie = @"Set-Cookie";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderKeyUserAgent = @"User-Agent";
ITUNESCLOUD_EXPORT NSString * const ICHTTPHeaderParameterMaxAge = @"max-age";
ITUNESCLOUD_EXPORT NSString * const ICHomeManagerPropertiesDidChangeNotification = @"com.apple.iTunesCloud.ICHomeManager.ICHomeManagerPropertiesDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageEntryResourceIdentifierTemplate = @"ICInAppMessageEntryResourceIdentifierTemplate";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageEntryResourceIdentifierWebArchive = @"ICInAppMessageEntryResourceIdentifierWebArchive";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageManagerServiceXPCEntitlement = @"com.apple.itunescloud.in-app-message-service";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageStorePropertyKeyAccountDSID = @"accountDSID";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageStorePropertyKeyLastSyncAttempt = @"lastSyncAttempt";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageStorePropertyKeyLastSyncedOSVersion = @"lastSyncedOSVersion";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageStorePropertyKeyServerRevision = @"serverRevision";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessageStorePropertyKeySyncPending = @"syncPending";
ITUNESCLOUD_EXPORT NSString * const ICInAppMessagesDidChangeNotification = @"ICInAppMessagesDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICKeyServerErrorDomain = @"ICKeyServerError";
ITUNESCLOUD_EXPORT NSString * const ICLibraryAuthServiceClientTokenDidChangeNotification = @"ICLibraryAuthServiceClientTokenDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICLiveLinkErrorDomain = @"ICLiveLinkErrorDomain";
ITUNESCLOUD_EXPORT NSString * const ICLiveLinkParticipantsDidChangeNotification = @"ICLiveLinkParticipantsDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICLiveLinkServerErrorDomain = @"ICLiveLinkServerErrorDomain";
ITUNESCLOUD_EXPORT NSString * const ICMediaUserStateCenterEntitlementSiri = @"com.apple.private.itunescloud.ICUserStateCenter.siri";
ITUNESCLOUD_EXPORT NSString * const ICMediaUserStateCenterServerStateUpdatedNotification = @"ICMediaUserStateCenterServerStateUpdatedNotification";
ITUNESCLOUD_EXPORT NSString * const ICMediaUserStateCenterUserStatesDidChangeNotification = @"ICMediaUserStateCenterUserStatesDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICMediaUserStateErrorDomain = @"ICMediaUserStateError";
ITUNESCLOUD_EXPORT NSString * const ICMusicAccountNotificationsSettingsSwitchArtistsAndShows = @"notifications.music.account.artistsAndShows";
ITUNESCLOUD_EXPORT NSString * const ICMusicAccountNotificationsSettingsSwitchIdentifierKey = @"settingId";
ITUNESCLOUD_EXPORT NSString * const ICMusicAccountNotificationsSettingsSwitchIsToggledKey = @"data";
ITUNESCLOUD_EXPORT NSString * const ICMusicAccountNotificationsSettingsSwitchShowInLibrary = @"notifications.music.account.showInLibrary";
ITUNESCLOUD_EXPORT NSString * const ICMusicKitServerErrorDomain = @"ICMusicKitServerError";
ITUNESCLOUD_EXPORT NSString * const ICMusicSubscriptionCarrierBundlingServerErrorDomain = @"ICMusicSubscriptionCarrierBundlingServerError";
ITUNESCLOUD_EXPORT NSString * const ICMusicSubscriptionFairPlayKeyStatusDidChangeNotification = @"ICMusicSubscriptionFairPlayKeyStatusDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICMusicSubscriptionLeaseSessionLeaseStatusDidChangeNotification = @"ICMusicSubscriptionLeaseSessionLeaseStatusDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICMusicSubscriptionStatusCacheDidChangeNotification = @"ICMusicSubscriptionStatusCacheDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICMusicSubscriptionStatusCacheUnderlyingCachingPropertiesDidChangeNotification = @"ICMusicSubscriptionStatusCacheUnderlyingCachingPropertiesDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICMusicSubscriptionStatusDidChangeNotification = @"ICMusicSubscriptionStatusDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICMusicUserStateGroupSessionCapabilityChangedNotification = @"ICMusicUserStateGroupSessionCapabilityChangedNotification";
ITUNESCLOUD_EXPORT NSString * const ICNewStatusForMusicSubscriptionStatusDidChangeKey = @"ICNewStatusForMusicSubscriptionStatusDidChangeKey";
ITUNESCLOUD_EXPORT NSString * const ICOldStatusForMusicSubscriptionStatusDidChangeKey = @"ICOldStatusForMusicSubscriptionStatusDidChangeKey";
ITUNESCLOUD_EXPORT NSString * const ICPlayInfoRequestSubscriptionPlaybackTypeRenew = @"lease-renew";
ITUNESCLOUD_EXPORT NSString * const ICPlayInfoRequestSubscriptionPlaybackTypeStart = @"lease-start";
ITUNESCLOUD_EXPORT NSString * const ICPlaybackPositionServiceDomainDefault = @"com.apple.upp";
ITUNESCLOUD_EXPORT NSString * const ICPlaybackPositionServiceDomainExtras = @"com.apple.upp-extras";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierAppStore = @"AppStore";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierBooks = @"Books";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierFitnessPlus = @"FitnessPlus";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierImproveFitnessPlus = @"ImproveFitnessPlus";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierMusic = @"Music";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierPodcasts = @"Podcasts";
ITUNESCLOUD_EXPORT NSString * const ICPrivacyIdentifierTV = @"TV";
ITUNESCLOUD_EXPORT NSString * const ICPushNotificationTypeBookkeeper = @"mzbookkeeper";
ITUNESCLOUD_EXPORT NSString * const ICPushNotificationTypePurchase = @"purchase";
ITUNESCLOUD_EXPORT NSString * const ICRadioLibraryTrackKindMusicVideo = @"music-video";
ITUNESCLOUD_EXPORT NSString * const ICRadioLibraryTrackKindSong = @"song";
ITUNESCLOUD_EXPORT NSString * const ICRadioLibraryTrackKindUploadedAudio = @"uploaded-audio";
ITUNESCLOUD_EXPORT NSString * const ICRadioLibraryTrackKindUploadedVideo = @"uploaded-video";
ITUNESCLOUD_EXPORT NSString * const ICRadioServerErrorDomain = @"ICRadioServerError";
ITUNESCLOUD_EXPORT NSString * const ICRecentlyPlayedDidChangeNotification = @"com.apple.itunescloud.RecentlyPlayedDidChange";
ITUNESCLOUD_EXPORT NSString * const ICSQLiteErrorDomain = @"ICSQLiteError";
ITUNESCLOUD_EXPORT NSString * const ICSecurityInfoFirstUnlockNotification = @"ICSecurityInfoFirstUnlockNotification";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoColorKindBackground = @"bgColor";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoColorKindText1 = @"textColor1";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoColorKindText2 = @"textColor2";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoColorKindText3 = @"textColor3";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoColorKindText4 = @"textColor4";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleBoundedBox = @"bb";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleConstrainedHeight = @"h";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleConstrainedWidth = @"w";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleFCCrop170T100B = @"fc";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleFCCrop270 = @"fa";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleFCCrop44 = @"fb";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleSourceSize = @"ss";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleSpecificRectangle = @"sr";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoCropStyleSquareCenterCrop = @"cc";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoFlavorMotionDetailTall = @"motionDetailTall";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoImageFormatHEIC = @"heic";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoImageFormatJPEG = @"jpg";
ITUNESCLOUD_EXPORT NSString * const ICStoreArtworkInfoImageFormatPNG = @"png";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyBiometricAuthAllowed = @"m-allowed";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyButtonActionBuyParams = @"buyParams";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyButtonActionItemName = @"itemName";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyButtonActionSubtarget = @"subtarget";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyButtonActionURL = @"url";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyCancelButtonAction = @"cancelButtonAction";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyCancelButtonTitle = @"cancelButtonString";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyDefaultButton = @"defaultButton";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyExplanation = @"explanation";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyInitialCheckboxValue = @"initialCheckboxValue";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyIsFree = @"isFree";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyKind = @"kind";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyMessage = @"message";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyOKButtonAction = @"okButtonAction";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyOKButtonTitle = @"okButtonString";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyOtherButtonAction = @"otherButtonAction";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseKeyOtherButtonTitle = @"otherButtonString";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueAccount = @"account";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueAuthorization = @"authorization";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueBackground = @"background";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueBuy = @"Buy";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueCancel = @"cancel";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueGoto = @"Goto";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueOK = @"ok";
ITUNESCLOUD_EXPORT NSString * const ICStoreDialogResponseValueOther = @"other";
ITUNESCLOUD_EXPORT NSString * const ICStoreFileAssetFairPlayInfoResponseKeyDPInfo = @"dpInfo";
ITUNESCLOUD_EXPORT NSString * const ICStoreFileAssetFairPlayInfoResponseKeyIdentifier = @"id";
ITUNESCLOUD_EXPORT NSString * const ICStoreFileAssetFairPlayInfoResponseKeyPinf = @"pinf";
ITUNESCLOUD_EXPORT NSString * const ICStoreFileAssetFairPlayInfoResponseKeySinf = @"sinf";
ITUNESCLOUD_EXPORT NSString * const ICStoreFileAssetFairPlayInfoResponseKeySinf2 = @"sinf2";
ITUNESCLOUD_EXPORT NSString * const ICStoreFinanceItemMetadataMediaTypeFeatureMovie = @"feature-movie";
ITUNESCLOUD_EXPORT NSString * const ICStoreFinanceItemMetadataMediaTypeMusicVideo = @"music-video";
ITUNESCLOUD_EXPORT NSString * const ICStoreFinanceItemMetadataMediaTypeSong = @"song";
ITUNESCLOUD_EXPORT NSString * const ICStoreFinanceItemMetadataMediaTypeTVEpisode = @"tv-episode";
ITUNESCLOUD_EXPORT NSString * const ICStoreHLSAssetInfoKeyProtocolTypeSimplified = @"simplified";
ITUNESCLOUD_EXPORT NSString * const ICStoreHLSAssetInfoKeyProtocolTypeStandard = @"standard";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPCookieNameITFE = @"itfe";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPCookieNameITRE = @"itre";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPCookieNameITRV = @"itrv";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPCookieNameITST = @"itst";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyICloudDSID = @"iCloud-DSID";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleAMD = @"X-Apple-AMD";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleAMDAction = @"X-Apple-AMD-Action";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleAMDData = @"X-Apple-AMD-Data";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleAMDM = @"X-Apple-AMD-M";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleAMDS = @"X-Apple-AMD-S";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleActionSignature = @"X-Apple-ActionSignature";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleAllowAuthTypes = @"X-Apple-Allow-Auth-Types";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleApplicationSite = @"X-Apple-Application-Site";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleCachePolicy = @"X-Apple-NSURLCachePolicy";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleClientApplication = @"X-Mme-Client-Application";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleClientTime = @"X-Apple-I-Client-Time";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleCloudMediaLibraryID = @"X-Apple-Cuid";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleConnectionType = @"X-Apple-Connection-Type";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleDeviceModelKey = @"X-Apple-Device-Model";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleEnqueuerPrivateListening = @"X-Apple-Enqueuer-Private-Listening";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleEnqueuerStoreFront = @"X-Apple-Enqueuer-Store-Front";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleIssuingProcess = @"X-Apple-Issuing-Process";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleJingleCorrelationKey = @"x-apple-jingle-correlation-key";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleMD = @"X-Apple-MD";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleMDAction = @"X-Apple-MD-Action";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleMDData = @"X-Apple-MD-Data";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleMDM = @"X-Apple-MD-M";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleMDS = @"X-Apple-MD-S";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXApplePrivateListening = @"X-Apple-Private-Listening";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleRequestStoreFront = @"X-Apple-Request-Store-Front";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleRequestingBundleID = @"X-Apple-Requesting-Bundle-Id";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleRequestingBundleVersion = @"X-Apple-Requesting-Bundle-Version";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleRequestingProcess = @"X-Apple-Requesting-Process";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleSetCookie = @"X-Apple-Set-Cookie";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleSetUserCookie = @"X-Apple-Set-User-Cookie";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleStorefront = @"X-Apple-Store-Front";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleTimezoneOffset = @"X-Apple-Tz";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleTimingApp = @"apple-timing-app";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXAppleUseAMD = @"x-apple-use-amd";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXCache = @"X-Cache";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXDAAPClientDebugFeatures = @"X-DAAP-debug-features";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXDAAPClientFeaturesVersion = @"X-DAAP-Client-Features-Versions";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXDAAPSupportedFeatures = @"X-DAAP-Supported-Features";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXDSID = @"X-Dsid";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXEnqueuerDSID = @"X-Enqueuer-DSID";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXGUID = @"X-Guid";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXRequestTimestamp = @"X-Request-TimeStamp";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXSecureInvalidationDSID = @"X-Secure-Invalidation-Dsid";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXSetAppleStoreFront = @"X-Set-Apple-Store-Front";
ITUNESCLOUD_EXPORT NSString * const ICStoreHTTPHeaderKeyXWHAToken = @"X-WHA-Token";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformAudioTraitAtmos = @"atmos";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformAudioTraitHiResLossless = @"hi-res-lossless";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformAudioTraitLossless = @"lossless";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformAudioTraitLossyStereo = @"lossy-stereo";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformAudioTraitSpatial = @"spatial";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformAudioTraitSurround = @"surround";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformKeyProfileLockup = @"lockup";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformKeyProfilePlay = @"play";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformKeyProfilePlaylistProduct = @"playlist-product";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformKeyProfileProduct = @"product";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformKeyProfileURL = @"url";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindAlbum = @"album";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindArtist = @"artist";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindMovie = @"movie";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindMusicVideo = @"musicVideo";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindPlaylist = @"playlist";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindRadioStation = @"radioStation";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindSong = @"song";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindTVEpisode = @"tvEpisode";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindTVSeason = @"tvSeason";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindUploadedAudio = @"uploadedAudio";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformMetadataKindUploadedVideo = @"uploadedVideo";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformOfferTypeBuy = @"buy";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformOfferTypeRadio = @"radio";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformOfferTypeRedownload = @"redownload";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformOfferTypeSubscription = @"subscription";
ITUNESCLOUD_EXPORT NSString * const ICStorePlatformPlatformIdentifierOmni = @"omni";
ITUNESCLOUD_EXPORT NSString * const ICStoreServerErrorDomain = @"ICStoreServerError";
ITUNESCLOUD_EXPORT NSString * const ICStoreURLQueryParameterKeyDeviceGUIDQueryParam = @"guid";
ITUNESCLOUD_EXPORT NSString * const ICStoreURLRequestHTTPStatusCodeUserInfoKey = @"ICStoreURLRequestHTTPStatusCodeUserInfoKey";
ITUNESCLOUD_EXPORT NSString * const ICStoreURLRequestParsedBodyInfoKey = @"ICStoreURLRequestParsedBodyInfoKey";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeHardware1 = @"HARDWARE_1";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeHomePod = @"HOME_POD";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeIntro = @"INTRO";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeMintSpecial = @"MINT_SPECIAL";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeNone = @"NONE";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeRetail = @"RETAIL";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeStudent1 = @"STUDENT_1";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeWinback1 = @"WIN_BACK_1";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeWinback2 = @"WIN_BACK_2";
ITUNESCLOUD_EXPORT NSString * const ICSubscriptionStatusOfferTypeWinback3 = @"WIN_BACK_3";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAMDDomains = @"amd-domains";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAMPMusicAPIDomains = @"ampMusicAPIDomains";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAMPMusicAPIRegexDomains = @"ampMusicAPIRegexDomains";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAMSUIJSURL = @"musicui-js-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAMSUISources = @"amsui-sources";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAPSSamplingPercentage = @"aps-sampling-percentage";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAbsintheRequests = @"absinthe-requests";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAddFundsURL = @"AddFundsUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAddToSiriTagHistoryBaseURL = @"addToSiriTagHistoryBaseUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAddToTRHistoryBaseURL = @"addToTRHistoryBaseUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAddToWishListURL = @"addToWishlistBaseUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAppleMusicDeviceOfferDeepLink = @"appleMusicDeviceOfferDeepLink";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyArtistNewContent = @"artist-new-content";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAuthCanPost = @"auth-can-post";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAuthorizeMachine = @"authorizeMachine";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyAutoEnrollmentPercentage = @"auto-enrollment-percentage";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyBrowseGroupingURL = @"browse";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyBuyProduct = @"buyProduct";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyClientIDDomains = @"clientIDDomains";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCloudAddComputer = @"cloud-add-computer";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCloudAssetsUpdate = @"cloud-assets-update";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCloudLibraryOptOutUrl = @"cloud-library-opt-out-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCloudLibraryUpdateCheck = @"cloud-library-update-check";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCloudLibraryUpdateRequest = @"cloud-library-update-request";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCloudWelcome = @"cloud-welcome";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCommerceApp = @"commerceApp";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCommerceAppBaseUrl = @"commerceAppBaseUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCommerceAppFallbackUrl = @"commerceAppFallbackUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCommerceUIURLs = @"commerce-ui-urls";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyCountryCode = @"countryCode";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyDelegatePlayback = @"delegatePlayback";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyDisableSubscription = @"disableSubscrption";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyEnableSubscription = @"enableSubscription";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyEnhancedAudio = @"enhanced-audio";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyExplicitContentAgeVerificationURL = @"korAgeVerificationUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyExplicitContentRequiresAgeVerification = @"isExplicitContentAgeVerificationRequired";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyExplicitContentTreatment = @"ExplicitContentBadgeTreatment";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyFetchMiniSinfs = @"fetchSinfs";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyFinanceApp = @"financeApp";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyForYouURL = @"musicForYou";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyFuseCarrierMccMncList = @"fuseCarrierMccMncList";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyFuseHeaderEnrichment = @"fuseHeaderEnrichment";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyFuseHeaderEnrichmentResponse = @"fuseHeaderEnrichmentResponse";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGUIDURLs = @"guid-urls";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetMusicSDKAuthorizationsSrv = @"getMusicSDKAuthorizationsSrv";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetPlayInfo = @"get-play-info";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetShareIdentifiers = @"getShareIdentifiers";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetSubscriptionOffersSrv = @"getSubscriptionOffersSrv";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetSubscriptionStatus = @"getSubscriptionStatus";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetSubscriptionStatusSrvURL = @"getSubscriptionStatusSrv";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyGetWholeHouseAudioPlayInfo = @"getWholeHouseAudioPlayInfo";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyHeifFormatRollout = @"heif-format-rollout";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyIOSAppDownloadRetryCount = @"ios-app-download-retry-count";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyIOSAppURL = @"ios-app-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyImagePreconnectURL = @"ImagePreconnectUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyInAppMessages = @"inAppMessages";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyIsExplicitMusicDisallowed = @"isExplicitMusicDisallowed";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyIsMatchServiceEnabled = @"isMatchServiceEnabled";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyJSAppURL = @"js-app-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyKVSRequestURLGet = @"kvs-get";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyKVSRequestURLGetAll = @"kvs-getall";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyKVSRequestURLPut = @"kvs-put";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyKVSRequestURLPutAll = @"kvs-putall";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyKVSRequestURLSync = @"kvs-sync";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyLanguage = @"language";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyLanguageTag = @"language-tag";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyLibraryAuthServiceTokenURL = @"library-auth-service-token-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyLibraryDAAP = @"library-daap";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyLibraryMatchRules = @"library-match-rules";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyLyricsOnByDefaultDisabled = @"lyricsOnByDefaultDisabled";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMDDomains = @"md-domains";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMachineDataFinishProvisioningURL_1_0 = @"md-finish-provisioning";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMachineDataFinishProvisioningURL_1_5 = @"amd-finish-provisioning";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMachineDataSyncURL_1_0 = @"md-sync-machine";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMachineDataSyncURL_1_5 = @"amd-sync-machine";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyManageAddFundsURL = @"AddFundsUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyManageSubscriptionsURL = @"manageSubscriptionsUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyManageSubscriptionsV2URL = @"manageSubscriptionsV2Url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMarketingItemDynamicUIUrl = @"marketingItemDynamicUIUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMarketingItemMediaAPIPath = @"marketing-item-media-api-path";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMarketingItemMediaAPIRealmMappings = @"marketing-item-media-api-realm-mappings";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMatchRedownloadURL = @"paidRedownloadProduct";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMatchStatusURL = @"getMatchStatusSrv";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMaxMiniSinfBatchSize = @"max-mini-sinf-batch-size";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMediaContentTastePostURL = @"preference-service-sync-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMediaContentTasteRefreshIntervalInMins = @"preference-service-scheduled-sync-period-in-minutes";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMescalCertificateURL = @"sign-sap-setup-cert";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMescalSetupURL = @"sign-sap-setup";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMetrics = @"metrics";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMinArtistUpdatePollingFrequencySecs = @"min-artist-update-polling-frequency-secs";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMinimumCellularQualityForMediaDownloads = @"minimumCellularQualityForMediaDownloads";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMobileNetworkConstraints = @"mobile-network-constraints";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyModifyAccount = @"modifyAccount";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicCommon = @"musicCommon";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicConnect = @"musicConnect";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicFriends = @"musicFriends";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicMediaAPIHost = @"music-media-api-host";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicSubscription = @"musicSubscription";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicSubscriptionOffersForStorefront = @"musicSubscriptionOffersForStorefront";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicTabs = @"musicTabs";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyMusicUserToken = @"createMusicToken";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPMFeedbackBaseURL = @"pm-feedback-base-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPastisCertificateURL = @"fps-cert";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPastisKeyServerURL = @"fps-request";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPersonalizedStorePlatform = @"storeplatform-lookup-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPlayActivityFeedRequestPostURL = @"play-activity-feed-request-post-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPlayMoreLikeThisURL = @"pmlt-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseOfflineRenew = @"podcasts-license-offline-renew";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseOfflineStart = @"podcasts-license-offline-start";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseOfflineStop = @"podcasts-license-offline-stop";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseOfflineStopNonce = @"podcasts-license-offline-stop-nonce";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseStreamingRenew = @"podcasts-license-streaming-renew";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseStreamingStart = @"podcasts-license-streaming-start";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPodcastsLicenseStreamingStop = @"podcasts-license-streaming-stop";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyProcessRedirectURL = @"processRedirectUrl";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPurchaseDAAP = @"purchase-daap";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPurchaseRedownloadURL = @"redownloadProduct";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPushNotificationTypes = @"push-notification-types";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyPushNotifications = @"push-notifications";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRadioDictionary = @"radio";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRadioGroupingURL = @"grouping";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRadioStreamURL = @"sRdnld";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRadioTab = @"radioTab";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRatingWarningText = @"ratingWarningText";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRatingWarningThreshold = @"ratingWarningThreshold";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRatingWarningTitle = @"ratingWarningTitle";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRedeemCodeLanding = @"redeemCodeLanding";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRestoreConfiguration = @"p2-content-restore";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRevokeMusicSDKAuthorizationSrv = @"revokeMusicSDKAuthorizationSrv";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyRevokeMusicUserTokenURL = @"revokeMusicToken";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySetParentalControl = @"push-notification-allowexplicit";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySharedControls = @"sharedControls";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySignSAPRequest = @"sign-sap-request";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySignSAPResponse = @"sign-sap-response";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySignedActions = @"signed-actions";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySongDownloadDoneURL = @"songDownloadDone";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyStoreFrontID = @"storeFrontId";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyStorefrontHeaderSuffix = @"storefront-header-suffix";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySubscriptionDownload = @"subDownload";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySubscriptionStatusRefreshIntervalSeconds = @"subscription-status-refresh-interval-in-seconds";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySubscriptionStorefrontHeaderSuffix = @"subscription-storefront-header-suffix";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySuzeLeaseRenewURL = @"lease-renew";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySuzeLeaseStartURL = @"lease-start";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeySuzeLeaseStopURL = @"lease-stop";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyTFOSamplingPercentage = @"TFOSamplingPercentage";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyTFOSamplingSessionDuration = @"TFOSamplingSessionDuration";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyTLSSamplingPercentage = @"TLSSamplingPercentage";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyTLSSamplingSessionDuration = @"TLSSamplingSessionDuration";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyTrustedDomains = @"trustedDomains";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyURLRegexMap = @"url-regex-map";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyUnpersonalizedStorePlatform = @"storeplatform-lookup-url-unpersonalized";
ITUNESCLOUD_EXPORT NSString * const ICURLBagKeyUseApplePayClassic = @"use-apple-pay-classic";
ITUNESCLOUD_EXPORT NSString * const ICURLBagProviderDidUpdateBagNotification = @"ICURLBagProviderDidUpdateBagNotification";
ITUNESCLOUD_EXPORT NSString * const ICURLBagProviderDidUpdateBagNotificationRequestContextUserInfoKey = @"request_context";
ITUNESCLOUD_EXPORT NSString * const ICURLBagProviderDidUpdateBagNotificationURLBagUserInfoKey = @"url_bag";
ITUNESCLOUD_EXPORT NSString * const ICURLBagRadioKeyBaseURL = @"base-url";
ITUNESCLOUD_EXPORT NSString * const ICURLBagRadioKeyLikeEventURL = @"like-event-url";
ITUNESCLOUD_EXPORT NSString * const ICURLRequestDidStartNotification = @"ICURLRequestDidStartNotification";
ITUNESCLOUD_EXPORT NSString * const ICURLRequestTaskDidCompleteNotification = @"ICURLRequestTaskDidCompleteNotification";
ITUNESCLOUD_EXPORT NSString * const ICURLRequestTaskDidReceiveResponseNotification = @"ICURLRequestTaskDidReceiveResponseNotification";
ITUNESCLOUD_EXPORT NSString * const ICURLRequestTaskDidResumeNotification = @"ICURLRequestTaskDidResumeNotification";
ITUNESCLOUD_EXPORT NSString * const ICURLResponseHandlingRetryReasonAuthenticationPerformed = @"authentication-performed";
ITUNESCLOUD_EXPORT NSString * const ICURLResponseHandlingRetryReasonDialogProcessed = @"dialog-processed";
ITUNESCLOUD_EXPORT NSString * const ICURLResponseHandlingRetryReasonMachineDataActionPerformed = @"machine-data-action-performed";
ITUNESCLOUD_EXPORT NSString * const ICURLResponseHandlingRetryReasonOther = @"other";
ITUNESCLOUD_EXPORT NSString * const ICUserIdentityForMusicSubscriptionStatusDidChangeKey = @"ICUserIdentityForMusicSubscriptionStatusDidChangeKey";
ITUNESCLOUD_EXPORT NSString * const ICUserIdentityStoreDelegateAccountStoreDidChangeNotification = @"ICUserIdentityStoreDelegateAccountStoreDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICUserIdentityStoreDidChangeNotification = @"ICUserIdentityStoreDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICUserIdentityStoreLocalStoreAccountPropertiesDidChangeNotification = @"ICUserIdentityStoreLocalStoreAccountPropertiesDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICUserIdentityUnknownPersonID = @"Unknown-PersonID";
ITUNESCLOUD_EXPORT NSString * const ICUserNotificationSettingsAreAuthorizedUserInfoKey = @"com.apple.itunescloud.ICUserNotificationSettingsAreAuthorizedUserInfoKey";
ITUNESCLOUD_EXPORT NSString * const ICUserNotificationSettingsDidChangeNotification = @"com.apple.itunescloud.ICUserNotificationSettingsDidChangeNotification";
ITUNESCLOUD_EXPORT NSString * const ICWiFiManagerWiFiDidChangeNotification = @"ICWiFiManagerWiFiDidChangeNotification";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define ITUNESCLOUD_STUB_FN(fn) ITUNESCLOUD_EXPORT void *fn(void) { return NULL; }
ITUNESCLOUD_STUB_FN(DAAPPinTypeFromICLibraryPinEntityType)
ITUNESCLOUD_STUB_FN(ICBundleIdentifierForSystemApplicationType)
ITUNESCLOUD_STUB_FN(ICCDelegationProviderServiceXPCGetInterface)
ITUNESCLOUD_STUB_FN(ICCloudClientCreateArtworkInfoDictionary)
ITUNESCLOUD_STUB_FN(ICCloudClientGetStringForAddToLibraryBehavior)
ITUNESCLOUD_STUB_FN(ICCloudClientGetStringForAddToPlaylistBehavior)
ITUNESCLOUD_STUB_FN(ICCloudClientGetStringForRequestReason)
ITUNESCLOUD_STUB_FN(ICCloudClientIsSagaEnabledInURLBag)
ITUNESCLOUD_STUB_FN(ICCloudClientMigrateAllowMatchOnCellularToAllowAutoDownloadOnCellular)
ITUNESCLOUD_STUB_FN(ICCloudClientMigrateStoreAllowAutomaticDownloadsOnCellularToMusicAllowDownloadOnCellular)
ITUNESCLOUD_STUB_FN(ICCloudServerSupportedServiceForName)
ITUNESCLOUD_STUB_FN(ICCloudServerSupportedServiceGetName)
ITUNESCLOUD_STUB_FN(ICCloudServiceCapabilitiesGetDescription)
ITUNESCLOUD_STUB_FN(ICCreateLoggableValueForDSID)
ITUNESCLOUD_STUB_FN(ICCreateLoggableValueForDSIDString)
ITUNESCLOUD_STUB_FN(ICCurrentApplicationIsSystemApp)
ITUNESCLOUD_STUB_FN(ICDAAPUtilitiesCreateData)
ITUNESCLOUD_STUB_FN(ICDAAPUtilitiesCreateDataForContainer)
ITUNESCLOUD_STUB_FN(ICDAAPUtilitiesCreateDataForItemKindContainer)
ITUNESCLOUD_STUB_FN(ICDAAPUtilitiesWriteContainer)
ITUNESCLOUD_STUB_FN(ICDAAPUtilitiesWriteProperty)
ITUNESCLOUD_STUB_FN(ICDefaultCacheDirectory)
ITUNESCLOUD_STUB_FN(ICDelegateAccountStorePrimaryKeyForUserIdentity)
ITUNESCLOUD_STUB_FN(ICDelegateAccountStoreRaiseInvalidUserIdentityException)
ITUNESCLOUD_STUB_FN(ICDelegateAccountStoreRaiseOutOfScopeException)
ITUNESCLOUD_STUB_FN(ICDelegateAccountStoreServiceClientGetInterface)
ITUNESCLOUD_STUB_FN(ICDelegateAccountStoreServiceGetInterface)
ITUNESCLOUD_STUB_FN(ICDelegateTokenPersistentValueForTokenType)
ITUNESCLOUD_STUB_FN(ICDelegateTokenTypeForPersistentValue)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkLinkQualityDescription)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkLinkQualityIsHigh)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkLinkQualityIsLow)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkTypeIsBluetooth)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkTypeIsCellular)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkTypeIsWiFi)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkTypeIsWifi)
ITUNESCLOUD_STUB_FN(ICEnvironmentNetworkTypeIsWired)
ITUNESCLOUD_STUB_FN(ICFairPlayCopyKeyBagSyncData)
ITUNESCLOUD_STUB_FN(ICFairPlayCopyKeyBagSyncDataWithContextID)
ITUNESCLOUD_STUB_FN(ICFairPlayGetContextIdentifier)
ITUNESCLOUD_STUB_FN(ICFairPlayGetContextIdentifierForFolderPath)
ITUNESCLOUD_STUB_FN(ICFairPlayGetHardwareInfo)
ITUNESCLOUD_STUB_FN(ICFairPlayGetHardwareInfoFromDeviceUDID)
ITUNESCLOUD_STUB_FN(ICFairPlayImportKeybagData)
ITUNESCLOUD_STUB_FN(ICFairPlayImportKeybagDataWithContextID)
ITUNESCLOUD_STUB_FN(ICFileURLIsLocalReadable)
ITUNESCLOUD_STUB_FN(ICFileURLIsLocalWritable)
ITUNESCLOUD_STUB_FN(ICGetCloudDAAPClientPrefix)
ITUNESCLOUD_STUB_FN(ICIAMApplicationBadgeReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMApplicationMessageReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMApplicationMessageSyncCommandReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMApplicationMessageSyncResponseReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMImageReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMImpressionNodeReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMLocalNotificationReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMLogEventRequestReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMLogEventResponseReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMMessageActionReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMMessageContentReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMMessagePresentationTriggerReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMMessageRuleReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMMetricEventReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMParameterReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMSerialCheckRequestReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMSerialCheckResponseReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMSynchronizeMessagesRequestReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMSynchronizeMessagesResponseReadFrom)
ITUNESCLOUD_STUB_FN(ICIAMTriggerConditionReadFrom)
ITUNESCLOUD_STUB_FN(ICKnownClientVersionForSystemApplication)
ITUNESCLOUD_STUB_FN(ICKnownProcessNameForSystemApplication)
ITUNESCLOUD_STUB_FN(ICMusicSubscriptionStatusCapabilitiesGetDescription)
ITUNESCLOUD_STUB_FN(ICMusicSubscriptionStatusReasonTypeGetDescription)
ITUNESCLOUD_STUB_FN(ICMusicSubscriptionStatusTypeGetDescription)
ITUNESCLOUD_STUB_FN(ICNSStringForICMediaContentTaste)
ITUNESCLOUD_STUB_FN(ICNSStringForICMediaContentTasteItem)
ITUNESCLOUD_STUB_FN(ICPlaybackPositionEntityIdentifierForProperties)
ITUNESCLOUD_STUB_FN(ICSDelegationProviderServiceXPCGetInterface)
ITUNESCLOUD_STUB_FN(ICSecureKeyDeliveryRequestSupportsAssetResourceLoadingRequest)
ITUNESCLOUD_STUB_FN(ICSiriGetSharedUserIDs)
ITUNESCLOUD_STUB_FN(ICSiriPostDynamiteClientStateChangedNotification)
ITUNESCLOUD_STUB_FN(ICStoreArtworkInfoBestArtworkMatchingSize)
ITUNESCLOUD_STUB_FN(ICStoreVideoArtworkInfoBestSizesForSize)
ITUNESCLOUD_STUB_FN(ICSystemApplicationIsInstalled)
ITUNESCLOUD_STUB_FN(ICSystemApplicationTypeForBundleIdentifier)
ITUNESCLOUD_STUB_FN(ICURLResponseStatusCodeGetDebuggingDescription)
ITUNESCLOUD_STUB_FN(ICURLResponseStatusCodeGetDescription)
ITUNESCLOUD_STUB_FN(ICURLResponseStatusCodeGetExtendedDescription)
ITUNESCLOUD_STUB_FN(ICUserIdentityTimestamp)
ITUNESCLOUD_STUB_FN(ICUserNotificationGetResponseButton)
ITUNESCLOUD_STUB_FN(ICUserVerificationInteractionLevelDescription)
ITUNESCLOUD_STUB_FN(NSStringFromICErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICFairPlayErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICFavoriteMediaEntityType)
ITUNESCLOUD_STUB_FN(NSStringFromICKeyServerErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICLibraryPinAction)
ITUNESCLOUD_STUB_FN(NSStringFromICLibraryPinEntityType)
ITUNESCLOUD_STUB_FN(NSStringFromICLiveLinkEventType)
ITUNESCLOUD_STUB_FN(NSStringFromICMediaUserStateErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICMusicKitServerErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICMusicSubscriptionCarrierBundlingServerErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICRadioServerErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICSQLiteErrorCode)
ITUNESCLOUD_STUB_FN(NSStringFromICStoreServerErrorCode)
#undef ITUNESCLOUD_STUB_FN

/* GUESS: data by their names, on an executable page like constants; type and value. */
ITUNESCLOUD_EXPORT const void *ICDelegateAccountStoreExpiredTokenPruningInterval = NULL;
ITUNESCLOUD_EXPORT const void *ICSAPVersionStore = NULL;
ITUNESCLOUD_EXPORT const void *ICURLResponseHandlingRetryReasonNone = NULL;
ITUNESCLOUD_EXPORT const void *kICStorePlatformRequestMaximumBatchSize = NULL;
ITUNESCLOUD_EXPORT const void *kICStorePlatformRequestMaximumLargeProfileBatchSize = NULL;

static inline void iTunesCloudForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define ITUNESCLOUD_FWD_CLASS(Cls) \
	ITUNESCLOUD_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { iTunesCloudForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { iTunesCloudForwardInvocation(self, inv); } \
	@end

ITUNESCLOUD_FWD_CLASS(ICADIProvisionSession)
ITUNESCLOUD_FWD_CLASS(ICADIUtilities)
ITUNESCLOUD_FWD_CLASS(ICAMSBagAdapter)
ITUNESCLOUD_FWD_CLASS(ICAddToWishListResponse)
ITUNESCLOUD_FWD_CLASS(ICAgeVerificationManager)
ITUNESCLOUD_FWD_CLASS(ICAgeVerificationState)
ITUNESCLOUD_FWD_CLASS(ICAgeVerifier)
ITUNESCLOUD_FWD_CLASS(ICAuthServiceClientTokenProviderDebugConfiguration)
ITUNESCLOUD_FWD_CLASS(ICAuthorizeMachineRequest)
ITUNESCLOUD_FWD_CLASS(ICAuthorizeMachineResponse)
ITUNESCLOUD_FWD_CLASS(ICBGTaskScheduler)
ITUNESCLOUD_FWD_CLASS(ICBook)
ITUNESCLOUD_FWD_CLASS(ICClientInfo)
ITUNESCLOUD_FWD_CLASS(ICCloudAddReferral)
ITUNESCLOUD_FWD_CLASS(ICCloudAvailabilityController)
ITUNESCLOUD_FWD_CLASS(ICCloudClient)
ITUNESCLOUD_FWD_CLASS(ICCloudClientAvailabilityService)
ITUNESCLOUD_FWD_CLASS(ICCloudClientCollaborationEditParams)
ITUNESCLOUD_FWD_CLASS(ICCloudContentTasteRequestListener)
ITUNESCLOUD_FWD_CLASS(ICCloudItemIDList)
ITUNESCLOUD_FWD_CLASS(ICCloudServiceStatusMonitor)
ITUNESCLOUD_FWD_CLASS(ICCloudServiceStatusRemoteMonitoring)
ITUNESCLOUD_FWD_CLASS(ICConnectionConfiguration)
ITUNESCLOUD_FWD_CLASS(ICContentKeyNonceResponse)
ITUNESCLOUD_FWD_CLASS(ICContentKeySession)
ITUNESCLOUD_FWD_CLASS(ICContentKeyStoreEntry)
ITUNESCLOUD_FWD_CLASS(ICDefaults)
ITUNESCLOUD_FWD_CLASS(ICDelegateAccountStore)
ITUNESCLOUD_FWD_CLASS(ICDelegateAccountStoreOptions)
ITUNESCLOUD_FWD_CLASS(ICDelegateAccountStoreReader)
ITUNESCLOUD_FWD_CLASS(ICDelegateAccountStoreSQLWriter)
ITUNESCLOUD_FWD_CLASS(ICDelegateAccountStoreSchema)
ITUNESCLOUD_FWD_CLASS(ICDelegateAccountStoreServiceListener)
ITUNESCLOUD_FWD_CLASS(ICDelegateToken)
ITUNESCLOUD_FWD_CLASS(ICDelegationConsumerService)
ITUNESCLOUD_FWD_CLASS(ICDelegationConsumerServiceRequest)
ITUNESCLOUD_FWD_CLASS(ICDelegationProviderService)
ITUNESCLOUD_FWD_CLASS(ICDelegationProviderServiceAssertion)
ITUNESCLOUD_FWD_CLASS(ICDeveloperTokenDefaultProvider)
ITUNESCLOUD_FWD_CLASS(ICDeviceInfo)
ITUNESCLOUD_FWD_CLASS(ICDeviceSetupStatusMonitor)
ITUNESCLOUD_FWD_CLASS(ICDispatchOnce)
ITUNESCLOUD_FWD_CLASS(ICEnvironmentMonitor)
ITUNESCLOUD_FWD_CLASS(ICFileContentKeyStore)
ITUNESCLOUD_FWD_CLASS(ICHTTPArchive)
ITUNESCLOUD_FWD_CLASS(ICHTTPCookieStore)
ITUNESCLOUD_FWD_CLASS(ICHomeManager)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageEntry)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageEventEntry)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageManager)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageMetadataEntry)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageStore)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageUserNotificationCoordinator)
ITUNESCLOUD_FWD_CLASS(ICJSSign)
ITUNESCLOUD_FWD_CLASS(ICJSSignConfiguration)
ITUNESCLOUD_FWD_CLASS(ICKeyedSharedInstanceManager)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceBulkClientTokenResponse)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceClientTokenIdentifier)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceClientTokenProvider)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceClientTokenResponse)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceClientTokenResult)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceClientTokenStatus)
ITUNESCLOUD_FWD_CLASS(ICLightweightMusicSubscriptionStatus)
ITUNESCLOUD_FWD_CLASS(ICLightweightMusicSubscriptionStatusResponse)
ITUNESCLOUD_FWD_CLASS(ICLiveLink)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkCustomEvent)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkEvent)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkIdentity)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkPlaybackEvent)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEvent)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventContentAdded)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventContentPlayedNow)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventContentRemoved)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventContentReordered)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventContentReplaced)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventContentUpdatedMessage)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkQueueEventPlaybackModeChanged)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkReactionEvent)
ITUNESCLOUD_FWD_CLASS(ICLiveLinkSessionEvent)
ITUNESCLOUD_FWD_CLASS(ICLocalStoreAccountProperties)
ITUNESCLOUD_FWD_CLASS(ICMediaAPIURLMapping)
ITUNESCLOUD_FWD_CLASS(ICMediaAPIURLMappingProvider)
ITUNESCLOUD_FWD_CLASS(ICMediaAPIURLMappingSet)
ITUNESCLOUD_FWD_CLASS(ICMediaRedownloadResponse)
ITUNESCLOUD_FWD_CLASS(ICMediaUserState)
ITUNESCLOUD_FWD_CLASS(ICMediaUserStateCenter)
ITUNESCLOUD_FWD_CLASS(ICMemoryContentKeyStore)
ITUNESCLOUD_FWD_CLASS(ICMonitoredAccountStore)
ITUNESCLOUD_FWD_CLASS(ICMusicAccountNotificationsSettingsManager)
ITUNESCLOUD_FWD_CLASS(ICMusicAccountNotificationsSettingsResponse)
ITUNESCLOUD_FWD_CLASS(ICMusicAccountNotificationsSettingsSwitch)
ITUNESCLOUD_FWD_CLASS(ICMusicKitTokensResponse)
ITUNESCLOUD_FWD_CLASS(ICMusicLibraryAuthToken)
ITUNESCLOUD_FWD_CLASS(ICMusicLibraryAuthTokenStatus)
ITUNESCLOUD_FWD_CLASS(ICMusicRestoreRequestParameters)
ITUNESCLOUD_FWD_CLASS(ICMusicSocialProfile)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionAccountlessPlaybackRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionFairPlayController)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionFairPlayKeyStatus)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionLeaseController)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionLeasePlaybackRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionLeaseSession)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionLeaseStatus)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionPlaybackResponse)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionPlaybackResponseItem)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatus)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusCache)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusController)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusMonitor)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusRemoteRequesting)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusResponse)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusTerms)
ITUNESCLOUD_FWD_CLASS(ICMusicUserProfile)
ITUNESCLOUD_FWD_CLASS(ICMusicUserState)
ITUNESCLOUD_FWD_CLASS(ICMusicUserStateCookies)
ITUNESCLOUD_FWD_CLASS(ICNanoPairedDeviceStatusMonitor)
ITUNESCLOUD_FWD_CLASS(ICNetworkConstraints)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityAudioQualityProperties)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityCenter)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityEnqueuerProperties)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityEvent)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityEventContainerIDs)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityEventItemIDs)
ITUNESCLOUD_FWD_CLASS(ICPlayActivityTable)
ITUNESCLOUD_FWD_CLASS(ICPlayInfoResponse)
ITUNESCLOUD_FWD_CLASS(ICPlaybackPositionClient)
ITUNESCLOUD_FWD_CLASS(ICPlaybackPositionEntity)
ITUNESCLOUD_FWD_CLASS(ICPrivacyInfo)
ITUNESCLOUD_FWD_CLASS(ICPushNotificationMessage)
ITUNESCLOUD_FWD_CLASS(ICPushNotificationsResponse)
ITUNESCLOUD_FWD_CLASS(ICRadioContentReference)
ITUNESCLOUD_FWD_CLASS(ICRadioFetchMetadataRequest)
ITUNESCLOUD_FWD_CLASS(ICRadioGetTracksRequest)
ITUNESCLOUD_FWD_CLASS(ICRadioResponse)
ITUNESCLOUD_FWD_CLASS(ICRadioStationMetadata)
ITUNESCLOUD_FWD_CLASS(ICRadioStationProviderResource)
ITUNESCLOUD_FWD_CLASS(ICRadioStationTrack)
ITUNESCLOUD_FWD_CLASS(ICRemoteRequestOperationExecuting)
ITUNESCLOUD_FWD_CLASS(ICRemoteRequestOperationExecutionContext)
ITUNESCLOUD_FWD_CLASS(ICRemoteRequestOperationExecutionResponse)
ITUNESCLOUD_FWD_CLASS(ICRequestContext)
ITUNESCLOUD_FWD_CLASS(ICSAPSession)
ITUNESCLOUD_FWD_CLASS(ICSecureKeyDeliveryRequest)
ITUNESCLOUD_FWD_CLASS(ICSecureKeyDeliveryResponse)
ITUNESCLOUD_FWD_CLASS(ICSecurityInfo)
ITUNESCLOUD_FWD_CLASS(ICSharedListeningContainer)
ITUNESCLOUD_FWD_CLASS(ICSharedListeningItem)
ITUNESCLOUD_FWD_CLASS(ICSharedListeningQueue)
ITUNESCLOUD_FWD_CLASS(ICSharedTracklistPosition)
ITUNESCLOUD_FWD_CLASS(ICStorageManager)
ITUNESCLOUD_FWD_CLASS(ICStoreArtworkGradientInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreArtworkInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreArtworkSizeInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreDialogResponse)
ITUNESCLOUD_FWD_CLASS(ICStoreDialogResponseButton)
ITUNESCLOUD_FWD_CLASS(ICStoreDialogResponseButtonAction)
ITUNESCLOUD_FWD_CLASS(ICStoreDialogResponseHandler)
ITUNESCLOUD_FWD_CLASS(ICStoreDialogResponseHandlerConfiguration)
ITUNESCLOUD_FWD_CLASS(ICStoreFileAssetFairPlayInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreFileAssetInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreFinanceItemMetadata)
ITUNESCLOUD_FWD_CLASS(ICStoreHLSAssetInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreMediaResponseItem)
ITUNESCLOUD_FWD_CLASS(ICStorePlatformMetadata)
ITUNESCLOUD_FWD_CLASS(ICStorePlatformOffer)
ITUNESCLOUD_FWD_CLASS(ICStorePlatformOfferAsset)
ITUNESCLOUD_FWD_CLASS(ICStorePlatformRequest)
ITUNESCLOUD_FWD_CLASS(ICStorePlatformResponse)
ITUNESCLOUD_FWD_CLASS(ICStoreRadioStreamAssetInfo)
ITUNESCLOUD_FWD_CLASS(ICStoreURLRequestBuilderProperties)
ITUNESCLOUD_FWD_CLASS(ICStoreVideoArtworkInfo)
ITUNESCLOUD_FWD_CLASS(ICSuzeLeaseSession)
ITUNESCLOUD_FWD_CLASS(ICSuzeLeaseSessionConfiguration)
ITUNESCLOUD_FWD_CLASS(ICTVUserState)
ITUNESCLOUD_FWD_CLASS(ICURLAggregatedPerformanceMetrics)
ITUNESCLOUD_FWD_CLASS(ICURLBag)
ITUNESCLOUD_FWD_CLASS(ICURLBagEnhancedAudioConfiguration)
ITUNESCLOUD_FWD_CLASS(ICURLBagLibraryDAAPConfiguration)
ITUNESCLOUD_FWD_CLASS(ICURLBagMescalConfiguration)
ITUNESCLOUD_FWD_CLASS(ICURLBagMonitor)
ITUNESCLOUD_FWD_CLASS(ICURLBagProvider)
ITUNESCLOUD_FWD_CLASS(ICURLBagRadioConfiguration)
ITUNESCLOUD_FWD_CLASS(ICURLPerformanceMetrics)
ITUNESCLOUD_FWD_CLASS(ICURLRequest)
ITUNESCLOUD_FWD_CLASS(ICURLResponse)
ITUNESCLOUD_FWD_CLASS(ICURLResponseAuthenticationProvider)
ITUNESCLOUD_FWD_CLASS(ICURLResponseHandler)
ITUNESCLOUD_FWD_CLASS(ICURLSession)
ITUNESCLOUD_FWD_CLASS(ICURLSessionManager)
ITUNESCLOUD_FWD_CLASS(ICUnfairLock)
ITUNESCLOUD_FWD_CLASS(ICUserAuthenticationValidationRequest)
ITUNESCLOUD_FWD_CLASS(ICUserCredentialProvider)
ITUNESCLOUD_FWD_CLASS(ICUserCredentialRequest)
ITUNESCLOUD_FWD_CLASS(ICUserCredentialResponse)
ITUNESCLOUD_FWD_CLASS(ICUserIdentity)
ITUNESCLOUD_FWD_CLASS(ICUserIdentityContext)
ITUNESCLOUD_FWD_CLASS(ICUserIdentityProperties)
ITUNESCLOUD_FWD_CLASS(ICUserIdentityStore)
ITUNESCLOUD_FWD_CLASS(ICUserIdentityStoreACAccountBackend)
ITUNESCLOUD_FWD_CLASS(ICUserIdentityStoreTestingBackend)
ITUNESCLOUD_FWD_CLASS(ICUserNotificationBuilder)
ITUNESCLOUD_FWD_CLASS(ICUserNotificationManager)
ITUNESCLOUD_FWD_CLASS(ICUserVerificationContext)
ITUNESCLOUD_FWD_CLASS(ICUserVerificationRequest)
ITUNESCLOUD_FWD_CLASS(ICValueHistory)
ITUNESCLOUD_FWD_CLASS(ICWiFiManager)
ITUNESCLOUD_FWD_CLASS(ICAVAssetDownloadURLSession)
ITUNESCLOUD_FWD_CLASS(ICAsyncOperation)
ITUNESCLOUD_FWD_CLASS(ICIAMApplicationBadge)
ITUNESCLOUD_FWD_CLASS(ICIAMApplicationMessage)
ITUNESCLOUD_FWD_CLASS(ICIAMApplicationMessageSyncCommand)
ITUNESCLOUD_FWD_CLASS(ICIAMApplicationMessageSyncResponse)
ITUNESCLOUD_FWD_CLASS(ICIAMImage)
ITUNESCLOUD_FWD_CLASS(ICIAMImpressionNode)
ITUNESCLOUD_FWD_CLASS(ICIAMLocalNotification)
ITUNESCLOUD_FWD_CLASS(ICIAMLogEventRequest)
ITUNESCLOUD_FWD_CLASS(ICIAMLogEventResponse)
ITUNESCLOUD_FWD_CLASS(ICIAMMessageAction)
ITUNESCLOUD_FWD_CLASS(ICIAMMessageContent)
ITUNESCLOUD_FWD_CLASS(ICIAMMessagePresentationTrigger)
ITUNESCLOUD_FWD_CLASS(ICIAMMessageRule)
ITUNESCLOUD_FWD_CLASS(ICIAMMetricEvent)
ITUNESCLOUD_FWD_CLASS(ICIAMParameter)
ITUNESCLOUD_FWD_CLASS(ICIAMSerialCheckRequest)
ITUNESCLOUD_FWD_CLASS(ICIAMSerialCheckResponse)
ITUNESCLOUD_FWD_CLASS(ICIAMSynchronizeMessagesRequest)
ITUNESCLOUD_FWD_CLASS(ICIAMSynchronizeMessagesResponse)
ITUNESCLOUD_FWD_CLASS(ICIAMTriggerCondition)
ITUNESCLOUD_FWD_CLASS(ICMusicKitURLRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicKitURLResponse)
ITUNESCLOUD_FWD_CLASS(ICMutableClientInfo)
ITUNESCLOUD_FWD_CLASS(ICMutableLocalStoreAccountProperties)
ITUNESCLOUD_FWD_CLASS(ICMutableNetworkConstraints)
ITUNESCLOUD_FWD_CLASS(ICMutablePlayActivityAudioQualityProperties)
ITUNESCLOUD_FWD_CLASS(ICMutablePlayActivityEnqueuerProperties)
ITUNESCLOUD_FWD_CLASS(ICMutablePlayActivityEvent)
ITUNESCLOUD_FWD_CLASS(ICMutablePlayActivityEventContainerIDs)
ITUNESCLOUD_FWD_CLASS(ICMutablePlayActivityEventItemIDs)
ITUNESCLOUD_FWD_CLASS(ICMutableUserIdentityProperties)
ITUNESCLOUD_FWD_CLASS(ICRadioFetchMetadataResponse)
ITUNESCLOUD_FWD_CLASS(ICRadioGetTracksResponse)
ITUNESCLOUD_FWD_CLASS(ICRadioLibraryAlbumContentReference)
ITUNESCLOUD_FWD_CLASS(ICRadioLibraryArtistContentReference)
ITUNESCLOUD_FWD_CLASS(ICRadioLibraryTrackContentReference)
ITUNESCLOUD_FWD_CLASS(ICRadioStoreContentReference)
ITUNESCLOUD_FWD_CLASS(ICStoreRequestContext)
ITUNESCLOUD_FWD_CLASS(ICStoreURLRequest)
ITUNESCLOUD_FWD_CLASS(ICStoreURLResponseAuthenticationProvider)
ITUNESCLOUD_FWD_CLASS(ICStoreURLResponseHandler)
ITUNESCLOUD_FWD_CLASS(ICAsyncBlockOperation)
ITUNESCLOUD_FWD_CLASS(ICMusicKitRequestContext)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionStatusRequestOperation)
ITUNESCLOUD_FWD_CLASS(ICRadioTrackInfoContentReference)
ITUNESCLOUD_FWD_CLASS(ICRequestOperation)
ITUNESCLOUD_FWD_CLASS(ICStorePlatformRequestOperation)
ITUNESCLOUD_FWD_CLASS(ICUserVerificationOperation)
ITUNESCLOUD_FWD_CLASS(ICACAccountVerificationOperation)
ITUNESCLOUD_FWD_CLASS(ICAddToWishListRequest)
ITUNESCLOUD_FWD_CLASS(ICBuyProductRequest)
ITUNESCLOUD_FWD_CLASS(ICContentKeyNonceRequest)
ITUNESCLOUD_FWD_CLASS(ICInAppMessageSyncRequest)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceBulkClientTokenRequest)
ITUNESCLOUD_FWD_CLASS(ICLibraryAuthServiceClientTokenRequest)
ITUNESCLOUD_FWD_CLASS(ICLightweightMusicSubscriptionStatusRequest)
ITUNESCLOUD_FWD_CLASS(ICMediaAssetDownloadRequest)
ITUNESCLOUD_FWD_CLASS(ICMediaRedownloadRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicAccountNotificationsSettingsRequestOperation)
ITUNESCLOUD_FWD_CLASS(ICMusicRestoreRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicSubscriptionRecommendationsRequest)
ITUNESCLOUD_FWD_CLASS(ICPlayInfoRequest)
ITUNESCLOUD_FWD_CLASS(ICPushNotificationsDisableTypesRequest)
ITUNESCLOUD_FWD_CLASS(ICPushNotificationsEnableTypesRequest)
ITUNESCLOUD_FWD_CLASS(ICPushNotificationsRegisterAPNSTokenRequest)
ITUNESCLOUD_FWD_CLASS(ICRemoteRequestOperation)
ITUNESCLOUD_FWD_CLASS(ICRemoveMediaDRMOperation)
ITUNESCLOUD_FWD_CLASS(ICSagaGetAccountStatusRequest)
ITUNESCLOUD_FWD_CLASS(ICSetParentalControlRequestOperation)
ITUNESCLOUD_FWD_CLASS(ICSiriAddToAccousticHistoryRequest)
ITUNESCLOUD_FWD_CLASS(ICSongDownloadDoneRequest)
ITUNESCLOUD_FWD_CLASS(ICUpdateAutomaticDownloadMediaKindsRequest)
ITUNESCLOUD_FWD_CLASS(ICDeveloperTokenFetchRequest)
ITUNESCLOUD_FWD_CLASS(ICMatchRedownloadRequest)
ITUNESCLOUD_FWD_CLASS(ICMusicUserTokenFetchRequest)
ITUNESCLOUD_FWD_CLASS(ICPurchaseRedownloadRequest)
ITUNESCLOUD_FWD_CLASS(ICSubscriptionRedownloadRequest)

#undef ITUNESCLOUD_FWD_CLASS
