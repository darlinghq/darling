/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef ITUNESCLOUD_H
#define ITUNESCLOUD_H

#import <Foundation/Foundation.h>
#import <ProtocolBuffer/PBCodable.h>
#import <ProtocolBuffer/PBRequest.h>

#ifndef ITUNESCLOUD_EXPORT
#define ITUNESCLOUD_EXPORT __attribute__((visibility("default")))
#endif

ITUNESCLOUD_EXPORT extern NSString * const ICActiveUserIdentityDidChangeNotification;

ITUNESCLOUD_EXPORT @interface ICADIProvisionSession : NSObject @end
ITUNESCLOUD_EXPORT @interface ICADIUtilities : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAMSBagAdapter : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAddToWishListResponse : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAgeVerificationManager : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAgeVerificationState : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAgeVerifier : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAuthServiceClientTokenProviderDebugConfiguration : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAuthorizeMachineRequest : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAuthorizeMachineResponse : NSObject @end
ITUNESCLOUD_EXPORT @interface ICBGTaskScheduler : NSObject @end
ITUNESCLOUD_EXPORT @interface ICBook : NSObject @end
ITUNESCLOUD_EXPORT @interface ICClientInfo : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudAddReferral : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudAvailabilityController : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudClient : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudClientAvailabilityService : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudClientCollaborationEditParams : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudContentTasteRequestListener : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudItemIDList : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudServiceStatusMonitor : NSObject @end
ITUNESCLOUD_EXPORT @interface ICCloudServiceStatusRemoteMonitoring : NSObject @end
ITUNESCLOUD_EXPORT @interface ICConnectionConfiguration : NSObject @end
ITUNESCLOUD_EXPORT @interface ICContentKeyNonceResponse : NSObject @end
ITUNESCLOUD_EXPORT @interface ICContentKeySession : NSObject @end
ITUNESCLOUD_EXPORT @interface ICContentKeyStoreEntry : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDefaults : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateAccountStore : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateAccountStoreOptions : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateAccountStoreReader : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateAccountStoreSQLWriter : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateAccountStoreSchema : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateAccountStoreServiceListener : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegateToken : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegationConsumerService : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegationConsumerServiceRequest : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegationProviderService : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDelegationProviderServiceAssertion : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDeveloperTokenDefaultProvider : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDeviceInfo : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDeviceSetupStatusMonitor : NSObject @end
ITUNESCLOUD_EXPORT @interface ICDispatchOnce : NSObject @end
ITUNESCLOUD_EXPORT @interface ICEnvironmentMonitor : NSObject @end
ITUNESCLOUD_EXPORT @interface ICFileContentKeyStore : NSObject @end
ITUNESCLOUD_EXPORT @interface ICHTTPArchive : NSObject @end
ITUNESCLOUD_EXPORT @interface ICHTTPCookieStore : NSObject @end
ITUNESCLOUD_EXPORT @interface ICHomeManager : NSObject @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageEntry : NSObject @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageEventEntry : NSObject @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageManager : NSObject @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageMetadataEntry : NSObject @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageStore : NSObject @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageUserNotificationCoordinator : NSObject @end
ITUNESCLOUD_EXPORT @interface ICJSSign : NSObject @end
ITUNESCLOUD_EXPORT @interface ICJSSignConfiguration : NSObject @end
ITUNESCLOUD_EXPORT @interface ICKeyedSharedInstanceManager : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceBulkClientTokenResponse : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceClientTokenIdentifier : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceClientTokenProvider : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceClientTokenResponse : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceClientTokenResult : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceClientTokenStatus : NSObject @end
ITUNESCLOUD_EXPORT @interface ICLightweightMusicSubscriptionStatus : NSObject @end
ITUNESCLOUD_EXPORT @interface ICURLSession : NSObject @end
ITUNESCLOUD_EXPORT @interface ICAVAssetDownloadURLSession : ICURLSession @end
ITUNESCLOUD_EXPORT @interface ICAsyncOperation : NSOperation @end
ITUNESCLOUD_EXPORT @interface ICIAMApplicationBadge : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMApplicationMessage : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMApplicationMessageSyncCommand : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMApplicationMessageSyncResponse : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMImage : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMImpressionNode : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMLocalNotification : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMLogEventRequest : PBRequest @end
ITUNESCLOUD_EXPORT @interface ICIAMLogEventResponse : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMMessageAction : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMMessageContent : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMMessagePresentationTrigger : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMMessageRule : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMMetricEvent : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMParameter : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMSerialCheckRequest : PBRequest @end
ITUNESCLOUD_EXPORT @interface ICIAMSerialCheckResponse : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMSynchronizeMessagesRequest : PBRequest @end
ITUNESCLOUD_EXPORT @interface ICIAMSynchronizeMessagesResponse : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICIAMTriggerCondition : PBCodable @end
ITUNESCLOUD_EXPORT @interface ICAsyncBlockOperation : ICAsyncOperation @end
ITUNESCLOUD_EXPORT @interface ICRequestOperation : ICAsyncOperation @end
ITUNESCLOUD_EXPORT @interface ICUserVerificationOperation : ICAsyncOperation @end
ITUNESCLOUD_EXPORT @interface ICACAccountVerificationOperation : ICUserVerificationOperation @end
ITUNESCLOUD_EXPORT @interface ICAddToWishListRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICBuyProductRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICContentKeyNonceRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICInAppMessageSyncRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceBulkClientTokenRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICLibraryAuthServiceClientTokenRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICLightweightMusicSubscriptionStatusRequest : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICRemoteRequestOperation : ICRequestOperation @end
ITUNESCLOUD_EXPORT @interface ICDeveloperTokenFetchRequest : ICRemoteRequestOperation @end

#endif
