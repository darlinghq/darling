/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Email/Email.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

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
