// CFLAGS: -Isrc/private-frameworks/Email/include -Isrc/private-frameworks/EmailFoundation/include -Isrc/private-frameworks/AppleAccount/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework Email -framework AppleAccount -framework EmailFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for Email.framework (MRC). */

#if !defined(__LP64__)
#error "email.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <Email/Email.h>
#include <dlfcn.h>
#include <mach-o/getsect.h>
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
#error "email.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/Email.framework/Versions/A/Email";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_EMAccountSchemeDataAccess", "_EMAccountSchemeEWS", "_EMAccountSchemeIMAP", "_EMAccountSchemeLocal", "_EMAccountSchemePOP",
	"_EMAccountsChangedNotification", "_EMAccountsChangedNotificationAccountsKey", "_EMActivityFetchStateKey", "_EMActivityKindFetch",
	"_EMActivityLastSuccessfulUpdateKey", "_EMActivityMailboxObjectIDKey", "_EMActivityUseIsIndeterminateForFetchStateKey", "_EMAppleMailForwardURLScheme",
	"_EMAppleMailHandoffPayloadURLScheme", "_EMAppleMailReplyURLScheme", "_EMAppleMailShowVIPMessagesURLScheme", "_EMAppleMailShowVIPSettingsURLScheme",
	"_EMAppleMailURLScheme", "_EMAppleMailboxURLScheme", "_EMBIMIIncomingServerHighLevelDomainIsAllowlisted", "_EMBIMIIncomingServerIsAllowlisted",
	"_EMBIMIMailProviderDisplayNameForIncomingMailServer", "_EMBlackPearlIsFeatureEnabled", "_EMBlackPearlIsLanguageSupported",
	"_EMBlockedSenderManagerAddedBlockedSendersKey", "_EMBlockedSenderManagerBlockedListDidChangeNotification", "_EMBlockedSenderManagerBlockedSendersKey",
	"_EMBlockedSenderManagerIsBlockedSenderEnabledKey", "_EMBlockedSenderManagerRemovedBlockedSendersKey", "_EMBlockedSenderOptionsDidChangeNotification",
	"_EMCategoryFromSubtype", "_EMCategoryTypeFromString", "_EMContactStoreErrorDomain", "_EMContactStoreErrorKeyAddress",
	"_EMContentRepresentationNetworkTransportKey", "_EMContentRepresentationTypeEmailMessage", "_EMContentRepresentationTypeHTML",
	"_EMContentRepresentationTypePlainText", "_EMContentRepresentationTypeRaw", "_EMDaemonMailAppConfiguredNotification",
	"_EMDaemonServiceAvailabilityNotification", "_EMDaemonServiceName", "_EMDatabaseIDUndefined", "_EMDirectoryNameLostAndFound", "_EMDirectoryNameMail",
	"_EMDirectoryNameV1MailData", "_EMDirectoryNameVersionedMailData", "_EMErrorDomain", "_EMFeatureOverride", "_EMFetchTypeBackground",
	"_EMFetchTypeCompacting", "_EMFetchTypeForced", "_EMFetchTypeForcedAll", "_EMFetchTypeLaunch", "_EMFetchTypePowerNap", "_EMFetchTypePush",
	"_EMFetchTypeResume", "_EMFetchTypeScheduled", "_EMFetchTypeStandardMailbox", "_EMFetchTypeUserInitiatedMailbox",
	"_EMFetchTypeUserInitiatedUpdateMailboxList", "_EMFileNamePersistenceInfo", "_EMGenerativeModelsOnDemandSummarizationAvailabilityDidChange",
	"_EMGenerativeModelsSmartReplyAvailabilityDidChange", "_EMGenerativeModelsSummarizationAvailabilityDidChange", "_EMGroupedSenderGroupingDescription",
	"_EMGroupedSenderKeyPathUnseenCount", "_EMHeaderTagHMEAddress", "_EMHeaderTagHMEForwardingAddress", "_EMHeaderTagHMESenderAddress",
	"_EMHeaderTagIsHMEReply", "_EMHideMyEmailErrorDomain", "_EMHideMyEmailTwoFactorSystemPreferenceURL", "_EMHideMyEmailmacOSSystemPreferencesURL",
	"_EMInstantAnswersDefaultLimit", "_EMInvalidCount", "_EMIsGreymatterAvailable", "_EMIsGreymatterSupported", "_EMLogAttachments", "_EMLogBIMI",
	"_EMLogCategoryMessageLoading", "_EMLogCompose", "_EMLogMailDrop", "_EMLogSearch", "_EMLogSearchableIndexStatus", "_EMLogUtilities",
	"_EMMailAppBundleIdentifier", "_EMMailCleanupIsFeatureEnabled", "_EMMailDropAttachmentMarkupFormat", "_EMMailDropBannerClass",
	"_EMMailDropImageArchiveName", "_EMMailDropItemClass", "_EMMailDropMetadataClass", "_EMMailDropMetadataExpiration", "_EMMailDropMetadataFilename",
	"_EMMailDropMetadataSize", "_EMMailDropMetadataURL", "_EMMailDropThumbnailClass", "_EMMailToURLScheme", "_EMMailboxObjectIDURLSchemeEphemeral",
	"_EMMarkAsReadBehaviorExplanation", "_EMMessageIDURLScheme", "_EMMessageListAddedItemsExtraInfoKeySnippetHintsByObjectID",
	"_EMMessageListAddedItemsExtraInfoKeyUnreadMessageIDs", "_EMMessageListChangedItemsExtraInfoKeyChangesByObjectID",
	"_EMMessageListChangedItemsExtraInfoKeyInstantAnswer", "_EMMessageListChangedItemsExtraInfoKeyPrecachedItems", "_EMMessageListDefaultSectionIndex",
	"_EMMessageListExtraInfoKeyCollectionItemIDBySections", "_EMMessageListExtraInfoKeyLocalSearchInfo", "_EMMessageListItemKeyPathAttachmentCount",
	"_EMMessageListItemKeyPathAuthenticationState", "_EMMessageListItemKeyPathBccAddress", "_EMMessageListItemKeyPathBccDisplayName",
	"_EMMessageListItemKeyPathBrandIndicatorLocation", "_EMMessageListItemKeyPathBusinessID", "_EMMessageListItemKeyPathBusinessLogoID",
	"_EMMessageListItemKeyPathCCList", "_EMMessageListItemKeyPathCategoryHighImpact", "_EMMessageListItemKeyPathCategorySubtype",
	"_EMMessageListItemKeyPathCategoryType", "_EMMessageListItemKeyPathCcAddress", "_EMMessageListItemKeyPathCcDisplayName",
	"_EMMessageListItemKeyPathConversationID", "_EMMessageListItemKeyPathConversationNotificationLevel", "_EMMessageListItemKeyPathCount",
	"_EMMessageListItemKeyPathDate", "_EMMessageListItemKeyPathDisplayDate", "_EMMessageListItemKeyPathDisplayMessageItemID",
	"_EMMessageListItemKeyPathFlagColors", "_EMMessageListItemKeyPathFlags", "_EMMessageListItemKeyPathFollowUpEndDate",
	"_EMMessageListItemKeyPathFollowUpIsActive", "_EMMessageListItemKeyPathFollowUpStartDate", "_EMMessageListItemKeyPathGeneratedSummary",
	"_EMMessageListItemKeyPathGeneratedSummarySynopsis", "_EMMessageListItemKeyPathGeneratedSummaryTopLine",
	"_EMMessageListItemKeyPathGeneratedSummaryUrgent", "_EMMessageListItemKeyPathHasAttachments", "_EMMessageListItemKeyPathHasUnflagged",
	"_EMMessageListItemKeyPathIsBlocked", "_EMMessageListItemKeyPathIsCCMe", "_EMMessageListItemKeyPathIsToMe", "_EMMessageListItemKeyPathIsUrgent",
	"_EMMessageListItemKeyPathIsVIP", "_EMMessageListItemKeyPathMailboxAccountID", "_EMMessageListItemKeyPathMailboxObjectIDs",
	"_EMMessageListItemKeyPathMailboxObjectIDsURLAbsoluteString", "_EMMessageListItemKeyPathMailboxType", "_EMMessageListItemKeyPathMailboxes",
	"_EMMessageListItemKeyPathMessageColor", "_EMMessageListItemKeyPathMessageFlagColor", "_EMMessageListItemKeyPathMessageFlagFlagged",
	"_EMMessageListItemKeyPathMessageFlagRead", "_EMMessageListItemKeyPathMessageFlagTouchedByCleanup", "_EMMessageListItemKeyPathMessageSize",
	"_EMMessageListItemKeyPathPriority", "_EMMessageListItemKeyPathReadLaterDate", "_EMMessageListItemKeyPathReadLaterIsActive",
	"_EMMessageListItemKeyPathSearchBody", "_EMMessageListItemKeyPathSearchResultType", "_EMMessageListItemKeyPathSearchSubject",
	"_EMMessageListItemKeyPathSendLaterDate", "_EMMessageListItemKeyPathSenderAddress", "_EMMessageListItemKeyPathSenderDisplayName",
	"_EMMessageListItemKeyPathSenderList", "_EMMessageListItemKeyPathSpotlightQueryString", "_EMMessageListItemKeyPathSubject",
	"_EMMessageListItemKeyPathSummary", "_EMMessageListItemKeyPathToAddress", "_EMMessageListItemKeyPathToDisplayName", "_EMMessageListItemKeyPathToList",
	"_EMMessageListItemKeyPathUnsubscribeType", "_EMMessageListItemKeyPathUserQueryString", "_EMMessageListItemQueryOptionUpdateDisplayDate",
	"_EMMessageListQueryOptionPrecacheAndIncludeItemWithObjectIDInInitialBatch", "_EMMessageListQueryOptionPrecacheItemsInInitialBatchWithCount",
	"_EMMessageListQueryOptionSectionPredicates", "_EMMessageListQueryOptionShouldSectionItemsRemainInSection", "_EMMessageSnippetHintZoneAttachmentNames",
	"_EMMessageSnippetHintZoneAttachmentTypes", "_EMMessageSnippetHintZoneAuthor", "_EMMessageSnippetHintZoneAuthorEmailAddresses",
	"_EMMessageSnippetHintZoneEmailAddresses", "_EMMessageSnippetHintZoneOther", "_EMMessageSnippetHintZoneRecipientEmailAddresses",
	"_EMMessageSnippetHintZoneRecipients", "_EMMessageSnippetHintZoneSubject", "_EMMessageSnippetHintZoneTextContent",
	"_EMParsecInstantAnswersFlightArrivalActualTimeKey", "_EMParsecInstantAnswersFlightArrivalGateKey", "_EMParsecInstantAnswersFlightArrivalTerminalKey",
	"_EMParsecInstantAnswersFlightCarrierWebsiteKey", "_EMParsecInstantAnswersFlightDepartureActualTimeKey",
	"_EMParsecInstantAnswersFlightDepartureGateKey", "_EMParsecInstantAnswersFlightDepartureTerminalKey",
	"_EMParsecInstantAnswersFlightDivertedAirportKey", "_EMParsecInstantAnswersFlightStatusKey", "_EMPersistenceStatisticsKeyAttachmentsIndexed",
	"_EMPersistenceStatisticsKeyAttachmentsToIndex", "_EMPersistenceStatisticsKeyIndexPaused", "_EMPersistenceStatisticsKeyIndexableAttachments",
	"_EMPersistenceStatisticsKeyIndexableMessages", "_EMPersistenceStatisticsKeyIndexableRemoteAttachments",
	"_EMPersistenceStatisticsKeyIndexableRemoteMessages", "_EMPersistenceStatisticsKeyIndexingEnabledForBudgeted",
	"_EMPersistenceStatisticsKeyIndexingEnabledForFastPass", "_EMPersistenceStatisticsKeyIndexingEnabledForMaintenance",
	"_EMPersistenceStatisticsKeyMailboxesNeedingReconcilication", "_EMPersistenceStatisticsKeyMessageBodiesIndexed",
	"_EMPersistenceStatisticsKeyMessageData", "_EMPersistenceStatisticsKeyMessageDataDeleted", "_EMPersistenceStatisticsKeyMessages",
	"_EMPersistenceStatisticsKeyMessagesDeleted", "_EMPersistenceStatisticsKeyMessagesInLargestRemoteAccount",
	"_EMPersistenceStatisticsKeyMessagesIndexed", "_EMPersistenceStatisticsKeyMessagesMarkedAsJournaled", "_EMPersistenceStatisticsKeyMessagesToIndex",
	"_EMPersistenceStatisticsKeyMessagesToRedonate", "_EMPersistenceStatisticsKeyPercentIndexedLastMonth",
	"_EMPersistenceStatisticsKeyPercentIndexedLastTwoDays", "_EMPersistenceStatisticsKeyPercentUnindexedBodiesInFrecentMailboxes",
	"_EMPersistenceStatisticsKeyProtectedDataAvailable", "_EMPersistenceStatisticsKeyProtectedMessageData",
	"_EMPersistenceStatisticsKeyRemoteAttachmentsIndexed", "_EMPersistenceStatisticsKeyRemoteAttachmentsToIndex",
	"_EMPersistenceStatisticsKeyRemoteMessagesIndexed", "_EMPersistenceStatisticsKeyRemoteMessagesToIndex",
	"_EMPersistenceStatisticsKeyRemoteMessagesToRedonate", "_EMPredicateAccountKeyPathName", "_EMPredicateMailboxKeyPathAccount",
	"_EMPredicateMailboxKeyPathIsSmartMailbox", "_EMPredicateMailboxKeyPathIsTopLevelMailbox", "_EMPredicateMailboxKeyPathMailboxChildren",
	"_EMPredicateMailboxKeyPathName", "_EMPredicateMailboxKeyPathType", "_EMPredicateMessageKeyPathFrom", "_EMPredicateMessageKeyPathObjectID",
	"_EMPredicateMessageKeyPathSubject", "_EMPrivacyProxyIsDisabledForNetwork", "_EMPromptUserForBlockedSenderKey", "_EMRecodeDataToNetwork",
	"_EMResetFeatureOverrides", "_EMSetFeatureOverride", "_EMShortStringForCategory", "_EMShortStringFromCategoryType", "_EMShortStringFromSubtype",
	"_EMStringFromCategorizationState", "_EMStringFromCategoryType", "_EMStringFromSubtype", "_EMTopHitsQueryDefaultLimit",
	"_EMUbiquitouslyPersistedDictionaryKeyData", "_EMUbiquitouslyPersistedDictionaryKeyUpdatedAt", "_EMUbiquitouslyPersistedDictionaryKeyValue",
	"_EMUbiquitouslyPersistedDictionaryKeyVersion", "_EMUserDefaultAddFollowUpMailboxOnEnablement", "_EMUserDefaultAddLogoOriginBadges",
	"_EMUserDefaultAdditionalPointerInteractions", "_EMUserDefaultAdoptMessageSecurity", "_EMUserDefaultAlertOnBlankCell",
	"_EMUserDefaultAllInboxesEnabled", "_EMUserDefaultAllowBIMILogosInGroupedSenders", "_EMUserDefaultAllowFilterBySender", "_EMUserDefaultAlwaysBCCSelf",
	"_EMUserDefaultAlwaysVerifyServerProvidedRemoteContentLinks", "_EMUserDefaultBlackPearlMailboxLastOpenTime", "_EMUserDefaultBlankCellBlockRate",
	"_EMUserDefaultBlankCellMaximumBlockDuration", "_EMUserDefaultBlankCellMinimumBlockDuration", "_EMUserDefaultBlockedSenderAction",
	"_EMUserDefaultBlockedSenderEnabled", "_EMUserDefaultCategoriesEnabledByDefault", "_EMUserDefaultDeleteOrMoveMessageAction",
	"_EMUserDefaultDigestScrollsToNewest", "_EMUserDefaultDisableAddLinkPreviews", "_EMUserDefaultDisableAutomaticMessageSummarization",
	"_EMUserDefaultDisableCategorizationOnboardingAllMail", "_EMUserDefaultDisableCategorizationOnboardingPrimary",
	"_EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCount", "_EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCountV1",
	"_EMUserDefaultDisableCategorizationOnboardingPrimaryV1", "_EMUserDefaultDisableCategorizationOnboardingPromotions",
	"_EMUserDefaultDisableCategorizationOnboardingTransactions", "_EMUserDefaultDisableCategorizationOnboardingUpdates", "_EMUserDefaultDisableFollowUp",
	"_EMUserDefaultDisableGroupingInCommerceMailbox", "_EMUserDefaultDisableIndexing", "_EMUserDefaultDisableInitialMessageSelection",
	"_EMUserDefaultDisableQueryLogSubmission", "_EMUserDefaultDisableServerSideSearch", "_EMUserDefaultDisableSnapshotInvalidation",
	"_EMUserDefaultDisableStateRestoration", "_EMUserDefaultDynamicallyUpdateGeneratedSummaries", "_EMUserDefaultEncryptedMailMostSecure",
	"_EMUserDefaultFavoriteFlagColorMailbox", "_EMUserDefaultFilesMarkedPurgeable", "_EMUserDefaultFocusedAccountIdentifiers",
	"_EMUserDefaultForceAccountIsManaged", "_EMUserDefaultForceAdvertiseGCMCapability", "_EMUserDefaultForceAdvertiseSubjectEncryptionCapability",
	"_EMUserDefaultForceCollapsedSenderHeader", "_EMUserDefaultForceDisplayOfAllModernBanners", "_EMUserDefaultForceEncryptSubject",
	"_EMUserDefaultForceEncryptWithGCM", "_EMUserDefaultForceInMemoryThreading", "_EMUserDefaultForceMiniTip", "_EMUserDefaultForceStatus",
	"_EMUserDefaultGenerateFakeManualSummaries", "_EMUserDefaultGenerateFakeSummaries", "_EMUserDefaultHasCompletedAppleIntelligenceOnboarding",
	"_EMUserDefaultHideMaildIndexedResults", "_EMUserDefaultHideMessageListAvatar", "_EMUserDefaultHideSearchIndexerResults",
	"_EMUserDefaultIgnoreBIMIAllowlist", "_EMUserDefaultIncludeFakeInstantAnswer", "_EMUserDefaultIncludeSearchResultsFromJunkKey",
	"_EMUserDefaultIncludeSearchResultsFromTrashKey", "_EMUserDefaultIncorrectBusinessAddressMappingsReported",
	"_EMUserDefaultIndexStatusCollectAfterDate", "_EMUserDefaultIndexStatusMaxIndexedToTotalRatio", "_EMUserDefaultIndexStatusMinMessageToIndex",
	"_EMUserDefaultIndexingTurboMode", "_EMUserDefaultInteractionEventLogDebug", "_EMUserDefaultLastForegroundedTimestamp",
	"_EMUserDefaultLastMailAppLaunchTime", "_EMUserDefaultLinesOfPreviewKey", "_EMUserDefaultLoadRemoteContentKey", "_EMUserDefaultLogMassDeletion",
	"_EMUserDefaultLogMassDeletionAlertCancel", "_EMUserDefaultLogMassDeletionAlertOption", "_EMUserDefaultLogMassDeletionAll",
	"_EMUserDefaultLogMassDeletionGmailThreshold", "_EMUserDefaultLogMassDeletionInPersistence", "_EMUserDefaultLogRemoteContentLinksUnredacted",
	"_EMUserDefaultMarkAsReadBehavior", "_EMUserDefaultMessageConsideredUrgentHourLimit", "_EMUserDefaultMessageSecurityExtension",
	"_EMUserDefaultMutedThreadActionDidChangeNotification", "_EMUserDefaultMutedThreadActionKey", "_EMUserDefaultMutedThreadActionMarkAsRead",
	"_EMUserDefaultMutedThreadActionMoveToArchiveOrDelete", "_EMUserDefaultNotificationPostingDelayTime",
	"_EMUserDefaultOverrideAsGreymatterSupportedDevice", "_EMUserDefaultOverrideGreymatterAvailability", "_EMUserDefaultPreferBIMIOverBrandedMail",
	"_EMUserDefaultPreferredGroupedSenderGrouping", "_EMUserDefaultPreviousSuggestionsFollowUpFetchCompleted", "_EMUserDefaultPreviouslyViewedHighlights",
	"_EMUserDefaultProxyServerURL", "_EMUserDefaultRemindMeDebugDate", "_EMUserDefaultRemoteContentAlertDate",
	"_EMUserDefaultRemoteContentRequestShortInterval", "_EMUserDefaultRemoteContentVPNBannerHasBeenDismissed",
	"_EMUserDefaultRemoveTimeLimitForHighlights", "_EMUserDefaultSearchFeedback", "_EMUserDefaultSearchFeedbackNextReset",
	"_EMUserDefaultSendSignEncryptSigned", "_EMUserDefaultShimmerHighlightsWhenAppearing", "_EMUserDefaultShouldBlockSQLQueries",
	"_EMUserDefaultShouldBlockXPCQueue", "_EMUserDefaultShouldDisableGroupingInPromotions", "_EMUserDefaultShouldDisableGroupingInTransactions",
	"_EMUserDefaultShouldDisableGroupingInUpdates", "_EMUserDefaultShouldHideHighlights", "_EMUserDefaultShouldIgnoreBlackPearlRestrictions",
	"_EMUserDefaultShouldIgnoreLocaleRestrictions", "_EMUserDefaultShowCategorizationState", "_EMUserDefaultShowCategoryAsTimeSensitiveImage",
	"_EMUserDefaultShowDebugInfo", "_EMUserDefaultShowFCSFeedbackOptions", "_EMUserDefaultShowHelpMailLearnDate", "_EMUserDefaultShowSearchFeedbackPrompt",
	"_EMUserDefaultShowSearchRelevanceInfo", "_EMUserDefaultShownSendLaterDisclaimer", "_EMUserDefaultShownSendLaterOnboarding",
	"_EMUserDefaultSignUsingPKCS7MIME", "_EMUserDefaultSimulateDelayedFreeSpaceStatus", "_EMUserDefaultSimulateDelayedFreeSpaceStatusTime",
	"_EMUserDefaultSimulateSensitiveContentSummarizationError", "_EMUserDefaultSkipEncryptedMailDeviceCheck",
	"_EMUserDefaultSuggestionsFollowUpDebugEndDate", "_EMUserDefaultSuggestionsFollowUpDebugStartDate", "_EMUserDefaultTimeSensitivePromotionsDescription",
	"_EMUserDefaultTimeSensitiveTransactionsDescription", "_EMUserDefaultTimeSensitiveUpdatesDescription", "_EMUserDefaultTopHitsInCommittedSearchLimit",
	"_EMUserDefaultUndoSendDelayTime", "_EMUserDefaultUseFlaggedForCYUInsteadOfUrgent", "_EMUserDefaultUseLegacyMessageIDHashFormat",
	"_EMUserDefaultVerifyMessageBodyWithDKIM", "_EMUserDefaultViewedPrimaryWithNoOnboarding", "_EMUserDefaultsDidChangeNotification",
	"_EMUserDefaultsMailAppGroup", "_EMVIPsDidChangeNotification", "_EMVIPsRemovedKey", "_EMVIPsUpdatedKey", "_MFMailDropiCloudURL",
	"_NSStringFromEMSmartMailboxType", "_OBJC_CLASS_$_EMAccount", "_OBJC_CLASS_$_EMAccountAuthentication", "_OBJC_CLASS_$_EMAccountRepository",
	"_OBJC_CLASS_$_EMActivity", "_OBJC_CLASS_$_EMActivityObjectID", "_OBJC_CLASS_$_EMActivityRegistry", "_OBJC_CLASS_$_EMActivityStateObserver",
	"_OBJC_CLASS_$_EMAddressMetadata", "_OBJC_CLASS_$_EMAttachmentData", "_OBJC_CLASS_$_EMBaseMessageListItem", "_OBJC_CLASS_$_EMBiomeEvent",
	"_OBJC_CLASS_$_EMBiomeMessage", "_OBJC_CLASS_$_EMBiomeStreamDirectory", "_OBJC_CLASS_$_EMBlockedSenderManager", "_OBJC_CLASS_$_EMBusinessExternalID",
	"_OBJC_CLASS_$_EMCSLoggingAdditions", "_OBJC_CLASS_$_EMCachingContactStore", "_OBJC_CLASS_$_EMCategorizationSyncManager", "_OBJC_CLASS_$_EMCategory",
	"_OBJC_CLASS_$_EMCertificateTrustInformation", "_OBJC_CLASS_$_EMClientState", "_OBJC_CLASS_$_EMCollectionItemIDStateCapturer",
	"_OBJC_CLASS_$_EMContentRepresentation", "_OBJC_CLASS_$_EMContentRequestOptions", "_OBJC_CLASS_$_EMCoreAnalyticsCollector",
	"_OBJC_CLASS_$_EMCoreAnalyticsEvent", "_OBJC_CLASS_$_EMCreateMailboxChangeAction", "_OBJC_CLASS_$_EMDaemonBooster", "_OBJC_CLASS_$_EMDaemonInterface",
	"_OBJC_CLASS_$_EMDaemonInterfaceRequest", "_OBJC_CLASS_$_EMDeleteMailboxChangeAction", "_OBJC_CLASS_$_EMDeliveryAccount",
	"_OBJC_CLASS_$_EMDiagnosticInfoGatherer", "_OBJC_CLASS_$_EMDiagnosticsHelper", "_OBJC_CLASS_$_EMFetchController", "_OBJC_CLASS_$_EMFocus",
	"_OBJC_CLASS_$_EMFocusController", "_OBJC_CLASS_$_EMFollowUp", "_OBJC_CLASS_$_EMForceBlankCellsController", "_OBJC_CLASS_$_EMGeneratedSummary",
	"_OBJC_CLASS_$_EMGroupedSender", "_OBJC_CLASS_$_EMGroupedSenderChange", "_OBJC_CLASS_$_EMGroupedSenderCollectionItemID",
	"_OBJC_CLASS_$_EMGroupedSenderObjectID", "_OBJC_CLASS_$_EMHMERecipientCreationRequest", "_OBJC_CLASS_$_EMHMERecipientCreationResponse",
	"_OBJC_CLASS_$_EMHideMyEmail", "_OBJC_CLASS_$_EMIMAPSyncError", "_OBJC_CLASS_$_EMInstantAnswer", "_OBJC_CLASS_$_EMInstantAnswerFlight",
	"_OBJC_CLASS_$_EMInstantAnswerHotel", "_OBJC_CLASS_$_EMInteractionLogger", "_OBJC_CLASS_$_EMInternalMessageID", "_OBJC_CLASS_$_EMInternalPreferences",
	"_OBJC_CLASS_$_EMListUnsubscribeCommand", "_OBJC_CLASS_$_EMListUnsubscribeDetector", "_OBJC_CLASS_$_EMListUnsubscribeMailtoValues",
	"_OBJC_CLASS_$_EMListUnsubscribeMessageGenerator", "_OBJC_CLASS_$_EMListUnsubscribePostValues", "_OBJC_CLASS_$_EMListUnsubscribeSuggestion",
	"_OBJC_CLASS_$_EMLocalSearchInfo", "_OBJC_CLASS_$_EMMailDropMetadata", "_OBJC_CLASS_$_EMMailDropParser", "_OBJC_CLASS_$_EMMailSearchQueryBiomeLogger",
	"_OBJC_CLASS_$_EMMailSearchUIBiomeLogger", "_OBJC_CLASS_$_EMMailSearchUIResultSectionBuilder", "_OBJC_CLASS_$_EMMailToURLComponents",
	"_OBJC_CLASS_$_EMMailbox", "_OBJC_CLASS_$_EMMailboxCategoryCloudStorage", "_OBJC_CLASS_$_EMMailboxChangeAction", "_OBJC_CLASS_$_EMMailboxObjectID",
	"_OBJC_CLASS_$_EMMailboxRepository", "_OBJC_CLASS_$_EMMailboxScope", "_OBJC_CLASS_$_EMMessage", "_OBJC_CLASS_$_EMMessageBodyParsingUtils",
	"_OBJC_CLASS_$_EMMessageCategoryChangeAction", "_OBJC_CLASS_$_EMMessageCategoryFeedbackAction", "_OBJC_CLASS_$_EMMessageChangeAction",
	"_OBJC_CLASS_$_EMMessageCollectionItemID", "_OBJC_CLASS_$_EMMessageContentCachedMetadata", "_OBJC_CLASS_$_EMMessageConversationFlagChangeAction",
	"_OBJC_CLASS_$_EMMessageDeleteAction", "_OBJC_CLASS_$_EMMessageDeleteAllAction", "_OBJC_CLASS_$_EMMessageDeliveryResult",
	"_OBJC_CLASS_$_EMMessageFlagChangeAction", "_OBJC_CLASS_$_EMMessageFlagChangeAllAction", "_OBJC_CLASS_$_EMMessageFollowUpAction",
	"_OBJC_CLASS_$_EMMessageHeaders", "_OBJC_CLASS_$_EMMessageList", "_OBJC_CLASS_$_EMMessageListChangeObserverHelper",
	"_OBJC_CLASS_$_EMMessageListItemChange", "_OBJC_CLASS_$_EMMessageListItemPredicates", "_OBJC_CLASS_$_EMMessageListItemSearchPredicates",
	"_OBJC_CLASS_$_EMMessageObjectID", "_OBJC_CLASS_$_EMMessageReadLaterAction", "_OBJC_CLASS_$_EMMessageRepository",
	"_OBJC_CLASS_$_EMMessageRepositoryRemoteContentURLInfo", "_OBJC_CLASS_$_EMMessageRestoreModelCategoryForAllMessagesChangeAction",
	"_OBJC_CLASS_$_EMMessageSigner", "_OBJC_CLASS_$_EMMessageSnippetHintZoneBuilder", "_OBJC_CLASS_$_EMMessageTransferAction",
	"_OBJC_CLASS_$_EMMessageTransferAllAction", "_OBJC_CLASS_$_EMModifyHighImpactAction", "_OBJC_CLASS_$_EMMoveMailboxChangeAction",
	"_OBJC_CLASS_$_EMNSUserDefaultsBoolObserver", "_OBJC_CLASS_$_EMObject", "_OBJC_CLASS_$_EMObjectID", "_OBJC_CLASS_$_EMOneTimeCodeAccelerator",
	"_OBJC_CLASS_$_EMOrderedMessageIDData", "_OBJC_CLASS_$_EMOriginalContentMessage", "_OBJC_CLASS_$_EMOutgoingMessage",
	"_OBJC_CLASS_$_EMOutgoingMessageRepository", "_OBJC_CLASS_$_EMParsecInstantAnswers", "_OBJC_CLASS_$_EMPersistenceLayoutManager",
	"_OBJC_CLASS_$_EMQuery", "_OBJC_CLASS_$_EMQueryingCollection", "_OBJC_CLASS_$_EMReadLater", "_OBJC_CLASS_$_EMReceivingAccount",
	"_OBJC_CLASS_$_EMRemoteConnection", "_OBJC_CLASS_$_EMRemoteConnectionRecoveryAssertion", "_OBJC_CLASS_$_EMRemoteContentURLCache",
	"_OBJC_CLASS_$_EMRemoteContentURLSchemeHandler", "_OBJC_CLASS_$_EMRemoteContentURLSession", "_OBJC_CLASS_$_EMRenameMailboxChangeAction",
	"_OBJC_CLASS_$_EMRepository", "_OBJC_CLASS_$_EMRepositoryObject", "_OBJC_CLASS_$_EMSMIMEUtilities", "_OBJC_CLASS_$_EMSearchableIndex",
	"_OBJC_CLASS_$_EMSearchableIndexInstantAnswersQueryResult", "_OBJC_CLASS_$_EMSearchableIndexQuery", "_OBJC_CLASS_$_EMSearchableIndexQueryExpression",
	"_OBJC_CLASS_$_EMSearchableIndexSuggestionsQueryResult", "_OBJC_CLASS_$_EMSearchableIndexTopHitsQuery",
	"_OBJC_CLASS_$_EMSearchableIndexTopHitsQueryResult", "_OBJC_CLASS_$_EMSearchableIndexUserQuery", "_OBJC_CLASS_$_EMSearchableItemSearchResult",
	"_OBJC_CLASS_$_EMSearchableItemSnippetData", "_OBJC_CLASS_$_EMSearchableMessageID", "_OBJC_CLASS_$_EMSecurityInformation", "_OBJC_CLASS_$_EMSender",
	"_OBJC_CLASS_$_EMSenderBlockingAction", "_OBJC_CLASS_$_EMSenderRepository", "_OBJC_CLASS_$_EMServerConfiguration", "_OBJC_CLASS_$_EMSmartMailbox",
	"_OBJC_CLASS_$_EMSortableMessage", "_OBJC_CLASS_$_EMStatusUpdateProvider", "_OBJC_CLASS_$_EMSuppressNotAuthenticatedAction", "_OBJC_CLASS_$_EMThread",
	"_OBJC_CLASS_$_EMThreadCollectionItemID", "_OBJC_CLASS_$_EMThreadObjectID", "_OBJC_CLASS_$_EMThreadReloadSummaryHelper", "_OBJC_CLASS_$_EMThreadScope",
	"_OBJC_CLASS_$_EMUbiquitouslyPersistedDictionary", "_OBJC_CLASS_$_EMUbiquitouslyPersistedDictionaryMergeResult",
	"_OBJC_CLASS_$_EMUndoIndividualAction", "_OBJC_CLASS_$_EMUndoMessageAction", "_OBJC_CLASS_$_EMUnsubscribeAction",
	"_OBJC_CLASS_$_EMUserProfileProvider", "_OBJC_CLASS_$_EMVIP", "_OBJC_CLASS_$_EMVIPManager", "_OBJC_CLASS_$_EMWebViewScriptHandler",
	"_OBJC_CLASS_$__EMAttachmentContentItem", "_OBJC_CLASS_$__EMBlockedSenderState", "_OBJC_CLASS_$__EMBusinessExternalIDComponents",
	"_OBJC_CLASS_$__EMContactsCache", "_OBJC_CLASS_$__EMMessageRepositoryMailboxPredictionObserver", "_OBJC_CLASS_$__EMMutableConnectionWrapper",
	"_OBJC_CLASS_$__EMRemoteContentDataTaskInfo", "_OBJC_CLASS_$__EMSpecialMailboxScope", "_OBJC_CLASS_$__EMUnsubscribeInfo",
	"_OBJC_CLASS_$__EMUserActionState", "_OBJC_METACLASS_$_EMAccount", "_OBJC_METACLASS_$_EMAccountAuthentication",
	"_OBJC_METACLASS_$_EMAccountRepository", "_OBJC_METACLASS_$_EMActivity", "_OBJC_METACLASS_$_EMActivityObjectID",
	"_OBJC_METACLASS_$_EMActivityRegistry", "_OBJC_METACLASS_$_EMActivityStateObserver", "_OBJC_METACLASS_$_EMAddressMetadata",
	"_OBJC_METACLASS_$_EMAttachmentData", "_OBJC_METACLASS_$_EMBaseMessageListItem", "_OBJC_METACLASS_$_EMBiomeEvent", "_OBJC_METACLASS_$_EMBiomeMessage",
	"_OBJC_METACLASS_$_EMBiomeStreamDirectory", "_OBJC_METACLASS_$_EMBlockedSenderManager", "_OBJC_METACLASS_$_EMBusinessExternalID",
	"_OBJC_METACLASS_$_EMCSLoggingAdditions", "_OBJC_METACLASS_$_EMCachingContactStore", "_OBJC_METACLASS_$_EMCategorizationSyncManager",
	"_OBJC_METACLASS_$_EMCategory", "_OBJC_METACLASS_$_EMCertificateTrustInformation", "_OBJC_METACLASS_$_EMClientState",
	"_OBJC_METACLASS_$_EMCollectionItemIDStateCapturer", "_OBJC_METACLASS_$_EMContentRepresentation", "_OBJC_METACLASS_$_EMContentRequestOptions",
	"_OBJC_METACLASS_$_EMCoreAnalyticsCollector", "_OBJC_METACLASS_$_EMCoreAnalyticsEvent", "_OBJC_METACLASS_$_EMCreateMailboxChangeAction",
	"_OBJC_METACLASS_$_EMDaemonBooster", "_OBJC_METACLASS_$_EMDaemonInterface", "_OBJC_METACLASS_$_EMDaemonInterfaceRequest",
	"_OBJC_METACLASS_$_EMDeleteMailboxChangeAction", "_OBJC_METACLASS_$_EMDeliveryAccount", "_OBJC_METACLASS_$_EMDiagnosticInfoGatherer",
	"_OBJC_METACLASS_$_EMDiagnosticsHelper", "_OBJC_METACLASS_$_EMFetchController", "_OBJC_METACLASS_$_EMFocus", "_OBJC_METACLASS_$_EMFocusController",
	"_OBJC_METACLASS_$_EMFollowUp", "_OBJC_METACLASS_$_EMForceBlankCellsController", "_OBJC_METACLASS_$_EMGeneratedSummary",
	"_OBJC_METACLASS_$_EMGroupedSender", "_OBJC_METACLASS_$_EMGroupedSenderChange", "_OBJC_METACLASS_$_EMGroupedSenderCollectionItemID",
	"_OBJC_METACLASS_$_EMGroupedSenderObjectID", "_OBJC_METACLASS_$_EMHMERecipientCreationRequest", "_OBJC_METACLASS_$_EMHMERecipientCreationResponse",
	"_OBJC_METACLASS_$_EMHideMyEmail", "_OBJC_METACLASS_$_EMIMAPSyncError", "_OBJC_METACLASS_$_EMInstantAnswer", "_OBJC_METACLASS_$_EMInstantAnswerFlight",
	"_OBJC_METACLASS_$_EMInstantAnswerHotel", "_OBJC_METACLASS_$_EMInteractionLogger", "_OBJC_METACLASS_$_EMInternalMessageID",
	"_OBJC_METACLASS_$_EMInternalPreferences", "_OBJC_METACLASS_$_EMListUnsubscribeCommand", "_OBJC_METACLASS_$_EMListUnsubscribeDetector",
	"_OBJC_METACLASS_$_EMListUnsubscribeMailtoValues", "_OBJC_METACLASS_$_EMListUnsubscribeMessageGenerator",
	"_OBJC_METACLASS_$_EMListUnsubscribePostValues", "_OBJC_METACLASS_$_EMListUnsubscribeSuggestion", "_OBJC_METACLASS_$_EMLocalSearchInfo",
	"_OBJC_METACLASS_$_EMMailDropMetadata", "_OBJC_METACLASS_$_EMMailDropParser", "_OBJC_METACLASS_$_EMMailSearchQueryBiomeLogger",
	"_OBJC_METACLASS_$_EMMailSearchUIBiomeLogger", "_OBJC_METACLASS_$_EMMailSearchUIResultSectionBuilder", "_OBJC_METACLASS_$_EMMailToURLComponents",
	"_OBJC_METACLASS_$_EMMailbox", "_OBJC_METACLASS_$_EMMailboxCategoryCloudStorage", "_OBJC_METACLASS_$_EMMailboxChangeAction",
	"_OBJC_METACLASS_$_EMMailboxObjectID", "_OBJC_METACLASS_$_EMMailboxRepository", "_OBJC_METACLASS_$_EMMailboxScope", "_OBJC_METACLASS_$_EMMessage",
	"_OBJC_METACLASS_$_EMMessageBodyParsingUtils", "_OBJC_METACLASS_$_EMMessageCategoryChangeAction", "_OBJC_METACLASS_$_EMMessageCategoryFeedbackAction",
	"_OBJC_METACLASS_$_EMMessageChangeAction", "_OBJC_METACLASS_$_EMMessageCollectionItemID", "_OBJC_METACLASS_$_EMMessageContentCachedMetadata",
	"_OBJC_METACLASS_$_EMMessageConversationFlagChangeAction", "_OBJC_METACLASS_$_EMMessageDeleteAction", "_OBJC_METACLASS_$_EMMessageDeleteAllAction",
	"_OBJC_METACLASS_$_EMMessageDeliveryResult", "_OBJC_METACLASS_$_EMMessageFlagChangeAction", "_OBJC_METACLASS_$_EMMessageFlagChangeAllAction",
	"_OBJC_METACLASS_$_EMMessageFollowUpAction", "_OBJC_METACLASS_$_EMMessageHeaders", "_OBJC_METACLASS_$_EMMessageList",
	"_OBJC_METACLASS_$_EMMessageListChangeObserverHelper", "_OBJC_METACLASS_$_EMMessageListItemChange", "_OBJC_METACLASS_$_EMMessageListItemPredicates",
	"_OBJC_METACLASS_$_EMMessageListItemSearchPredicates", "_OBJC_METACLASS_$_EMMessageObjectID", "_OBJC_METACLASS_$_EMMessageReadLaterAction",
	"_OBJC_METACLASS_$_EMMessageRepository", "_OBJC_METACLASS_$_EMMessageRepositoryRemoteContentURLInfo",
	"_OBJC_METACLASS_$_EMMessageRestoreModelCategoryForAllMessagesChangeAction", "_OBJC_METACLASS_$_EMMessageSigner",
	"_OBJC_METACLASS_$_EMMessageSnippetHintZoneBuilder", "_OBJC_METACLASS_$_EMMessageTransferAction", "_OBJC_METACLASS_$_EMMessageTransferAllAction",
	"_OBJC_METACLASS_$_EMModifyHighImpactAction", "_OBJC_METACLASS_$_EMMoveMailboxChangeAction", "_OBJC_METACLASS_$_EMNSUserDefaultsBoolObserver",
	"_OBJC_METACLASS_$_EMObject", "_OBJC_METACLASS_$_EMObjectID", "_OBJC_METACLASS_$_EMOneTimeCodeAccelerator", "_OBJC_METACLASS_$_EMOrderedMessageIDData",
	"_OBJC_METACLASS_$_EMOriginalContentMessage", "_OBJC_METACLASS_$_EMOutgoingMessage", "_OBJC_METACLASS_$_EMOutgoingMessageRepository",
	"_OBJC_METACLASS_$_EMParsecInstantAnswers", "_OBJC_METACLASS_$_EMPersistenceLayoutManager", "_OBJC_METACLASS_$_EMQuery",
	"_OBJC_METACLASS_$_EMQueryingCollection", "_OBJC_METACLASS_$_EMReadLater", "_OBJC_METACLASS_$_EMReceivingAccount",
	"_OBJC_METACLASS_$_EMRemoteConnection", "_OBJC_METACLASS_$_EMRemoteConnectionRecoveryAssertion", "_OBJC_METACLASS_$_EMRemoteContentURLCache",
	"_OBJC_METACLASS_$_EMRemoteContentURLSchemeHandler", "_OBJC_METACLASS_$_EMRemoteContentURLSession", "_OBJC_METACLASS_$_EMRenameMailboxChangeAction",
	"_OBJC_METACLASS_$_EMRepository", "_OBJC_METACLASS_$_EMRepositoryObject", "_OBJC_METACLASS_$_EMSMIMEUtilities", "_OBJC_METACLASS_$_EMSearchableIndex",
	"_OBJC_METACLASS_$_EMSearchableIndexInstantAnswersQueryResult", "_OBJC_METACLASS_$_EMSearchableIndexQuery",
	"_OBJC_METACLASS_$_EMSearchableIndexQueryExpression", "_OBJC_METACLASS_$_EMSearchableIndexSuggestionsQueryResult",
	"_OBJC_METACLASS_$_EMSearchableIndexTopHitsQuery", "_OBJC_METACLASS_$_EMSearchableIndexTopHitsQueryResult",
	"_OBJC_METACLASS_$_EMSearchableIndexUserQuery", "_OBJC_METACLASS_$_EMSearchableItemSearchResult", "_OBJC_METACLASS_$_EMSearchableItemSnippetData",
	"_OBJC_METACLASS_$_EMSearchableMessageID", "_OBJC_METACLASS_$_EMSecurityInformation", "_OBJC_METACLASS_$_EMSender",
	"_OBJC_METACLASS_$_EMSenderBlockingAction", "_OBJC_METACLASS_$_EMSenderRepository", "_OBJC_METACLASS_$_EMServerConfiguration",
	"_OBJC_METACLASS_$_EMSmartMailbox", "_OBJC_METACLASS_$_EMSortableMessage", "_OBJC_METACLASS_$_EMStatusUpdateProvider",
	"_OBJC_METACLASS_$_EMSuppressNotAuthenticatedAction", "_OBJC_METACLASS_$_EMThread", "_OBJC_METACLASS_$_EMThreadCollectionItemID",
	"_OBJC_METACLASS_$_EMThreadObjectID", "_OBJC_METACLASS_$_EMThreadReloadSummaryHelper", "_OBJC_METACLASS_$_EMThreadScope",
	"_OBJC_METACLASS_$_EMUbiquitouslyPersistedDictionary", "_OBJC_METACLASS_$_EMUbiquitouslyPersistedDictionaryMergeResult",
	"_OBJC_METACLASS_$_EMUndoIndividualAction", "_OBJC_METACLASS_$_EMUndoMessageAction", "_OBJC_METACLASS_$_EMUnsubscribeAction",
	"_OBJC_METACLASS_$_EMUserProfileProvider", "_OBJC_METACLASS_$_EMVIP", "_OBJC_METACLASS_$_EMVIPManager", "_OBJC_METACLASS_$_EMWebViewScriptHandler",
	"_OBJC_METACLASS_$__EMAttachmentContentItem", "_OBJC_METACLASS_$__EMBlockedSenderState", "_OBJC_METACLASS_$__EMBusinessExternalIDComponents",
	"_OBJC_METACLASS_$__EMContactsCache", "_OBJC_METACLASS_$__EMMessageRepositoryMailboxPredictionObserver",
	"_OBJC_METACLASS_$__EMMutableConnectionWrapper", "_OBJC_METACLASS_$__EMRemoteContentDataTaskInfo", "_OBJC_METACLASS_$__EMSpecialMailboxScope",
	"_OBJC_METACLASS_$__EMUnsubscribeInfo", "_OBJC_METACLASS_$__EMUserActionState", "__EMGenerativeModelsAvailabilityFeature",
	"__ef_log_EMBlockedSenderManager", "__ef_log_EMCategorizationSyncManager", "__ef_log_EMFocusController", "__ef_log_EMGroupedSenderCollectionItemID",
	"__ef_log_EMMailboxCategoryCloudStorage", "__ef_log_EMRemoteContentURLSession", "__ef_log_EMSMIMEUtilities", "__ef_log_EMServerConfiguration",
	"__groupedSenderMessageListItemsPropertiesAreEqual", "_combineSets", "_combinedMailboxScopeForMailboxScopes",
	"_combinedMailboxScopeForMailboxScopesHelper", "_expectedNumberEmbeddingDistances", "_hasMailboxPredicates", "_hashForPredicate",
	"_isExclusionPredicate", "_kBiomeDataVersion", "_kBiomeStream", "_kDaysInAMonth", "_kEMBiomeBlackPearlStreamIdentifier", "_kEMBiomeStreamIdentifier",
	"_kEMEventNameAppBackground", "_kEMEventNameAppLaunch", "_kEMEventNameAppResume", "_kEMEventNameForwardDraftStarted", "_kEMEventNameLinkClicked",
	"_kEMEventNameMessageListDisplayEnded", "_kEMEventNameMessageListDisplayStarted", "_kEMEventNameMessageMoved", "_kEMEventNameMessageViewEnd",
	"_kEMEventNameMessageViewStart", "_kEMEventNameReplyDraftStarted", "_kEMMailSearchUIBiomeLoggerMaximumMessagesCountInSection",
	"_kEMPayloadKeyAccountID", "_kEMPayloadKeyCategorizationEnabled", "_kEMPayloadKeyCellStyle", "_kEMPayloadKeyConversationID", "_kEMPayloadKeyDuration",
	"_kEMPayloadKeyGlobalMessageID", "_kEMPayloadKeyMailboxType", "_kEMPayloadKeyMessageListType", "_kEMPayloadKeyPersistentID", "_kEMPayloadKeyPosition",
	"_kEMPayloadKeyScheme", "_kEMPayloadKeyScrolledToEnd", "_kEMSearchableIndexAttachmentIdentifierPrefix", "_kEMSearchableIndexRichLinkIdentifierPrefix",
	"_mailboxObjectIDForConstantValue", "_mailboxScopeForComparisonPredicate", "_mailboxScopeForCompoundPredicate", "_mailboxScopeForMailboxObjectIDValue",
	"_mailboxScopeForMailboxTypeValue", "_mailboxScopeForMessageObjectIDConstantValue", "_mailboxScopeForNotPredicate", "_mailboxScopeForPredicate",
	"_mailboxScopeForThreadWithPredicate", "_maxValidSqDistance", "_minValidSqDistance", "_normalizedForNotCompoundPredicate",
	"_otherMailboxScopeForSpecialMailboxScope", "_predicateFromComparisonPredicateIgnoringKeyPaths", "_predicateFromCompoundPredicateWithChangeBlock",
	"_predicateFromPredicateIgnoringKeyPaths", "_predicateFromPredicateIgnoringPredicates", "_predicatesAreEqual", "_predicatesByHashAreEqual",
	"_predicatesByHashForPredicates", "_resolveSetsForAnd", "_resolveSetsForOr", "_spotlightRetrievalTypeSemantic", "_spotlightRetrievalTypeSyntactic",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"EMAccountSchemeDataAccess", "as"}, {"EMAccountSchemeEWS", "ews"}, {"EMAccountSchemeIMAP", "imap"}, {"EMAccountSchemeLocal", "local"},
	{"EMAccountSchemePOP", "pop"}, {"EMAccountsChangedNotification", "EMAccountsChangedNotification"},
	{"EMAccountsChangedNotificationAccountsKey", "EMAccountsChangedNotificationAccountsKey"}, {"EMActivityFetchStateKey", "activityFetchState"},
	{"EMActivityKindFetch", "com.apple.mail.activity.fetch"}, {"EMActivityLastSuccessfulUpdateKey", "lastSuccessfulUpdate"},
	{"EMActivityMailboxObjectIDKey", "mailboxObjectID"}, {"EMActivityUseIsIndeterminateForFetchStateKey", "useIsIndeterminateForFetchState"},
	{"EMAppleMailForwardURLScheme", "x-apple-mail-forward"}, {"EMAppleMailHandoffPayloadURLScheme", "x-mail-handoff-payload"},
	{"EMAppleMailReplyURLScheme", "x-apple-mail-reply"}, {"EMAppleMailShowVIPMessagesURLScheme", "x-apple-mail-vip-messages"},
	{"EMAppleMailShowVIPSettingsURLScheme", "x-apple-mail-vip-settings"}, {"EMAppleMailURLScheme", "x-apple-mail"},
	{"EMAppleMailboxURLScheme", "x-apple-mail-mailbox"}, {"EMBlockedSenderManagerAddedBlockedSendersKey", "EMBlockedSenderManagerAddedBlockedSendersKey"},
	{"EMBlockedSenderManagerBlockedListDidChangeNotification", "EMBlockedSenderManagerBlockedListDidChangeNotification"},
	{"EMBlockedSenderManagerBlockedSendersKey", "EMBlockedSenderManagerBlockedSendersKey"},
	{"EMBlockedSenderManagerIsBlockedSenderEnabledKey", "EMBlockedSenderManagerIsBlockedSenderEnabledKey"},
	{"EMBlockedSenderManagerRemovedBlockedSendersKey", "EMBlockedSenderManagerRemovedBlockedSendersKey"},
	{"EMBlockedSenderOptionsDidChangeNotification", "com.apple.mail.EMBlockedSenderOptionsDidChangeNotification"},
	{"EMContactStoreErrorDomain", "EMContactStoreErrorDomain"}, {"EMContactStoreErrorKeyAddress", "EMContactStoreErrorKeyAddress"},
	{"EMContentRepresentationNetworkTransportKey", "EMContentRepresentationNetworkTransport"}, {"EMContentRepresentationTypeEmailMessage", "email"},
	{"EMContentRepresentationTypeHTML", "text/html"}, {"EMContentRepresentationTypePlainText", "text/plain"}, {"EMContentRepresentationTypeRaw", "raw"},
	{"EMDaemonMailAppConfiguredNotification", "EMDaemonMailAppConfiguredNotification"},
	{"EMDaemonServiceAvailabilityNotification", "com.apple.email.maild.launched"}, {"EMDaemonServiceName", "com.apple.email.maild"},
	{"EMDirectoryNameLostAndFound", "Mail Lost+Found"}, {"EMDirectoryNameMail", "Mail"}, {"EMDirectoryNameV1MailData", "Metadata"},
	{"EMDirectoryNameVersionedMailData", "MailData"}, {"EMErrorDomain", "EMErrorDomain"}, {"EMFileNamePersistenceInfo", "PersistenceInfo.plist"},
	{"EMGenerativeModelsOnDemandSummarizationAvailabilityDidChange", "EMGenerativeModelsOnDemandSummarizationAvailabilityDidChange"},
	{"EMGenerativeModelsSmartReplyAvailabilityDidChange", "EMGenerativeModelsSmartReplyAvailabilityDidChange"},
	{"EMGenerativeModelsSummarizationAvailabilityDidChange", "EMGenerativeModelsSummarizationAvailabilityDidChange"},
	{"EMGroupedSenderKeyPathUnseenCount", "unseenCount"}, {"EMHeaderTagHMEAddress", "p"}, {"EMHeaderTagHMEForwardingAddress", "f"},
	{"EMHeaderTagHMESenderAddress", "s"}, {"EMHeaderTagIsHMEReply", "r"}, {"EMHideMyEmailErrorDomain", "EMHideMyEmailErrorDomain"},
	{"EMHideMyEmailTwoFactorSystemPreferenceURL", "x-apple.systempreferences:com.apple.systempreferences.AppleIDSettings?loadPasswordSecurityUI"},
	{"EMHideMyEmailmacOSSystemPreferencesURL", "https://setup.icloud.com/private/email?flow=PRIVATE_EMAIL_MANAGE"},
	{"EMMailAppBundleIdentifier", "com.apple.mail"}, {"EMMailDropAttachmentMarkupFormat", "<div>%@ %@ %lu %f %@ %@ %@ %@</div>"},
	{"EMMailDropBannerClass", "x-apple-maildropbanner"}, {"EMMailDropImageArchiveName", "Images.zip"}, {"EMMailDropItemClass", "x-apple-maildrop"},
	{"EMMailDropMetadataClass", "class"}, {"EMMailDropMetadataExpiration", "data-expiration"}, {"EMMailDropMetadataFilename", "data-filename"},
	{"EMMailDropMetadataSize", "data-size"}, {"EMMailDropMetadataURL", "data-url"}, {"EMMailDropThumbnailClass", "maildrop-thumbnail"},
	{"EMMailToURLScheme", "mailto"}, {"EMMailboxObjectIDURLSchemeEphemeral", "ephemeral"}, {"EMMessageIDURLScheme", "message"},
	{"EMMessageListAddedItemsExtraInfoKeySnippetHintsByObjectID", "snippetHintsByObjectID"},
	{"EMMessageListAddedItemsExtraInfoKeyUnreadMessageIDs", "unreadMessageIDs"},
	{"EMMessageListChangedItemsExtraInfoKeyChangesByObjectID", "changesByObjectID"},
	{"EMMessageListChangedItemsExtraInfoKeyInstantAnswer", "instantAnswer"}, {"EMMessageListChangedItemsExtraInfoKeyPrecachedItems", "precachedItems"},
	{"EMMessageListExtraInfoKeyCollectionItemIDBySections", "collectionItemIDBySections"}, {"EMMessageListExtraInfoKeyLocalSearchInfo", "localSearchInfo"},
	{"EMMessageListItemKeyPathAttachmentCount", "attachmentCount"}, {"EMMessageListItemKeyPathAuthenticationState", "AuthenticationState"},
	{"EMMessageListItemKeyPathBccAddress", "bccList.emailAddressValue.simpleAddress"},
	{"EMMessageListItemKeyPathBccDisplayName", "bccList.emailAddressValue.displayName"},
	{"EMMessageListItemKeyPathBrandIndicatorLocation", "brandIndicatorLocation"}, {"EMMessageListItemKeyPathBusinessID", "businessID"},
	{"EMMessageListItemKeyPathBusinessLogoID", "businessLogoID"}, {"EMMessageListItemKeyPathCCList", "ccList"},
	{"EMMessageListItemKeyPathCategoryHighImpact", "category.isHighImpact"}, {"EMMessageListItemKeyPathCategorySubtype", "category.subCategory"},
	{"EMMessageListItemKeyPathCategoryType", "category.type"}, {"EMMessageListItemKeyPathCcAddress", "ccList.emailAddressValue.simpleAddress"},
	{"EMMessageListItemKeyPathCcDisplayName", "ccList.emailAddressValue.displayName"}, {"EMMessageListItemKeyPathConversationID", "conversationID"},
	{"EMMessageListItemKeyPathConversationNotificationLevel", "conversationNotificationLevel"}, {"EMMessageListItemKeyPathCount", "count"},
	{"EMMessageListItemKeyPathDate", "date"}, {"EMMessageListItemKeyPathDisplayDate", "displayDate"},
	{"EMMessageListItemKeyPathDisplayMessageItemID", "displayMessageItemID"}, {"EMMessageListItemKeyPathFlagColors", "flagColors"},
	{"EMMessageListItemKeyPathFlags", "flags"}, {"EMMessageListItemKeyPathFollowUpEndDate", "followUp.endDate"},
	{"EMMessageListItemKeyPathFollowUpIsActive", "followUp.isActive"}, {"EMMessageListItemKeyPathFollowUpStartDate", "followUp.startDate"},
	{"EMMessageListItemKeyPathGeneratedSummary", "generatedSummary"}, {"EMMessageListItemKeyPathGeneratedSummarySynopsis", "generatedSummary.synopsis"},
	{"EMMessageListItemKeyPathGeneratedSummaryTopLine", "generatedSummary.topLine"},
	{"EMMessageListItemKeyPathGeneratedSummaryUrgent", "generatedSummary.urgent"}, {"EMMessageListItemKeyPathHasAttachments", "hasAttachments"},
	{"EMMessageListItemKeyPathHasUnflagged", "hasUnflagged"}, {"EMMessageListItemKeyPathIsBlocked", "isBlocked"},
	{"EMMessageListItemKeyPathIsCCMe", "isCCMe"}, {"EMMessageListItemKeyPathIsToMe", "isToMe"}, {"EMMessageListItemKeyPathIsUrgent", "isUrgent"},
	{"EMMessageListItemKeyPathIsVIP", "isVIP"}, {"EMMessageListItemKeyPathMailboxAccountID", "mailboxes.accountIdentifier.representedObjectID"},
	{"EMMessageListItemKeyPathMailboxObjectIDs", "mailboxObjectIDs"},
	{"EMMessageListItemKeyPathMailboxObjectIDsURLAbsoluteString", "mailboxObjectIDs.url.absoluteString"},
	{"EMMessageListItemKeyPathMailboxType", "mailboxes.type"}, {"EMMessageListItemKeyPathMailboxes", "mailboxes"},
	{"EMMessageListItemKeyPathMessageColor", "messageColor"}, {"EMMessageListItemKeyPathMessageFlagColor", "flags.flagColor"},
	{"EMMessageListItemKeyPathMessageFlagFlagged", "flags.flagged"}, {"EMMessageListItemKeyPathMessageFlagRead", "flags.read"},
	{"EMMessageListItemKeyPathMessageFlagTouchedByCleanup", "flags.touchedByCleanup"}, {"EMMessageListItemKeyPathMessageSize", "messageSize"},
	{"EMMessageListItemKeyPathPriority", "priority"}, {"EMMessageListItemKeyPathReadLaterDate", "readLater.date"},
	{"EMMessageListItemKeyPathReadLaterIsActive", "readLater.isActive"}, {"EMMessageListItemKeyPathSearchBody", "body"},
	{"EMMessageListItemKeyPathSearchResultType", "searchResultType"}, {"EMMessageListItemKeyPathSearchSubject", "subject.subjectWithoutPrefix"},
	{"EMMessageListItemKeyPathSendLaterDate", "sendLaterDate"}, {"EMMessageListItemKeyPathSenderAddress", "senderList.emailAddressValue.simpleAddress"},
	{"EMMessageListItemKeyPathSenderDisplayName", "senderList.emailAddressValue.displayName"}, {"EMMessageListItemKeyPathSenderList", "senderList"},
	{"EMMessageListItemKeyPathSpotlightQueryString", "SpotlightQuery"}, {"EMMessageListItemKeyPathSubject", "subject"},
	{"EMMessageListItemKeyPathSummary", "summary"}, {"EMMessageListItemKeyPathToAddress", "toList.emailAddressValue.simpleAddress"},
	{"EMMessageListItemKeyPathToDisplayName", "toList.emailAddressValue.displayName"}, {"EMMessageListItemKeyPathToList", "toList"},
	{"EMMessageListItemKeyPathUnsubscribeType", "unsubscribeType"}, {"EMMessageListItemKeyPathUserQueryString", "Spotlight"},
	{"EMMessageListItemQueryOptionUpdateDisplayDate", "UpdateDisplayDate"},
	{"EMMessageListQueryOptionPrecacheAndIncludeItemWithObjectIDInInitialBatch", "objectIDForInitialBatch"},
	{"EMMessageListQueryOptionPrecacheItemsInInitialBatchWithCount", "precacheItemsWithCount"},
	{"EMMessageListQueryOptionSectionPredicates", "SectionPredicates"},
	{"EMMessageListQueryOptionShouldSectionItemsRemainInSection", "ShouldSectionItemsRemainInSection"},
	{"EMMessageSnippetHintZoneAttachmentNames", "EMMessageSnippetHintZoneAttachmentNames"},
	{"EMMessageSnippetHintZoneAttachmentTypes", "EMMessageSnippetHintZoneAttachmentTypes"},
	{"EMMessageSnippetHintZoneAuthor", "EMMessageSnippetHintZoneAuthor"},
	{"EMMessageSnippetHintZoneAuthorEmailAddresses", "EMMessageSnippetHintZoneAuthorEmailAddresses"},
	{"EMMessageSnippetHintZoneEmailAddresses", "EMMessageSnippetHintZoneEmailAddresses"},
	{"EMMessageSnippetHintZoneOther", "EMMessageSnippetHintZoneOther"},
	{"EMMessageSnippetHintZoneRecipientEmailAddresses", "EMMessageSnippetHintZoneRecipientEmailAddresses"},
	{"EMMessageSnippetHintZoneRecipients", "EMMessageSnippetHintZoneRecipients"}, {"EMMessageSnippetHintZoneSubject", "EMMessageSnippetHintZoneSubject"},
	{"EMMessageSnippetHintZoneTextContent", "EMMessageSnippetHintZoneTextContent"},
	{"EMParsecInstantAnswersFlightArrivalActualTimeKey", "arrivalActualTime"}, {"EMParsecInstantAnswersFlightArrivalGateKey", "arrivalGate"},
	{"EMParsecInstantAnswersFlightArrivalTerminalKey", "arrivalTerminal"}, {"EMParsecInstantAnswersFlightCarrierWebsiteKey", "carrierWebsite"},
	{"EMParsecInstantAnswersFlightDepartureActualTimeKey", "departureActualTime"}, {"EMParsecInstantAnswersFlightDepartureGateKey", "departureGate"},
	{"EMParsecInstantAnswersFlightDepartureTerminalKey", "departureTerminal"}, {"EMParsecInstantAnswersFlightDivertedAirportKey", "divertedAirport"},
	{"EMParsecInstantAnswersFlightStatusKey", "status"}, {"EMPersistenceStatisticsKeyAttachmentsIndexed", "attachmentsIndexed"},
	{"EMPersistenceStatisticsKeyAttachmentsToIndex", "attachmentsToIndex"}, {"EMPersistenceStatisticsKeyIndexPaused", "indexingPaused"},
	{"EMPersistenceStatisticsKeyIndexableAttachments", "indexableAttachments"}, {"EMPersistenceStatisticsKeyIndexableMessages", "indexableMessages"},
	{"EMPersistenceStatisticsKeyIndexableRemoteAttachments", "indexableRemoteAttachments"},
	{"EMPersistenceStatisticsKeyIndexableRemoteMessages", "indexableRemoteMessages"},
	{"EMPersistenceStatisticsKeyIndexingEnabledForBudgeted", "indexingEnabledForBudgeted"},
	{"EMPersistenceStatisticsKeyIndexingEnabledForFastPass", "indexingEnabledForFastPass"},
	{"EMPersistenceStatisticsKeyIndexingEnabledForMaintenance", "indexingEnabledForMaintenance"},
	{"EMPersistenceStatisticsKeyMailboxesNeedingReconcilication", "mailboxesNeedingReconciliation"},
	{"EMPersistenceStatisticsKeyMessageBodiesIndexed", "messageBodiesIndexed"}, {"EMPersistenceStatisticsKeyMessageData", "messageData"},
	{"EMPersistenceStatisticsKeyMessageDataDeleted", "messageDataDeleted"}, {"EMPersistenceStatisticsKeyMessages", "messages"},
	{"EMPersistenceStatisticsKeyMessagesDeleted", "messagesDeleted"},
	{"EMPersistenceStatisticsKeyMessagesInLargestRemoteAccount", "messagesinLargestRemoteAccount"},
	{"EMPersistenceStatisticsKeyMessagesIndexed", "messagesIndexed"}, {"EMPersistenceStatisticsKeyMessagesMarkedAsJournaled", "messagesMarkedAsJournaled"},
	{"EMPersistenceStatisticsKeyMessagesToIndex", "messagesToIndex"}, {"EMPersistenceStatisticsKeyMessagesToRedonate", "messagesToRedonate"},
	{"EMPersistenceStatisticsKeyPercentIndexedLastMonth", "% indexed last month"},
	{"EMPersistenceStatisticsKeyPercentIndexedLastTwoDays", "% indexed last 2 days"},
	{"EMPersistenceStatisticsKeyPercentUnindexedBodiesInFrecentMailboxes", "% unindexed bodies in frecent"},
	{"EMPersistenceStatisticsKeyProtectedDataAvailable", "protectedDataAvailable"},
	{"EMPersistenceStatisticsKeyProtectedMessageData", "protectedMessageData"},
	{"EMPersistenceStatisticsKeyRemoteAttachmentsIndexed", "remoteAttachmentsIndexed"},
	{"EMPersistenceStatisticsKeyRemoteAttachmentsToIndex", "remoteAttachmentsToIndex"},
	{"EMPersistenceStatisticsKeyRemoteMessagesIndexed", "remoteMessagesIndexed"},
	{"EMPersistenceStatisticsKeyRemoteMessagesToIndex", "remoteMessagesToIndex"},
	{"EMPersistenceStatisticsKeyRemoteMessagesToRedonate", "remoteMessagesToRedonate"}, {"EMPredicateAccountKeyPathName", "name"},
	{"EMPredicateMailboxKeyPathAccount", "account.objectID.representedObjectID"}, {"EMPredicateMailboxKeyPathIsSmartMailbox", "isSmartMailbox"},
	{"EMPredicateMailboxKeyPathIsTopLevelMailbox", "isTopLevelMailbox"}, {"EMPredicateMailboxKeyPathMailboxChildren", "parent.objectID.url"},
	{"EMPredicateMailboxKeyPathName", "name"}, {"EMPredicateMailboxKeyPathType", "type"},
	{"EMPredicateMessageKeyPathFrom", "senderList.emailAddressValue.simpleAddress"},
	{"EMPredicateMessageKeyPathObjectID", "objectID.serializedRepresentation"}, {"EMPredicateMessageKeyPathSubject", "subject"},
	{"EMPromptUserForBlockedSenderKey", "EMPromptUserForBlockedSenderKey"}, {"EMUbiquitouslyPersistedDictionaryKeyData", "data"},
	{"EMUbiquitouslyPersistedDictionaryKeyUpdatedAt", "updatedAt"}, {"EMUbiquitouslyPersistedDictionaryKeyValue", "value"},
	{"EMUbiquitouslyPersistedDictionaryKeyVersion", "version"}, {"EMUserDefaultAddFollowUpMailboxOnEnablement", "AddFollowUpMailboxOnEnablement"},
	{"EMUserDefaultAddLogoOriginBadges", "AddLogoOriginBadges"}, {"EMUserDefaultAdditionalPointerInteractions", "AdditionalCursorInteractions"},
	{"EMUserDefaultAdoptMessageSecurity", "AdoptMessageSecurity"}, {"EMUserDefaultAlertOnBlankCell", "AlertOnBlankCell"},
	{"EMUserDefaultAllInboxesEnabled", "AllInboxesEnabled"}, {"EMUserDefaultAllowBIMILogosInGroupedSenders", "GroupedSendersShowsBIMI"},
	{"EMUserDefaultAllowFilterBySender", "AllowFilterBySender"}, {"EMUserDefaultAlwaysBCCSelf", "AlwaysBCCSelf"},
	{"EMUserDefaultAlwaysVerifyServerProvidedRemoteContentLinks", "AlwaysVerifyServerProvidedRemoteContentLinks"},
	{"EMUserDefaultBlackPearlMailboxLastOpenTime", "MailboxLastOpenTime"}, {"EMUserDefaultBlankCellBlockRate", "BlankCellBlockRate"},
	{"EMUserDefaultBlankCellMaximumBlockDuration", "BlankCellMaximumBlockDuration"},
	{"EMUserDefaultBlankCellMinimumBlockDuration", "BlankCellMinimumBlockDuration"}, {"EMUserDefaultBlockedSenderAction", "BlockedSenderAction"},
	{"EMUserDefaultBlockedSenderEnabled", "BlockedSenderEnabled"}, {"EMUserDefaultCategoriesEnabledByDefault", "CategoriesEnabledByDefault"},
	{"EMUserDefaultDeleteOrMoveMessageAction", "DeleteOrMoveMessageAction"}, {"EMUserDefaultDigestScrollsToNewest", "DigestScrollsToNewest"},
	{"EMUserDefaultDisableAddLinkPreviews", "DisableAddLinkPreviews"},
	{"EMUserDefaultDisableAutomaticMessageSummarization", "DisableAutomaticMessageSummarization"},
	{"EMUserDefaultDisableCategorizationOnboardingAllMail", "DisableCategorizationOnboardingAllMail"},
	{"EMUserDefaultDisableCategorizationOnboardingPrimary", "DisableCategorizationOnboardingPrimary-v2"},
	{"EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCount", "DisableCategorizationOnboardingPrimaryBadgeCount-v2"},
	{"EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCountV1", "DisableCategorizationOnboardingPrimaryBadgeCount"},
	{"EMUserDefaultDisableCategorizationOnboardingPrimaryV1", "DisableCategorizationOnboardingPrimary"},
	{"EMUserDefaultDisableCategorizationOnboardingPromotions", "DisableCategorizationOnboardingPromotions"},
	{"EMUserDefaultDisableCategorizationOnboardingTransactions", "DisableCategorizationOnboardingTransactions"},
	{"EMUserDefaultDisableCategorizationOnboardingUpdates", "DisableCategorizationOnboardingUpdates"}, {"EMUserDefaultDisableFollowUp", "DisableFollowUp"},
	{"EMUserDefaultDisableGroupingInCommerceMailbox", "DisableGroupingInCommerceMailbox"}, {"EMUserDefaultDisableIndexing", "DisableIndexing"},
	{"EMUserDefaultDisableInitialMessageSelection", "DisableInitialMessageSelection"},
	{"EMUserDefaultDisableQueryLogSubmission", "DisableQueryLogSubmission"}, {"EMUserDefaultDisableServerSideSearch", "DisableServerSideSearch"},
	{"EMUserDefaultDisableSnapshotInvalidation", "DisableSnapshotInvalidation"}, {"EMUserDefaultDisableStateRestoration", "DisableStateRestoration"},
	{"EMUserDefaultDynamicallyUpdateGeneratedSummaries", "DynamicallyUpdateGeneratedSummaries"},
	{"EMUserDefaultEncryptedMailMostSecure", "EncryptedMailMostSecure"}, {"EMUserDefaultFavoriteFlagColorMailbox", "FavoriteFlagColorMailbox"},
	{"EMUserDefaultFilesMarkedPurgeable", "FilesMarkedPurgeable"}, {"EMUserDefaultFocusedAccountIdentifiers", "FocusedAccountIdentifiers"},
	{"EMUserDefaultForceAccountIsManaged", "ForceAccountIsManaged"}, {"EMUserDefaultForceAdvertiseGCMCapability", "ForceAdvertiseGCMCapability"},
	{"EMUserDefaultForceAdvertiseSubjectEncryptionCapability", "ForceAdvertiseSubjectEncryptionCapability"},
	{"EMUserDefaultForceCollapsedSenderHeader", "ForceCollapsedSenderHeader"},
	{"EMUserDefaultForceDisplayOfAllModernBanners", "ForceDisplayOfAllModernBanners"}, {"EMUserDefaultForceEncryptSubject", "ForceEncryptSubject"},
	{"EMUserDefaultForceEncryptWithGCM", "ForceEncryptWithGCM"}, {"EMUserDefaultForceInMemoryThreading", "ForceInMemoryThreading"},
	{"EMUserDefaultForceMiniTip", "ForceMiniTip"}, {"EMUserDefaultForceStatus", "ForceMailStatus"},
	{"EMUserDefaultGenerateFakeManualSummaries", "GenerateFakeManualSummaries"}, {"EMUserDefaultGenerateFakeSummaries", "GenerateFakeSummaries"},
	{"EMUserDefaultHasCompletedAppleIntelligenceOnboarding", "HasCompletedAppleIntelligenceOnboarding"},
	{"EMUserDefaultHideMaildIndexedResults", "HideMaildIndexedResults"}, {"EMUserDefaultHideMessageListAvatar", "HideMessageListAvatar"},
	{"EMUserDefaultHideSearchIndexerResults", "HideSearchIndexerResults"}, {"EMUserDefaultIgnoreBIMIAllowlist", "IgnoreBIMIAllowlist"},
	{"EMUserDefaultIncludeFakeInstantAnswer", "IncludeFakeInstantAnswer"},
	{"EMUserDefaultIncludeSearchResultsFromJunkKey", "IncludeSearchResultsFromJunkMailboxes"},
	{"EMUserDefaultIncludeSearchResultsFromTrashKey", "IncludeSearchResultsFromTrashMailboxes"},
	{"EMUserDefaultIncorrectBusinessAddressMappingsReported", "IncorrectBusinessAddressMappingsReported"},
	{"EMUserDefaultIndexStatusCollectAfterDate", "IndexStatusCollectAfterDate"},
	{"EMUserDefaultIndexStatusMaxIndexedToTotalRatio", "IndexStatusMaxIndexedToTotalRatio"},
	{"EMUserDefaultIndexStatusMinMessageToIndex", "IndexStatusMinMessageToIndex"}, {"EMUserDefaultIndexingTurboMode", "IndexingTurboMode"},
	{"EMUserDefaultInteractionEventLogDebug", "InteractionEventLogDebug"}, {"EMUserDefaultLastForegroundedTimestamp", "lastForegroundedTimestamp"},
	{"EMUserDefaultLastMailAppLaunchTime", "LastMailAppLaunchTime"}, {"EMUserDefaultLinesOfPreviewKey", "LinesOfPreview"},
	{"EMUserDefaultLoadRemoteContentKey", "LoadRemoteContent-v2"}, {"EMUserDefaultLogMassDeletion", "EMUserDefaultLogMassDeletion"},
	{"EMUserDefaultLogMassDeletionAlertCancel", "EMUserDefaultLogMassDeletionAlertCancel"},
	{"EMUserDefaultLogMassDeletionAlertOption", "EMUserDefaultLogMassDeletionAlertOption"},
	{"EMUserDefaultLogMassDeletionAll", "EMUserDefaultLogMassDeletionAll"},
	{"EMUserDefaultLogMassDeletionGmailThreshold", "EMUserDefaultLogMassDeletionGmailThreshold"},
	{"EMUserDefaultLogMassDeletionInPersistence", "EMUserDefaultLogMassDeletionInPersistence"},
	{"EMUserDefaultLogRemoteContentLinksUnredacted", "LogRemoteContentLinksUnredacted"}, {"EMUserDefaultMarkAsReadBehavior", "MarkAsReadBehavior"},
	{"EMUserDefaultMessageConsideredUrgentHourLimit", "MessageConsideredUrgentHourLimit"},
	{"EMUserDefaultMessageSecurityExtension", "MessageSecurityExtension"},
	{"EMUserDefaultMutedThreadActionDidChangeNotification", "com.apple.mail.EMUserDefaultMutedThreadActionDidChangeNotification"},
	{"EMUserDefaultMutedThreadActionKey", "MutedThreadActionKey"}, {"EMUserDefaultMutedThreadActionMarkAsRead", "MarkAsRead"},
	{"EMUserDefaultMutedThreadActionMoveToArchiveOrDelete", "MoveToArchiveOrDelete"},
	{"EMUserDefaultNotificationPostingDelayTime", "NotificationPostingDelayTime"},
	{"EMUserDefaultOverrideAsGreymatterSupportedDevice", "OverrideAsGreymatterSupportedDevice"},
	{"EMUserDefaultOverrideGreymatterAvailability", "OverrideGreymatterAvailability"},
	{"EMUserDefaultPreferBIMIOverBrandedMail", "PreferBIMIOverBrandedMail"},
	{"EMUserDefaultPreferredGroupedSenderGrouping", "PreferredGroupedSenderGroupingLogic"},
	{"EMUserDefaultPreviousSuggestionsFollowUpFetchCompleted", "PreviousSuggestionsFollowUpFetchCompleted"},
	{"EMUserDefaultPreviouslyViewedHighlights", "PreviouslyViewedHighlights"}, {"EMUserDefaultProxyServerURL", "ProxyServerURL"},
	{"EMUserDefaultRemindMeDebugDate", "RemindMeDebugDate"}, {"EMUserDefaultRemoteContentAlertDate", "RemoteContentAlertDate"},
	{"EMUserDefaultRemoteContentRequestShortInterval", "RemoteContentRequestShortInterval"},
	{"EMUserDefaultRemoteContentVPNBannerHasBeenDismissed", "RemoteContentVPNBannerHasBeenDismissed"},
	{"EMUserDefaultRemoveTimeLimitForHighlights", "RemoveTimeLimitForHighlights"}, {"EMUserDefaultSearchFeedback", "SearchFeedback"},
	{"EMUserDefaultSearchFeedbackNextReset", "SearchFeedbackLastReset"}, {"EMUserDefaultSendSignEncryptSigned", "SendSignEncryptSigned"},
	{"EMUserDefaultShimmerHighlightsWhenAppearing", "ShimmerHighlightsWhenAppearing"}, {"EMUserDefaultShouldBlockSQLQueries", "ShouldBlockSQLQueries"},
	{"EMUserDefaultShouldBlockXPCQueue", "ShouldBlockXPCQueue"}, {"EMUserDefaultShouldDisableGroupingInPromotions", "ShouldDisableGroupingInPromotions"},
	{"EMUserDefaultShouldDisableGroupingInTransactions", "ShouldDisableGroupingInTransactions"},
	{"EMUserDefaultShouldDisableGroupingInUpdates", "ShouldDisableGroupingInUpdates"}, {"EMUserDefaultShouldHideHighlights", "ShouldHideHighlights"},
	{"EMUserDefaultShouldIgnoreBlackPearlRestrictions", "ShouldIgnoreBlackPearlRestrictions"},
	{"EMUserDefaultShouldIgnoreLocaleRestrictions", "ShouldIgnoreLocaleRestrictions"}, {"EMUserDefaultShowCategorizationState", "ShowCategorizationState"},
	{"EMUserDefaultShowCategoryAsTimeSensitiveImage", "ShowCategoryAsTimeSensitiveImage"}, {"EMUserDefaultShowDebugInfo", "ShowDebugInfo"},
	{"EMUserDefaultShowFCSFeedbackOptions", "ShowFCSFeedbackOptions"}, {"EMUserDefaultShowHelpMailLearnDate", "ShowHelpMailLearnDate"},
	{"EMUserDefaultShowSearchFeedbackPrompt", "ShowSearchFeedbackPrompt"}, {"EMUserDefaultShowSearchRelevanceInfo", "ShowSearchRelevanceInfo"},
	{"EMUserDefaultShownSendLaterDisclaimer", "ShownSendLaterDisclaimer"}, {"EMUserDefaultShownSendLaterOnboarding", "ShownSendLaterOnboarding"},
	{"EMUserDefaultSignUsingPKCS7MIME", "SignUsingPKCS7MIME"}, {"EMUserDefaultSimulateDelayedFreeSpaceStatus", "SimulateDelayedFreeSpaceStatus"},
	{"EMUserDefaultSimulateDelayedFreeSpaceStatusTime", "SimulateDelayedFreeSpaceStatusTime"},
	{"EMUserDefaultSimulateSensitiveContentSummarizationError", "SimulateSensitiveContentSummarizationError"},
	{"EMUserDefaultSkipEncryptedMailDeviceCheck", "SkipEncryptedMailDeviceCheck"},
	{"EMUserDefaultSuggestionsFollowUpDebugEndDate", "SuggestionsFollowUpDebugEndDate"},
	{"EMUserDefaultSuggestionsFollowUpDebugStartDate", "SuggestionsFollowUpDebugStartDate"},
	{"EMUserDefaultTimeSensitivePromotionsDescription", "TimeSensitivePromotionsDescription"},
	{"EMUserDefaultTimeSensitiveTransactionsDescription", "TimeSensitiveTransactionsDescription"},
	{"EMUserDefaultTimeSensitiveUpdatesDescription", "TimeSensitiveUpdatesDescription"},
	{"EMUserDefaultTopHitsInCommittedSearchLimit", "TopHitsInCommittedSearchLimit"}, {"EMUserDefaultUndoSendDelayTime", "UndoSendDelayTime"},
	{"EMUserDefaultUseFlaggedForCYUInsteadOfUrgent", "UseFlaggedForCYUInsteadOfUrgent"},
	{"EMUserDefaultUseLegacyMessageIDHashFormat", "UseLegacyMessageIDHashFormat"}, {"EMUserDefaultVerifyMessageBodyWithDKIM", "VerifyMessageBodyWithDKIM"},
	{"EMUserDefaultViewedPrimaryWithNoOnboarding", "ViewedPrimaryWithNoOnboarding"},
	{"EMUserDefaultsDidChangeNotification", "com.apple.mail.EMUserDefaultsDidChangeNotification"}, {"EMUserDefaultsMailAppGroup", "group.com.apple.mail"},
	{"EMVIPsDidChangeNotification", "VIPsDidChange"}, {"EMVIPsRemovedKey", "VIPsRemoved"}, {"EMVIPsUpdatedKey", "VIPsUpdated"},
	{"MFMailDropiCloudURL", "https://www.icloud.com/attachment/"}, {"kBiomeStream", "BiomeStream"},
	{"kEMBiomeBlackPearlStreamIdentifier", "Mail.Categorization"}, {"kEMBiomeStreamIdentifier", "mailIntelligence"},
	{"kEMEventNameAppBackground", "app_background"}, {"kEMEventNameAppLaunch", "app_launch"}, {"kEMEventNameAppResume", "app_resume"},
	{"kEMEventNameForwardDraftStarted", "forward_draft_started"}, {"kEMEventNameLinkClicked", "link_clicked"},
	{"kEMEventNameMessageListDisplayEnded", "message_list_display_ended"}, {"kEMEventNameMessageListDisplayStarted", "message_list_display_started"},
	{"kEMEventNameMessageMoved", "message_moved"}, {"kEMEventNameMessageViewEnd", "message_view_end"},
	{"kEMEventNameMessageViewStart", "message_view_start"}, {"kEMEventNameReplyDraftStarted", "reply_draft_started"},
	{"kEMPayloadKeyAccountID", "accountID"}, {"kEMPayloadKeyCategorizationEnabled", "categorization_enabled"}, {"kEMPayloadKeyCellStyle", "cell_style"},
	{"kEMPayloadKeyConversationID", "conversationID"}, {"kEMPayloadKeyDuration", "duration"}, {"kEMPayloadKeyGlobalMessageID", "globalMessageID"},
	{"kEMPayloadKeyMailboxType", "mailbox_type"}, {"kEMPayloadKeyMessageListType", "message_list_type"}, {"kEMPayloadKeyPersistentID", "persistentID"},
	{"kEMPayloadKeyPosition", "position"}, {"kEMPayloadKeyScheme", "scheme"}, {"kEMPayloadKeyScrolledToEnd", "scrolled_to_end"},
	{"kEMSearchableIndexAttachmentIdentifierPrefix", "attachment:"}, {"kEMSearchableIndexRichLinkIdentifierPrefix", "richLink:"},
};

static const char *const kFunctions[] = {
	"EMBIMIIncomingServerHighLevelDomainIsAllowlisted", "EMBIMIIncomingServerIsAllowlisted", "EMBIMIMailProviderDisplayNameForIncomingMailServer",
	"EMBlackPearlIsFeatureEnabled", "EMBlackPearlIsLanguageSupported", "EMCategoryFromSubtype", "EMCategoryTypeFromString",
	"EMFeatureOverride",
 "EMGroupedSenderGroupingDescription",
	"EMIsGreymatterAvailable", "EMIsGreymatterSupported", "EMLogAttachments", "EMLogBIMI", "EMLogCategoryMessageLoading", "EMLogCompose", "EMLogMailDrop",
	"EMLogSearch", "EMLogSearchableIndexStatus", "EMLogUtilities", "EMMailCleanupIsFeatureEnabled", "EMMarkAsReadBehaviorExplanation",
 "EMPrivacyProxyIsDisabledForNetwork", "EMRecodeDataToNetwork", "EMResetFeatureOverrides", "EMSetFeatureOverride",
	"EMShortStringForCategory", "EMShortStringFromCategoryType", "EMShortStringFromSubtype", "EMStringFromCategorizationState", "EMStringFromCategoryType",
	"EMStringFromSubtype", "NSStringFromEMSmartMailboxType", "_EMGenerativeModelsAvailabilityFeature",
	"_ef_log_EMBlockedSenderManager", "_ef_log_EMCategorizationSyncManager", "_ef_log_EMFocusController", "_ef_log_EMGroupedSenderCollectionItemID",
	"_ef_log_EMMailboxCategoryCloudStorage", "_ef_log_EMRemoteContentURLSession", "_ef_log_EMSMIMEUtilities", "_ef_log_EMServerConfiguration",
	"_groupedSenderMessageListItemsPropertiesAreEqual", "combineSets", "combinedMailboxScopeForMailboxScopes",
	"combinedMailboxScopeForMailboxScopesHelper", "hasMailboxPredicates", "hashForPredicate", "isExclusionPredicate",
 "mailboxObjectIDForConstantValue", "mailboxScopeForComparisonPredicate", "mailboxScopeForCompoundPredicate",
	"mailboxScopeForMailboxObjectIDValue", "mailboxScopeForMailboxTypeValue", "mailboxScopeForMessageObjectIDConstantValue", "mailboxScopeForNotPredicate",
	"mailboxScopeForPredicate", "mailboxScopeForThreadWithPredicate", "normalizedForNotCompoundPredicate",
	"otherMailboxScopeForSpecialMailboxScope", "predicateFromComparisonPredicateIgnoringKeyPaths", "predicateFromCompoundPredicateWithChangeBlock",
	"predicateFromPredicateIgnoringKeyPaths", "predicateFromPredicateIgnoringPredicates", "predicatesAreEqual", "predicatesByHashAreEqual",
	"predicatesByHashForPredicates", "resolveSetsForAnd", "resolveSetsForOr",
};

// Constants: data in __TEXT,__const with the bytes that macOS 26.7.3 has.
static const struct { const char *name; size_t size; unsigned long long bytes; } kConstants[] = {
	{"EMDatabaseIDUndefined", 8, 0xffffffffffffffffULL},
	{"EMFetchTypeBackground", 4, 0x0000000000400010ULL},
	{"EMFetchTypeCompacting", 4, 0x0000000000b0801dULL},
	{"EMFetchTypeForced", 4, 0x0000000000500031ULL},
	{"EMFetchTypeForcedAll", 4, 0x000000000060007dULL},
	{"EMFetchTypeLaunch", 4, 0x0000000000700074ULL},
	{"EMFetchTypePowerNap", 4, 0x0000000000a06000ULL},
	{"EMFetchTypePush", 4, 0x0000000000800120ULL},
	{"EMFetchTypeResume", 4, 0x000000000030007cULL},
	{"EMFetchTypeScheduled", 4, 0x0000000000d00210ULL},
	{"EMFetchTypeStandardMailbox", 4, 0x000000000020006dULL},
	{"EMFetchTypeUserInitiatedMailbox", 4, 0x000000000010006fULL},
	{"EMFetchTypeUserInitiatedUpdateMailboxList", 4, 0x0000000000c0006fULL},
	{"EMInstantAnswersDefaultLimit", 8, 0x0000000000000001ULL},
	{"EMInvalidCount", 8, 0xffffffffffffffffULL},
	{"EMMessageListDefaultSectionIndex", 8, 0x7fffffffffffffffULL},
	{"EMTopHitsQueryDefaultLimit", 8, 0x0000000000000002ULL},
	{"expectedNumberEmbeddingDistances", 8, 0x0000000000000003ULL},
	{"kBiomeDataVersion", 8, 0x0000000000000001ULL},
	{"kDaysInAMonth", 8, 0x000000000000001eULL},
	{"maxValidSqDistance", 8, 0x0000000000000004ULL},
	{"minValidSqDistance", 8, 0x0000000000000000ULL},
	{"spotlightRetrievalTypeSemantic", 8, 0x0000000000000002ULL},
	{"spotlightRetrievalTypeSyntactic", 8, 0x0000000000000001ULL},
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 171,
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
				else if (strstr(nm, "/AppleAccount.framework/") && ends_with(nm, "/AppleAccount")) ++has_ext;
				else if (strstr(nm, "/EmailFoundation.framework/") && ends_with(nm, "/EmailFoundation")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 5 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 2 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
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
	{"EMAccount", "EMObject"},
	{"EMAccountRepository", "EMRepository"},
	{"EMActivityObjectID", "EMObjectID"},
	{"EMBaseMessageListItem", "EMRepositoryObject"},
	{"EMCollectionItemIDStateCapturer", "EFListStateCapturer"},
	{"EMCreateMailboxChangeAction", "EMMailboxChangeAction"},
	{"EMDeleteMailboxChangeAction", "EMMailboxChangeAction"},
	{"EMDeliveryAccount", "EMAccount"},
	{"EMGroupedSender", "EMBaseMessageListItem"},
	{"EMGroupedSenderChange", "EMMessageListItemChange"},
	{"EMGroupedSenderObjectID", "EMObjectID"},
	{"EMHMERecipientCreationRequest", "AARequest"},
	{"EMHMERecipientCreationResponse", "AAResponse"},
	{"EMIMAPSyncError", "NSError"},
	{"EMMailbox", "EMRepositoryObject"},
	{"EMMailboxObjectID", "EMObjectID"},
	{"EMMailboxRepository", "EMRepository"},
	{"EMMessage", "EMBaseMessageListItem"},
	{"EMMessageCategoryChangeAction", "EMMessageChangeAction"},
	{"EMMessageCategoryFeedbackAction", "EMMessageCategoryChangeAction"},
	{"EMMessageConversationFlagChangeAction", "EMMessageChangeAction"},
	{"EMMessageDeleteAction", "EMMessageChangeAction"},
	{"EMMessageDeleteAllAction", "EMMessageChangeAction"},
	{"EMMessageFlagChangeAction", "EMMessageChangeAction"},
	{"EMMessageFlagChangeAllAction", "EMMessageFlagChangeAction"},
	{"EMMessageFollowUpAction", "EMMessageChangeAction"},
	{"EMMessageList", "EMQueryingCollection"},
	{"EMMessageObjectID", "EMObjectID"},
	{"EMMessageReadLaterAction", "EMMessageChangeAction"},
	{"EMMessageRepository", "EMRepository"},
	{"EMMessageRestoreModelCategoryForAllMessagesChangeAction", "EMMessageChangeAction"},
	{"EMMessageTransferAction", "EMMessageChangeAction"},
	{"EMMessageTransferAllAction", "EMMessageTransferAction"},
	{"EMModifyHighImpactAction", "EMMessageChangeAction"},
	{"EMMoveMailboxChangeAction", "EMMailboxChangeAction"},
	{"EMQueryingCollection", "EMRepositoryObject"},
	{"EMReceivingAccount", "EMAccount"},
	{"EMRemoteContentURLCache", "NSURLCache"},
	{"EMRenameMailboxChangeAction", "EMMailboxChangeAction"},
	{"EMRepositoryObject", "EMObject"},
	{"EMSearchableIndexUserQuery", "EMSearchableIndexQuery"},
	{"EMSenderBlockingAction", "EMMessageChangeAction"},
	{"EMSenderRepository", "EMRepository"},
	{"EMSmartMailbox", "EMMailbox"},
	{"EMSortableMessage", "EMObject"},
	{"EMSuppressNotAuthenticatedAction", "EMMessageChangeAction"},
	{"EMThread", "EMQueryingCollection"},
	{"EMThreadObjectID", "EMObjectID"},
	{"EMUndoMessageAction", "EMMessageChangeAction"},
	{"EMUnsubscribeAction", "EMMessageChangeAction"},
	{"_EMAttachmentContentItem", "EMObject"},
	{"_EMSpecialMailboxScope", "EMMailboxScope"},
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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"emPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"emPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"emPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"emPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"emClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"emClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"emClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"emClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

/* What one side of the app group writes through em_userDefaults, the other side reads by the name of the group. */
static int check_user_defaults(void)
{
	NSUserDefaults *shared = [NSUserDefaults em_userDefaults];
	if (![shared isKindOfClass:[NSUserDefaults class]] || shared != [NSUserDefaults em_userDefaults]) {
		fprintf(stderr, "FAIL em_userDefaults: no shared object\n"); return 1;
	}
	NSString *key = @"DarlingEmailTest", *value = [[NSProcessInfo processInfo] globallyUniqueString];
	NSUserDefaults *group = [[[NSUserDefaults alloc] initWithSuiteName:EMUserDefaultsMailAppGroup] autorelease];
	[shared setObject:value forKey:key];
	int f = [[group stringForKey:key] isEqualToString:value] ? 0 : 1;
	if ([[NSUserDefaults standardUserDefaults] objectForKey:key]) f = 1;
	[shared removeObjectForKey:key];
	if (f) fprintf(stderr, "FAIL em_userDefaults: not the app group\n");
	NSMutableSet *names = [NSMutableSet set];
	for (NSUInteger color = 0; color < 7; ++color) if ([shared displayNameForFlagColor:color].length) [names addObject:[shared displayNameForFlagColor:color]];
	if (names.count != 7 || [shared displayNameForFlagColor:7]) { fprintf(stderr, "FAIL names of flag colors\n"); ++f; }
	return f;
}

static int check_layout(void)
{
	NSString *base = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Mail"];
	NSURL *info = [EMPersistenceLayoutManager persistenceInfoFile];
	if ([[EMPersistenceLayoutManager baseMailDirectoryPath] isEqualToString:base]
	    && [[EMPersistenceLayoutManager unresolvedBaseMailDirectoryPath] isEqualToString:base]
	    && [[EMPersistenceLayoutManager nonContainerizedBaseMailDirectoryPath] isEqualToString:base]
	    && [info isKindOfClass:[NSURL class]] && [info isFileURL] && [[info path] isEqualToString:[base stringByAppendingPathComponent:EMFileNamePersistenceInfo]]
	    && [[EMPersistenceLayoutManager topLevelDirectoryNameForPersistenceLayoutVersion:10] isEqualToString:@"V10"]) return 0;
	fprintf(stderr, "FAIL EMPersistenceLayoutManager: paths\n");
	return 1;
}

static int check_bool_observer(void)
{
	int f = 0;
	NSString *key = @"DarlingEmailTestSwitch";
	NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
	Class cls = NSClassFromString(@"EMNSUserDefaultsBoolObserver");
	NSMutableArray *seen = [NSMutableArray array];
	void (^handler)(NSString *, BOOL) = ^(NSString *changed, BOOL enabled) { [seen addObject:[NSString stringWithFormat:@"%d%d", [changed isEqual:key], enabled]]; };
	[defaults removeObjectForKey:key];
	@autoreleasepool {
		id observer = [[cls alloc] initWithUserDefaultKey:key keyRepresentsDisabled:YES handler:handler];
		if (!observer || seen.count) { fprintf(stderr, "FAIL observer before a change\n"); ++f; }
		[defaults setBool:YES forKey:key];
		[defaults setBool:NO forKey:key];
		if (![seen isEqual:(@[@"10", @"11"])]) { fprintf(stderr, "FAIL key for disabled: %s\n", seen.description.UTF8String); ++f; }
		[defaults setBool:NO forKey:key];
		if (seen.count != 3) { fprintf(stderr, "FAIL same value again\n"); ++f; }
		[observer release];
		[seen removeAllObjects];
		[defaults setBool:YES forKey:key];
		if (seen.count) { fprintf(stderr, "FAIL released observer still calls\n"); ++f; }
	}
	@autoreleasepool {
		id observer = [[cls alloc] initWithUserDefaults:defaults keyPath:key keyRepresentsDisabled:NO handler:handler];
		[defaults setBool:NO forKey:key];
		if (![seen isEqual:@[@"10"]]) { fprintf(stderr, "FAIL key for enabled: %s\n", seen.description.UTF8String); ++f; }
		[observer release];
	}
	[defaults removeObjectForKey:key];
	return f;
}

@interface MockEMWebConfig : NSObject {
@public
	NSMutableDictionary *handlers;
	id ucc;
	int setCalls;
}
- (void)setURLSchemeHandler:(id)h forURLScheme:(NSString *)s;
- (id)urlSchemeHandlerForURLScheme:(NSString *)s;
- (id)userContentController;
@end
@implementation MockEMWebConfig
- (instancetype)init { self = [super init]; if (self) handlers = [[NSMutableDictionary alloc] init]; return self; }
- (void)dealloc { [handlers release]; [ucc release]; [super dealloc]; }
- (void)setURLSchemeHandler:(id)h forURLScheme:(NSString *)s {
	++setCalls;
	if ([handlers objectForKey:s]) [NSException raise:NSInvalidArgumentException format:@"dup %@", s];
	[handlers setObject:h forKey:s];
}
- (id)urlSchemeHandlerForURLScheme:(NSString *)s { return [handlers objectForKey:s]; }
- (id)userContentController { return ucc; }
@end

@interface MockEMThrowConfig : NSObject
- (void)setURLSchemeHandler:(id)h forURLScheme:(NSString *)s;
@end
@implementation MockEMThrowConfig
- (void)setURLSchemeHandler:(id)h forURLScheme:(NSString *)s {
	(void)h; [NSException raise:NSInvalidArgumentException format:@"reject %@", s];
}
@end

@interface MockEMUCC : NSObject {
@public
	NSMutableDictionary *handlers;
	int removals;
}
- (void)addScriptMessageHandler:(id)h name:(NSString *)n;
- (void)removeScriptMessageHandlerForName:(NSString *)n;
@end
@implementation MockEMUCC
- (instancetype)init { self = [super init]; if (self) handlers = [[NSMutableDictionary alloc] init]; return self; }
- (void)dealloc { [handlers release]; [super dealloc]; }
- (void)addScriptMessageHandler:(id)h name:(NSString *)n { [handlers setObject:h forKey:n]; }
- (void)removeScriptMessageHandlerForName:(NSString *)n { ++removals; [handlers removeObjectForKey:n]; }
@end

@interface MockEMUCCAddOnly : NSObject { @public id added; }
- (void)addScriptMessageHandler:(id)h name:(NSString *)n;
@end
@implementation MockEMUCCAddOnly
- (void)dealloc { [added release]; [super dealloc]; }
- (void)addScriptMessageHandler:(id)h name:(NSString *)n { (void)n; [added release]; added = [h retain]; }
@end

@interface MockEMWebView : NSObject { @public id cfg; }
- (id)configuration;
@end
@implementation MockEMWebView
- (void)dealloc { [cfg release]; [super dealloc]; }
- (id)configuration { return cfg; }
@end

@interface MockEMMsg : NSObject { @public id payload; }
- (id)body;
@end
@implementation MockEMMsg
- (void)dealloc { [payload release]; [super dealloc]; }
- (id)body { return payload; }
@end

@interface MockEMTask : NSObject { @public NSError *err; }
- (void)didFailWithError:(NSError *)e;
@end
@implementation MockEMTask
- (void)dealloc { [err release]; [super dealloc]; }
- (void)didFailWithError:(NSError *)e { [err release]; err = [e retain]; }
@end

static EMWebViewScriptHandler *make_script_handler(id wv, NSString *key, id *outBody, int *outCalls)
{
	int tag = 42;
	return [EMWebViewScriptHandler addScriptHandlerForWebView:wv key:key handler:^(id body) {
		if (tag == 42) { *outCalls += 1; *outBody = body; }
	}];
}

static int check_compose_helpers(void)
{
	int f = 0;
	NSNumber *bad = [NSNumber numberWithInt:1];
	NSObject *plain = [[[NSObject alloc] init] autorelease];

	EMHideMyEmail *hme1 = [EMHideMyEmail sharedInstance], *hme2 = [EMHideMyEmail sharedInstance];
	if (!hme1 || hme1 != hme2 || ![hme1 isKindOfClass:[EMHideMyEmail class]]) {
		fprintf(stderr, "FAIL EMHideMyEmail sharedInstance\n"); ++f;
	}

	EMRemoteContentURLCache *cache = [[[EMRemoteContentURLCache alloc] init] autorelease];
	NSURLCache *urlCache = [[[NSURLCache alloc] init] autorelease];
	EMRemoteContentURLSession *sess = [[EMRemoteContentURLSession alloc] initWithCache:cache];
	EMRemoteContentURLSession *sessUrl = [[EMRemoteContentURLSession alloc] initWithCache:(id)urlCache];
	EMRemoteContentURLSession *badSess = [[EMRemoteContentURLSession alloc] initWithCache:(id)bad];
	if (!sess || [sess cache] != cache || !sessUrl || [sessUrl cache] != (id)urlCache || !badSess || [badSess cache] != nil) {
		fprintf(stderr, "FAIL EMRemoteContentURLSession\n"); ++f;
	}

	NSMutableString *pfx = [NSMutableString stringWithString:@"X-Test-RC-"];
	EMRemoteContentURLSchemeHandler *sh = [[EMRemoteContentURLSchemeHandler alloc]
		initWithSession:sess schemePrefix:pfx allowProxying:YES];
	[pfx setString:@"mut-"];
	EMRemoteContentURLSchemeHandler *shBad = [[EMRemoteContentURLSchemeHandler alloc]
		initWithSession:(id)bad schemePrefix:(id)bad allowProxying:NO];
	EMRemoteContentURLSchemeHandler *shInv = [[EMRemoteContentURLSchemeHandler alloc]
		initWithSession:sess schemePrefix:@"1bad scheme-" allowProxying:NO];
	if (!sh || [sh session] != sess || ![[sh schemePrefix] isEqualToString:@"X-Test-RC-"] || ![sh allowProxying] ||
	    ![[sh remoteContentHTTPScheme] isEqualToString:@"x-test-rc-http"] ||
	    ![[sh remoteContentHTTPSScheme] isEqualToString:@"x-test-rc-https"] ||
	    !shBad || [shBad session] != nil || [shBad schemePrefix] != nil || [shBad allowProxying] ||
	    [shBad remoteContentHTTPScheme] != nil || !shInv || [shInv remoteContentHTTPScheme] != nil) {
		fprintf(stderr, "FAIL EMRemoteContentURLSchemeHandler init\n"); ++f;
	}

	MockEMWebConfig *cfg = [[MockEMWebConfig alloc] init];
	[cfg->handlers setObject:plain forKey:@"x-test-rc-http"];
	[sh setOnWebViewConfiguration:cfg];
	[sh setOnWebViewConfiguration:cfg];
	[shBad setOnWebViewConfiguration:cfg];
	[shInv setOnWebViewConfiguration:cfg];
	[sh setOnWebViewConfiguration:plain];
	[sh setOnWebViewConfiguration:nil];
	MockEMThrowConfig *tcfg = [[[MockEMThrowConfig alloc] init] autorelease];
	[sh setOnWebViewConfiguration:tcfg];
	if (cfg->setCalls != 1 || [cfg->handlers objectForKey:@"x-test-rc-http"] != plain ||
	    [cfg->handlers objectForKey:@"x-test-rc-https"] != sh) {
		fprintf(stderr, "FAIL setOnWebViewConfiguration\n"); ++f;
	}

	MockEMTask *task = [[MockEMTask alloc] init];
	[sh webView:nil startURLSchemeTask:task];
	[sh webView:nil startURLSchemeTask:nil];
	[sh webView:nil startURLSchemeTask:plain];
	[sh webView:nil stopURLSchemeTask:task];
	if (!task->err || ![[task->err domain] isEqualToString:NSURLErrorDomain] || [task->err code] != NSURLErrorCancelled) {
		fprintf(stderr, "FAIL startURLSchemeTask\n"); ++f;
	}

	MockEMUCC *ucc = [[MockEMUCC alloc] init];
	cfg->ucc = [ucc retain];
	MockEMWebView *wv = [[MockEMWebView alloc] init];
	wv->cfg = [cfg retain];
	id received = nil;
	int calls = 0;
	NSMutableString *keyMut = [NSMutableString stringWithString:@"composeReady"];
	EMWebViewScriptHandler *wsh = make_script_handler(wv, keyMut, &received, &calls);
	[keyMut setString:@"mutated"];
	MockEMMsg *msg = [[MockEMMsg alloc] init];
	msg->payload = [@"ok" retain];
	[wsh userContentController:ucc didReceiveScriptMessage:msg];
	if (calls != 1 || ![received isEqualToString:@"ok"]) { fprintf(stderr, "FAIL script msg body\n"); ++f; }
	[wsh userContentController:ucc didReceiveScriptMessage:nil];
	[wsh userContentController:ucc didReceiveScriptMessage:plain];
	EMWebViewScriptHandler *bareWsh = [[[EMWebViewScriptHandler alloc] init] autorelease];
	[bareWsh userContentController:ucc didReceiveScriptMessage:msg];
	MockEMWebConfig *cfg2 = [[[MockEMWebConfig alloc] init] autorelease];
	MockEMUCCAddOnly *ucc2 = [[[MockEMUCCAddOnly alloc] init] autorelease];
	cfg2->ucc = [ucc2 retain];
	MockEMWebView *wv2 = [[[MockEMWebView alloc] init] autorelease];
	wv2->cfg = [cfg2 retain];
	EMWebViewScriptHandler *wsh2 = make_script_handler(wv2, @"k2", &received, &calls);
	EMWebViewScriptHandler *wshPlain = make_script_handler(plain, @"kp", &received, &calls);
	if (!wsh || ![[wsh name] isEqualToString:@"composeReady"] || [ucc->handlers objectForKey:@"composeReady"] != wsh ||
	    ucc->removals != 1 || calls != 2 || received != nil || !wsh2 || ucc2->added != wsh2 || !wshPlain ||
	    [EMWebViewScriptHandler addScriptHandlerForWebView:wv key:@"composeReady" handler:nil] != nil ||
	    ucc->removals != 1 || [EMWebViewScriptHandler addScriptHandlerForWebView:nil key:@"k" handler:^(id b){(void)b;}] != nil ||
	    [EMWebViewScriptHandler addScriptHandlerForWebView:wv key:(id)bad handler:^(id b){(void)b;}] != nil ||
	    [EMWebViewScriptHandler addScriptHandlerForWebView:wv key:@"" handler:^(id b){(void)b;}] != nil) {
		fprintf(stderr, "FAIL EMWebViewScriptHandler\n"); ++f;
	}

	[msg release]; [wv release]; [ucc release]; [task release]; [cfg release];
	[shInv release]; [shBad release]; [sh release]; [badSess release]; [sessUrl release]; [sess release];
	return f;
}

@interface MockEMEndpoint : NSObject {
	int *_deallocCount;
}
- (instancetype)initWithDeallocCount:(int *)count;
@end
@implementation MockEMEndpoint
- (instancetype)initWithDeallocCount:(int *)count
{
	if ((self = [super init])) _deallocCount = count;
	return self;
}
- (void)dealloc
{
	if (_deallocCount) ++(*_deallocCount);
	[super dealloc];
}
@end

static int check_daemon_interface(void)
{
	int f = 0;
	if (![EMHideMyEmail instancesRespondToSelector:@selector(isAvailable)] ||
	    [[EMHideMyEmail sharedInstance] isAvailable]) {
		fprintf(stderr, "FAIL EMHideMyEmail isAvailable\n"); ++f;
	}
	if (![EMDaemonInterface instancesRespondToSelector:@selector(initWithDirectConnectionToMaild)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(initWithListenerEndpoint:)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(checkInMailAppEndpoint:)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(listenerEndpoint)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(vipManager)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(mailboxRepository)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(messageRepository)] ||
	    ![EMDaemonInterface instancesRespondToSelector:@selector(senderRepository)]) {
		fprintf(stderr, "FAIL EMDaemonInterface selectors missing\n");
		return f + 1;
	}

	int ep1Dealloc = 0, ep2Dealloc = 0;
	@autoreleasepool {
		MockEMEndpoint *ep1 = [[MockEMEndpoint alloc] initWithDeallocCount:&ep1Dealloc];
		MockEMEndpoint *ep2 = [[MockEMEndpoint alloc] initWithDeallocCount:&ep2Dealloc];
		EMDaemonInterface *direct = [[EMDaemonInterface alloc] initWithDirectConnectionToMaild];
		if (!direct || [direct listenerEndpoint] != nil) { fprintf(stderr, "FAIL initWithDirectConnectionToMaild\n"); ++f; }
		[direct checkInMailAppEndpoint:ep1];
		[ep1 release];
		if ([direct listenerEndpoint] != ep1 || ep1Dealloc != 0) { fprintf(stderr, "FAIL checkInMailAppEndpoint retain\n"); ++f; }
		[direct checkInMailAppEndpoint:ep2];
		[ep2 release];
		if ([direct listenerEndpoint] != ep2 || ep2Dealloc != 0) { fprintf(stderr, "FAIL checkInMailAppEndpoint replace\n"); ++f; }
		[direct checkInMailAppEndpoint:nil];
		if ([direct listenerEndpoint] != nil) { fprintf(stderr, "FAIL checkInMailAppEndpoint clear\n"); ++f; }
		[direct release];
		if (ep1Dealloc != 0 || ep2Dealloc != 0) { fprintf(stderr, "FAIL listenerEndpoint not autoreleased\n"); ++f; }
	}
	if (ep1Dealloc != 1 || ep2Dealloc != 1) { fprintf(stderr, "FAIL endpoint dealloc %d/%d\n", ep1Dealloc, ep2Dealloc); ++f; }

	int ep3Dealloc = 0, vipDealloc = 0, mbDealloc = 0, msgDealloc = 0, sndDealloc = 0;
	static char kRepoCanaryKey;
	@autoreleasepool {
		MockEMEndpoint *ep3 = [[MockEMEndpoint alloc] initWithDeallocCount:&ep3Dealloc];
		EMDaemonInterface *iface = [[EMDaemonInterface alloc] initWithListenerEndpoint:ep3];
		[ep3 release];
		if (!iface || [iface listenerEndpoint] != ep3) { fprintf(stderr, "FAIL initWithListenerEndpoint:\n"); ++f; }
		EMVIPManager *vip1 = [iface vipManager], *vip2 = [iface vipManager];
		EMMailboxRepository *mb1 = [iface mailboxRepository], *mb2 = [iface mailboxRepository];
		EMMessageRepository *msg1 = [iface messageRepository], *msg2 = [iface messageRepository];
		EMSenderRepository *snd1 = [iface senderRepository], *snd2 = [iface senderRepository];
		if (![vip1 isKindOfClass:[EMVIPManager class]] || vip1 != vip2 ||
		    ![mb1 isKindOfClass:[EMMailboxRepository class]] || mb1 != mb2 ||
		    ![msg1 isKindOfClass:[EMMessageRepository class]] || msg1 != msg2 ||
		    ![snd1 isKindOfClass:[EMSenderRepository class]] || snd1 != snd2) {
			fprintf(stderr, "FAIL EMDaemonInterface repositories\n"); ++f;
		}
		MockEMEndpoint *cVip = [[MockEMEndpoint alloc] initWithDeallocCount:&vipDealloc];
		MockEMEndpoint *cMb = [[MockEMEndpoint alloc] initWithDeallocCount:&mbDealloc];
		MockEMEndpoint *cMsg = [[MockEMEndpoint alloc] initWithDeallocCount:&msgDealloc];
		MockEMEndpoint *cSnd = [[MockEMEndpoint alloc] initWithDeallocCount:&sndDealloc];
		objc_setAssociatedObject(vip1, &kRepoCanaryKey, cVip, OBJC_ASSOCIATION_RETAIN); [cVip release];
		objc_setAssociatedObject(mb1, &kRepoCanaryKey, cMb, OBJC_ASSOCIATION_RETAIN); [cMb release];
		objc_setAssociatedObject(msg1, &kRepoCanaryKey, cMsg, OBJC_ASSOCIATION_RETAIN); [cMsg release];
		objc_setAssociatedObject(snd1, &kRepoCanaryKey, cSnd, OBJC_ASSOCIATION_RETAIN); [cSnd release];
		EMDaemonInterface *other = [[EMDaemonInterface alloc] initWithListenerEndpoint:nil];
		if (!other || [other listenerEndpoint] != nil ||
		    [other vipManager] != vip1 || [other mailboxRepository] == mb1 ||
		    [other messageRepository] == msg1 || [other senderRepository] == snd1) {
			fprintf(stderr, "FAIL EMDaemonInterface per-instance isolation\n"); ++f;
		}
		[other release];
		[iface release];
		if (ep3Dealloc != 0 || vipDealloc != 0 || mbDealloc != 0 || msgDealloc != 0 || sndDealloc != 0) {
			fprintf(stderr, "FAIL daemon interface getter autorelease: %d/%d/%d/%d/%d\n", ep3Dealloc, vipDealloc, mbDealloc, msgDealloc, sndDealloc); ++f;
		}
	}
	if (ep3Dealloc != 1 || vipDealloc != 0 /* one VIP manager for all interfaces */ || mbDealloc != 1 || msgDealloc != 1 || sndDealloc != 1) {
		fprintf(stderr, "FAIL daemon interface dealloc: %d/%d/%d/%d/%d\n", ep3Dealloc, vipDealloc, mbDealloc, msgDealloc, sndDealloc); ++f;
	}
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
		id made = [NSClassFromString(@"EMDaemonInterface") alloc];
		if ([made performSelector:NSSelectorFromString(@"initWithDarling:test:") withObject:nil withObject:nil] != made || [made performSelector:NSSelectorFromString(@"initialDarlingTest")]) { fprintf(stderr, "FAIL unknown initializer\n"); ++f; }
		[made release];
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (size_t i = 0; i < sizeof(kConstants) / sizeof(kConstants[0]); ++i) {
			const void *value = dlsym(h, kConstants[i].name);
			f += check_sym_owner((void *)value, hdr, kConstants[i].name);
			Dl_info info;
			unsigned long size = 0;
			const uint8_t *text = value && dladdr(value, &info) ? getsectiondata((const struct mach_header_64 *)info.dli_fbase, "__TEXT", "__const", &size) : NULL;
			if (!text || (const uint8_t *)value < text || (const uint8_t *)value >= text + size || memcmp(value, &kConstants[i].bytes, kConstants[i].size)) {
				fprintf(stderr, "FAIL constant %s\n", kConstants[i].name);
				++f;
			}
		}
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		if (kEMMailSearchUIBiomeLoggerMaximumMessagesCountInSection != 100) { fprintf(stderr, "FAIL C constants\n"); ++f; }
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		f += check_user_defaults();
		f += check_layout();
		f += check_bool_observer();
		f += check_compose_helpers();
		f += check_daemon_interface();
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL email_test: %d\n", f); return 1; }
		printf("PASS: email_test\n");
		return 0;
	}
}
