/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAIL_H
#define EMAIL_H

#import <Foundation/Foundation.h>
#import <AppleAccount/AARequest.h>
#import <AppleAccount/AAResponse.h>
#import <EmailFoundation/EmailFoundation.h>

#ifndef EMAIL_EXPORT
#define EMAIL_EXPORT __attribute__((visibility("default")))
#endif

EMAIL_EXPORT @interface EMAccountAuthentication : NSObject @end
EMAIL_EXPORT @interface EMActivity : NSObject @end
EMAIL_EXPORT @interface EMActivityRegistry : NSObject @end
EMAIL_EXPORT @interface EMActivityStateObserver : NSObject @end
EMAIL_EXPORT @interface EMAddressMetadata : NSObject @end
EMAIL_EXPORT @interface EMAttachmentData : NSObject @end
EMAIL_EXPORT @interface EMBiomeEvent : NSObject @end
EMAIL_EXPORT @interface EMBiomeMessage : NSObject @end
EMAIL_EXPORT @interface EMBiomeStreamDirectory : NSObject @end
EMAIL_EXPORT @interface EMBlockedSenderManager : NSObject @end
EMAIL_EXPORT @interface EMBusinessExternalID : NSObject @end
EMAIL_EXPORT @interface EMCSLoggingAdditions : NSObject @end
EMAIL_EXPORT @interface EMCachingContactStore : NSObject @end
EMAIL_EXPORT @interface EMCategorizationSyncManager : NSObject @end
EMAIL_EXPORT @interface EMCategory : NSObject @end
EMAIL_EXPORT @interface EMCertificateTrustInformation : NSObject @end
EMAIL_EXPORT @interface EMClientState : NSObject @end
EMAIL_EXPORT @interface EMContentRepresentation : NSObject @end
EMAIL_EXPORT @interface EMContentRequestOptions : NSObject @end
EMAIL_EXPORT @interface EMCoreAnalyticsCollector : NSObject @end
EMAIL_EXPORT @interface EMCoreAnalyticsEvent : NSObject @end
EMAIL_EXPORT @interface EMDaemonBooster : NSObject @end
EMAIL_EXPORT @interface EMDaemonInterface : NSObject @end
EMAIL_EXPORT @interface EMDaemonInterfaceRequest : NSObject @end
EMAIL_EXPORT @interface EMDiagnosticInfoGatherer : NSObject @end
EMAIL_EXPORT @interface EMDiagnosticsHelper : NSObject @end
EMAIL_EXPORT @interface EMFetchController : NSObject @end
EMAIL_EXPORT @interface EMFocus : NSObject @end
EMAIL_EXPORT @interface EMFocusController : NSObject @end
EMAIL_EXPORT @interface EMFollowUp : NSObject @end
EMAIL_EXPORT @interface EMForceBlankCellsController : NSObject @end
EMAIL_EXPORT @interface EMGeneratedSummary : NSObject @end
EMAIL_EXPORT @interface EMGroupedSenderCollectionItemID : NSObject @end
EMAIL_EXPORT @interface EMHideMyEmail : NSObject @end
EMAIL_EXPORT @interface EMInstantAnswer : NSObject @end
EMAIL_EXPORT @interface EMInstantAnswerFlight : NSObject @end
EMAIL_EXPORT @interface EMInstantAnswerHotel : NSObject @end
EMAIL_EXPORT @interface EMInteractionLogger : NSObject @end
EMAIL_EXPORT @interface EMInternalMessageID : NSObject @end
EMAIL_EXPORT @interface EMInternalPreferences : NSObject @end
EMAIL_EXPORT @interface EMListUnsubscribeCommand : NSObject @end
EMAIL_EXPORT @interface EMListUnsubscribeDetector : NSObject @end
EMAIL_EXPORT @interface EMListUnsubscribeMailtoValues : NSObject @end
EMAIL_EXPORT @interface EMListUnsubscribeMessageGenerator : NSObject @end
EMAIL_EXPORT @interface EMListUnsubscribePostValues : NSObject @end
EMAIL_EXPORT @interface EMListUnsubscribeSuggestion : NSObject @end
EMAIL_EXPORT @interface EMLocalSearchInfo : NSObject @end
EMAIL_EXPORT @interface EMMailDropMetadata : NSObject @end
EMAIL_EXPORT @interface EMMailDropParser : NSObject @end
EMAIL_EXPORT @interface EMMailSearchQueryBiomeLogger : NSObject @end
EMAIL_EXPORT @interface EMMailSearchUIBiomeLogger : NSObject @end
EMAIL_EXPORT @interface EMMailSearchUIResultSectionBuilder : NSObject @end
EMAIL_EXPORT @interface EMMailToURLComponents : NSObject @end
EMAIL_EXPORT @interface EMMailboxCategoryCloudStorage : NSObject @end
EMAIL_EXPORT @interface EMMailboxChangeAction : NSObject @end
EMAIL_EXPORT @interface EMMailboxScope : NSObject @end
EMAIL_EXPORT @interface EMMessageBodyParsingUtils : NSObject @end
EMAIL_EXPORT @interface EMMessageChangeAction : NSObject @end
EMAIL_EXPORT @interface EMMessageCollectionItemID : NSObject @end
EMAIL_EXPORT @interface EMMessageContentCachedMetadata : NSObject @end
EMAIL_EXPORT @interface EMMessageListItemChange : NSObject @end
EMAIL_EXPORT @interface EMObject : NSObject @end
EMAIL_EXPORT @interface EMObjectID : NSObject @end
EMAIL_EXPORT @interface EMRepository : NSObject @end
EMAIL_EXPORT @interface EMAccount : EMObject @end
EMAIL_EXPORT @interface EMAccountRepository : EMRepository @end
EMAIL_EXPORT @interface EMActivityObjectID : EMObjectID @end
EMAIL_EXPORT @interface EMCollectionItemIDStateCapturer : EFListStateCapturer @end
EMAIL_EXPORT @interface EMCreateMailboxChangeAction : EMMailboxChangeAction @end
EMAIL_EXPORT @interface EMDeleteMailboxChangeAction : EMMailboxChangeAction @end
EMAIL_EXPORT @interface EMGroupedSenderChange : EMMessageListItemChange @end
EMAIL_EXPORT @interface EMGroupedSenderObjectID : EMObjectID @end
EMAIL_EXPORT @interface EMHMERecipientCreationRequest : AARequest @end
EMAIL_EXPORT @interface EMHMERecipientCreationResponse : AAResponse @end
EMAIL_EXPORT @interface EMIMAPSyncError : NSError @end
EMAIL_EXPORT @interface EMMailboxObjectID : EMObjectID @end
EMAIL_EXPORT @interface EMMailboxRepository : EMRepository @end
EMAIL_EXPORT @interface EMMessageCategoryChangeAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMRepositoryObject : EMObject @end
EMAIL_EXPORT @interface EMBaseMessageListItem : EMRepositoryObject @end
EMAIL_EXPORT @interface EMDeliveryAccount : EMAccount @end
EMAIL_EXPORT @interface EMMailbox : EMRepositoryObject @end
EMAIL_EXPORT @interface EMMessageCategoryFeedbackAction : EMMessageCategoryChangeAction @end
EMAIL_EXPORT @interface EMGroupedSender : EMBaseMessageListItem @end
EMAIL_EXPORT @interface EMMessage : EMBaseMessageListItem @end

#endif
