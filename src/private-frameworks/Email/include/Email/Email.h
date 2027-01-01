/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAIL_H
#define EMAIL_H

#include <stdint.h>
#import <Foundation/Foundation.h>
#import <AppleAccount/AARequest.h>
#import <AppleAccount/AAResponse.h>
#import <EmailFoundation/EmailFoundation.h>

#ifndef EMAIL_EXPORT
#define EMAIL_EXPORT __attribute__((visibility("default")))
#endif

EMAIL_EXPORT extern NSString * const EMAccountSchemeDataAccess;
EMAIL_EXPORT extern NSString * const EMAccountSchemeEWS;
EMAIL_EXPORT extern NSString * const EMAccountSchemeIMAP;
EMAIL_EXPORT extern NSString * const EMAccountSchemeLocal;
EMAIL_EXPORT extern NSString * const EMAccountSchemePOP;
EMAIL_EXPORT extern NSString * const EMAccountsChangedNotification;
EMAIL_EXPORT extern NSString * const EMAccountsChangedNotificationAccountsKey;
EMAIL_EXPORT extern NSString * const EMActivityFetchStateKey;
EMAIL_EXPORT extern NSString * const EMActivityKindFetch;
EMAIL_EXPORT extern NSString * const EMActivityLastSuccessfulUpdateKey;
EMAIL_EXPORT extern NSString * const EMActivityMailboxObjectIDKey;
EMAIL_EXPORT extern NSString * const EMActivityUseIsIndeterminateForFetchStateKey;
EMAIL_EXPORT extern NSString * const EMAppleMailForwardURLScheme;
EMAIL_EXPORT extern NSString * const EMAppleMailHandoffPayloadURLScheme;
EMAIL_EXPORT extern NSString * const EMAppleMailReplyURLScheme;
EMAIL_EXPORT extern NSString * const EMAppleMailShowVIPMessagesURLScheme;
EMAIL_EXPORT extern NSString * const EMAppleMailShowVIPSettingsURLScheme;
EMAIL_EXPORT extern NSString * const EMAppleMailURLScheme;
EMAIL_EXPORT extern NSString * const EMAppleMailboxURLScheme;
EMAIL_EXPORT extern NSString * const EMBlockedSenderManagerAddedBlockedSendersKey;
EMAIL_EXPORT extern NSString * const EMBlockedSenderManagerBlockedListDidChangeNotification;
EMAIL_EXPORT extern NSString * const EMBlockedSenderManagerBlockedSendersKey;
EMAIL_EXPORT extern NSString * const EMBlockedSenderManagerIsBlockedSenderEnabledKey;
EMAIL_EXPORT extern NSString * const EMBlockedSenderManagerRemovedBlockedSendersKey;
EMAIL_EXPORT extern NSString * const EMBlockedSenderOptionsDidChangeNotification;
EMAIL_EXPORT extern NSString * const EMContactStoreErrorDomain;
EMAIL_EXPORT extern NSString * const EMContactStoreErrorKeyAddress;
EMAIL_EXPORT extern NSString * const EMContentRepresentationNetworkTransportKey;
EMAIL_EXPORT extern NSString * const EMContentRepresentationTypeEmailMessage;
EMAIL_EXPORT extern NSString * const EMContentRepresentationTypeHTML;
EMAIL_EXPORT extern NSString * const EMContentRepresentationTypePlainText;
EMAIL_EXPORT extern NSString * const EMContentRepresentationTypeRaw;
EMAIL_EXPORT extern NSString * const EMDaemonMailAppConfiguredNotification;
EMAIL_EXPORT extern NSString * const EMDaemonServiceAvailabilityNotification;
EMAIL_EXPORT extern NSString * const EMDaemonServiceName;
EMAIL_EXPORT extern NSString * const EMDirectoryNameLostAndFound;
EMAIL_EXPORT extern NSString * const EMDirectoryNameMail;
EMAIL_EXPORT extern NSString * const EMDirectoryNameV1MailData;
EMAIL_EXPORT extern NSString * const EMDirectoryNameVersionedMailData;
EMAIL_EXPORT extern NSString * const EMErrorDomain;
EMAIL_EXPORT extern NSString * const EMFileNamePersistenceInfo;
EMAIL_EXPORT extern NSString * const EMGenerativeModelsOnDemandSummarizationAvailabilityDidChange;
EMAIL_EXPORT extern NSString * const EMGenerativeModelsSmartReplyAvailabilityDidChange;
EMAIL_EXPORT extern NSString * const EMGenerativeModelsSummarizationAvailabilityDidChange;
EMAIL_EXPORT extern NSString * const EMGroupedSenderKeyPathUnseenCount;
EMAIL_EXPORT extern NSString * const EMHeaderTagHMEAddress;
EMAIL_EXPORT extern NSString * const EMHeaderTagHMEForwardingAddress;
EMAIL_EXPORT extern NSString * const EMHeaderTagHMESenderAddress;
EMAIL_EXPORT extern NSString * const EMHeaderTagIsHMEReply;
EMAIL_EXPORT extern NSString * const EMHideMyEmailErrorDomain;
EMAIL_EXPORT extern NSString * const EMHideMyEmailTwoFactorSystemPreferenceURL;
EMAIL_EXPORT extern NSString * const EMHideMyEmailmacOSSystemPreferencesURL;
EMAIL_EXPORT extern NSString * const EMMailAppBundleIdentifier;
EMAIL_EXPORT extern NSString * const EMMailDropAttachmentMarkupFormat;
EMAIL_EXPORT extern NSString * const EMMailDropBannerClass;
EMAIL_EXPORT extern NSString * const EMMailDropImageArchiveName;
EMAIL_EXPORT extern NSString * const EMMailDropItemClass;
EMAIL_EXPORT extern NSString * const EMMailDropMetadataClass;
EMAIL_EXPORT extern NSString * const EMMailDropMetadataExpiration;
EMAIL_EXPORT extern NSString * const EMMailDropMetadataFilename;
EMAIL_EXPORT extern NSString * const EMMailDropMetadataSize;
EMAIL_EXPORT extern NSString * const EMMailDropMetadataURL;
EMAIL_EXPORT extern NSString * const EMMailDropThumbnailClass;
EMAIL_EXPORT extern NSString * const EMMailToURLScheme;
EMAIL_EXPORT extern NSString * const EMMailboxObjectIDURLSchemeEphemeral;
EMAIL_EXPORT extern NSString * const EMMessageIDURLScheme;
EMAIL_EXPORT extern NSString * const EMMessageListAddedItemsExtraInfoKeySnippetHintsByObjectID;
EMAIL_EXPORT extern NSString * const EMMessageListAddedItemsExtraInfoKeyUnreadMessageIDs;
EMAIL_EXPORT extern NSString * const EMMessageListChangedItemsExtraInfoKeyChangesByObjectID;
EMAIL_EXPORT extern NSString * const EMMessageListChangedItemsExtraInfoKeyInstantAnswer;
EMAIL_EXPORT extern NSString * const EMMessageListChangedItemsExtraInfoKeyPrecachedItems;
EMAIL_EXPORT extern NSString * const EMMessageListExtraInfoKeyCollectionItemIDBySections;
EMAIL_EXPORT extern NSString * const EMMessageListExtraInfoKeyLocalSearchInfo;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathAttachmentCount;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathAuthenticationState;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathBccAddress;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathBccDisplayName;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathBrandIndicatorLocation;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathBusinessID;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathBusinessLogoID;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCCList;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCategoryHighImpact;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCategorySubtype;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCategoryType;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCcAddress;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCcDisplayName;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathConversationID;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathConversationNotificationLevel;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathCount;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathDate;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathDisplayDate;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathDisplayMessageItemID;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathFlagColors;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathFlags;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathFollowUpEndDate;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathFollowUpIsActive;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathFollowUpStartDate;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathGeneratedSummary;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathGeneratedSummarySynopsis;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathGeneratedSummaryTopLine;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathGeneratedSummaryUrgent;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathHasAttachments;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathHasUnflagged;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathIsBlocked;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathIsCCMe;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathIsToMe;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathIsUrgent;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathIsVIP;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMailboxAccountID;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMailboxObjectIDs;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMailboxObjectIDsURLAbsoluteString;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMailboxType;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMailboxes;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMessageColor;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMessageFlagColor;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMessageFlagFlagged;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMessageFlagRead;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMessageFlagTouchedByCleanup;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathMessageSize;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathPriority;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathReadLaterDate;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathReadLaterIsActive;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSearchBody;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSearchResultType;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSearchSubject;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSendLaterDate;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSenderAddress;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSenderDisplayName;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSenderList;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSpotlightQueryString;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSubject;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathSummary;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathToAddress;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathToDisplayName;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathToList;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathUnsubscribeType;
EMAIL_EXPORT extern NSString * const EMMessageListItemKeyPathUserQueryString;
EMAIL_EXPORT extern NSString * const EMMessageListItemQueryOptionUpdateDisplayDate;
EMAIL_EXPORT extern NSString * const EMMessageListQueryOptionPrecacheAndIncludeItemWithObjectIDInInitialBatch;
EMAIL_EXPORT extern NSString * const EMMessageListQueryOptionPrecacheItemsInInitialBatchWithCount;
EMAIL_EXPORT extern NSString * const EMMessageListQueryOptionSectionPredicates;
EMAIL_EXPORT extern NSString * const EMMessageListQueryOptionShouldSectionItemsRemainInSection;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneAttachmentNames;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneAttachmentTypes;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneAuthor;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneAuthorEmailAddresses;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneEmailAddresses;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneOther;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneRecipientEmailAddresses;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneRecipients;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneSubject;
EMAIL_EXPORT extern NSString * const EMMessageSnippetHintZoneTextContent;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightArrivalActualTimeKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightArrivalGateKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightArrivalTerminalKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightCarrierWebsiteKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightDepartureActualTimeKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightDepartureGateKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightDepartureTerminalKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightDivertedAirportKey;
EMAIL_EXPORT extern NSString * const EMParsecInstantAnswersFlightStatusKey;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyAttachmentsIndexed;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyAttachmentsToIndex;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexPaused;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexableAttachments;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexableMessages;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexableRemoteAttachments;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexableRemoteMessages;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexingEnabledForBudgeted;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexingEnabledForFastPass;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyIndexingEnabledForMaintenance;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMailboxesNeedingReconcilication;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessageBodiesIndexed;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessageData;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessageDataDeleted;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessages;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessagesDeleted;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessagesInLargestRemoteAccount;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessagesIndexed;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessagesMarkedAsJournaled;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessagesToIndex;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyMessagesToRedonate;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyPercentIndexedLastMonth;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyPercentIndexedLastTwoDays;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyPercentUnindexedBodiesInFrecentMailboxes;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyProtectedDataAvailable;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyProtectedMessageData;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyRemoteAttachmentsIndexed;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyRemoteAttachmentsToIndex;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyRemoteMessagesIndexed;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyRemoteMessagesToIndex;
EMAIL_EXPORT extern NSString * const EMPersistenceStatisticsKeyRemoteMessagesToRedonate;
EMAIL_EXPORT extern NSString * const EMPredicateAccountKeyPathName;
EMAIL_EXPORT extern NSString * const EMPredicateMailboxKeyPathAccount;
EMAIL_EXPORT extern NSString * const EMPredicateMailboxKeyPathIsSmartMailbox;
EMAIL_EXPORT extern NSString * const EMPredicateMailboxKeyPathIsTopLevelMailbox;
EMAIL_EXPORT extern NSString * const EMPredicateMailboxKeyPathMailboxChildren;
EMAIL_EXPORT extern NSString * const EMPredicateMailboxKeyPathName;
EMAIL_EXPORT extern NSString * const EMPredicateMailboxKeyPathType;
EMAIL_EXPORT extern NSString * const EMPredicateMessageKeyPathFrom;
EMAIL_EXPORT extern NSString * const EMPredicateMessageKeyPathObjectID;
EMAIL_EXPORT extern NSString * const EMPredicateMessageKeyPathSubject;
EMAIL_EXPORT extern NSString * const EMPromptUserForBlockedSenderKey;
EMAIL_EXPORT extern NSString * const EMUbiquitouslyPersistedDictionaryKeyData;
EMAIL_EXPORT extern NSString * const EMUbiquitouslyPersistedDictionaryKeyUpdatedAt;
EMAIL_EXPORT extern NSString * const EMUbiquitouslyPersistedDictionaryKeyValue;
EMAIL_EXPORT extern NSString * const EMUbiquitouslyPersistedDictionaryKeyVersion;
EMAIL_EXPORT extern NSString * const EMUserDefaultAddFollowUpMailboxOnEnablement;
EMAIL_EXPORT extern NSString * const EMUserDefaultAddLogoOriginBadges;
EMAIL_EXPORT extern NSString * const EMUserDefaultAdditionalPointerInteractions;
EMAIL_EXPORT extern NSString * const EMUserDefaultAdoptMessageSecurity;
EMAIL_EXPORT extern NSString * const EMUserDefaultAlertOnBlankCell;
EMAIL_EXPORT extern NSString * const EMUserDefaultAllInboxesEnabled;
EMAIL_EXPORT extern NSString * const EMUserDefaultAllowBIMILogosInGroupedSenders;
EMAIL_EXPORT extern NSString * const EMUserDefaultAllowFilterBySender;
EMAIL_EXPORT extern NSString * const EMUserDefaultAlwaysBCCSelf;
EMAIL_EXPORT extern NSString * const EMUserDefaultAlwaysVerifyServerProvidedRemoteContentLinks;
EMAIL_EXPORT extern NSString * const EMUserDefaultBlackPearlMailboxLastOpenTime;
EMAIL_EXPORT extern NSString * const EMUserDefaultBlankCellBlockRate;
EMAIL_EXPORT extern NSString * const EMUserDefaultBlankCellMaximumBlockDuration;
EMAIL_EXPORT extern NSString * const EMUserDefaultBlankCellMinimumBlockDuration;
EMAIL_EXPORT extern NSString * const EMUserDefaultBlockedSenderAction;
EMAIL_EXPORT extern NSString * const EMUserDefaultBlockedSenderEnabled;
EMAIL_EXPORT extern NSString * const EMUserDefaultCategoriesEnabledByDefault;
EMAIL_EXPORT extern NSString * const EMUserDefaultDeleteOrMoveMessageAction;
EMAIL_EXPORT extern NSString * const EMUserDefaultDigestScrollsToNewest;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableAddLinkPreviews;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableAutomaticMessageSummarization;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingAllMail;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingPrimary;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCount;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCountV1;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingPrimaryV1;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingPromotions;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingTransactions;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableCategorizationOnboardingUpdates;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableFollowUp;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableGroupingInCommerceMailbox;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableIndexing;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableInitialMessageSelection;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableQueryLogSubmission;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableServerSideSearch;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableSnapshotInvalidation;
EMAIL_EXPORT extern NSString * const EMUserDefaultDisableStateRestoration;
EMAIL_EXPORT extern NSString * const EMUserDefaultDynamicallyUpdateGeneratedSummaries;
EMAIL_EXPORT extern NSString * const EMUserDefaultEncryptedMailMostSecure;
EMAIL_EXPORT extern NSString * const EMUserDefaultFavoriteFlagColorMailbox;
EMAIL_EXPORT extern NSString * const EMUserDefaultFilesMarkedPurgeable;
EMAIL_EXPORT extern NSString * const EMUserDefaultFocusedAccountIdentifiers;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceAccountIsManaged;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceAdvertiseGCMCapability;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceAdvertiseSubjectEncryptionCapability;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceCollapsedSenderHeader;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceDisplayOfAllModernBanners;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceEncryptSubject;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceEncryptWithGCM;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceInMemoryThreading;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceMiniTip;
EMAIL_EXPORT extern NSString * const EMUserDefaultForceStatus;
EMAIL_EXPORT extern NSString * const EMUserDefaultGenerateFakeManualSummaries;
EMAIL_EXPORT extern NSString * const EMUserDefaultGenerateFakeSummaries;
EMAIL_EXPORT extern NSString * const EMUserDefaultHasCompletedAppleIntelligenceOnboarding;
EMAIL_EXPORT extern NSString * const EMUserDefaultHideMaildIndexedResults;
EMAIL_EXPORT extern NSString * const EMUserDefaultHideMessageListAvatar;
EMAIL_EXPORT extern NSString * const EMUserDefaultHideSearchIndexerResults;
EMAIL_EXPORT extern NSString * const EMUserDefaultIgnoreBIMIAllowlist;
EMAIL_EXPORT extern NSString * const EMUserDefaultIncludeFakeInstantAnswer;
EMAIL_EXPORT extern NSString * const EMUserDefaultIncludeSearchResultsFromJunkKey;
EMAIL_EXPORT extern NSString * const EMUserDefaultIncludeSearchResultsFromTrashKey;
EMAIL_EXPORT extern NSString * const EMUserDefaultIncorrectBusinessAddressMappingsReported;
EMAIL_EXPORT extern NSString * const EMUserDefaultIndexStatusCollectAfterDate;
EMAIL_EXPORT extern NSString * const EMUserDefaultIndexStatusMaxIndexedToTotalRatio;
EMAIL_EXPORT extern NSString * const EMUserDefaultIndexStatusMinMessageToIndex;
EMAIL_EXPORT extern NSString * const EMUserDefaultIndexingTurboMode;
EMAIL_EXPORT extern NSString * const EMUserDefaultInteractionEventLogDebug;
EMAIL_EXPORT extern NSString * const EMUserDefaultLastForegroundedTimestamp;
EMAIL_EXPORT extern NSString * const EMUserDefaultLastMailAppLaunchTime;
EMAIL_EXPORT extern NSString * const EMUserDefaultLinesOfPreviewKey;
EMAIL_EXPORT extern NSString * const EMUserDefaultLoadRemoteContentKey;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogMassDeletion;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogMassDeletionAlertCancel;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogMassDeletionAlertOption;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogMassDeletionAll;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogMassDeletionGmailThreshold;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogMassDeletionInPersistence;
EMAIL_EXPORT extern NSString * const EMUserDefaultLogRemoteContentLinksUnredacted;
EMAIL_EXPORT extern NSString * const EMUserDefaultMarkAsReadBehavior;
EMAIL_EXPORT extern NSString * const EMUserDefaultMessageConsideredUrgentHourLimit;
EMAIL_EXPORT extern NSString * const EMUserDefaultMessageSecurityExtension;
EMAIL_EXPORT extern NSString * const EMUserDefaultMutedThreadActionDidChangeNotification;
EMAIL_EXPORT extern NSString * const EMUserDefaultMutedThreadActionKey;
EMAIL_EXPORT extern NSString * const EMUserDefaultMutedThreadActionMarkAsRead;
EMAIL_EXPORT extern NSString * const EMUserDefaultMutedThreadActionMoveToArchiveOrDelete;
EMAIL_EXPORT extern NSString * const EMUserDefaultNotificationPostingDelayTime;
EMAIL_EXPORT extern NSString * const EMUserDefaultOverrideAsGreymatterSupportedDevice;
EMAIL_EXPORT extern NSString * const EMUserDefaultOverrideGreymatterAvailability;
EMAIL_EXPORT extern NSString * const EMUserDefaultPreferBIMIOverBrandedMail;
EMAIL_EXPORT extern NSString * const EMUserDefaultPreferredGroupedSenderGrouping;
EMAIL_EXPORT extern NSString * const EMUserDefaultPreviousSuggestionsFollowUpFetchCompleted;
EMAIL_EXPORT extern NSString * const EMUserDefaultPreviouslyViewedHighlights;
EMAIL_EXPORT extern NSString * const EMUserDefaultProxyServerURL;
EMAIL_EXPORT extern NSString * const EMUserDefaultRemindMeDebugDate;
EMAIL_EXPORT extern NSString * const EMUserDefaultRemoteContentAlertDate;
EMAIL_EXPORT extern NSString * const EMUserDefaultRemoteContentRequestShortInterval;
EMAIL_EXPORT extern NSString * const EMUserDefaultRemoteContentVPNBannerHasBeenDismissed;
EMAIL_EXPORT extern NSString * const EMUserDefaultRemoveTimeLimitForHighlights;
EMAIL_EXPORT extern NSString * const EMUserDefaultSearchFeedback;
EMAIL_EXPORT extern NSString * const EMUserDefaultSearchFeedbackNextReset;
EMAIL_EXPORT extern NSString * const EMUserDefaultSendSignEncryptSigned;
EMAIL_EXPORT extern NSString * const EMUserDefaultShimmerHighlightsWhenAppearing;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldBlockSQLQueries;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldBlockXPCQueue;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldDisableGroupingInPromotions;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldDisableGroupingInTransactions;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldDisableGroupingInUpdates;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldHideHighlights;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldIgnoreBlackPearlRestrictions;
EMAIL_EXPORT extern NSString * const EMUserDefaultShouldIgnoreLocaleRestrictions;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowCategorizationState;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowCategoryAsTimeSensitiveImage;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowDebugInfo;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowFCSFeedbackOptions;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowHelpMailLearnDate;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowSearchFeedbackPrompt;
EMAIL_EXPORT extern NSString * const EMUserDefaultShowSearchRelevanceInfo;
EMAIL_EXPORT extern NSString * const EMUserDefaultShownSendLaterDisclaimer;
EMAIL_EXPORT extern NSString * const EMUserDefaultShownSendLaterOnboarding;
EMAIL_EXPORT extern NSString * const EMUserDefaultSignUsingPKCS7MIME;
EMAIL_EXPORT extern NSString * const EMUserDefaultSimulateDelayedFreeSpaceStatus;
EMAIL_EXPORT extern NSString * const EMUserDefaultSimulateDelayedFreeSpaceStatusTime;
EMAIL_EXPORT extern NSString * const EMUserDefaultSimulateSensitiveContentSummarizationError;
EMAIL_EXPORT extern NSString * const EMUserDefaultSkipEncryptedMailDeviceCheck;
EMAIL_EXPORT extern NSString * const EMUserDefaultSuggestionsFollowUpDebugEndDate;
EMAIL_EXPORT extern NSString * const EMUserDefaultSuggestionsFollowUpDebugStartDate;
EMAIL_EXPORT extern NSString * const EMUserDefaultTimeSensitivePromotionsDescription;
EMAIL_EXPORT extern NSString * const EMUserDefaultTimeSensitiveTransactionsDescription;
EMAIL_EXPORT extern NSString * const EMUserDefaultTimeSensitiveUpdatesDescription;
EMAIL_EXPORT extern NSString * const EMUserDefaultTopHitsInCommittedSearchLimit;
EMAIL_EXPORT extern NSString * const EMUserDefaultUndoSendDelayTime;
EMAIL_EXPORT extern NSString * const EMUserDefaultUseFlaggedForCYUInsteadOfUrgent;
EMAIL_EXPORT extern NSString * const EMUserDefaultUseLegacyMessageIDHashFormat;
EMAIL_EXPORT extern NSString * const EMUserDefaultVerifyMessageBodyWithDKIM;
EMAIL_EXPORT extern NSString * const EMUserDefaultViewedPrimaryWithNoOnboarding;
EMAIL_EXPORT extern NSString * const EMUserDefaultsDidChangeNotification;
EMAIL_EXPORT extern NSString * const EMUserDefaultsMailAppGroup;
EMAIL_EXPORT extern NSString * const EMVIPsDidChangeNotification;
EMAIL_EXPORT extern NSString * const EMVIPsRemovedKey;
EMAIL_EXPORT extern NSString * const EMVIPsUpdatedKey;
EMAIL_EXPORT extern NSString * const MFMailDropiCloudURL;
EMAIL_EXPORT extern NSString * const kBiomeStream;
EMAIL_EXPORT extern NSString * const kEMBiomeBlackPearlStreamIdentifier;
EMAIL_EXPORT extern NSString * const kEMBiomeStreamIdentifier;
EMAIL_EXPORT extern NSString * const kEMEventNameAppBackground;
EMAIL_EXPORT extern NSString * const kEMEventNameAppLaunch;
EMAIL_EXPORT extern NSString * const kEMEventNameAppResume;
EMAIL_EXPORT extern NSString * const kEMEventNameForwardDraftStarted;
EMAIL_EXPORT extern NSString * const kEMEventNameLinkClicked;
EMAIL_EXPORT extern NSString * const kEMEventNameMessageListDisplayEnded;
EMAIL_EXPORT extern NSString * const kEMEventNameMessageListDisplayStarted;
EMAIL_EXPORT extern NSString * const kEMEventNameMessageMoved;
EMAIL_EXPORT extern NSString * const kEMEventNameMessageViewEnd;
EMAIL_EXPORT extern NSString * const kEMEventNameMessageViewStart;
EMAIL_EXPORT extern NSString * const kEMEventNameReplyDraftStarted;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyAccountID;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyCategorizationEnabled;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyCellStyle;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyConversationID;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyDuration;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyGlobalMessageID;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyMailboxType;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyMessageListType;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyPersistentID;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyPosition;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyScheme;
EMAIL_EXPORT extern NSString * const kEMPayloadKeyScrolledToEnd;
EMAIL_EXPORT extern NSString * const kEMSearchableIndexAttachmentIdentifierPrefix;
EMAIL_EXPORT extern NSString * const kEMSearchableIndexRichLinkIdentifierPrefix;

/* GUESS: signatures unknown. */
EMAIL_EXPORT void *EMBIMIIncomingServerHighLevelDomainIsAllowlisted(void);
EMAIL_EXPORT void *EMBIMIIncomingServerIsAllowlisted(void);
EMAIL_EXPORT void *EMBIMIMailProviderDisplayNameForIncomingMailServer(void);
EMAIL_EXPORT void *EMBlackPearlIsFeatureEnabled(void);
EMAIL_EXPORT void *EMBlackPearlIsLanguageSupported(void);
EMAIL_EXPORT void *EMCategoryFromSubtype(void);
EMAIL_EXPORT void *EMCategoryTypeFromString(void);
EMAIL_EXPORT extern const int64_t EMDatabaseIDUndefined;
EMAIL_EXPORT void *EMFeatureOverride(void);
EMAIL_EXPORT extern const int32_t EMFetchTypeBackground;
EMAIL_EXPORT extern const int32_t EMFetchTypeCompacting;
EMAIL_EXPORT extern const int32_t EMFetchTypeForced;
EMAIL_EXPORT extern const int32_t EMFetchTypeForcedAll;
EMAIL_EXPORT extern const int32_t EMFetchTypeLaunch;
EMAIL_EXPORT extern const int32_t EMFetchTypePowerNap;
EMAIL_EXPORT extern const int32_t EMFetchTypePush;
EMAIL_EXPORT extern const int32_t EMFetchTypeResume;
EMAIL_EXPORT extern const int32_t EMFetchTypeScheduled;
EMAIL_EXPORT extern const int32_t EMFetchTypeStandardMailbox;
EMAIL_EXPORT extern const int32_t EMFetchTypeUserInitiatedMailbox;
EMAIL_EXPORT extern const int32_t EMFetchTypeUserInitiatedUpdateMailboxList;
EMAIL_EXPORT void *EMGroupedSenderGroupingDescription(void);
EMAIL_EXPORT extern const int64_t EMInstantAnswersDefaultLimit;
EMAIL_EXPORT extern const int64_t EMInvalidCount;
EMAIL_EXPORT void *EMIsGreymatterAvailable(void);
EMAIL_EXPORT void *EMIsGreymatterSupported(void);
EMAIL_EXPORT void *EMLogAttachments(void);
EMAIL_EXPORT void *EMLogBIMI(void);
EMAIL_EXPORT void *EMLogCategoryMessageLoading(void);
EMAIL_EXPORT void *EMLogCompose(void);
EMAIL_EXPORT void *EMLogMailDrop(void);
EMAIL_EXPORT void *EMLogSearch(void);
EMAIL_EXPORT void *EMLogSearchableIndexStatus(void);
EMAIL_EXPORT void *EMLogUtilities(void);
EMAIL_EXPORT void *EMMailCleanupIsFeatureEnabled(void);
EMAIL_EXPORT void *EMMarkAsReadBehaviorExplanation(void);
EMAIL_EXPORT extern const int64_t EMMessageListDefaultSectionIndex;
EMAIL_EXPORT void *EMPrivacyProxyIsDisabledForNetwork(void);
EMAIL_EXPORT void *EMRecodeDataToNetwork(void);
EMAIL_EXPORT void *EMResetFeatureOverrides(void);
EMAIL_EXPORT void *EMSetFeatureOverride(void);
EMAIL_EXPORT void *EMShortStringForCategory(void);
EMAIL_EXPORT void *EMShortStringFromCategoryType(void);
EMAIL_EXPORT void *EMShortStringFromSubtype(void);
EMAIL_EXPORT void *EMStringFromCategorizationState(void);
EMAIL_EXPORT void *EMStringFromCategoryType(void);
EMAIL_EXPORT void *EMStringFromSubtype(void);
EMAIL_EXPORT extern const int64_t EMTopHitsQueryDefaultLimit;
EMAIL_EXPORT void *NSStringFromEMSmartMailboxType(void);
EMAIL_EXPORT void *_EMGenerativeModelsAvailabilityFeature(void);
EMAIL_EXPORT void *_ef_log_EMBlockedSenderManager(void);
EMAIL_EXPORT void *_ef_log_EMCategorizationSyncManager(void);
EMAIL_EXPORT void *_ef_log_EMFocusController(void);
EMAIL_EXPORT void *_ef_log_EMGroupedSenderCollectionItemID(void);
EMAIL_EXPORT void *_ef_log_EMMailboxCategoryCloudStorage(void);
EMAIL_EXPORT void *_ef_log_EMRemoteContentURLSession(void);
EMAIL_EXPORT void *_ef_log_EMSMIMEUtilities(void);
EMAIL_EXPORT void *_ef_log_EMServerConfiguration(void);
EMAIL_EXPORT void *_groupedSenderMessageListItemsPropertiesAreEqual(void);
EMAIL_EXPORT void *combineSets(void);
EMAIL_EXPORT void *combinedMailboxScopeForMailboxScopes(void);
EMAIL_EXPORT void *combinedMailboxScopeForMailboxScopesHelper(void);
EMAIL_EXPORT extern const int64_t expectedNumberEmbeddingDistances;
EMAIL_EXPORT void *hasMailboxPredicates(void);
EMAIL_EXPORT void *hashForPredicate(void);
EMAIL_EXPORT void *isExclusionPredicate(void);
EMAIL_EXPORT extern const int64_t kBiomeDataVersion;
EMAIL_EXPORT extern const int64_t kDaysInAMonth;
EMAIL_EXPORT void *mailboxObjectIDForConstantValue(void);
EMAIL_EXPORT void *mailboxScopeForComparisonPredicate(void);
EMAIL_EXPORT void *mailboxScopeForCompoundPredicate(void);
EMAIL_EXPORT void *mailboxScopeForMailboxObjectIDValue(void);
EMAIL_EXPORT void *mailboxScopeForMailboxTypeValue(void);
EMAIL_EXPORT void *mailboxScopeForMessageObjectIDConstantValue(void);
EMAIL_EXPORT void *mailboxScopeForNotPredicate(void);
EMAIL_EXPORT void *mailboxScopeForPredicate(void);
EMAIL_EXPORT void *mailboxScopeForThreadWithPredicate(void);
EMAIL_EXPORT extern const int64_t maxValidSqDistance;
EMAIL_EXPORT extern const int64_t minValidSqDistance;
EMAIL_EXPORT void *normalizedForNotCompoundPredicate(void);
EMAIL_EXPORT void *otherMailboxScopeForSpecialMailboxScope(void);
EMAIL_EXPORT void *predicateFromComparisonPredicateIgnoringKeyPaths(void);
EMAIL_EXPORT void *predicateFromCompoundPredicateWithChangeBlock(void);
EMAIL_EXPORT void *predicateFromPredicateIgnoringKeyPaths(void);
EMAIL_EXPORT void *predicateFromPredicateIgnoringPredicates(void);
EMAIL_EXPORT void *predicatesAreEqual(void);
EMAIL_EXPORT void *predicatesByHashAreEqual(void);
EMAIL_EXPORT void *predicatesByHashForPredicates(void);
EMAIL_EXPORT void *resolveSetsForAnd(void);
EMAIL_EXPORT void *resolveSetsForOr(void);
EMAIL_EXPORT extern const int64_t spotlightRetrievalTypeSemantic;
EMAIL_EXPORT extern const int64_t spotlightRetrievalTypeSyntactic;

/* Rung 4: values from a guest probe (see PROVENANCE.md). GUESS: const and the exact type. */
EMAIL_EXPORT extern const long kEMMailSearchUIBiomeLoggerMaximumMessagesCountInSection;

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
EMAIL_EXPORT @interface EMMessageDeliveryResult : NSObject @end
EMAIL_EXPORT @interface EMMessageHeaders : NSObject @end
EMAIL_EXPORT @interface EMMessageListChangeObserverHelper : NSObject @end
EMAIL_EXPORT @interface EMMessageListItemChange : NSObject @end
EMAIL_EXPORT @interface EMMessageListItemPredicates : NSObject @end
EMAIL_EXPORT @interface EMMessageListItemSearchPredicates : NSObject @end
EMAIL_EXPORT @interface EMMessageRepositoryRemoteContentURLInfo : NSObject @end
EMAIL_EXPORT @interface EMMessageSigner : NSObject @end
EMAIL_EXPORT @interface EMMessageSnippetHintZoneBuilder : NSObject @end
EMAIL_EXPORT @interface EMNSUserDefaultsBoolObserver : NSObject @end
EMAIL_EXPORT @interface EMObject : NSObject @end
EMAIL_EXPORT @interface EMObjectID : NSObject @end
EMAIL_EXPORT @interface EMOneTimeCodeAccelerator : NSObject @end
EMAIL_EXPORT @interface EMOrderedMessageIDData : NSObject @end
EMAIL_EXPORT @interface EMOriginalContentMessage : NSObject @end
EMAIL_EXPORT @interface EMOutgoingMessage : NSObject @end
EMAIL_EXPORT @interface EMOutgoingMessageRepository : NSObject @end
EMAIL_EXPORT @interface EMParsecInstantAnswers : NSObject @end
EMAIL_EXPORT @interface EMPersistenceLayoutManager : NSObject @end
EMAIL_EXPORT @interface EMQuery : NSObject @end
EMAIL_EXPORT @interface EMReadLater : NSObject @end
EMAIL_EXPORT @interface EMRemoteConnection : NSObject @end
EMAIL_EXPORT @interface EMRemoteConnectionRecoveryAssertion : NSObject @end
EMAIL_EXPORT @interface EMRemoteContentURLSchemeHandler : NSObject @end
EMAIL_EXPORT @interface EMRemoteContentURLSession : NSObject @end
EMAIL_EXPORT @interface EMRepository : NSObject @end
EMAIL_EXPORT @interface EMSMIMEUtilities : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndex : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndexInstantAnswersQueryResult : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndexQuery : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndexQueryExpression : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndexSuggestionsQueryResult : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndexTopHitsQuery : NSObject @end
EMAIL_EXPORT @interface EMSearchableIndexTopHitsQueryResult : NSObject @end
EMAIL_EXPORT @interface EMSearchableItemSearchResult : NSObject @end
EMAIL_EXPORT @interface EMSearchableItemSnippetData : NSObject @end
EMAIL_EXPORT @interface EMSearchableMessageID : NSObject @end
EMAIL_EXPORT @interface EMSecurityInformation : NSObject @end
EMAIL_EXPORT @interface EMSender : NSObject @end
EMAIL_EXPORT @interface EMServerConfiguration : NSObject @end
EMAIL_EXPORT @interface EMStatusUpdateProvider : NSObject @end
EMAIL_EXPORT @interface EMThreadCollectionItemID : NSObject @end
EMAIL_EXPORT @interface EMThreadReloadSummaryHelper : NSObject @end
EMAIL_EXPORT @interface EMThreadScope : NSObject @end
EMAIL_EXPORT @interface EMUbiquitouslyPersistedDictionary : NSObject @end
EMAIL_EXPORT @interface EMUbiquitouslyPersistedDictionaryMergeResult : NSObject @end
EMAIL_EXPORT @interface EMUndoIndividualAction : NSObject @end
EMAIL_EXPORT @interface EMUserProfileProvider : NSObject @end
EMAIL_EXPORT @interface EMVIP : NSObject @end
EMAIL_EXPORT @interface EMVIPManager : NSObject @end
EMAIL_EXPORT @interface EMWebViewScriptHandler : NSObject @end
EMAIL_EXPORT @interface _EMBlockedSenderState : NSObject @end
EMAIL_EXPORT @interface _EMBusinessExternalIDComponents : NSObject @end
EMAIL_EXPORT @interface _EMContactsCache : NSObject @end
EMAIL_EXPORT @interface _EMMessageRepositoryMailboxPredictionObserver : NSObject @end
EMAIL_EXPORT @interface _EMMutableConnectionWrapper : NSObject @end
EMAIL_EXPORT @interface _EMRemoteContentDataTaskInfo : NSObject @end
EMAIL_EXPORT @interface _EMUnsubscribeInfo : NSObject @end
EMAIL_EXPORT @interface _EMUserActionState : NSObject @end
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
EMAIL_EXPORT @interface EMMessageConversationFlagChangeAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageDeleteAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageDeleteAllAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageFlagChangeAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageFollowUpAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageObjectID : EMObjectID @end
EMAIL_EXPORT @interface EMMessageReadLaterAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageRepository : EMRepository @end
EMAIL_EXPORT @interface EMMessageRestoreModelCategoryForAllMessagesChangeAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMessageTransferAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMModifyHighImpactAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMMoveMailboxChangeAction : EMMailboxChangeAction @end
EMAIL_EXPORT @interface EMRemoteContentURLCache : NSURLCache @end
EMAIL_EXPORT @interface EMRenameMailboxChangeAction : EMMailboxChangeAction @end
EMAIL_EXPORT @interface EMRepositoryObject : EMObject @end
EMAIL_EXPORT @interface EMSearchableIndexUserQuery : EMSearchableIndexQuery @end
EMAIL_EXPORT @interface EMSenderBlockingAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMSenderRepository : EMRepository @end
EMAIL_EXPORT @interface EMSortableMessage : EMObject @end
EMAIL_EXPORT @interface EMSuppressNotAuthenticatedAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMThreadObjectID : EMObjectID @end
EMAIL_EXPORT @interface EMUndoMessageAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface EMUnsubscribeAction : EMMessageChangeAction @end
EMAIL_EXPORT @interface _EMAttachmentContentItem : EMObject @end
EMAIL_EXPORT @interface _EMSpecialMailboxScope : EMMailboxScope @end
EMAIL_EXPORT @interface EMBaseMessageListItem : EMRepositoryObject @end
EMAIL_EXPORT @interface EMDeliveryAccount : EMAccount @end
EMAIL_EXPORT @interface EMMailbox : EMRepositoryObject @end
EMAIL_EXPORT @interface EMMessageCategoryFeedbackAction : EMMessageCategoryChangeAction @end
EMAIL_EXPORT @interface EMMessageFlagChangeAllAction : EMMessageFlagChangeAction @end
EMAIL_EXPORT @interface EMMessageTransferAllAction : EMMessageTransferAction @end
EMAIL_EXPORT @interface EMQueryingCollection : EMRepositoryObject @end
EMAIL_EXPORT @interface EMReceivingAccount : EMAccount @end
EMAIL_EXPORT @interface EMGroupedSender : EMBaseMessageListItem @end
EMAIL_EXPORT @interface EMMessage : EMBaseMessageListItem @end
EMAIL_EXPORT @interface EMMessageList : EMQueryingCollection @end
EMAIL_EXPORT @interface EMSmartMailbox : EMMailbox @end
EMAIL_EXPORT @interface EMThread : EMQueryingCollection @end

@interface NSUserDefaults (EmailAdditions)
/// The defaults that Mail and its helpers share.
+ (NSUserDefaults *)em_userDefaults;
- (NSString *)displayNameForFlagColor:(NSUInteger)color;
@end

// Where Mail keeps its messages. GUESS: the directory and the names of the versions; PROVENANCE.md says why.
@interface EMPersistenceLayoutManager (Paths)
+ (NSString *)baseMailDirectoryPath;
+ (NSString *)unresolvedBaseMailDirectoryPath;
+ (NSString *)nonContainerizedBaseMailDirectoryPath;
+ (NSURL *)persistenceInfoFile;
+ (NSString *)topLevelDirectoryNameForPersistenceLayoutVersion:(NSInteger)version;
@end

@interface EMNSUserDefaultsBoolObserver (Observing)
- (instancetype)initWithUserDefaultKey:(NSString *)key keyRepresentsDisabled:(BOOL)disabled handler:(void (^)(NSString *key, BOOL enabled))handler;
- (instancetype)initWithUserDefaults:(NSUserDefaults *)defaults keyPath:(NSString *)keyPath keyRepresentsDisabled:(BOOL)disabled handler:(void (^)(NSString *key, BOOL enabled))handler;
@end

@interface EMHideMyEmail (Compose)
+ (instancetype)sharedInstance;
- (BOOL)isAvailable;
@end

@interface EMDaemonInterface (Startup)
- (instancetype)initWithDirectConnectionToMaild;
- (instancetype)initWithListenerEndpoint:(id)endpoint;
- (void)checkInMailAppEndpoint:(id)endpoint;
- (id)listenerEndpoint;
- (EMVIPManager *)vipManager;
- (EMMailboxRepository *)mailboxRepository;
- (EMMessageRepository *)messageRepository;
- (EMSenderRepository *)senderRepository;
@end

@interface EMRemoteContentURLSession (Compose)
- (instancetype)initWithCache:(EMRemoteContentURLCache *)cache;
- (EMRemoteContentURLCache *)cache;
@end

@interface EMRemoteContentURLSchemeHandler (Compose)
- (instancetype)initWithSession:(EMRemoteContentURLSession *)session
                   schemePrefix:(NSString *)schemePrefix
                  allowProxying:(BOOL)allowProxying;
- (EMRemoteContentURLSession *)session;
- (NSString *)schemePrefix;
- (BOOL)allowProxying;
- (NSString *)remoteContentHTTPScheme;
- (NSString *)remoteContentHTTPSScheme;
- (void)setOnWebViewConfiguration:(id)configuration;
- (void)webView:(id)webView startURLSchemeTask:(id)urlSchemeTask;
- (void)webView:(id)webView stopURLSchemeTask:(id)urlSchemeTask;
@end

@interface EMWebViewScriptHandler (Compose)
+ (instancetype)addScriptHandlerForWebView:(id)webView
                                       key:(NSString *)key
                                   handler:(void (^)(id body))handler;
- (NSString *)name;
- (void (^)(id body))handler;
- (void)userContentController:(id)userContentController didReceiveScriptMessage:(id)message;
@end

#endif
