/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <ReminderKit/ReminderKit.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "ReminderKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

REMINDERKIT_EXPORT NSString * const CompletedRemindersCount = @"CompletedRemindersCountInList";
REMINDERKIT_EXPORT NSString * const CompletedRemindersCountInList = @"CompletedRemindersCount";
REMINDERKIT_EXPORT NSString * const CustomSmartListsCount = @"CustomSmartListsCount";
REMINDERKIT_EXPORT NSString * const DADREMAccountSetPersonIDAuthorKey = @"com.apple.remindd.dataaccess.accountSetPersonID.author";
REMINDERKIT_EXPORT NSString * const DADREMDAChangeTrackingHelperClientName = @"com.apple.remindd.dataaccess";
REMINDERKIT_EXPORT NSString * const DADREMSaveRequestAuthorKey = @"com.apple.remindd.dataaccess.REMSaveRequest.author";
REMINDERKIT_EXPORT NSString * const HashtagsCount = @"HashtagsCount";
REMINDERKIT_EXPORT NSString * const ListsCount = @"ListsCount";
REMINDERKIT_EXPORT NSString * const ListsWithCustomBadgeCount = @"ListsWithCustomBadgeCount";
REMINDERKIT_EXPORT NSString * const RDAutoCategorizationOperationAuthor = @"com.apple.remindd.RDAutoCategorizationOperation.author";
REMINDERKIT_EXPORT NSString * const RDGroceryOperationAuthor = @"com.apple.remindd.RDGroceryOperation.author";
REMINDERKIT_EXPORT NSString * const RDHashtagLabelUpdaterAuthor = @"com.apple.remindd.RDHashtagLabelUpdater.author";
REMINDERKIT_EXPORT NSString * const RDNotificationConsumerLastBannerPresentationDateAuthor = @"com.apple.remindd.notificationConsumer.lastBannerPresentationDate";
REMINDERKIT_EXPORT NSString * const RDSharedInlineTagAutoConvertAuthor = @"com.apple.remindd.RDSharedInlineTagAutoConvertEngine.author";
REMINDERKIT_EXPORT NSString * const RDStagedLightweightMigrationAuthor = @"com.apple.remindd.RDStagedLightweightMigrationAuthor.author";
REMINDERKIT_EXPORT NSString * const RDStalePinnedListsEventHandlerAuthor = @"com.apple.remindd.RDStalePinnedListsEventHandler.author";
REMINDERKIT_EXPORT NSString * const RDStaleSharedToMeListMostRecentTargetTemplateIdentifierByCurrentUserEventHandlerAuthor = @"com.apple.remindd.RDStaleSharedToMeListMostRecentTargetTemplateIdentifierByCurrentUserEventHandler.author";
REMINDERKIT_EXPORT NSString * const RDStoreControllerAccountIdentifierHashtagLabelsMigrationAuthor = @"RDStoreControllerAccountIdentifierHashtagLabelsMigrationAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerAutoConvertSharedInlineTagsMigrationAuthor = @"com.apple.remindd.RDStoreController.AutoConvertSharedInlineTagsMigration";
REMINDERKIT_EXPORT NSString * const RDStoreControllerBatchDeleteExpiredRemindersActivityAuthor = @"RDStoreController.BatchDeleteExpiredRemindersActivityAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerCKParentReminderIdentifierMigrationAuthor = @"com.apple.remindd.RDStoreController.CKParentReminderIdentifierMigration";
REMINDERKIT_EXPORT NSString * const RDStoreControllerCreateAccountStoreAuthor = @"com.apple.RDStoreController.createAccountStore";
REMINDERKIT_EXPORT NSString * const RDStoreControllerDeduplicationActivityAuthor = @"RDStoreController.DeduplicationActivityAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerDefaultValuesMigrationAuthor = @"com.apple.remindd.RDStoreController.defaultValuesMigration";
REMINDERKIT_EXPORT NSString * const RDStoreControllerDeleteAccountStoreAuthor = @"com.apple.RDStoreController.deleteAccountStore";
REMINDERKIT_EXPORT NSString * const RDStoreControllerDiacriticsInsensitiveHashtagLabelsMigrationAuthor = @"com.apple.remindd.RDStoreController.DiacriticsInsensitiveHashtagLabelsMigration";
REMINDERKIT_EXPORT NSString * const RDStoreControllerDisplayDateUpdaterAuthor = @"com.apple.remindd.RDDisplayDateUpdater";
REMINDERKIT_EXPORT NSString * const RDStoreControllerICCloudContextAuthor = @"com.apple.remindd.ICCloudContext";
REMINDERKIT_EXPORT NSString * const RDStoreControllerICCloudContextInternalAuthor = @"com.apple.remindd.ICCloudContext.internal";
REMINDERKIT_EXPORT NSString * const RDStoreControllerICCloudContextServerChangeTokenAuthor = @"com.apple.remindd.ICCloudContext.serverChangeToken";
REMINDERKIT_EXPORT NSString * const RDStoreControllerIsPinnedByCurrentUserMigrationAuthor = @"com.apple.remindd.RDStoreController.IsPinnedByCurrentUserMigrationAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerJSONPropertiesMigrationAuthor = @"com.apple.remindd.RDStoreController.JSONPropertiesMigration";
REMINDERKIT_EXPORT NSString * const RDStoreControllerMostRecentTargetTemplateIdentifierByCurrentUserMigrationAuthor = @"com.apple.remindd.RDStoreController.MostRecentTargetTemplateIdentifierByCurrentUserMigrationAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerOrphanedListMigrationAuthor = @"com.apple.remindd.RDStoreController.OrphanedListMigration";
REMINDERKIT_EXPORT NSString * const RDStoreControllerRemoveObsoleteDueDateDeltasMigrationAuthor = @"com.apple.remindd.RDStoreController.RemoveObsoleteDueDateDeltasMigrationAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerSuggestConversionToGroceryListActivityAuthor = @"RDStoreController.SuggestConversionToGroceryListActivityAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerUnsetCKDirtyFlagsInNonCKAccountsMigrationAuthor = @"RDStoreControllerUnsetCKDirtyFlagsInNonCKAccountsMigrationAuthor";
REMINDERKIT_EXPORT NSString * const RDStoreControllerUpdateAlternativeDueDatesOfCalDavRemindersMigrationAuthor = @"com.apple.remindd.RDStoreController.UpdateAlternativeDueDatesOfCalDavRemindersMigrationAuthor";
REMINDERKIT_EXPORT NSString * const RDSyncActivityNotificationEngineAuthor = @"com.apple.remindd.RDSyncActivityNotificationEngine.author";
REMINDERKIT_EXPORT NSString * const RDTemplateOperationAuthor = @"com.apple.remindd.RDTemplateOperation.author";
REMINDERKIT_EXPORT NSString * const RDTodayNotificationLastBannerPresentationDateAuthor = @"com.apple.remindd.todayEngine.notification.lastBannerPresentationDate";
REMINDERKIT_EXPORT NSString * const RDUrgentAlarmConsumerLastBannerPresentationDateAuthor = @"com.apple.remindd.urgentAlarmConsumer.lastBannerPresentationDate";
REMINDERKIT_EXPORT NSString * const REMACAccountPropertyDidChooseToMigrate = @"remindersIsUsingCloudKit";
REMINDERKIT_EXPORT NSString * const REMACAccountPropertyDidFinishMigration = @"remindersDidFinishMigrationToCloudKit";
REMINDERKIT_EXPORT NSString * const REMAppBundleIdentifier = @"com.apple.reminders";
REMINDERKIT_EXPORT NSString * const REMAppGroupBundleIdentifier = @"group.com.apple.reminders";
REMINDERKIT_EXPORT NSString * const REMAppIntentsGroupEntityName = @"GroupEntity";
REMINDERKIT_EXPORT NSString * const REMAppIntentsGroupTypeDisplayName = @"Group";
REMINDERKIT_EXPORT NSString * const REMAppIntentsListEntityName = @"ListEntity";
REMINDERKIT_EXPORT NSString * const REMAppIntentsListTypeDisplayName = @"List";
REMINDERKIT_EXPORT NSString * const REMAppIntentsReminderEntityName = @"ReminderEntity";
REMINDERKIT_EXPORT NSString * const REMAppIntentsReminderTypeDisplayName = @"Reminder";
REMINDERKIT_EXPORT NSString * const REMAppIntentsSectionEntityName = @"SectionEntity";
REMINDERKIT_EXPORT NSString * const REMAppIntentsSectionTypeDisplayName = @"Section";
REMINDERKIT_EXPORT NSString * const REMAppStoreCreatedOrCompletedRemindersLastMonthCountFetchResultKey = @"CreatedOrCompletedRemindersLastMonthCount";
REMINDERKIT_EXPORT NSString * const REMChangeErrorDomain = @"com.apple.ReminderKit.REMChangeErrorDomain";
REMINDERKIT_EXPORT NSString * const REMDA_kCalDAVMobileAccountDelegatePrincipalPath = @"CalDAVMobileAccountDelegatePrincipalPath";
REMINDERKIT_EXPORT NSString * const REMDaemonAPSNamedDelegatePort = @"com.apple.aps.remindd";
REMINDERKIT_EXPORT NSString * const REMDaemonBundleIdentifier = @"com.apple.remindd";
REMINDERKIT_EXPORT NSString * const REMDaemonCoreSpotlightIndexName = @"com.apple.reminders.ReminderIndex";
REMINDERKIT_EXPORT NSString * const REMDaemonExecutableName = @"remindd";
REMINDERKIT_EXPORT NSString * const REMDaemonMachServiceName = @"com.apple.remindd";
REMINDERKIT_EXPORT NSString * const REMDaemonMachServiceName_userInteractive = @"com.apple.remindd.userInteractive";
REMINDERKIT_EXPORT NSString * const REMDistributedEvaluationCollectionOptionsReminderTitleCategoryEmbeddingFilenameKey = @"reminderTitleCategoryEmbeddingFilename";
REMINDERKIT_EXPORT NSString * const REMErrorDomain = @"com.apple.reminderkit";
REMINDERKIT_EXPORT NSString * const REMErrorObjectIDEntityNameKey = @"REMErrorObjectIDEntityNameKey";
REMINDERKIT_EXPORT NSString * const REMErrorObjectIDUUIDKey = @"REMErrorObjectIDUUIDKey";
REMINDERKIT_EXPORT NSString * const REMErrorRetryAfterKey = @"REMErrorRetryAfterKey";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemBookmarks1 = @"bookmarks1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemBookmarks2 = @"bookmarks2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemCelebration1 = @"celebration1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemCelebration2 = @"celebration2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemConcept1 = @"concept1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemConcept2 = @"concept2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemConcept3 = @"concept3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemDefault = @"default";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemEducation1 = @"education1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemEducation2 = @"education2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemEducation3 = @"education3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemEducation4 = @"education4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemEducation5 = @"education5";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemFinance1 = @"finance1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemFinance2 = @"finance2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemFinance3 = @"finance3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemFitness = @"fitness";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemFood = @"food";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemHealth1 = @"health1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemHealth2 = @"health2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemLifestyle1 = @"lifestyle1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemLifestyle2 = @"lifestyle2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemLocation1 = @"location1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemLocation2 = @"location2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemLocation3 = @"location3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemMedia1 = @"media1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemMedia2 = @"media2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemMedia3 = @"media3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemMedia4 = @"media4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemMedia5 = @"media5";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemNature1 = @"nature1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemNature2 = @"nature2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemPeople1 = @"people1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemPeople2 = @"people2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemPeople3 = @"people3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemPet1 = @"pet1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemPet2 = @"pet2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemPet3 = @"pet3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemShopping1 = @"shopping1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemShopping2 = @"shopping2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemShopping3 = @"shopping3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemShopping4 = @"shopping4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSport1 = @"sport1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSport2 = @"sport2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSport3 = @"sport3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSport4 = @"sport4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSport5 = @"sport5";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSport6 = @"sport6";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol1 = @"symbol1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol2 = @"symbol2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol3 = @"symbol3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol4 = @"symbol4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol5 = @"symbol5";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol6 = @"symbol6";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemSymbol7 = @"symbol7";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemTransport1 = @"transport1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemTransport2 = @"transport2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemTransport3 = @"transport3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemTransport4 = @"transport4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemVacation = @"vacation";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWeather1 = @"weather1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWeather2 = @"weather2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWeather3 = @"weather3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWeather4 = @"weather4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWeather5 = @"weather5";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWine = @"wine";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWork1 = @"work1";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWork2 = @"work2";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWork3 = @"work3";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWork4 = @"work4";
REMINDERKIT_EXPORT NSString * const REMListBadgeEmblemWork5 = @"work5";
REMINDERKIT_EXPORT NSString * const REMListDefaultColorHexString = @"#007AFF";
REMINDERKIT_EXPORT NSString * const REMListSectionsDataViewFetchSectionsCountResultKey = @"SectionsCount";
REMINDERKIT_EXPORT NSString * const REMMinimumSearchTermLengthBaseLanguageDefault = @"REMMinimumSearchTermLengthBaseLanguageDefault";
REMINDERKIT_EXPORT NSString * const REMNSPersistentHistoryTrackingAuthor = @"com.apple.remindd.historyTracking";
REMINDERKIT_EXPORT NSString * const REMObjectIDCRCoderTypeName = @"com.apple.CRDT.REMObjectID";
REMINDERKIT_EXPORT NSString * const REMRadarUtilitiesAlertMessageDefault = @"You encountered a serious bug in remindd. Will you please file a Radar?";
REMINDERKIT_EXPORT NSString * const REMRadarUtilitiesBugDescriptionDefault = @"Please run `remindtool diagnose --privacy normal` and attach the generated diagnose tar file to the radar (However, if you do not wish to disclose your reminders database, run `remindtool diagnose` instead so the database is excluded).";
REMINDERKIT_EXPORT NSString * const REMReminderCreationViewServiceBundleID = @"com.apple.ReminderKitUI.ReminderCreationViewService";
REMINDERKIT_EXPORT NSString * const REMReminderICSObjectTypeIdentifier = @"com.apple.reminders.ics";
REMINDERKIT_EXPORT NSString * const REMRemindersDataViewFetchReminderSubtasksMasksResultKey = @"ReminderSubtasksMasks";
REMINDERKIT_EXPORT NSString * const REMRemindersDataViewFetchRemindersCountResultKey = @"RemindersCount";
REMINDERKIT_EXPORT NSString * const REMSettingsDefaultListIdentifier = @"DEFAULT_LIST";
REMINDERKIT_EXPORT NSString * const REMSettingsGroceryAddLanguageIdentifier = @"ADD_LANGUAGE";
REMINDERKIT_EXPORT NSString * const REMSettingsGroceryLanguageListIdentifier = @"LANGUAGE_LIST";
REMINDERKIT_EXPORT NSString * const REMSettingsGroceryResetCategoriesIdentifier = @"RESET_CATEGORIES";
REMINDERKIT_EXPORT NSString * const REMSettingsIncludeDueTodayIdentifier = @"INCLUDE_DUE_TODAY";
REMINDERKIT_EXPORT NSString * const REMSettingsMuteNotificationsIdentifier = @"MUTE_NOTIFICATIONS";
REMINDERKIT_EXPORT NSString * const REMSettingsNavigationDeepLinkGeneralPath = @"settings-navigation://com.apple.Settings.Apps/com.apple.reminders";
REMINDERKIT_EXPORT NSString * const REMSettingsShowAsOverdueIdentifier = @"SHOW_AS_OVERDUE";
REMINDERKIT_EXPORT NSString * const REMSettingsShowSuggestionsIdentifier = @"SHOW_SUGGESTIONS";
REMINDERKIT_EXPORT NSString * const REMSettingsTimeZoneIdentifier = @"TIME_ZONE";
REMINDERKIT_EXPORT NSString * const REMSettingsTimeZoneOverrideIdentifier = @"TIME_ZONE_OVERRIDE";
REMINDERKIT_EXPORT NSString * const REMSettingsTodayNotificationIdentifier = @"TODAY_NOTIFICATIONS";
REMINDERKIT_EXPORT NSString * const REMSettingsUrgentRemindersShowStopButtonAsCompleteIdentifier = @"URGENT_REMINDERS";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeAll = @"com.apple.reminders.smartlist.all";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeAssigned = @"com.apple.reminders.smartlist.assigned";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeCompleted = @"com.apple.reminders.smartlist.completed";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeCustom = @"com.apple.reminders.smartlist.custom";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeFlagged = @"com.apple.reminders.smartlist.flagged";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeScheduled = @"com.apple.reminders.smartlist.scheduled";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeSiriFoundInApps = @"com.apple.reminders.smartlist.siriFoundInApps";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeTagged = @"com.apple.reminders.smartlist.tagged";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeToday = @"com.apple.reminders.smartlist.today";
REMINDERKIT_EXPORT NSString * const REMSmartListTypeUrgent = @"com.apple.reminders.smartlist.urgent";
REMINDERKIT_EXPORT NSString * const REMSortingStyleCreationDateNewestFirst = @"creationDate_desc";
REMINDERKIT_EXPORT NSString * const REMSortingStyleCreationDateOldestFirst = @"creationDate_asc";
REMINDERKIT_EXPORT NSString * const REMSortingStyleDefault = @"default";
REMINDERKIT_EXPORT NSString * const REMSortingStyleDisplayDateNewestFirst = @"displayDate_desc";
REMINDERKIT_EXPORT NSString * const REMSortingStyleDisplayDateOldestFirst = @"displayDate_asc";
REMINDERKIT_EXPORT NSString * const REMSortingStyleManual = @"manual";
REMINDERKIT_EXPORT NSString * const REMSortingStylePriorityHighestFirst = @"priority_desc";
REMINDERKIT_EXPORT NSString * const REMSortingStylePriorityLowestFirst = @"priority_asc";
REMINDERKIT_EXPORT NSString * const REMSortingStyleTitleAscending = @"title_asc";
REMINDERKIT_EXPORT NSString * const REMSortingStyleTitleDescending = @"title_desc";
REMINDERKIT_EXPORT NSString * const REMStoreDidChangeNotification = @"REMStoreDidChangeNotification";
REMINDERKIT_EXPORT NSString * const REMStoreSyncReasonAppDelegate = @"AppDelegate";
REMINDERKIT_EXPORT NSString * const REMStoreSyncReasonDebugMenu = @"DebugMenu";
REMINDERKIT_EXPORT NSString * const REMStoreSyncReasonSignificantTimeChanged = @"SignificantTimeChanged";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameBlue = @"blue";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameBrown = @"brown";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameCustom = @"custom";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameGray = @"gray";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameGreen = @"green";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameIndigo = @"indigo";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameLightBlue = @"lightBlue";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameOrange = @"orange";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNamePink = @"pink";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNamePurple = @"purple";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameRed = @"red";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameRose = @"rose";
REMINDERKIT_EXPORT NSString * const REMSymbolicColorNameYellow = @"yellow";
REMINDERKIT_EXPORT NSString * const REMTTPresentationAttributeNameItemNumber = @"TPItemNumber";
REMINDERKIT_EXPORT NSString * const REMToolBundleIdentifier = @"com.apple.remindtool";
REMINDERKIT_EXPORT NSString * const REMUniversalAppBundleIdentifier = @"com.apple.reminders";
REMINDERKIT_EXPORT NSString * const REMUnlocalizedDefaultListName = @"Reminders";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonAppDelegate = @"AppDelegate";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonDebugMenu = @"DebugMenu";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonFamilyChecklistCloudKitSync = @"FamilyChecklist(CloudKitSync)";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitDeleteAll = @"Remindtool(CloudKitDeleteAll)";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitRestart = @"Remindtool(CloudKitRestart)";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitSync = @"Remindtool(CloudKitSync)";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonSignificantTimeChanged = @"SignificantTimeChanged";
REMINDERKIT_EXPORT NSString * const REMXPCSyncInterfaceSyncReasonUpdateAccounts = @"UpdateAccounts";
REMINDERKIT_EXPORT NSString * const TTAttributeNameFont = @"TTFont";
REMINDERKIT_EXPORT NSString * const TTAttributeNameFontHints = @"TTHints";
REMINDERKIT_EXPORT NSString * const TTAttributeNameForegroundColor = @"TTColor";
REMINDERKIT_EXPORT NSString * const TTAttributeNameParagraphStyle = @"TTStyle";
REMINDERKIT_EXPORT NSString * const TTAttributeNameStrikethrough = @"TTStrikethrough";
REMINDERKIT_EXPORT NSString * const TTAttributeNameSuperscript = @"NSSuperScript";
REMINDERKIT_EXPORT NSString * const TTAttributeNameTimestamp = @"TTTimestamp";
REMINDERKIT_EXPORT NSString * const TTAttributeNameUnderline = @"TTUnderline";
REMINDERKIT_EXPORT NSString * const TTNSAttachmentAttributeName = @"NSAttachment";
REMINDERKIT_EXPORT NSString * const TTPresentationAttributeNameApproxMaxItemNumber = @"TPMaxApproxItemNumber";
REMINDERKIT_EXPORT NSString * const TTPresentationAttributeNameInsertDate = @"TPInsertDate";
REMINDERKIT_EXPORT NSString * const TTPresentationAttributeNameItemNumber = @"TPItemNumber";
REMINDERKIT_EXPORT NSString * const TTREMHashtagAttributeName = @"_TTREMHashtag";
REMINDERKIT_EXPORT NSString * const UncompletedRemindersCount = @"UncompletedRemindersCount";
REMINDERKIT_EXPORT NSString * const kREMObjectIDURLScheme = @"x-apple-reminderkit";
REMINDERKIT_EXPORT NSString * const kStructuredLocationABIDKey = @"X-APPLE-ABUID";
REMINDERKIT_EXPORT NSString * const kStructuredLocationABIDKey_oldAndBusted = @"X-Apple-ABUID";
REMINDERKIT_EXPORT NSString * const kStructuredLocationRadiusKey = @"X-APPLE-RADIUS";
REMINDERKIT_EXPORT NSString * const kStructuredLocationRadiusKey_oldAndBusted = @"X-Apple-Radius";
REMINDERKIT_EXPORT NSString * const kStructuredLocationReferenceFrameKey = @"X-APPLE-REFERENCEFRAME";
REMINDERKIT_EXPORT NSString * const k_REM_ImportOptionConsiderDTENDForDueDate = @"ImportOptionConsiderDTENDForDueDate";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define REMINDERKIT_STUB_FN(fn) REMINDERKIT_EXPORT void *fn(void) { return NULL; }
REMINDERKIT_STUB_FN(NSStringFromREMAccountType)
REMINDERKIT_STUB_FN(NSStringFromREMFetchRequestType)
REMINDERKIT_STUB_FN(NewBase64Decode)
REMINDERKIT_STUB_FN(NewBase64Encode)
REMINDERKIT_STUB_FN(PropertyNameFromREMReminderChangeTrackingProperty)
REMINDERKIT_STUB_FN(REMAccountTypeMaskContainsType)
REMINDERKIT_STUB_FN(REMBundleGet)
REMINDERKIT_STUB_FN(REMCFTypeCast)
REMINDERKIT_STUB_FN(REMCheckedDynamicCast)
REMINDERKIT_STUB_FN(REMCheckedProtocolCast)
REMINDERKIT_STUB_FN(REMClassAndProtocolCast)
REMINDERKIT_STUB_FN(REMDynamicCast)
REMINDERKIT_STUB_FN(REMGetRealUIDFromRecurrenceUID)
REMINDERKIT_STUB_FN(REMGetRecurrenceUIDFromRealUID)
REMINDERKIT_STUB_FN(REMICSExportingEventKitSync)
REMINDERKIT_STUB_FN(REMInternalDescriptionFromREMAccountType)
REMINDERKIT_STUB_FN(REMInvalidICSAlarmDateComponents)
REMINDERKIT_STUB_FN(REMIsInvalidICSAlarmDateComponents)
REMINDERKIT_STUB_FN(REMLocalizedTimeOfDayCreationHour)
REMINDERKIT_STUB_FN(REMProtocolCast)
REMINDERKIT_STUB_FN(REMReminderDefaultPriorityForPriorityLevel)
REMINDERKIT_STUB_FN(REMReminderPriorityLevelForPriority)
REMINDERKIT_STUB_FN(REMSpecificCast)
REMINDERKIT_STUB_FN(REMSymbolicColorIsSupportedByCK)
REMINDERKIT_STUB_FN(REMSymbolicColorIsSupportedByDA)
REMINDERKIT_STUB_FN(REMiCalendarDataFromICSCalendar)
REMINDERKIT_STUB_FN(_REMGetLocalizedString)
REMINDERKIT_STUB_FN(_auto_REMAccountTypeForPrimaryCloudKit)
REMINDERKIT_STUB_FN(cloudBasedAccountTypes)
REMINDERKIT_STUB_FN(cloudKitAccountTypes)
REMINDERKIT_STUB_FN(rem_currentRuntimeVersion)
REMINDERKIT_STUB_FN(rem_feature_enabled)
REMINDERKIT_STUB_FN(rem_isEqualNonces)
REMINDERKIT_STUB_FN(rem_isNonceUnset)
REMINDERKIT_STUB_FN(rem_isUnsupportedVersionByRuntime)
REMINDERKIT_STUB_FN(rem_logObject)
REMINDERKIT_STUB_FN(rem_loggableSupportedVersionFrom)

// Results as seen in a guest probe.
REMINDERKIT_EXPORT NSString *NSStringFromPriorityLevel(NSInteger level)
{
	switch (level) {
	case 1: return @"low";
	case 2: return @"medium";
	case 3: return @"high";
	default: return @"none";
	}
}
#undef REMINDERKIT_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
REMINDERKIT_EXPORT const void *REMReplicaManagerMaxSerializedSize = NULL;
REMINDERKIT_EXPORT const char *const _REMStoreChangedNotificationName = "com.apple.reminderkit.storeChanged";
REMINDERKIT_EXPORT const char *const _REMStoreDaemonDidLaunchNotificationName = "com.apple.reminderkit.daemonDidLaunch";
REMINDERKIT_EXPORT const char *const _REMStoreDidCompleteInitializeAllAccounts = "com.apple.reminderkit.didCompleteInitializeAllAccounts";
REMINDERKIT_EXPORT const char *const _REMStoreMustRefreshNotificationName = "com.apple.reminderkit.storeMustRefresh";
REMINDERKIT_EXPORT const char *const _REMStoreShouldNotifyOfInteractionWithPeopleNotificationName = "com.apple.reminderkit.shouldNotifyOfInteractionWithPeople";
REMINDERKIT_EXPORT const void *kPreviousRecurrentNewDueDatesPerBatch = NULL;
REMINDERKIT_EXPORT const void *kREMCurrentRuntimeVersion = NULL;
REMINDERKIT_EXPORT const void *kREMNonceUnset = NULL;
REMINDERKIT_EXPORT const void *kREMSupportedVersionFor2022 = NULL;
REMINDERKIT_EXPORT const void *kREMSupportedVersionFor2023 = NULL;
REMINDERKIT_EXPORT const void *kREMSupportedVersionFor2024 = NULL;
REMINDERKIT_EXPORT const void *kREMSupportedVersionFor2025C = NULL;
REMINDERKIT_EXPORT const void *kREMSupportedVersionFor2025Seed1 = NULL;
REMINDERKIT_EXPORT const void *kREMSupportedVersionUnset = NULL;

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
REMINDERKIT_EXPORT const double ReminderKitVersionNumber = 1.0;
REMINDERKIT_EXPORT const unsigned char ReminderKitVersionString[] = "1.0.0";

static inline void ReminderKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define REMINDERKIT_FWD_CLASS(Cls) \
	REMINDERKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { ReminderKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { ReminderKitForwardInvocation(self, inv); } \
	@end

@implementation CRRegister
@end
@implementation TTMergeableString
@end
@implementation TTMergeableUndoString
@end
@implementation TTVersionedDocument
@end
REMINDERKIT_FWD_CLASS(CRArray)
REMINDERKIT_FWD_CLASS(CRCoder)
REMINDERKIT_FWD_CLASS(CRConstant)
REMINDERKIT_FWD_CLASS(CRDocument)
REMINDERKIT_FWD_CLASS(CRObject)
REMINDERKIT_FWD_CLASS(CRSet)
REMINDERKIT_FWD_CLASS(CRTimestamp)
REMINDERKIT_FWD_CLASS(CRTombstoneOrderedSet)
REMINDERKIT_FWD_CLASS(CRVectorTimestamp)
REMINDERKIT_FWD_CLASS(CRVectorTimestampElement)
REMINDERKIT_FWD_CLASS(REMAccount)
REMINDERKIT_FWD_CLASS(REMAccountCapabilities)
REMINDERKIT_FWD_CLASS(REMAccountChangeItem)
REMINDERKIT_FWD_CLASS(REMAccountGroupContext)
REMINDERKIT_FWD_CLASS(REMAccountGroupContextChangeItem)
REMINDERKIT_FWD_CLASS(REMAccountPinnedListsContextChangeItem)
REMINDERKIT_FWD_CLASS(REMAccountSortDescriptor)
REMINDERKIT_FWD_CLASS(REMAccountStorage)
REMINDERKIT_FWD_CLASS(REMAccountTemplatesContext)
REMINDERKIT_FWD_CLASS(REMAccountTemplatesContextChangeItem)
REMINDERKIT_FWD_CLASS(REMAccountTypeHost)
REMINDERKIT_FWD_CLASS(REMAccountsDataView)
REMINDERKIT_FWD_CLASS(REMAlarm)
REMINDERKIT_FWD_CLASS(REMAlarmTrigger)
REMINDERKIT_FWD_CLASS(REMAppStoreDataView)
REMINDERKIT_FWD_CLASS(REMAppleAccountUtilities)
REMINDERKIT_FWD_CLASS(REMAssignment)
REMINDERKIT_FWD_CLASS(REMAttachment)
REMINDERKIT_FWD_CLASS(REMAutoCategorizationActivity)
REMINDERKIT_FWD_CLASS(REMAuxiliaryChangeInfoFetchResult)
REMINDERKIT_FWD_CLASS(REMAuxiliaryChangeInfoType)
REMINDERKIT_FWD_CLASS(REMBaseSection)
REMINDERKIT_FWD_CLASS(REMBaseSectionChangeItem)
REMINDERKIT_FWD_CLASS(REMBaseSectionStorage)
REMINDERKIT_FWD_CLASS(REMBundleLookupObject)
REMINDERKIT_FWD_CLASS(REMCRMergeableOrderedSet)
REMINDERKIT_FWD_CLASS(REMCRMergeableStringDocument)
REMINDERKIT_FWD_CLASS(REMCRReminderIDList)
REMINDERKIT_FWD_CLASS(REMCRUndo)
REMINDERKIT_FWD_CLASS(REMCalDAVNotification)
REMINDERKIT_FWD_CLASS(REMChangeObject)
REMINDERKIT_FWD_CLASS(REMChangeSet)
REMINDERKIT_FWD_CLASS(REMChangeToken)
REMINDERKIT_FWD_CLASS(REMChangeTombstone)
REMINDERKIT_FWD_CLASS(REMChangeTracking)
REMINDERKIT_FWD_CLASS(REMChangeTrackingState)
REMINDERKIT_FWD_CLASS(REMChangeTransaction)
REMINDERKIT_FWD_CLASS(REMChangedKeysObserver)
REMINDERKIT_FWD_CLASS(REMClockElementList)
REMINDERKIT_FWD_CLASS(REMCloudContainer)
REMINDERKIT_FWD_CLASS(REMColor)
REMINDERKIT_FWD_CLASS(REMContactRepresentation)
REMINDERKIT_FWD_CLASS(REMDAAssignmentTombstone)
REMINDERKIT_FWD_CLASS(REMDAChangeTrackingHelper)
REMINDERKIT_FWD_CLASS(REMDAHashtagTombstone)
REMINDERKIT_FWD_CLASS(REMDAShareeTombstone)
REMINDERKIT_FWD_CLASS(REMDataAccessBehaviorManager)
REMINDERKIT_FWD_CLASS(REMDatabaseMigrationAccountInfo)
REMINDERKIT_FWD_CLASS(REMDatabaseMigrationContext)
REMINDERKIT_FWD_CLASS(REMDispatchQueue)
REMINDERKIT_FWD_CLASS(REMDisplayDate)
REMINDERKIT_FWD_CLASS(REMDisplayDateUtils)
REMINDERKIT_FWD_CLASS(REMDisplayNameUtils)
REMINDERKIT_FWD_CLASS(REMDistributedEvaluationCollectionOptions)
REMINDERKIT_FWD_CLASS(REMDueDateDeltaAlert)
REMINDERKIT_FWD_CLASS(REMDueDateDeltaAlertChangeItem)
REMINDERKIT_FWD_CLASS(REMDueDateDeltaInterval)
REMINDERKIT_FWD_CLASS(REMEnableObjectiveCpp)
REMINDERKIT_FWD_CLASS(REMError)
REMINDERKIT_FWD_CLASS(REMEventKitBridgingDataView)
REMINDERKIT_FWD_CLASS(REMExporting)
REMINDERKIT_FWD_CLASS(REMExternalSyncMetadataUtils)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistDataView)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistFamilyGroceryListEligibility)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistSharedGroceryList)
REMINDERKIT_FWD_CLASS(REMFetchMetadata)
REMINDERKIT_FWD_CLASS(REMFetchRequest)
REMINDERKIT_FWD_CLASS(REMFetchResult)
REMINDERKIT_FWD_CLASS(REMFetchResultToken)
REMINDERKIT_FWD_CLASS(REMFindMyDeviceInformation)
REMINDERKIT_FWD_CLASS(REMGrocerySuggestedSection)
REMINDERKIT_FWD_CLASS(REMGrocerySuggestions)
REMINDERKIT_FWD_CLASS(REMHashtag)
REMINDERKIT_FWD_CLASS(REMHashtagLabel)
REMINDERKIT_FWD_CLASS(REMICloudIsOffDataView)
REMINDERKIT_FWD_CLASS(REMList)
REMINDERKIT_FWD_CLASS(REMListAppearanceContext)
REMINDERKIT_FWD_CLASS(REMListAppearanceContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListAutoCategorizeContext)
REMINDERKIT_FWD_CLASS(REMListAutoCategorizeContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListBadge)
REMINDERKIT_FWD_CLASS(REMListCalDAVNotificationContext)
REMINDERKIT_FWD_CLASS(REMListCalDAVNotificationContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListChangeItem)
REMINDERKIT_FWD_CLASS(REMListGroceryContext)
REMINDERKIT_FWD_CLASS(REMListGroceryContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListPredicateDescriptor)
REMINDERKIT_FWD_CLASS(REMListSectionContext)
REMINDERKIT_FWD_CLASS(REMListSectionContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListSectionsDataView)
REMINDERKIT_FWD_CLASS(REMListShareeContext)
REMINDERKIT_FWD_CLASS(REMListShareeContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListSortDescriptor)
REMINDERKIT_FWD_CLASS(REMListStorage)
REMINDERKIT_FWD_CLASS(REMListSublistContext)
REMINDERKIT_FWD_CLASS(REMListSublistContextChangeItem)
REMINDERKIT_FWD_CLASS(REMListsDataView)
REMINDERKIT_FWD_CLASS(REMLog)
REMINDERKIT_FWD_CLASS(REMLogStore)
REMINDERKIT_FWD_CLASS(REMManualOrdering)
REMINDERKIT_FWD_CLASS(REMMembership)
REMINDERKIT_FWD_CLASS(REMMemberships)
REMINDERKIT_FWD_CLASS(REMMigrationResult)
REMINDERKIT_FWD_CLASS(REMMutableCRMergeableOrderedSet)
REMINDERKIT_FWD_CLASS(REMMutableCRMergeableStringDocument)
REMINDERKIT_FWD_CLASS(REMMutableCRUndo)
REMINDERKIT_FWD_CLASS(REMObjectID)
REMINDERKIT_FWD_CLASS(REMOrderedIdentifierMap)
REMINDERKIT_FWD_CLASS(REMPaths)
REMINDERKIT_FWD_CLASS(REMRadarUtilities)
REMINDERKIT_FWD_CLASS(REMRecurrenceDayOfWeek)
REMINDERKIT_FWD_CLASS(REMRecurrenceEnd)
REMINDERKIT_FWD_CLASS(REMRecurrenceRule)
REMINDERKIT_FWD_CLASS(REMRecurrenceRuleFormatter)
REMINDERKIT_FWD_CLASS(REMReminder)
REMINDERKIT_FWD_CLASS(REMReminderAssignmentContext)
REMINDERKIT_FWD_CLASS(REMReminderAssignmentContextChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderAttachmentContext)
REMINDERKIT_FWD_CLASS(REMReminderAttachmentContextChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderDueDateDeltaAlertContext)
REMINDERKIT_FWD_CLASS(REMReminderDueDateDeltaAlertContextChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderExtractionInput)
REMINDERKIT_FWD_CLASS(REMReminderExtractionOutput)
REMINDERKIT_FWD_CLASS(REMReminderFetchMetadataDueDateCount)
REMINDERKIT_FWD_CLASS(REMReminderFetchOptions)
REMINDERKIT_FWD_CLASS(REMReminderFlaggedContext)
REMINDERKIT_FWD_CLASS(REMReminderFlaggedContextChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderHashtagContext)
REMINDERKIT_FWD_CLASS(REMReminderHashtagContextChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderPredicateDescriptor)
REMINDERKIT_FWD_CLASS(REMReminderSortDescriptor)
REMINDERKIT_FWD_CLASS(REMReminderStorage)
REMINDERKIT_FWD_CLASS(REMReminderSubtaskContext)
REMINDERKIT_FWD_CLASS(REMReminderSubtaskContextChangeItem)
REMINDERKIT_FWD_CLASS(REMReminderUrgentAlarmContext)
REMINDERKIT_FWD_CLASS(REMReminderUrgentAlarmContextChangeItem)
REMINDERKIT_FWD_CLASS(REMRemindersDataView)
REMINDERKIT_FWD_CLASS(REMReplicaEntry)
REMINDERKIT_FWD_CLASS(REMReplicaIDHelper)
REMINDERKIT_FWD_CLASS(REMReplicaIDSource)
REMINDERKIT_FWD_CLASS(REMReplicaManager)
REMINDERKIT_FWD_CLASS(REMReplicaManagerSerializedData)
REMINDERKIT_FWD_CLASS(REMResolutionToken)
REMINDERKIT_FWD_CLASS(REMResolutionTokenMap)
REMINDERKIT_FWD_CLASS(REMSaveRequest)
REMINDERKIT_FWD_CLASS(REMSaveRequestTrackedValueContainer)
REMINDERKIT_FWD_CLASS(REMSecondaryGroceryLocale)
REMINDERKIT_FWD_CLASS(REMSharedEntitySyncActivity)
REMINDERKIT_FWD_CLASS(REMSharedToMeReminderPlaceholder)
REMINDERKIT_FWD_CLASS(REMSharee)
REMINDERKIT_FWD_CLASS(REMSignpost)
REMINDERKIT_FWD_CLASS(REMSiriSearchLimitedDataView)
REMINDERKIT_FWD_CLASS(REMSmartList)
REMINDERKIT_FWD_CLASS(REMSmartListChangeItem)
REMINDERKIT_FWD_CLASS(REMSmartListCustomContext)
REMINDERKIT_FWD_CLASS(REMSmartListCustomContextChangeItem)
REMINDERKIT_FWD_CLASS(REMSmartListSectionContext)
REMINDERKIT_FWD_CLASS(REMSmartListSectionContextChangeItem)
REMINDERKIT_FWD_CLASS(REMSmartListSectionsDataView)
REMINDERKIT_FWD_CLASS(REMSmartListStorage)
REMINDERKIT_FWD_CLASS(REMSmartListsDataView)
REMINDERKIT_FWD_CLASS(REMSnoozeTimeUtils)
REMINDERKIT_FWD_CLASS(REMStore)
REMINDERKIT_FWD_CLASS(REMStoreContainerToken)
REMINDERKIT_FWD_CLASS(REMStoreInvocationValueStorage)
REMINDERKIT_FWD_CLASS(REMStoreSwiftInvocation)
REMINDERKIT_FWD_CLASS(REMStoreSwiftInvocationResult)
REMINDERKIT_FWD_CLASS(REMStructuredLocation)
REMINDERKIT_FWD_CLASS(REMSuggestedAttributesPerformer)
REMINDERKIT_FWD_CLASS(REMSystemUtilities)
REMINDERKIT_FWD_CLASS(REMTTHashtag)
REMINDERKIT_FWD_CLASS(REMTTParagraphStyle)
REMINDERKIT_FWD_CLASS(REMTTStyle)
REMINDERKIT_FWD_CLASS(REMTemplate)
REMINDERKIT_FWD_CLASS(REMTemplateChangeItem)
REMINDERKIT_FWD_CLASS(REMTemplateConfiguration)
REMINDERKIT_FWD_CLASS(REMTemplateContentAttributes)
REMINDERKIT_FWD_CLASS(REMTemplatePublicLink)
REMINDERKIT_FWD_CLASS(REMTemplatePublicLinkConfiguration)
REMINDERKIT_FWD_CLASS(REMTemplateSectionContext)
REMINDERKIT_FWD_CLASS(REMTemplateSectionContextChangeItem)
REMINDERKIT_FWD_CLASS(REMTemplateSectionsDataView)
REMINDERKIT_FWD_CLASS(REMTemplateStorage)
REMINDERKIT_FWD_CLASS(REMTemplatesDataView)
REMINDERKIT_FWD_CLASS(REMTextMemberships)
REMINDERKIT_FWD_CLASS(REMTimestampedUUID)
REMINDERKIT_FWD_CLASS(REMTipKitDataView)
REMINDERKIT_FWD_CLASS(REMUrgentPresentationAlarm)
REMINDERKIT_FWD_CLASS(REMUrgentPresentationAlarmStatePerUser)
REMINDERKIT_FWD_CLASS(REMUserActivity)
REMINDERKIT_FWD_CLASS(REMUserDefaults)
REMINDERKIT_FWD_CLASS(REMUserDefaultsObserver)
REMINDERKIT_FWD_CLASS(REMXPCChangeTrackingPerformerInterface)
REMINDERKIT_FWD_CLASS(REMXPCClientInterface)
REMINDERKIT_FWD_CLASS(REMXPCDaemonController)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerExportedObject)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerPerformerResolver)
REMINDERKIT_FWD_CLASS(REMXPCDaemonInterface)
REMINDERKIT_FWD_CLASS(REMXPCDebugPerformerInterface)
REMINDERKIT_FWD_CLASS(REMXPCIndexingPerformerInterface)
REMINDERKIT_FWD_CLASS(REMXPCStorageClasses)
REMINDERKIT_FWD_CLASS(REMXPCStorePerformerInterface)
REMINDERKIT_FWD_CLASS(REMXPCSuggestedAttributesPerformerInterface)
REMINDERKIT_FWD_CLASS(REMXPCSyncInterfacePerformerInterface)
REMINDERKIT_FWD_CLASS(TTArray)
REMINDERKIT_FWD_CLASS(TTParagraphStyle)
REMINDERKIT_FWD_CLASS(TTREMHashtag)
REMINDERKIT_FWD_CLASS(TTVectorTimestamp)
REMINDERKIT_FWD_CLASS(TTVectorTimestampElement)
REMINDERKIT_FWD_CLASS(_REMAppStoreReviewCloudConfigurationStorage)
REMINDERKIT_FWD_CLASS(_REMChangeTrackingClientID)
REMINDERKIT_FWD_CLASS(_REMChangedObjectIDStorage)
REMINDERKIT_FWD_CLASS(_REMDACalDAVSyncReplicaManagerProvider)
REMINDERKIT_FWD_CLASS(_REMDefaultReplicaManagerProvider)
REMINDERKIT_FWD_CLASS(_REMFetchExecutor)
REMINDERKIT_FWD_CLASS(_REMICloudIsOffCloudConfigurationStorage)
REMINDERKIT_FWD_CLASS(_REMInProgressSaveRequestsContainer)
REMINDERKIT_FWD_CLASS(_REMNSPersistentHistoryChangeStorage)
REMINDERKIT_FWD_CLASS(_REMNSPersistentHistoryTransactionStorage)
REMINDERKIT_FWD_CLASS(CRCoderArchiver)
REMINDERKIT_FWD_CLASS(CRCoderUnarchiver)
REMINDERKIT_FWD_CLASS(CRRegisterLatest)
REMINDERKIT_FWD_CLASS(CRRegisterMultiValue)
REMINDERKIT_FWD_CLASS(CRTTCompatibleDocument)
REMINDERKIT_FWD_CLASS(REMAlarmContactTrigger)
REMINDERKIT_FWD_CLASS(REMAlarmDateTrigger)
REMINDERKIT_FWD_CLASS(REMAlarmDueDateDeltaAlertTrigger)
REMINDERKIT_FWD_CLASS(REMAlarmLocationTrigger)
REMINDERKIT_FWD_CLASS(REMAlarmTimeIntervalTrigger)
REMINDERKIT_FWD_CLASS(REMAlarmVehicleTrigger)
REMINDERKIT_FWD_CLASS(REMAuxiliaryReminderChangeDeleteInfo)
REMINDERKIT_FWD_CLASS(REMAuxiliaryReminderChangeMoveInfo)
REMINDERKIT_FWD_CLASS(REMCRMutableAttributedString)
REMINDERKIT_FWD_CLASS(REMDaemonUserDefaults)
REMINDERKIT_FWD_CLASS(REMFileAttachment)
REMINDERKIT_FWD_CLASS(REMListFetchExecutor)
REMINDERKIT_FWD_CLASS(REMListFetchMetadata)
REMINDERKIT_FWD_CLASS(REMListSection)
REMINDERKIT_FWD_CLASS(REMListSectionChangeItem)
REMINDERKIT_FWD_CLASS(REMListSectionStorage)
REMINDERKIT_FWD_CLASS(REMMutableCalDAVNotification)
REMINDERKIT_FWD_CLASS(REMNSPersistentHistoryChange)
REMINDERKIT_FWD_CLASS(REMNSPersistentHistoryChangeTombstone)
REMINDERKIT_FWD_CLASS(REMNSPersistentHistoryToken)
REMINDERKIT_FWD_CLASS(REMNSPersistentHistoryTransaction)
REMINDERKIT_FWD_CLASS(REMReminderFetchExecutor)
REMINDERKIT_FWD_CLASS(REMReminderFetchMetadata)
REMINDERKIT_FWD_CLASS(REMSmartListSection)
REMINDERKIT_FWD_CLASS(REMSmartListSectionChangeItem)
REMINDERKIT_FWD_CLASS(REMSmartListSectionStorage)
REMINDERKIT_FWD_CLASS(REMStoreInvocation)
REMINDERKIT_FWD_CLASS(REMStoreInvocationResult)
REMINDERKIT_FWD_CLASS(REMTemplateSection)
REMINDERKIT_FWD_CLASS(REMTemplateSectionChangeItem)
REMINDERKIT_FWD_CLASS(REMTemplateSectionStorage)
REMINDERKIT_FWD_CLASS(REMURLAttachment)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerPerformerResolver_changeTracking)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerPerformerResolver_debug)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerPerformerResolver_indexing)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerPerformerResolver_store)
REMINDERKIT_FWD_CLASS(REMXPCDaemonControllerPerformerResolver_sync)
REMINDERKIT_FWD_CLASS(TTMergeableAttributedString)
REMINDERKIT_FWD_CLASS(TTMergeableStringVersionedDocument)
REMINDERKIT_FWD_CLASS(_REMChangeUniversalToken)
REMINDERKIT_FWD_CLASS(CRRegisterMultiValueLeast)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocationREMObjectIDOnlyResult)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocation_fetchActiveCloudKitAccountObjectIDs)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocation_fetchAll)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocation_fetchByExternalIdentifier)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocation_fetchByObjectID)
REMINDERKIT_FWD_CLASS(REMAccountsDataViewInvocation_fetchPrimaryActiveCloudKitAccount)
REMINDERKIT_FWD_CLASS(REMAppStoreDataViewConfigurationsInvocationResult)
REMINDERKIT_FWD_CLASS(REMAppStoreDataViewInvocation_fetchCreatedOrCompletedRemindersCount)
REMINDERKIT_FWD_CLASS(REMAppStoreDataViewInvocation_fetchICCloudConfigurationProperties)
REMINDERKIT_FWD_CLASS(REMAssignmentsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMAssignmentsDataViewInvocation_fetchByObjectID)
REMINDERKIT_FWD_CLASS(REMEventKitBridgingDataViewInvocation_fetchCompletedRemindersWithCompletionDate)
REMINDERKIT_FWD_CLASS(REMEventKitBridgingDataViewInvocation_fetchIncompleteRemindersWithDueDate)
REMINDERKIT_FWD_CLASS(REMEventKitBridgingDataViewInvocation_fetchLists)
REMINDERKIT_FWD_CLASS(REMEventKitBridgingDataViewInvocation_fetchReminders)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistDataViewInvocation_fetchFamilyGroceryListEligibility)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistDataViewInvocation_fetchSharedGroceryLists)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistFamilyGroceryListEligibilityInvocationResult)
REMINDERKIT_FWD_CLASS(REMFamilyChecklistSharedGroceryListInvocationResult)
REMINDERKIT_FWD_CLASS(REMHashtagsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMHashtagsDataViewInvocation_fetchByObjectID)
REMINDERKIT_FWD_CLASS(REMICloudIsOffDataViewConfigurationsInvocationResult)
REMINDERKIT_FWD_CLASS(REMICloudIsOffDataViewFetchHasAnyCKDirtyObjectInAccountInvocationResult)
REMINDERKIT_FWD_CLASS(REMICloudIsOffDataViewInvocation_fetchHasAnyDirtyCloudObjectInAccount)
REMINDERKIT_FWD_CLASS(REMICloudIsOffDataViewInvocation_fetchICCloudConfigurationProperties)
REMINDERKIT_FWD_CLASS(REMImageAttachment)
REMINDERKIT_FWD_CLASS(REMListSectionsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMListSectionsDataViewInvocation_fetchByObjectIDs)
REMINDERKIT_FWD_CLASS(REMListSectionsDataViewInvocation_fetchListSectionsCountInList)
REMINDERKIT_FWD_CLASS(REMListSectionsDataViewInvocation_fetchListSectionsInList)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_changeTrackingFetchByObjectIDIncludingConcealed)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_dataAccessFetchByExternalIdentifier)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_dataAccessFetchByObjectID)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_dataAccessFetchListsInAccount)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_debugFetchPhantomLists)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchByObjectIDs)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchByTemplateObjectID)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchDefaultList)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchDefaultListRequiringCloudKit)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchGroceryListsWithRequiringOneOrMoreIncompleteReminders)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchListsAndSublistsInAccount)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchListsInAccount)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchListsInGroup)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_fetchUserSelectableDefaultLists)
REMINDERKIT_FWD_CLASS(REMListsDataViewInvocation_userActivityFetchByExternalIdentifier)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByBatchCreationID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByDACalendarItemUniqueIdentifier)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByExternalIdentifier)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByListID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByObjectID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByParentReminderID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByParentReminderIDs)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchByPredicateDescriptor)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchReminderIDsByParentReminderID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchRemindersCountByBatchCreationID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchRemindersCountByListID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchRemindersCountByParentReminderID)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchRemindersWithLocationAlarms)
REMINDERKIT_FWD_CLASS(REMRemindersDataViewInvocation_fetchSubtasksMasksByParentReminderID)
REMINDERKIT_FWD_CLASS(REMSiriSearchLimitedDataViewInvocation_fetchReminders)
REMINDERKIT_FWD_CLASS(REMSmartListSectionsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMSmartListSectionsDataViewInvocation_fetchByObjectIDs)
REMINDERKIT_FWD_CLASS(REMSmartListSectionsDataViewInvocation_fetchSmartListSectionsInSmartList)
REMINDERKIT_FWD_CLASS(REMSmartListsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMSmartListsDataViewInvocation_fetchAllCustomSmartLists)
REMINDERKIT_FWD_CLASS(REMSmartListsDataViewInvocation_fetchCustomSmartListsInAccount)
REMINDERKIT_FWD_CLASS(REMSmartListsDataViewInvocation_fetchCustomSmartListsInGroup)
REMINDERKIT_FWD_CLASS(REMSmartListsDataViewInvocation_fetchSmartList)
REMINDERKIT_FWD_CLASS(REMTemplateSectionsDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMTemplateSectionsDataViewInvocation_fetchByObjectIDs)
REMINDERKIT_FWD_CLASS(REMTemplateSectionsDataViewInvocation_fetchTemplateSectionsInTemplate)
REMINDERKIT_FWD_CLASS(REMTemplatesDataViewInvocationResult)
REMINDERKIT_FWD_CLASS(REMTemplatesDataViewInvocation_fetchByObjectIDs)
REMINDERKIT_FWD_CLASS(REMTemplatesDataViewInvocation_fetchTemplatesInAccount)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchCompletedRemindersCount)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchCompletedRemindersCountInList)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchCustomSmartListsCount)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchHashtagsCount)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchListsCount)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchListsWithCustomBadgeCount)
REMINDERKIT_FWD_CLASS(REMTipKitDataViewInvocation_fetchUncompletedRemindersCount)

#undef REMINDERKIT_FWD_CLASS
