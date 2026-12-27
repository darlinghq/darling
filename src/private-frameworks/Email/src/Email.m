/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Email/Email.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Email.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void EmailForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EMAIL_FWD_CLASS(Cls) \
	EMAIL_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailForwardInvocation(self, inv); } \
	@end

EMAIL_FWD_CLASS(EMAccountAuthentication)
EMAIL_FWD_CLASS(EMActivity)
EMAIL_FWD_CLASS(EMActivityRegistry)
EMAIL_FWD_CLASS(EMActivityStateObserver)
EMAIL_FWD_CLASS(EMAddressMetadata)
EMAIL_FWD_CLASS(EMAttachmentData)
EMAIL_FWD_CLASS(EMBiomeEvent)
EMAIL_FWD_CLASS(EMBiomeMessage)
EMAIL_FWD_CLASS(EMBiomeStreamDirectory)
EMAIL_FWD_CLASS(EMBlockedSenderManager)
EMAIL_FWD_CLASS(EMBusinessExternalID)
EMAIL_FWD_CLASS(EMCSLoggingAdditions)
EMAIL_FWD_CLASS(EMCachingContactStore)
EMAIL_FWD_CLASS(EMCategorizationSyncManager)
EMAIL_FWD_CLASS(EMCategory)
EMAIL_FWD_CLASS(EMCertificateTrustInformation)
EMAIL_FWD_CLASS(EMClientState)
EMAIL_FWD_CLASS(EMContentRepresentation)
EMAIL_FWD_CLASS(EMContentRequestOptions)
EMAIL_FWD_CLASS(EMCoreAnalyticsCollector)
EMAIL_FWD_CLASS(EMCoreAnalyticsEvent)
EMAIL_FWD_CLASS(EMDaemonBooster)
EMAIL_FWD_CLASS(EMDaemonInterface)
EMAIL_FWD_CLASS(EMDaemonInterfaceRequest)
EMAIL_FWD_CLASS(EMDiagnosticInfoGatherer)
EMAIL_FWD_CLASS(EMDiagnosticsHelper)
EMAIL_FWD_CLASS(EMFetchController)
EMAIL_FWD_CLASS(EMFocus)
EMAIL_FWD_CLASS(EMFocusController)
EMAIL_FWD_CLASS(EMFollowUp)
EMAIL_FWD_CLASS(EMForceBlankCellsController)
EMAIL_FWD_CLASS(EMGeneratedSummary)
EMAIL_FWD_CLASS(EMGroupedSenderCollectionItemID)
EMAIL_FWD_CLASS(EMHideMyEmail)
EMAIL_FWD_CLASS(EMInstantAnswer)
EMAIL_FWD_CLASS(EMInstantAnswerFlight)
EMAIL_FWD_CLASS(EMInstantAnswerHotel)
EMAIL_FWD_CLASS(EMInteractionLogger)
EMAIL_FWD_CLASS(EMInternalMessageID)
EMAIL_FWD_CLASS(EMInternalPreferences)
EMAIL_FWD_CLASS(EMListUnsubscribeCommand)
EMAIL_FWD_CLASS(EMListUnsubscribeDetector)
EMAIL_FWD_CLASS(EMListUnsubscribeMailtoValues)
EMAIL_FWD_CLASS(EMListUnsubscribeMessageGenerator)
EMAIL_FWD_CLASS(EMListUnsubscribePostValues)
EMAIL_FWD_CLASS(EMListUnsubscribeSuggestion)
EMAIL_FWD_CLASS(EMLocalSearchInfo)
EMAIL_FWD_CLASS(EMMailDropMetadata)
EMAIL_FWD_CLASS(EMMailDropParser)
EMAIL_FWD_CLASS(EMMailSearchQueryBiomeLogger)
EMAIL_FWD_CLASS(EMMailSearchUIBiomeLogger)
EMAIL_FWD_CLASS(EMMailSearchUIResultSectionBuilder)
EMAIL_FWD_CLASS(EMMailToURLComponents)
EMAIL_FWD_CLASS(EMMailboxCategoryCloudStorage)
EMAIL_FWD_CLASS(EMMailboxChangeAction)
EMAIL_FWD_CLASS(EMMailboxScope)
EMAIL_FWD_CLASS(EMMessageBodyParsingUtils)
EMAIL_FWD_CLASS(EMMessageChangeAction)
EMAIL_FWD_CLASS(EMMessageCollectionItemID)
EMAIL_FWD_CLASS(EMMessageContentCachedMetadata)
EMAIL_FWD_CLASS(EMMessageListItemChange)
EMAIL_FWD_CLASS(EMObject)
EMAIL_FWD_CLASS(EMObjectID)
EMAIL_FWD_CLASS(EMRepository)
EMAIL_FWD_CLASS(EMAccount)
EMAIL_FWD_CLASS(EMAccountRepository)
EMAIL_FWD_CLASS(EMActivityObjectID)
EMAIL_FWD_CLASS(EMCollectionItemIDStateCapturer)
EMAIL_FWD_CLASS(EMCreateMailboxChangeAction)
EMAIL_FWD_CLASS(EMDeleteMailboxChangeAction)
EMAIL_FWD_CLASS(EMGroupedSenderChange)
EMAIL_FWD_CLASS(EMGroupedSenderObjectID)
EMAIL_FWD_CLASS(EMHMERecipientCreationRequest)
EMAIL_FWD_CLASS(EMHMERecipientCreationResponse)
EMAIL_FWD_CLASS(EMIMAPSyncError)
EMAIL_FWD_CLASS(EMMailboxObjectID)
EMAIL_FWD_CLASS(EMMailboxRepository)
EMAIL_FWD_CLASS(EMMessageCategoryChangeAction)
EMAIL_FWD_CLASS(EMRepositoryObject)
EMAIL_FWD_CLASS(EMBaseMessageListItem)
EMAIL_FWD_CLASS(EMDeliveryAccount)
EMAIL_FWD_CLASS(EMMailbox)
EMAIL_FWD_CLASS(EMMessageCategoryFeedbackAction)
EMAIL_FWD_CLASS(EMGroupedSender)
EMAIL_FWD_CLASS(EMMessage)

#undef EMAIL_FWD_CLASS
