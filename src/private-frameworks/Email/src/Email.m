/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Email/Email.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>
#include <errno.h>
#include <objc/message.h>
#include <objc/runtime.h>

#if __has_feature(objc_arc)
#error "Email.m must be compiled with MRC (-fno-objc-arc)"
#endif

EMAIL_EXPORT NSString * const EMAccountSchemeDataAccess = @"as";
EMAIL_EXPORT NSString * const EMAccountSchemeEWS = @"ews";
EMAIL_EXPORT NSString * const EMAccountSchemeIMAP = @"imap";
EMAIL_EXPORT NSString * const EMAccountSchemeLocal = @"local";
EMAIL_EXPORT NSString * const EMAccountSchemePOP = @"pop";
EMAIL_EXPORT NSString * const EMAccountsChangedNotification = @"EMAccountsChangedNotification";
EMAIL_EXPORT NSString * const EMAccountsChangedNotificationAccountsKey = @"EMAccountsChangedNotificationAccountsKey";
EMAIL_EXPORT NSString * const EMActivityFetchStateKey = @"activityFetchState";
EMAIL_EXPORT NSString * const EMActivityKindFetch = @"com.apple.mail.activity.fetch";
EMAIL_EXPORT NSString * const EMActivityLastSuccessfulUpdateKey = @"lastSuccessfulUpdate";
EMAIL_EXPORT NSString * const EMActivityMailboxObjectIDKey = @"mailboxObjectID";
EMAIL_EXPORT NSString * const EMActivityUseIsIndeterminateForFetchStateKey = @"useIsIndeterminateForFetchState";
EMAIL_EXPORT NSString * const EMAppleMailForwardURLScheme = @"x-apple-mail-forward";
EMAIL_EXPORT NSString * const EMAppleMailHandoffPayloadURLScheme = @"x-mail-handoff-payload";
EMAIL_EXPORT NSString * const EMAppleMailReplyURLScheme = @"x-apple-mail-reply";
EMAIL_EXPORT NSString * const EMAppleMailShowVIPMessagesURLScheme = @"x-apple-mail-vip-messages";
EMAIL_EXPORT NSString * const EMAppleMailShowVIPSettingsURLScheme = @"x-apple-mail-vip-settings";
EMAIL_EXPORT NSString * const EMAppleMailURLScheme = @"x-apple-mail";
EMAIL_EXPORT NSString * const EMAppleMailboxURLScheme = @"x-apple-mail-mailbox";
EMAIL_EXPORT NSString * const EMBlockedSenderManagerAddedBlockedSendersKey = @"EMBlockedSenderManagerAddedBlockedSendersKey";
EMAIL_EXPORT NSString * const EMBlockedSenderManagerBlockedListDidChangeNotification = @"EMBlockedSenderManagerBlockedListDidChangeNotification";
EMAIL_EXPORT NSString * const EMBlockedSenderManagerBlockedSendersKey = @"EMBlockedSenderManagerBlockedSendersKey";
EMAIL_EXPORT NSString * const EMBlockedSenderManagerIsBlockedSenderEnabledKey = @"EMBlockedSenderManagerIsBlockedSenderEnabledKey";
EMAIL_EXPORT NSString * const EMBlockedSenderManagerRemovedBlockedSendersKey = @"EMBlockedSenderManagerRemovedBlockedSendersKey";
EMAIL_EXPORT NSString * const EMBlockedSenderOptionsDidChangeNotification = @"com.apple.mail.EMBlockedSenderOptionsDidChangeNotification";
EMAIL_EXPORT NSString * const EMContactStoreErrorDomain = @"EMContactStoreErrorDomain";
EMAIL_EXPORT NSString * const EMContactStoreErrorKeyAddress = @"EMContactStoreErrorKeyAddress";
EMAIL_EXPORT NSString * const EMContentRepresentationNetworkTransportKey = @"EMContentRepresentationNetworkTransport";
EMAIL_EXPORT NSString * const EMContentRepresentationTypeEmailMessage = @"email";
EMAIL_EXPORT NSString * const EMContentRepresentationTypeHTML = @"text/html";
EMAIL_EXPORT NSString * const EMContentRepresentationTypePlainText = @"text/plain";
EMAIL_EXPORT NSString * const EMContentRepresentationTypeRaw = @"raw";
EMAIL_EXPORT NSString * const EMDaemonMailAppConfiguredNotification = @"EMDaemonMailAppConfiguredNotification";
EMAIL_EXPORT NSString * const EMDaemonServiceAvailabilityNotification = @"com.apple.email.maild.launched";
EMAIL_EXPORT NSString * const EMDaemonServiceName = @"com.apple.email.maild";
EMAIL_EXPORT NSString * const EMDirectoryNameLostAndFound = @"Mail Lost+Found";
EMAIL_EXPORT NSString * const EMDirectoryNameMail = @"Mail";
EMAIL_EXPORT NSString * const EMDirectoryNameV1MailData = @"Metadata";
EMAIL_EXPORT NSString * const EMDirectoryNameVersionedMailData = @"MailData";
EMAIL_EXPORT NSString * const EMErrorDomain = @"EMErrorDomain";
EMAIL_EXPORT NSString * const EMFileNamePersistenceInfo = @"PersistenceInfo.plist";
EMAIL_EXPORT NSString * const EMGenerativeModelsOnDemandSummarizationAvailabilityDidChange = @"EMGenerativeModelsOnDemandSummarizationAvailabilityDidChange";
EMAIL_EXPORT NSString * const EMGenerativeModelsSmartReplyAvailabilityDidChange = @"EMGenerativeModelsSmartReplyAvailabilityDidChange";
EMAIL_EXPORT NSString * const EMGenerativeModelsSummarizationAvailabilityDidChange = @"EMGenerativeModelsSummarizationAvailabilityDidChange";
EMAIL_EXPORT NSString * const EMGroupedSenderKeyPathUnseenCount = @"unseenCount";
EMAIL_EXPORT NSString * const EMHeaderTagHMEAddress = @"p";
EMAIL_EXPORT NSString * const EMHeaderTagHMEForwardingAddress = @"f";
EMAIL_EXPORT NSString * const EMHeaderTagHMESenderAddress = @"s";
EMAIL_EXPORT NSString * const EMHeaderTagIsHMEReply = @"r";
EMAIL_EXPORT NSString * const EMHideMyEmailErrorDomain = @"EMHideMyEmailErrorDomain";
EMAIL_EXPORT NSString * const EMHideMyEmailTwoFactorSystemPreferenceURL = @"x-apple.systempreferences:com.apple.systempreferences.AppleIDSettings?loadPasswordSecurityUI";
EMAIL_EXPORT NSString * const EMHideMyEmailmacOSSystemPreferencesURL = @"https://setup.icloud.com/private/email?flow=PRIVATE_EMAIL_MANAGE";
EMAIL_EXPORT NSString * const EMMailAppBundleIdentifier = @"com.apple.mail";
// Darling's own markup; only the type and order of the format specifiers are from a guest probe (see PROVENANCE.md).
EMAIL_EXPORT NSString * const EMMailDropAttachmentMarkupFormat = @"<div>%@ %@ %lu %f %@ %@ %@ %@</div>";
EMAIL_EXPORT NSString * const EMMailDropBannerClass = @"x-apple-maildropbanner";
EMAIL_EXPORT NSString * const EMMailDropImageArchiveName = @"Images.zip";
EMAIL_EXPORT NSString * const EMMailDropItemClass = @"x-apple-maildrop";
EMAIL_EXPORT NSString * const EMMailDropMetadataClass = @"class";
EMAIL_EXPORT NSString * const EMMailDropMetadataExpiration = @"data-expiration";
EMAIL_EXPORT NSString * const EMMailDropMetadataFilename = @"data-filename";
EMAIL_EXPORT NSString * const EMMailDropMetadataSize = @"data-size";
EMAIL_EXPORT NSString * const EMMailDropMetadataURL = @"data-url";
EMAIL_EXPORT NSString * const EMMailDropThumbnailClass = @"maildrop-thumbnail";
EMAIL_EXPORT NSString * const EMMailToURLScheme = @"mailto";
EMAIL_EXPORT NSString * const EMMailboxObjectIDURLSchemeEphemeral = @"ephemeral";
EMAIL_EXPORT NSString * const EMMessageIDURLScheme = @"message";
EMAIL_EXPORT NSString * const EMMessageListAddedItemsExtraInfoKeySnippetHintsByObjectID = @"snippetHintsByObjectID";
EMAIL_EXPORT NSString * const EMMessageListAddedItemsExtraInfoKeyUnreadMessageIDs = @"unreadMessageIDs";
EMAIL_EXPORT NSString * const EMMessageListChangedItemsExtraInfoKeyChangesByObjectID = @"changesByObjectID";
EMAIL_EXPORT NSString * const EMMessageListChangedItemsExtraInfoKeyInstantAnswer = @"instantAnswer";
EMAIL_EXPORT NSString * const EMMessageListChangedItemsExtraInfoKeyPrecachedItems = @"precachedItems";
EMAIL_EXPORT NSString * const EMMessageListExtraInfoKeyCollectionItemIDBySections = @"collectionItemIDBySections";
EMAIL_EXPORT NSString * const EMMessageListExtraInfoKeyLocalSearchInfo = @"localSearchInfo";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathAttachmentCount = @"attachmentCount";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathAuthenticationState = @"AuthenticationState";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathBccAddress = @"bccList.emailAddressValue.simpleAddress";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathBccDisplayName = @"bccList.emailAddressValue.displayName";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathBrandIndicatorLocation = @"brandIndicatorLocation";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathBusinessID = @"businessID";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathBusinessLogoID = @"businessLogoID";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCCList = @"ccList";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCategoryHighImpact = @"category.isHighImpact";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCategorySubtype = @"category.subCategory";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCategoryType = @"category.type";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCcAddress = @"ccList.emailAddressValue.simpleAddress";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCcDisplayName = @"ccList.emailAddressValue.displayName";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathConversationID = @"conversationID";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathConversationNotificationLevel = @"conversationNotificationLevel";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathCount = @"count";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathDate = @"date";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathDisplayDate = @"displayDate";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathDisplayMessageItemID = @"displayMessageItemID";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathFlagColors = @"flagColors";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathFlags = @"flags";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathFollowUpEndDate = @"followUp.endDate";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathFollowUpIsActive = @"followUp.isActive";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathFollowUpStartDate = @"followUp.startDate";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathGeneratedSummary = @"generatedSummary";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathGeneratedSummarySynopsis = @"generatedSummary.synopsis";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathGeneratedSummaryTopLine = @"generatedSummary.topLine";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathGeneratedSummaryUrgent = @"generatedSummary.urgent";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathHasAttachments = @"hasAttachments";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathHasUnflagged = @"hasUnflagged";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathIsBlocked = @"isBlocked";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathIsCCMe = @"isCCMe";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathIsToMe = @"isToMe";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathIsUrgent = @"isUrgent";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathIsVIP = @"isVIP";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMailboxAccountID = @"mailboxes.accountIdentifier.representedObjectID";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMailboxObjectIDs = @"mailboxObjectIDs";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMailboxObjectIDsURLAbsoluteString = @"mailboxObjectIDs.url.absoluteString";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMailboxType = @"mailboxes.type";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMailboxes = @"mailboxes";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMessageColor = @"messageColor";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMessageFlagColor = @"flags.flagColor";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMessageFlagFlagged = @"flags.flagged";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMessageFlagRead = @"flags.read";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMessageFlagTouchedByCleanup = @"flags.touchedByCleanup";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathMessageSize = @"messageSize";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathPriority = @"priority";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathReadLaterDate = @"readLater.date";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathReadLaterIsActive = @"readLater.isActive";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSearchBody = @"body";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSearchResultType = @"searchResultType";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSearchSubject = @"subject.subjectWithoutPrefix";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSendLaterDate = @"sendLaterDate";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSenderAddress = @"senderList.emailAddressValue.simpleAddress";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSenderDisplayName = @"senderList.emailAddressValue.displayName";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSenderList = @"senderList";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSpotlightQueryString = @"SpotlightQuery";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSubject = @"subject";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathSummary = @"summary";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathToAddress = @"toList.emailAddressValue.simpleAddress";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathToDisplayName = @"toList.emailAddressValue.displayName";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathToList = @"toList";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathUnsubscribeType = @"unsubscribeType";
EMAIL_EXPORT NSString * const EMMessageListItemKeyPathUserQueryString = @"Spotlight";
EMAIL_EXPORT NSString * const EMMessageListItemQueryOptionUpdateDisplayDate = @"UpdateDisplayDate";
EMAIL_EXPORT NSString * const EMMessageListQueryOptionPrecacheAndIncludeItemWithObjectIDInInitialBatch = @"objectIDForInitialBatch";
EMAIL_EXPORT NSString * const EMMessageListQueryOptionPrecacheItemsInInitialBatchWithCount = @"precacheItemsWithCount";
EMAIL_EXPORT NSString * const EMMessageListQueryOptionSectionPredicates = @"SectionPredicates";
EMAIL_EXPORT NSString * const EMMessageListQueryOptionShouldSectionItemsRemainInSection = @"ShouldSectionItemsRemainInSection";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneAttachmentNames = @"EMMessageSnippetHintZoneAttachmentNames";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneAttachmentTypes = @"EMMessageSnippetHintZoneAttachmentTypes";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneAuthor = @"EMMessageSnippetHintZoneAuthor";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneAuthorEmailAddresses = @"EMMessageSnippetHintZoneAuthorEmailAddresses";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneEmailAddresses = @"EMMessageSnippetHintZoneEmailAddresses";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneOther = @"EMMessageSnippetHintZoneOther";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneRecipientEmailAddresses = @"EMMessageSnippetHintZoneRecipientEmailAddresses";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneRecipients = @"EMMessageSnippetHintZoneRecipients";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneSubject = @"EMMessageSnippetHintZoneSubject";
EMAIL_EXPORT NSString * const EMMessageSnippetHintZoneTextContent = @"EMMessageSnippetHintZoneTextContent";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightArrivalActualTimeKey = @"arrivalActualTime";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightArrivalGateKey = @"arrivalGate";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightArrivalTerminalKey = @"arrivalTerminal";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightCarrierWebsiteKey = @"carrierWebsite";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightDepartureActualTimeKey = @"departureActualTime";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightDepartureGateKey = @"departureGate";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightDepartureTerminalKey = @"departureTerminal";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightDivertedAirportKey = @"divertedAirport";
EMAIL_EXPORT NSString * const EMParsecInstantAnswersFlightStatusKey = @"status";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyAttachmentsIndexed = @"attachmentsIndexed";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyAttachmentsToIndex = @"attachmentsToIndex";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexPaused = @"indexingPaused";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexableAttachments = @"indexableAttachments";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexableMessages = @"indexableMessages";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexableRemoteAttachments = @"indexableRemoteAttachments";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexableRemoteMessages = @"indexableRemoteMessages";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexingEnabledForBudgeted = @"indexingEnabledForBudgeted";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexingEnabledForFastPass = @"indexingEnabledForFastPass";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyIndexingEnabledForMaintenance = @"indexingEnabledForMaintenance";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMailboxesNeedingReconcilication = @"mailboxesNeedingReconciliation";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessageBodiesIndexed = @"messageBodiesIndexed";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessageData = @"messageData";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessageDataDeleted = @"messageDataDeleted";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessages = @"messages";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessagesDeleted = @"messagesDeleted";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessagesInLargestRemoteAccount = @"messagesinLargestRemoteAccount";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessagesIndexed = @"messagesIndexed";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessagesMarkedAsJournaled = @"messagesMarkedAsJournaled";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessagesToIndex = @"messagesToIndex";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyMessagesToRedonate = @"messagesToRedonate";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyPercentIndexedLastMonth = @"% indexed last month";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyPercentIndexedLastTwoDays = @"% indexed last 2 days";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyPercentUnindexedBodiesInFrecentMailboxes = @"% unindexed bodies in frecent";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyProtectedDataAvailable = @"protectedDataAvailable";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyProtectedMessageData = @"protectedMessageData";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyRemoteAttachmentsIndexed = @"remoteAttachmentsIndexed";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyRemoteAttachmentsToIndex = @"remoteAttachmentsToIndex";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyRemoteMessagesIndexed = @"remoteMessagesIndexed";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyRemoteMessagesToIndex = @"remoteMessagesToIndex";
EMAIL_EXPORT NSString * const EMPersistenceStatisticsKeyRemoteMessagesToRedonate = @"remoteMessagesToRedonate";
EMAIL_EXPORT NSString * const EMPredicateAccountKeyPathName = @"name";
EMAIL_EXPORT NSString * const EMPredicateMailboxKeyPathAccount = @"account.objectID.representedObjectID";
EMAIL_EXPORT NSString * const EMPredicateMailboxKeyPathIsSmartMailbox = @"isSmartMailbox";
EMAIL_EXPORT NSString * const EMPredicateMailboxKeyPathIsTopLevelMailbox = @"isTopLevelMailbox";
EMAIL_EXPORT NSString * const EMPredicateMailboxKeyPathMailboxChildren = @"parent.objectID.url";
EMAIL_EXPORT NSString * const EMPredicateMailboxKeyPathName = @"name";
EMAIL_EXPORT NSString * const EMPredicateMailboxKeyPathType = @"type";
EMAIL_EXPORT NSString * const EMPredicateMessageKeyPathFrom = @"senderList.emailAddressValue.simpleAddress";
EMAIL_EXPORT NSString * const EMPredicateMessageKeyPathObjectID = @"objectID.serializedRepresentation";
EMAIL_EXPORT NSString * const EMPredicateMessageKeyPathSubject = @"subject";
EMAIL_EXPORT NSString * const EMPromptUserForBlockedSenderKey = @"EMPromptUserForBlockedSenderKey";
EMAIL_EXPORT NSString * const EMUbiquitouslyPersistedDictionaryKeyData = @"data";
EMAIL_EXPORT NSString * const EMUbiquitouslyPersistedDictionaryKeyUpdatedAt = @"updatedAt";
EMAIL_EXPORT NSString * const EMUbiquitouslyPersistedDictionaryKeyValue = @"value";
EMAIL_EXPORT NSString * const EMUbiquitouslyPersistedDictionaryKeyVersion = @"version";
EMAIL_EXPORT NSString * const EMUserDefaultAddFollowUpMailboxOnEnablement = @"AddFollowUpMailboxOnEnablement";
EMAIL_EXPORT NSString * const EMUserDefaultAddLogoOriginBadges = @"AddLogoOriginBadges";
EMAIL_EXPORT NSString * const EMUserDefaultAdditionalPointerInteractions = @"AdditionalCursorInteractions";
EMAIL_EXPORT NSString * const EMUserDefaultAdoptMessageSecurity = @"AdoptMessageSecurity";
EMAIL_EXPORT NSString * const EMUserDefaultAlertOnBlankCell = @"AlertOnBlankCell";
EMAIL_EXPORT NSString * const EMUserDefaultAllInboxesEnabled = @"AllInboxesEnabled";
EMAIL_EXPORT NSString * const EMUserDefaultAllowBIMILogosInGroupedSenders = @"GroupedSendersShowsBIMI";
EMAIL_EXPORT NSString * const EMUserDefaultAllowFilterBySender = @"AllowFilterBySender";
EMAIL_EXPORT NSString * const EMUserDefaultAlwaysBCCSelf = @"AlwaysBCCSelf";
EMAIL_EXPORT NSString * const EMUserDefaultAlwaysVerifyServerProvidedRemoteContentLinks = @"AlwaysVerifyServerProvidedRemoteContentLinks";
EMAIL_EXPORT NSString * const EMUserDefaultBlackPearlMailboxLastOpenTime = @"MailboxLastOpenTime";
EMAIL_EXPORT NSString * const EMUserDefaultBlankCellBlockRate = @"BlankCellBlockRate";
EMAIL_EXPORT NSString * const EMUserDefaultBlankCellMaximumBlockDuration = @"BlankCellMaximumBlockDuration";
EMAIL_EXPORT NSString * const EMUserDefaultBlankCellMinimumBlockDuration = @"BlankCellMinimumBlockDuration";
EMAIL_EXPORT NSString * const EMUserDefaultBlockedSenderAction = @"BlockedSenderAction";
EMAIL_EXPORT NSString * const EMUserDefaultBlockedSenderEnabled = @"BlockedSenderEnabled";
EMAIL_EXPORT NSString * const EMUserDefaultCategoriesEnabledByDefault = @"CategoriesEnabledByDefault";
EMAIL_EXPORT NSString * const EMUserDefaultDeleteOrMoveMessageAction = @"DeleteOrMoveMessageAction";
EMAIL_EXPORT NSString * const EMUserDefaultDigestScrollsToNewest = @"DigestScrollsToNewest";
EMAIL_EXPORT NSString * const EMUserDefaultDisableAddLinkPreviews = @"DisableAddLinkPreviews";
EMAIL_EXPORT NSString * const EMUserDefaultDisableAutomaticMessageSummarization = @"DisableAutomaticMessageSummarization";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingAllMail = @"DisableCategorizationOnboardingAllMail";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingPrimary = @"DisableCategorizationOnboardingPrimary-v2";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCount = @"DisableCategorizationOnboardingPrimaryBadgeCount-v2";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingPrimaryBadgeCountV1 = @"DisableCategorizationOnboardingPrimaryBadgeCount";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingPrimaryV1 = @"DisableCategorizationOnboardingPrimary";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingPromotions = @"DisableCategorizationOnboardingPromotions";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingTransactions = @"DisableCategorizationOnboardingTransactions";
EMAIL_EXPORT NSString * const EMUserDefaultDisableCategorizationOnboardingUpdates = @"DisableCategorizationOnboardingUpdates";
EMAIL_EXPORT NSString * const EMUserDefaultDisableFollowUp = @"DisableFollowUp";
EMAIL_EXPORT NSString * const EMUserDefaultDisableGroupingInCommerceMailbox = @"DisableGroupingInCommerceMailbox";
EMAIL_EXPORT NSString * const EMUserDefaultDisableIndexing = @"DisableIndexing";
EMAIL_EXPORT NSString * const EMUserDefaultDisableInitialMessageSelection = @"DisableInitialMessageSelection";
EMAIL_EXPORT NSString * const EMUserDefaultDisableQueryLogSubmission = @"DisableQueryLogSubmission";
EMAIL_EXPORT NSString * const EMUserDefaultDisableServerSideSearch = @"DisableServerSideSearch";
EMAIL_EXPORT NSString * const EMUserDefaultDisableSnapshotInvalidation = @"DisableSnapshotInvalidation";
EMAIL_EXPORT NSString * const EMUserDefaultDisableStateRestoration = @"DisableStateRestoration";
EMAIL_EXPORT NSString * const EMUserDefaultDynamicallyUpdateGeneratedSummaries = @"DynamicallyUpdateGeneratedSummaries";
EMAIL_EXPORT NSString * const EMUserDefaultEncryptedMailMostSecure = @"EncryptedMailMostSecure";
EMAIL_EXPORT NSString * const EMUserDefaultFavoriteFlagColorMailbox = @"FavoriteFlagColorMailbox";
EMAIL_EXPORT NSString * const EMUserDefaultFilesMarkedPurgeable = @"FilesMarkedPurgeable";
EMAIL_EXPORT NSString * const EMUserDefaultFocusedAccountIdentifiers = @"FocusedAccountIdentifiers";
EMAIL_EXPORT NSString * const EMUserDefaultForceAccountIsManaged = @"ForceAccountIsManaged";
EMAIL_EXPORT NSString * const EMUserDefaultForceAdvertiseGCMCapability = @"ForceAdvertiseGCMCapability";
EMAIL_EXPORT NSString * const EMUserDefaultForceAdvertiseSubjectEncryptionCapability = @"ForceAdvertiseSubjectEncryptionCapability";
EMAIL_EXPORT NSString * const EMUserDefaultForceCollapsedSenderHeader = @"ForceCollapsedSenderHeader";
EMAIL_EXPORT NSString * const EMUserDefaultForceDisplayOfAllModernBanners = @"ForceDisplayOfAllModernBanners";
EMAIL_EXPORT NSString * const EMUserDefaultForceEncryptSubject = @"ForceEncryptSubject";
EMAIL_EXPORT NSString * const EMUserDefaultForceEncryptWithGCM = @"ForceEncryptWithGCM";
EMAIL_EXPORT NSString * const EMUserDefaultForceInMemoryThreading = @"ForceInMemoryThreading";
EMAIL_EXPORT NSString * const EMUserDefaultForceMiniTip = @"ForceMiniTip";
EMAIL_EXPORT NSString * const EMUserDefaultForceStatus = @"ForceMailStatus";
EMAIL_EXPORT NSString * const EMUserDefaultGenerateFakeManualSummaries = @"GenerateFakeManualSummaries";
EMAIL_EXPORT NSString * const EMUserDefaultGenerateFakeSummaries = @"GenerateFakeSummaries";
EMAIL_EXPORT NSString * const EMUserDefaultHasCompletedAppleIntelligenceOnboarding = @"HasCompletedAppleIntelligenceOnboarding";
EMAIL_EXPORT NSString * const EMUserDefaultHideMaildIndexedResults = @"HideMaildIndexedResults";
EMAIL_EXPORT NSString * const EMUserDefaultHideMessageListAvatar = @"HideMessageListAvatar";
EMAIL_EXPORT NSString * const EMUserDefaultHideSearchIndexerResults = @"HideSearchIndexerResults";
EMAIL_EXPORT NSString * const EMUserDefaultIgnoreBIMIAllowlist = @"IgnoreBIMIAllowlist";
EMAIL_EXPORT NSString * const EMUserDefaultIncludeFakeInstantAnswer = @"IncludeFakeInstantAnswer";
EMAIL_EXPORT NSString * const EMUserDefaultIncludeSearchResultsFromJunkKey = @"IncludeSearchResultsFromJunkMailboxes";
EMAIL_EXPORT NSString * const EMUserDefaultIncludeSearchResultsFromTrashKey = @"IncludeSearchResultsFromTrashMailboxes";
EMAIL_EXPORT NSString * const EMUserDefaultIncorrectBusinessAddressMappingsReported = @"IncorrectBusinessAddressMappingsReported";
EMAIL_EXPORT NSString * const EMUserDefaultIndexStatusCollectAfterDate = @"IndexStatusCollectAfterDate";
EMAIL_EXPORT NSString * const EMUserDefaultIndexStatusMaxIndexedToTotalRatio = @"IndexStatusMaxIndexedToTotalRatio";
EMAIL_EXPORT NSString * const EMUserDefaultIndexStatusMinMessageToIndex = @"IndexStatusMinMessageToIndex";
EMAIL_EXPORT NSString * const EMUserDefaultIndexingTurboMode = @"IndexingTurboMode";
EMAIL_EXPORT NSString * const EMUserDefaultInteractionEventLogDebug = @"InteractionEventLogDebug";
EMAIL_EXPORT NSString * const EMUserDefaultLastForegroundedTimestamp = @"lastForegroundedTimestamp";
EMAIL_EXPORT NSString * const EMUserDefaultLastMailAppLaunchTime = @"LastMailAppLaunchTime";
EMAIL_EXPORT NSString * const EMUserDefaultLinesOfPreviewKey = @"LinesOfPreview";
EMAIL_EXPORT NSString * const EMUserDefaultLoadRemoteContentKey = @"LoadRemoteContent-v2";
EMAIL_EXPORT NSString * const EMUserDefaultLogMassDeletion = @"EMUserDefaultLogMassDeletion";
EMAIL_EXPORT NSString * const EMUserDefaultLogMassDeletionAlertCancel = @"EMUserDefaultLogMassDeletionAlertCancel";
EMAIL_EXPORT NSString * const EMUserDefaultLogMassDeletionAlertOption = @"EMUserDefaultLogMassDeletionAlertOption";
EMAIL_EXPORT NSString * const EMUserDefaultLogMassDeletionAll = @"EMUserDefaultLogMassDeletionAll";
EMAIL_EXPORT NSString * const EMUserDefaultLogMassDeletionGmailThreshold = @"EMUserDefaultLogMassDeletionGmailThreshold";
EMAIL_EXPORT NSString * const EMUserDefaultLogMassDeletionInPersistence = @"EMUserDefaultLogMassDeletionInPersistence";
EMAIL_EXPORT NSString * const EMUserDefaultLogRemoteContentLinksUnredacted = @"LogRemoteContentLinksUnredacted";
EMAIL_EXPORT NSString * const EMUserDefaultMarkAsReadBehavior = @"MarkAsReadBehavior";
EMAIL_EXPORT NSString * const EMUserDefaultMessageConsideredUrgentHourLimit = @"MessageConsideredUrgentHourLimit";
EMAIL_EXPORT NSString * const EMUserDefaultMessageSecurityExtension = @"MessageSecurityExtension";
EMAIL_EXPORT NSString * const EMUserDefaultMutedThreadActionDidChangeNotification = @"com.apple.mail.EMUserDefaultMutedThreadActionDidChangeNotification";
EMAIL_EXPORT NSString * const EMUserDefaultMutedThreadActionKey = @"MutedThreadActionKey";
EMAIL_EXPORT NSString * const EMUserDefaultMutedThreadActionMarkAsRead = @"MarkAsRead";
EMAIL_EXPORT NSString * const EMUserDefaultMutedThreadActionMoveToArchiveOrDelete = @"MoveToArchiveOrDelete";
EMAIL_EXPORT NSString * const EMUserDefaultNotificationPostingDelayTime = @"NotificationPostingDelayTime";
EMAIL_EXPORT NSString * const EMUserDefaultOverrideAsGreymatterSupportedDevice = @"OverrideAsGreymatterSupportedDevice";
EMAIL_EXPORT NSString * const EMUserDefaultOverrideGreymatterAvailability = @"OverrideGreymatterAvailability";
EMAIL_EXPORT NSString * const EMUserDefaultPreferBIMIOverBrandedMail = @"PreferBIMIOverBrandedMail";
EMAIL_EXPORT NSString * const EMUserDefaultPreferredGroupedSenderGrouping = @"PreferredGroupedSenderGroupingLogic";
EMAIL_EXPORT NSString * const EMUserDefaultPreviousSuggestionsFollowUpFetchCompleted = @"PreviousSuggestionsFollowUpFetchCompleted";
EMAIL_EXPORT NSString * const EMUserDefaultPreviouslyViewedHighlights = @"PreviouslyViewedHighlights";
EMAIL_EXPORT NSString * const EMUserDefaultProxyServerURL = @"ProxyServerURL";
EMAIL_EXPORT NSString * const EMUserDefaultRemindMeDebugDate = @"RemindMeDebugDate";
EMAIL_EXPORT NSString * const EMUserDefaultRemoteContentAlertDate = @"RemoteContentAlertDate";
EMAIL_EXPORT NSString * const EMUserDefaultRemoteContentRequestShortInterval = @"RemoteContentRequestShortInterval";
EMAIL_EXPORT NSString * const EMUserDefaultRemoteContentVPNBannerHasBeenDismissed = @"RemoteContentVPNBannerHasBeenDismissed";
EMAIL_EXPORT NSString * const EMUserDefaultRemoveTimeLimitForHighlights = @"RemoveTimeLimitForHighlights";
EMAIL_EXPORT NSString * const EMUserDefaultSearchFeedback = @"SearchFeedback";
EMAIL_EXPORT NSString * const EMUserDefaultSearchFeedbackNextReset = @"SearchFeedbackLastReset";
EMAIL_EXPORT NSString * const EMUserDefaultSendSignEncryptSigned = @"SendSignEncryptSigned";
EMAIL_EXPORT NSString * const EMUserDefaultShimmerHighlightsWhenAppearing = @"ShimmerHighlightsWhenAppearing";
EMAIL_EXPORT NSString * const EMUserDefaultShouldBlockSQLQueries = @"ShouldBlockSQLQueries";
EMAIL_EXPORT NSString * const EMUserDefaultShouldBlockXPCQueue = @"ShouldBlockXPCQueue";
EMAIL_EXPORT NSString * const EMUserDefaultShouldDisableGroupingInPromotions = @"ShouldDisableGroupingInPromotions";
EMAIL_EXPORT NSString * const EMUserDefaultShouldDisableGroupingInTransactions = @"ShouldDisableGroupingInTransactions";
EMAIL_EXPORT NSString * const EMUserDefaultShouldDisableGroupingInUpdates = @"ShouldDisableGroupingInUpdates";
EMAIL_EXPORT NSString * const EMUserDefaultShouldHideHighlights = @"ShouldHideHighlights";
EMAIL_EXPORT NSString * const EMUserDefaultShouldIgnoreBlackPearlRestrictions = @"ShouldIgnoreBlackPearlRestrictions";
EMAIL_EXPORT NSString * const EMUserDefaultShouldIgnoreLocaleRestrictions = @"ShouldIgnoreLocaleRestrictions";
EMAIL_EXPORT NSString * const EMUserDefaultShowCategorizationState = @"ShowCategorizationState";
EMAIL_EXPORT NSString * const EMUserDefaultShowCategoryAsTimeSensitiveImage = @"ShowCategoryAsTimeSensitiveImage";
EMAIL_EXPORT NSString * const EMUserDefaultShowDebugInfo = @"ShowDebugInfo";
EMAIL_EXPORT NSString * const EMUserDefaultShowFCSFeedbackOptions = @"ShowFCSFeedbackOptions";
EMAIL_EXPORT NSString * const EMUserDefaultShowHelpMailLearnDate = @"ShowHelpMailLearnDate";
EMAIL_EXPORT NSString * const EMUserDefaultShowSearchFeedbackPrompt = @"ShowSearchFeedbackPrompt";
EMAIL_EXPORT NSString * const EMUserDefaultShowSearchRelevanceInfo = @"ShowSearchRelevanceInfo";
EMAIL_EXPORT NSString * const EMUserDefaultShownSendLaterDisclaimer = @"ShownSendLaterDisclaimer";
EMAIL_EXPORT NSString * const EMUserDefaultShownSendLaterOnboarding = @"ShownSendLaterOnboarding";
EMAIL_EXPORT NSString * const EMUserDefaultSignUsingPKCS7MIME = @"SignUsingPKCS7MIME";
EMAIL_EXPORT NSString * const EMUserDefaultSimulateDelayedFreeSpaceStatus = @"SimulateDelayedFreeSpaceStatus";
EMAIL_EXPORT NSString * const EMUserDefaultSimulateDelayedFreeSpaceStatusTime = @"SimulateDelayedFreeSpaceStatusTime";
EMAIL_EXPORT NSString * const EMUserDefaultSimulateSensitiveContentSummarizationError = @"SimulateSensitiveContentSummarizationError";
EMAIL_EXPORT NSString * const EMUserDefaultSkipEncryptedMailDeviceCheck = @"SkipEncryptedMailDeviceCheck";
EMAIL_EXPORT NSString * const EMUserDefaultSuggestionsFollowUpDebugEndDate = @"SuggestionsFollowUpDebugEndDate";
EMAIL_EXPORT NSString * const EMUserDefaultSuggestionsFollowUpDebugStartDate = @"SuggestionsFollowUpDebugStartDate";
EMAIL_EXPORT NSString * const EMUserDefaultTimeSensitivePromotionsDescription = @"TimeSensitivePromotionsDescription";
EMAIL_EXPORT NSString * const EMUserDefaultTimeSensitiveTransactionsDescription = @"TimeSensitiveTransactionsDescription";
EMAIL_EXPORT NSString * const EMUserDefaultTimeSensitiveUpdatesDescription = @"TimeSensitiveUpdatesDescription";
EMAIL_EXPORT NSString * const EMUserDefaultTopHitsInCommittedSearchLimit = @"TopHitsInCommittedSearchLimit";
EMAIL_EXPORT NSString * const EMUserDefaultUndoSendDelayTime = @"UndoSendDelayTime";
EMAIL_EXPORT NSString * const EMUserDefaultUseFlaggedForCYUInsteadOfUrgent = @"UseFlaggedForCYUInsteadOfUrgent";
EMAIL_EXPORT NSString * const EMUserDefaultUseLegacyMessageIDHashFormat = @"UseLegacyMessageIDHashFormat";
EMAIL_EXPORT NSString * const EMUserDefaultVerifyMessageBodyWithDKIM = @"VerifyMessageBodyWithDKIM";
EMAIL_EXPORT NSString * const EMUserDefaultViewedPrimaryWithNoOnboarding = @"ViewedPrimaryWithNoOnboarding";
EMAIL_EXPORT NSString * const EMUserDefaultsDidChangeNotification = @"com.apple.mail.EMUserDefaultsDidChangeNotification";
EMAIL_EXPORT NSString * const EMUserDefaultsMailAppGroup = @"group.com.apple.mail";
EMAIL_EXPORT NSString * const EMVIPsDidChangeNotification = @"VIPsDidChange";
EMAIL_EXPORT NSString * const EMVIPsRemovedKey = @"VIPsRemoved";
EMAIL_EXPORT NSString * const EMVIPsUpdatedKey = @"VIPsUpdated";
EMAIL_EXPORT NSString * const MFMailDropiCloudURL = @"https://www.icloud.com/attachment/";
EMAIL_EXPORT NSString * const kBiomeStream = @"BiomeStream";
EMAIL_EXPORT NSString * const kEMBiomeBlackPearlStreamIdentifier = @"Mail.Categorization";
EMAIL_EXPORT NSString * const kEMBiomeStreamIdentifier = @"mailIntelligence";
EMAIL_EXPORT NSString * const kEMEventNameAppBackground = @"app_background";
EMAIL_EXPORT NSString * const kEMEventNameAppLaunch = @"app_launch";
EMAIL_EXPORT NSString * const kEMEventNameAppResume = @"app_resume";
EMAIL_EXPORT NSString * const kEMEventNameForwardDraftStarted = @"forward_draft_started";
EMAIL_EXPORT NSString * const kEMEventNameLinkClicked = @"link_clicked";
EMAIL_EXPORT NSString * const kEMEventNameMessageListDisplayEnded = @"message_list_display_ended";
EMAIL_EXPORT NSString * const kEMEventNameMessageListDisplayStarted = @"message_list_display_started";
EMAIL_EXPORT NSString * const kEMEventNameMessageMoved = @"message_moved";
EMAIL_EXPORT NSString * const kEMEventNameMessageViewEnd = @"message_view_end";
EMAIL_EXPORT NSString * const kEMEventNameMessageViewStart = @"message_view_start";
EMAIL_EXPORT NSString * const kEMEventNameReplyDraftStarted = @"reply_draft_started";
EMAIL_EXPORT NSString * const kEMPayloadKeyAccountID = @"accountID";
EMAIL_EXPORT NSString * const kEMPayloadKeyCategorizationEnabled = @"categorization_enabled";
EMAIL_EXPORT NSString * const kEMPayloadKeyCellStyle = @"cell_style";
EMAIL_EXPORT NSString * const kEMPayloadKeyConversationID = @"conversationID";
EMAIL_EXPORT NSString * const kEMPayloadKeyDuration = @"duration";
EMAIL_EXPORT NSString * const kEMPayloadKeyGlobalMessageID = @"globalMessageID";
EMAIL_EXPORT NSString * const kEMPayloadKeyMailboxType = @"mailbox_type";
EMAIL_EXPORT NSString * const kEMPayloadKeyMessageListType = @"message_list_type";
EMAIL_EXPORT NSString * const kEMPayloadKeyPersistentID = @"persistentID";
EMAIL_EXPORT NSString * const kEMPayloadKeyPosition = @"position";
EMAIL_EXPORT NSString * const kEMPayloadKeyScheme = @"scheme";
EMAIL_EXPORT NSString * const kEMPayloadKeyScrolledToEnd = @"scrolled_to_end";
EMAIL_EXPORT NSString * const kEMSearchableIndexAttachmentIdentifierPrefix = @"attachment:";
EMAIL_EXPORT NSString * const kEMSearchableIndexRichLinkIdentifierPrefix = @"richLink:";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define EMAIL_STUB_FN(fn) EMAIL_EXPORT void *fn(void) { return NULL; }
EMAIL_STUB_FN(EMBIMIIncomingServerHighLevelDomainIsAllowlisted)
EMAIL_STUB_FN(EMBIMIIncomingServerIsAllowlisted)
EMAIL_STUB_FN(EMBIMIMailProviderDisplayNameForIncomingMailServer)
EMAIL_STUB_FN(EMBlackPearlIsFeatureEnabled)
EMAIL_STUB_FN(EMBlackPearlIsLanguageSupported)
EMAIL_STUB_FN(EMCategoryFromSubtype)
EMAIL_STUB_FN(EMCategoryTypeFromString)
EMAIL_EXPORT const int64_t EMDatabaseIDUndefined = -1;
EMAIL_STUB_FN(EMFeatureOverride)
EMAIL_EXPORT const int32_t EMFetchTypeBackground = 0x00400010;
EMAIL_EXPORT const int32_t EMFetchTypeCompacting = 0x00b0801d;
EMAIL_EXPORT const int32_t EMFetchTypeForced = 0x00500031;
EMAIL_EXPORT const int32_t EMFetchTypeForcedAll = 0x0060007d;
EMAIL_EXPORT const int32_t EMFetchTypeLaunch = 0x00700074;
EMAIL_EXPORT const int32_t EMFetchTypePowerNap = 0x00a06000;
EMAIL_EXPORT const int32_t EMFetchTypePush = 0x00800120;
EMAIL_EXPORT const int32_t EMFetchTypeResume = 0x0030007c;
EMAIL_EXPORT const int32_t EMFetchTypeScheduled = 0x00d00210;
EMAIL_EXPORT const int32_t EMFetchTypeStandardMailbox = 0x0020006d;
EMAIL_EXPORT const int32_t EMFetchTypeUserInitiatedMailbox = 0x0010006f;
EMAIL_EXPORT const int32_t EMFetchTypeUserInitiatedUpdateMailboxList = 0x00c0006f;
EMAIL_STUB_FN(EMGroupedSenderGroupingDescription)
EMAIL_EXPORT const int64_t EMInstantAnswersDefaultLimit = 1;
EMAIL_EXPORT const int64_t EMInvalidCount = -1;
EMAIL_STUB_FN(EMIsGreymatterAvailable)
EMAIL_STUB_FN(EMIsGreymatterSupported)
EMAIL_STUB_FN(EMLogAttachments)
EMAIL_STUB_FN(EMLogBIMI)
EMAIL_STUB_FN(EMLogCategoryMessageLoading)
EMAIL_STUB_FN(EMLogCompose)
EMAIL_STUB_FN(EMLogMailDrop)
EMAIL_STUB_FN(EMLogSearch)
EMAIL_STUB_FN(EMLogSearchableIndexStatus)
EMAIL_STUB_FN(EMLogUtilities)
EMAIL_STUB_FN(EMMailCleanupIsFeatureEnabled)
EMAIL_STUB_FN(EMMarkAsReadBehaviorExplanation)
EMAIL_EXPORT const int64_t EMMessageListDefaultSectionIndex = INT64_MAX;
EMAIL_STUB_FN(EMPrivacyProxyIsDisabledForNetwork)
EMAIL_STUB_FN(EMRecodeDataToNetwork)
EMAIL_STUB_FN(EMResetFeatureOverrides)
EMAIL_STUB_FN(EMSetFeatureOverride)
EMAIL_STUB_FN(EMShortStringForCategory)
EMAIL_STUB_FN(EMShortStringFromCategoryType)
EMAIL_STUB_FN(EMShortStringFromSubtype)
EMAIL_STUB_FN(EMStringFromCategorizationState)
EMAIL_STUB_FN(EMStringFromCategoryType)
EMAIL_STUB_FN(EMStringFromSubtype)
EMAIL_EXPORT const int64_t EMTopHitsQueryDefaultLimit = 2;
EMAIL_STUB_FN(NSStringFromEMSmartMailboxType)
EMAIL_STUB_FN(_EMGenerativeModelsAvailabilityFeature)
EMAIL_STUB_FN(_ef_log_EMBlockedSenderManager)
EMAIL_STUB_FN(_ef_log_EMCategorizationSyncManager)
EMAIL_STUB_FN(_ef_log_EMFocusController)
EMAIL_STUB_FN(_ef_log_EMGroupedSenderCollectionItemID)
EMAIL_STUB_FN(_ef_log_EMMailboxCategoryCloudStorage)
EMAIL_STUB_FN(_ef_log_EMRemoteContentURLSession)
EMAIL_STUB_FN(_ef_log_EMSMIMEUtilities)
EMAIL_STUB_FN(_ef_log_EMServerConfiguration)
EMAIL_STUB_FN(_groupedSenderMessageListItemsPropertiesAreEqual)
EMAIL_STUB_FN(combineSets)
EMAIL_STUB_FN(combinedMailboxScopeForMailboxScopes)
EMAIL_STUB_FN(combinedMailboxScopeForMailboxScopesHelper)
EMAIL_EXPORT const int64_t expectedNumberEmbeddingDistances = 3;
EMAIL_STUB_FN(hasMailboxPredicates)
EMAIL_STUB_FN(hashForPredicate)
EMAIL_STUB_FN(isExclusionPredicate)
EMAIL_EXPORT const int64_t kBiomeDataVersion = 1;
EMAIL_EXPORT const int64_t kDaysInAMonth = 30;
EMAIL_STUB_FN(mailboxObjectIDForConstantValue)
EMAIL_STUB_FN(mailboxScopeForComparisonPredicate)
EMAIL_STUB_FN(mailboxScopeForCompoundPredicate)
EMAIL_STUB_FN(mailboxScopeForMailboxObjectIDValue)
EMAIL_STUB_FN(mailboxScopeForMailboxTypeValue)
EMAIL_STUB_FN(mailboxScopeForMessageObjectIDConstantValue)
EMAIL_STUB_FN(mailboxScopeForNotPredicate)
EMAIL_STUB_FN(mailboxScopeForPredicate)
EMAIL_STUB_FN(mailboxScopeForThreadWithPredicate)
EMAIL_EXPORT const int64_t maxValidSqDistance = 4;
EMAIL_EXPORT const int64_t minValidSqDistance = 0;
EMAIL_STUB_FN(normalizedForNotCompoundPredicate)
EMAIL_STUB_FN(otherMailboxScopeForSpecialMailboxScope)
EMAIL_STUB_FN(predicateFromComparisonPredicateIgnoringKeyPaths)
EMAIL_STUB_FN(predicateFromCompoundPredicateWithChangeBlock)
EMAIL_STUB_FN(predicateFromPredicateIgnoringKeyPaths)
EMAIL_STUB_FN(predicateFromPredicateIgnoringPredicates)
EMAIL_STUB_FN(predicatesAreEqual)
EMAIL_STUB_FN(predicatesByHashAreEqual)
EMAIL_STUB_FN(predicatesByHashForPredicates)
EMAIL_STUB_FN(resolveSetsForAnd)
EMAIL_STUB_FN(resolveSetsForOr)
EMAIL_EXPORT const int64_t spotlightRetrievalTypeSemantic = 2;
EMAIL_EXPORT const int64_t spotlightRetrievalTypeSyntactic = 1;
#undef EMAIL_STUB_FN

/* Rung 4: values from a guest probe (see PROVENANCE.md). GUESS: const and the exact type. */
EMAIL_EXPORT const long kEMMailSearchUIBiomeLoggerMaximumMessagesCountInSection = 100;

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
	- (void)forwardInvocation:(NSInvocation *)inv { \
		EmailForwardInvocation(self, inv); \
		if (DarlingStubIsInitializer(inv.selector)) { id made = [super init]; [inv setReturnValue:&made]; } \
	} \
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
EMAIL_FWD_CLASS(EMMessageDeliveryResult)
EMAIL_FWD_CLASS(EMMessageHeaders)
EMAIL_FWD_CLASS(EMMessageListChangeObserverHelper)
EMAIL_FWD_CLASS(EMMessageListItemChange)
EMAIL_FWD_CLASS(EMMessageListItemPredicates)
EMAIL_FWD_CLASS(EMMessageListItemSearchPredicates)
EMAIL_FWD_CLASS(EMMessageRepositoryRemoteContentURLInfo)
EMAIL_FWD_CLASS(EMMessageSigner)
EMAIL_FWD_CLASS(EMMessageSnippetHintZoneBuilder)
EMAIL_FWD_CLASS(EMNSUserDefaultsBoolObserver)
EMAIL_FWD_CLASS(EMObject)
EMAIL_FWD_CLASS(EMObjectID)
EMAIL_FWD_CLASS(EMOneTimeCodeAccelerator)
EMAIL_FWD_CLASS(EMOrderedMessageIDData)
EMAIL_FWD_CLASS(EMOriginalContentMessage)
EMAIL_FWD_CLASS(EMOutgoingMessage)
EMAIL_FWD_CLASS(EMOutgoingMessageRepository)
EMAIL_FWD_CLASS(EMParsecInstantAnswers)
EMAIL_FWD_CLASS(EMPersistenceLayoutManager)
EMAIL_FWD_CLASS(EMQuery)
EMAIL_FWD_CLASS(EMReadLater)
EMAIL_FWD_CLASS(EMRemoteConnection)
EMAIL_FWD_CLASS(EMRemoteConnectionRecoveryAssertion)
EMAIL_FWD_CLASS(EMRemoteContentURLSchemeHandler)
EMAIL_FWD_CLASS(EMRemoteContentURLSession)
EMAIL_FWD_CLASS(EMRepository)
EMAIL_FWD_CLASS(EMSMIMEUtilities)
EMAIL_FWD_CLASS(EMSearchableIndex)
EMAIL_FWD_CLASS(EMSearchableIndexInstantAnswersQueryResult)
EMAIL_FWD_CLASS(EMSearchableIndexQuery)
EMAIL_FWD_CLASS(EMSearchableIndexQueryExpression)
EMAIL_FWD_CLASS(EMSearchableIndexSuggestionsQueryResult)
EMAIL_FWD_CLASS(EMSearchableIndexTopHitsQuery)
EMAIL_FWD_CLASS(EMSearchableIndexTopHitsQueryResult)
EMAIL_FWD_CLASS(EMSearchableItemSearchResult)
EMAIL_FWD_CLASS(EMSearchableItemSnippetData)
EMAIL_FWD_CLASS(EMSearchableMessageID)
EMAIL_FWD_CLASS(EMSecurityInformation)
EMAIL_FWD_CLASS(EMSender)
EMAIL_FWD_CLASS(EMServerConfiguration)
EMAIL_FWD_CLASS(EMStatusUpdateProvider)
EMAIL_FWD_CLASS(EMThreadCollectionItemID)
EMAIL_FWD_CLASS(EMThreadReloadSummaryHelper)
EMAIL_FWD_CLASS(EMThreadScope)
EMAIL_FWD_CLASS(EMUbiquitouslyPersistedDictionary)
EMAIL_FWD_CLASS(EMUbiquitouslyPersistedDictionaryMergeResult)
EMAIL_FWD_CLASS(EMUndoIndividualAction)
EMAIL_FWD_CLASS(EMUserProfileProvider)
EMAIL_FWD_CLASS(EMVIP)
EMAIL_FWD_CLASS(EMVIPManager)
EMAIL_FWD_CLASS(EMWebViewScriptHandler)
EMAIL_FWD_CLASS(_EMBlockedSenderState)
EMAIL_FWD_CLASS(_EMBusinessExternalIDComponents)
EMAIL_FWD_CLASS(_EMContactsCache)
EMAIL_FWD_CLASS(_EMMessageRepositoryMailboxPredictionObserver)
EMAIL_FWD_CLASS(_EMMutableConnectionWrapper)
EMAIL_FWD_CLASS(_EMRemoteContentDataTaskInfo)
EMAIL_FWD_CLASS(_EMUnsubscribeInfo)
EMAIL_FWD_CLASS(_EMUserActionState)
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
EMAIL_FWD_CLASS(EMMessageConversationFlagChangeAction)
EMAIL_FWD_CLASS(EMMessageDeleteAction)
EMAIL_FWD_CLASS(EMMessageDeleteAllAction)
EMAIL_FWD_CLASS(EMMessageFlagChangeAction)
EMAIL_FWD_CLASS(EMMessageFollowUpAction)
EMAIL_FWD_CLASS(EMMessageObjectID)
EMAIL_FWD_CLASS(EMMessageReadLaterAction)
EMAIL_FWD_CLASS(EMMessageRepository)
EMAIL_FWD_CLASS(EMMessageRestoreModelCategoryForAllMessagesChangeAction)
EMAIL_FWD_CLASS(EMMessageTransferAction)
EMAIL_FWD_CLASS(EMModifyHighImpactAction)
EMAIL_FWD_CLASS(EMMoveMailboxChangeAction)
EMAIL_FWD_CLASS(EMRemoteContentURLCache)
EMAIL_FWD_CLASS(EMRenameMailboxChangeAction)
EMAIL_FWD_CLASS(EMRepositoryObject)
EMAIL_FWD_CLASS(EMSearchableIndexUserQuery)
EMAIL_FWD_CLASS(EMSenderBlockingAction)
EMAIL_FWD_CLASS(EMSenderRepository)
EMAIL_FWD_CLASS(EMSortableMessage)
EMAIL_FWD_CLASS(EMSuppressNotAuthenticatedAction)
EMAIL_FWD_CLASS(EMThreadObjectID)
EMAIL_FWD_CLASS(EMUndoMessageAction)
EMAIL_FWD_CLASS(EMUnsubscribeAction)
EMAIL_FWD_CLASS(_EMAttachmentContentItem)
EMAIL_FWD_CLASS(_EMSpecialMailboxScope)
EMAIL_FWD_CLASS(EMBaseMessageListItem)
EMAIL_FWD_CLASS(EMDeliveryAccount)
EMAIL_FWD_CLASS(EMMailbox)
EMAIL_FWD_CLASS(EMMessageCategoryFeedbackAction)
EMAIL_FWD_CLASS(EMMessageFlagChangeAllAction)
EMAIL_FWD_CLASS(EMMessageTransferAllAction)
EMAIL_FWD_CLASS(EMQueryingCollection)
EMAIL_FWD_CLASS(EMReceivingAccount)
EMAIL_FWD_CLASS(EMGroupedSender)
EMAIL_FWD_CLASS(EMMessage)
EMAIL_FWD_CLASS(EMMessageList)
EMAIL_FWD_CLASS(EMSmartMailbox)
EMAIL_FWD_CLASS(EMThread)

#undef EMAIL_FWD_CLASS

@implementation EMPersistenceLayoutManager (Paths)
+ (NSString *)baseMailDirectoryPath
{
	return [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Mail"];
}

// Darling runs Mail without a container, so all three are the same directory.
+ (NSString *)unresolvedBaseMailDirectoryPath { return [self baseMailDirectoryPath]; }
+ (NSString *)nonContainerizedBaseMailDirectoryPath { return [self baseMailDirectoryPath]; }

+ (NSURL *)persistenceInfoFile
{
	return [NSURL fileURLWithPath:[[self baseMailDirectoryPath] stringByAppendingPathComponent:EMFileNamePersistenceInfo] isDirectory:NO];
}

+ (NSString *)topLevelDirectoryNameForPersistenceLayoutVersion:(NSInteger)version
{
	return [NSString stringWithFormat:@"V%ld", (long)version];
}
@end

@implementation NSUserDefaults (EmailAdditions)
// GUESS: the defaults of Mail's app group; PROVENANCE.md says why.
+ (NSUserDefaults *)em_userDefaults
{
	static NSUserDefaults *defaults;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ defaults = [[NSUserDefaults alloc] initWithSuiteName:EMUserDefaultsMailAppGroup]; });
	return defaults;
}
// GUESS: the order of the colors, and that it belongs to this framework.
- (NSString *)displayNameForFlagColor:(NSUInteger)color
{
	NSArray *names = @[@"Red", @"Orange", @"Yellow", @"Green", @"Blue", @"Purple", @"Gray"];
	return color < names.count ? names[color] : nil;
}
@end

// GUESS: PROVENANCE.md says why.
@implementation EMNSUserDefaultsBoolObserver (Observing)
- (instancetype)initWithUserDefaultKey:(NSString *)key keyRepresentsDisabled:(BOOL)disabled handler:(void (^)(NSString *key, BOOL enabled))handler
{
	return [self initWithUserDefaults:NSUserDefaults.standardUserDefaults keyPath:key keyRepresentsDisabled:disabled handler:handler];
}
- (instancetype)initWithUserDefaults:(NSUserDefaults *)defaults keyPath:(NSString *)keyPath keyRepresentsDisabled:(BOOL)disabled handler:(void (^)(NSString *key, BOOL enabled))handler
{
	if ((self = [super init])) @autoreleasepool { // the pool: the token must end with self
		id token = [defaults ef_observeKeyPath:keyPath options:0 autoCancelToken:YES usingBlock:^(__unused NSDictionary *change) {
			handler(keyPath, [defaults boolForKey:keyPath] != disabled);
		}];
		objc_setAssociatedObject(self, @selector(initWithUserDefaults:keyPath:keyRepresentsDisabled:handler:), token, OBJC_ASSOCIATION_RETAIN);
	}
	return self;
}
@end

static char kEMSessionCacheKey;
static char kEMSchemeSessionKey;
static char kEMSchemePrefixKey;
static char kEMSchemeAllowProxyingKey;
static char kEMScriptHandlerNameKey;
static char kEMScriptHandlerBlockKey;
static char kEMDaemonEndpointKey;
static char kEMDaemonVIPManagerKey;
static char kEMDaemonMailboxRepoKey;
static char kEMDaemonMessageRepoKey;
static char kEMDaemonSenderRepoKey;

static id em_lazy_assoc(id self, const void *key, Class cls)
{
	id value = nil;
	@autoreleasepool {
		@synchronized (self) {
			value = [objc_getAssociatedObject(self, key) retain];
			if (value == nil) {
				value = [cls new];
				objc_setAssociatedObject(self, key, value, OBJC_ASSOCIATION_RETAIN);
			}
		}
	}
	return [value autorelease];
}

@implementation EMHideMyEmail (Compose)
+ (instancetype)sharedInstance
{
	return DarlingStubSharedObject(self);
}
- (BOOL)isAvailable
{
	return NO;
}
@end

@implementation EMDaemonInterface (Startup)
- (instancetype)initWithDirectConnectionToMaild
{
	return [super init];
}
- (instancetype)initWithListenerEndpoint:(id)endpoint
{
	if ((self = [super init])) {
		@synchronized (self) {
			objc_setAssociatedObject(self, &kEMDaemonEndpointKey, endpoint, OBJC_ASSOCIATION_RETAIN);
		}
	}
	return self;
}
- (void)checkInMailAppEndpoint:(id)endpoint
{
	id previous = nil;
	@autoreleasepool {
		@synchronized (self) {
			previous = [objc_getAssociatedObject(self, &kEMDaemonEndpointKey) retain];
			objc_setAssociatedObject(self, &kEMDaemonEndpointKey, endpoint, OBJC_ASSOCIATION_RETAIN);
		}
	}
	[previous release];
}
- (id)listenerEndpoint
{
	id endpoint = nil;
	@autoreleasepool {
		@synchronized (self) {
			endpoint = [objc_getAssociatedObject(self, &kEMDaemonEndpointKey) retain];
		}
	}
	return [endpoint autorelease];
}
- (EMVIPManager *)vipManager
{
	return em_lazy_assoc(self, &kEMDaemonVIPManagerKey, [EMVIPManager class]);
}
- (EMMailboxRepository *)mailboxRepository
{
	return em_lazy_assoc(self, &kEMDaemonMailboxRepoKey, [EMMailboxRepository class]);
}
- (EMMessageRepository *)messageRepository
{
	return em_lazy_assoc(self, &kEMDaemonMessageRepoKey, [EMMessageRepository class]);
}
- (EMSenderRepository *)senderRepository
{
	return em_lazy_assoc(self, &kEMDaemonSenderRepoKey, [EMSenderRepository class]);
}
@end

@implementation EMRemoteContentURLSession (Compose)
- (instancetype)initWithCache:(EMRemoteContentURLCache *)cache
{
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kEMSessionCacheKey, [cache isKindOfClass:[NSURLCache class]] ? cache : nil, OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (EMRemoteContentURLCache *)cache
{
	return objc_getAssociatedObject(self, &kEMSessionCacheKey);
}
@end

@implementation EMRemoteContentURLSchemeHandler (Compose)
- (instancetype)initWithSession:(EMRemoteContentURLSession *)session
                   schemePrefix:(NSString *)schemePrefix
                  allowProxying:(BOOL)allowProxying
{
	self = [super init];
	if (self == nil) return nil;
	objc_setAssociatedObject(self, &kEMSchemeSessionKey, [session isKindOfClass:[EMRemoteContentURLSession class]] ? session : nil, OBJC_ASSOCIATION_RETAIN);
	objc_setAssociatedObject(self, &kEMSchemePrefixKey, [schemePrefix isKindOfClass:[NSString class]] ? schemePrefix : nil, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(self, &kEMSchemeAllowProxyingKey, [NSNumber numberWithBool:allowProxying], OBJC_ASSOCIATION_RETAIN);
	return self;
}

- (EMRemoteContentURLSession *)session { return objc_getAssociatedObject(self, &kEMSchemeSessionKey); }
- (NSString *)schemePrefix { return objc_getAssociatedObject(self, &kEMSchemePrefixKey); }
- (BOOL)allowProxying { return [objc_getAssociatedObject(self, &kEMSchemeAllowProxyingKey) boolValue]; }

static NSString *EmailNormalizedURLScheme(NSString *prefix, NSString *suffix)
{
	if ([prefix length] == 0) return nil;
	NSString *scheme = [[prefix stringByAppendingString:suffix] lowercaseString];
	NSUInteger len = [scheme length];
	if (len == 0) return nil;
	unichar c0 = [scheme characterAtIndex:0];
	if (c0 < 'a' || c0 > 'z') return nil;
	for (NSUInteger i = 1; i < len; ++i) {
		unichar c = [scheme characterAtIndex:i];
		if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.')) return nil;
	}
	return scheme;
}

- (NSString *)remoteContentHTTPScheme
{
	return EmailNormalizedURLScheme([self schemePrefix], @"http");
}

- (NSString *)remoteContentHTTPSScheme
{
	return EmailNormalizedURLScheme([self schemePrefix], @"https");
}

- (void)setOnWebViewConfiguration:(id)configuration
{
	SEL setSel = NSSelectorFromString(@"setURLSchemeHandler:forURLScheme:");
	if (configuration == nil || ![configuration respondsToSelector:setSel]) return;
	SEL getSel = NSSelectorFromString(@"urlSchemeHandlerForURLScheme:");
	BOOL canQuery = [configuration respondsToSelector:getSel];
	Class wkCls = NSClassFromString(@"WKWebView");
	SEL handlesSel = NSSelectorFromString(@"handlesURLScheme:");
	BOOL canCheckBuiltIn = (wkCls != Nil && [wkCls respondsToSelector:handlesSel]);
	NSString *schemes[2] = { [self remoteContentHTTPScheme], [self remoteContentHTTPSScheme] };
	for (int i = 0; i < 2; ++i) {
		if (schemes[i] == nil) continue;
		if (canCheckBuiltIn && ((BOOL (*)(id, SEL, id))objc_msgSend)(wkCls, handlesSel, schemes[i])) continue;
		if (canQuery && [configuration performSelector:getSel withObject:schemes[i]] != nil) continue;
		@try {
			[configuration performSelector:setSel withObject:self withObject:schemes[i]];
		} @catch (NSException *e) {
			if (![[e name] isEqualToString:NSInvalidArgumentException]) @throw;
			NSLog(@"EMRemoteContentURLSchemeHandler: skipped scheme %@: %@", schemes[i], e);
		}
	}
}

- (void)webView:(id)webView startURLSchemeTask:(id)urlSchemeTask
{
	(void)webView;
	SEL failSel = NSSelectorFromString(@"didFailWithError:");
	if (urlSchemeTask != nil && [urlSchemeTask respondsToSelector:failSel]) {
		NSError *err = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCancelled userInfo:nil];
		[urlSchemeTask performSelector:failSel withObject:err];
	}
}

- (void)webView:(id)webView stopURLSchemeTask:(id)urlSchemeTask
{
	(void)webView;
	(void)urlSchemeTask;
}
@end

@implementation EMWebViewScriptHandler (Compose)
+ (instancetype)addScriptHandlerForWebView:(id)webView
                                       key:(NSString *)key
                                   handler:(void (^)(id body))handler
{
	if (webView == nil || handler == nil || ![key isKindOfClass:[NSString class]] || [key length] == 0) return nil;
	EMWebViewScriptHandler *scriptHandler = [[[self alloc] init] autorelease];
	if (scriptHandler == nil) return nil;
	objc_setAssociatedObject(scriptHandler, &kEMScriptHandlerNameKey, key, OBJC_ASSOCIATION_COPY);
	objc_setAssociatedObject(scriptHandler, &kEMScriptHandlerBlockKey, (id)handler, OBJC_ASSOCIATION_COPY);

	SEL cfgSel = NSSelectorFromString(@"configuration");
	SEL uccSel = NSSelectorFromString(@"userContentController");
	SEL rmSel = NSSelectorFromString(@"removeScriptMessageHandlerForName:");
	SEL addSel = NSSelectorFromString(@"addScriptMessageHandler:name:");
	id cfg = [webView respondsToSelector:cfgSel] ? [webView performSelector:cfgSel] : nil;
	id ucc = (cfg != nil && [cfg respondsToSelector:uccSel]) ? [cfg performSelector:uccSel] : nil;
	if (ucc != nil && [ucc respondsToSelector:addSel]) {
		if ([ucc respondsToSelector:rmSel]) {
			[ucc performSelector:rmSel withObject:[scriptHandler name]];
		}
		[ucc performSelector:addSel withObject:scriptHandler withObject:[scriptHandler name]];
	}
	return scriptHandler;
}

- (NSString *)name { return objc_getAssociatedObject(self, &kEMScriptHandlerNameKey); }
- (void (^)(id body))handler { return (void (^)(id body))objc_getAssociatedObject(self, &kEMScriptHandlerBlockKey); }

- (void)userContentController:(id)userContentController didReceiveScriptMessage:(id)message
{
	(void)userContentController;
	void (^blk)(id body) = [self handler];
	if (blk == nil || message == nil) return;
	SEL bodySel = NSSelectorFromString(@"body");
	id body = [message respondsToSelector:bodySel] ? [message performSelector:bodySel] : nil;
	blk(body);
}
@end
