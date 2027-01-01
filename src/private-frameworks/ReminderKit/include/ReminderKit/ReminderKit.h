/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef REMINDERKIT_H
#define REMINDERKIT_H

#import <Foundation/Foundation.h>

#ifndef REMINDERKIT_EXPORT
#define REMINDERKIT_EXPORT __attribute__((visibility("default")))
#endif

typedef enum REMLocalizedTimeOfDay : NSInteger {
    REMLocalizedTimeOfDayMorning = 0,
    REMLocalizedTimeOfDayAfternoon = 1,
    REMLocalizedTimeOfDayEvening = 2,
    REMLocalizedTimeOfDayNight = 3
} REMLocalizedTimeOfDay;

typedef enum REMErrorCode : NSInteger {
    REMErrorCodeInternalError = -1,
    REMErrorCodeObjectNotFound = -2,
    REMErrorCodeInvalidParameter = -3,
    REMErrorCodeNoSuchObject = -4,
    REMErrorCodeCancelled = -5
} REMErrorCode;

REMINDERKIT_EXPORT extern NSString * const CompletedRemindersCount;
REMINDERKIT_EXPORT extern NSString * const CompletedRemindersCountInList;
REMINDERKIT_EXPORT extern NSString * const CustomSmartListsCount;
REMINDERKIT_EXPORT extern NSString * const DADREMAccountSetPersonIDAuthorKey;
REMINDERKIT_EXPORT extern NSString * const DADREMDAChangeTrackingHelperClientName;
REMINDERKIT_EXPORT extern NSString * const DADREMSaveRequestAuthorKey;
REMINDERKIT_EXPORT extern NSString * const HashtagsCount;
REMINDERKIT_EXPORT extern NSString * const ListsCount;
REMINDERKIT_EXPORT extern NSString * const ListsWithCustomBadgeCount;
REMINDERKIT_EXPORT extern NSString * const RDAutoCategorizationOperationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDGroceryOperationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDHashtagLabelUpdaterAuthor;
REMINDERKIT_EXPORT extern NSString * const RDNotificationConsumerLastBannerPresentationDateAuthor;
REMINDERKIT_EXPORT extern NSString * const RDSharedInlineTagAutoConvertAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStagedLightweightMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStalePinnedListsEventHandlerAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStaleSharedToMeListMostRecentTargetTemplateIdentifierByCurrentUserEventHandlerAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerAccountIdentifierHashtagLabelsMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerAutoConvertSharedInlineTagsMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerBatchDeleteExpiredRemindersActivityAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerCKParentReminderIdentifierMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerCreateAccountStoreAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerDeduplicationActivityAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerDefaultValuesMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerDeleteAccountStoreAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerDiacriticsInsensitiveHashtagLabelsMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerDisplayDateUpdaterAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerICCloudContextAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerICCloudContextInternalAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerICCloudContextServerChangeTokenAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerIsPinnedByCurrentUserMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerJSONPropertiesMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerMostRecentTargetTemplateIdentifierByCurrentUserMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerOrphanedListMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerRemoveObsoleteDueDateDeltasMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerSuggestConversionToGroceryListActivityAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerUnsetCKDirtyFlagsInNonCKAccountsMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDStoreControllerUpdateAlternativeDueDatesOfCalDavRemindersMigrationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDSyncActivityNotificationEngineAuthor;
REMINDERKIT_EXPORT extern NSString * const RDTemplateOperationAuthor;
REMINDERKIT_EXPORT extern NSString * const RDTodayNotificationLastBannerPresentationDateAuthor;
REMINDERKIT_EXPORT extern NSString * const RDUrgentAlarmConsumerLastBannerPresentationDateAuthor;
REMINDERKIT_EXPORT extern NSString * const REMACAccountPropertyDidChooseToMigrate;
REMINDERKIT_EXPORT extern NSString * const REMACAccountPropertyDidFinishMigration;
REMINDERKIT_EXPORT extern NSString * const REMAppBundleIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMAppGroupBundleIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsGroupEntityName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsGroupTypeDisplayName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsListEntityName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsListTypeDisplayName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsReminderEntityName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsReminderTypeDisplayName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsSectionEntityName;
REMINDERKIT_EXPORT extern NSString * const REMAppIntentsSectionTypeDisplayName;
REMINDERKIT_EXPORT extern NSString * const REMAppStoreCreatedOrCompletedRemindersLastMonthCountFetchResultKey;
REMINDERKIT_EXPORT extern NSString * const REMChangeErrorDomain;
REMINDERKIT_EXPORT extern NSString * const REMDA_kCalDAVMobileAccountDelegatePrincipalPath;
REMINDERKIT_EXPORT extern NSString * const REMDaemonAPSNamedDelegatePort;
REMINDERKIT_EXPORT extern NSString * const REMDaemonBundleIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMDaemonCoreSpotlightIndexName;
REMINDERKIT_EXPORT extern NSString * const REMDaemonExecutableName;
REMINDERKIT_EXPORT extern NSString * const REMDaemonMachServiceName;
REMINDERKIT_EXPORT extern NSString * const REMDaemonMachServiceName_userInteractive;
REMINDERKIT_EXPORT extern NSString * const REMDistributedEvaluationCollectionOptionsReminderTitleCategoryEmbeddingFilenameKey;
REMINDERKIT_EXPORT extern NSString * const REMErrorDomain;
REMINDERKIT_EXPORT extern NSString * const REMErrorObjectIDEntityNameKey;
REMINDERKIT_EXPORT extern NSString * const REMErrorObjectIDUUIDKey;
REMINDERKIT_EXPORT extern NSString * const REMErrorRetryAfterKey;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemBookmarks1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemBookmarks2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemCelebration1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemCelebration2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemConcept1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemConcept2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemConcept3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemDefault;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemEducation1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemEducation2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemEducation3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemEducation4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemEducation5;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemFinance1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemFinance2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemFinance3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemFitness;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemFood;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemHealth1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemHealth2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemLifestyle1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemLifestyle2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemLocation1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemLocation2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemLocation3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemMedia1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemMedia2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemMedia3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemMedia4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemMedia5;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemNature1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemNature2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemPeople1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemPeople2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemPeople3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemPet1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemPet2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemPet3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemShopping1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemShopping2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemShopping3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemShopping4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSport1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSport2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSport3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSport4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSport5;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSport6;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol5;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol6;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemSymbol7;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemTransport1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemTransport2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemTransport3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemTransport4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemVacation;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWeather1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWeather2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWeather3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWeather4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWeather5;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWine;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWork1;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWork2;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWork3;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWork4;
REMINDERKIT_EXPORT extern NSString * const REMListBadgeEmblemWork5;
REMINDERKIT_EXPORT extern NSString * const REMListDefaultColorHexString;
REMINDERKIT_EXPORT extern NSString * const REMListSectionsDataViewFetchSectionsCountResultKey;
REMINDERKIT_EXPORT extern NSString * const REMMinimumSearchTermLengthBaseLanguageDefault;
REMINDERKIT_EXPORT extern NSString * const REMNSPersistentHistoryTrackingAuthor;
REMINDERKIT_EXPORT extern NSString * const REMObjectIDCRCoderTypeName;
REMINDERKIT_EXPORT extern NSString * const REMRadarUtilitiesAlertMessageDefault;
REMINDERKIT_EXPORT extern NSString * const REMRadarUtilitiesBugDescriptionDefault;
REMINDERKIT_EXPORT extern NSString * const REMReminderCreationViewServiceBundleID;
REMINDERKIT_EXPORT extern NSString * const REMReminderICSObjectTypeIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMRemindersDataViewFetchReminderSubtasksMasksResultKey;
REMINDERKIT_EXPORT extern NSString * const REMRemindersDataViewFetchRemindersCountResultKey;
REMINDERKIT_EXPORT extern NSString * const REMSettingsDefaultListIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsGroceryAddLanguageIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsGroceryLanguageListIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsGroceryResetCategoriesIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsIncludeDueTodayIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsMuteNotificationsIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsNavigationDeepLinkGeneralPath;
REMINDERKIT_EXPORT extern NSString * const REMSettingsShowAsOverdueIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsShowSuggestionsIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsTimeZoneIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsTimeZoneOverrideIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsTodayNotificationIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSettingsUrgentRemindersShowStopButtonAsCompleteIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeAll;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeAssigned;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeCompleted;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeCustom;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeFlagged;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeScheduled;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeSiriFoundInApps;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeTagged;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeToday;
REMINDERKIT_EXPORT extern NSString * const REMSmartListTypeUrgent;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleCreationDateNewestFirst;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleCreationDateOldestFirst;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleDefault;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleDisplayDateNewestFirst;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleDisplayDateOldestFirst;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleManual;
REMINDERKIT_EXPORT extern NSString * const REMSortingStylePriorityHighestFirst;
REMINDERKIT_EXPORT extern NSString * const REMSortingStylePriorityLowestFirst;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleTitleAscending;
REMINDERKIT_EXPORT extern NSString * const REMSortingStyleTitleDescending;
REMINDERKIT_EXPORT extern NSString * const REMStoreDidChangeNotification;
REMINDERKIT_EXPORT extern NSString * const REMStoreSyncReasonAppDelegate;
REMINDERKIT_EXPORT extern NSString * const REMStoreSyncReasonDebugMenu;
REMINDERKIT_EXPORT extern NSString * const REMStoreSyncReasonSignificantTimeChanged;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameBlue;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameBrown;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameCustom;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameGray;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameGreen;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameIndigo;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameLightBlue;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameOrange;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNamePink;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNamePurple;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameRed;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameRose;
REMINDERKIT_EXPORT extern NSString * const REMSymbolicColorNameYellow;
REMINDERKIT_EXPORT extern NSString * const REMTTPresentationAttributeNameItemNumber;
REMINDERKIT_EXPORT extern NSString * const REMToolBundleIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMUniversalAppBundleIdentifier;
REMINDERKIT_EXPORT extern NSString * const REMUnlocalizedDefaultListName;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonAppDelegate;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonDebugMenu;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonFamilyChecklistCloudKitSync;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitDeleteAll;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitRestart;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitSync;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonSignificantTimeChanged;
REMINDERKIT_EXPORT extern NSString * const REMXPCSyncInterfaceSyncReasonUpdateAccounts;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameFont;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameFontHints;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameForegroundColor;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameParagraphStyle;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameStrikethrough;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameSuperscript;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameTimestamp;
REMINDERKIT_EXPORT extern NSString * const TTAttributeNameUnderline;
REMINDERKIT_EXPORT extern NSString * const TTNSAttachmentAttributeName;
REMINDERKIT_EXPORT extern NSString * const TTPresentationAttributeNameApproxMaxItemNumber;
REMINDERKIT_EXPORT extern NSString * const TTPresentationAttributeNameInsertDate;
REMINDERKIT_EXPORT extern NSString * const TTPresentationAttributeNameItemNumber;
REMINDERKIT_EXPORT extern NSString * const TTREMHashtagAttributeName;
REMINDERKIT_EXPORT extern NSString * const UncompletedRemindersCount;
REMINDERKIT_EXPORT extern NSString * const kREMObjectIDURLScheme;
REMINDERKIT_EXPORT extern NSString * const kStructuredLocationABIDKey;
REMINDERKIT_EXPORT extern NSString * const kStructuredLocationABIDKey_oldAndBusted;
REMINDERKIT_EXPORT extern NSString * const kStructuredLocationRadiusKey;
REMINDERKIT_EXPORT extern NSString * const kStructuredLocationRadiusKey_oldAndBusted;
REMINDERKIT_EXPORT extern NSString * const kStructuredLocationReferenceFrameKey;
REMINDERKIT_EXPORT extern NSString * const k_REM_ImportOptionConsiderDTENDForDueDate;

/* GUESS: signatures unknown. */
REMINDERKIT_EXPORT NSString *NSStringFromPriorityLevel(NSInteger level);
REMINDERKIT_EXPORT void *NSStringFromREMAccountType(void);
REMINDERKIT_EXPORT void *NSStringFromREMFetchRequestType(void);
REMINDERKIT_EXPORT void *NewBase64Decode(void);
REMINDERKIT_EXPORT void *NewBase64Encode(void);
REMINDERKIT_EXPORT void *PropertyNameFromREMReminderChangeTrackingProperty(void);
REMINDERKIT_EXPORT void *REMAccountTypeMaskContainsType(void);
REMINDERKIT_EXPORT void *REMBundleGet(void);
REMINDERKIT_EXPORT void *REMCFTypeCast(void);
REMINDERKIT_EXPORT void *REMCheckedDynamicCast(void);
REMINDERKIT_EXPORT void *REMCheckedProtocolCast(void);
REMINDERKIT_EXPORT void *REMClassAndProtocolCast(void);
REMINDERKIT_EXPORT void *REMDynamicCast(void);
REMINDERKIT_EXPORT void *REMGetRealUIDFromRecurrenceUID(void);
REMINDERKIT_EXPORT void *REMGetRecurrenceUIDFromRealUID(void);
REMINDERKIT_EXPORT void *REMICSExportingEventKitSync(void);
REMINDERKIT_EXPORT void *REMInternalDescriptionFromREMAccountType(void);
REMINDERKIT_EXPORT void *REMInvalidICSAlarmDateComponents(void);
REMINDERKIT_EXPORT void *REMIsInvalidICSAlarmDateComponents(void);
REMINDERKIT_EXPORT void *REMLocalizedTimeOfDayCreationHour(void);
REMINDERKIT_EXPORT void *REMProtocolCast(void);
REMINDERKIT_EXPORT void *REMReminderDefaultPriorityForPriorityLevel(void);
REMINDERKIT_EXPORT void *REMReminderPriorityLevelForPriority(void);
REMINDERKIT_EXPORT void *REMSpecificCast(void);
REMINDERKIT_EXPORT void *REMSymbolicColorIsSupportedByCK(void);
REMINDERKIT_EXPORT void *REMSymbolicColorIsSupportedByDA(void);
REMINDERKIT_EXPORT void *REMiCalendarDataFromICSCalendar(void);
REMINDERKIT_EXPORT void *_REMGetLocalizedString(void);
REMINDERKIT_EXPORT void *_auto_REMAccountTypeForPrimaryCloudKit(void);
REMINDERKIT_EXPORT void *cloudBasedAccountTypes(void);
REMINDERKIT_EXPORT void *cloudKitAccountTypes(void);
REMINDERKIT_EXPORT void *rem_currentRuntimeVersion(void);
REMINDERKIT_EXPORT void *rem_feature_enabled(void);
REMINDERKIT_EXPORT void *rem_isEqualNonces(void);
REMINDERKIT_EXPORT void *rem_isNonceUnset(void);
REMINDERKIT_EXPORT void *rem_isUnsupportedVersionByRuntime(void);
REMINDERKIT_EXPORT void *rem_logObject(void);
REMINDERKIT_EXPORT void *rem_loggableSupportedVersionFrom(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
REMINDERKIT_EXPORT extern const void *REMReplicaManagerMaxSerializedSize;
REMINDERKIT_EXPORT extern const char *const _REMStoreChangedNotificationName;
REMINDERKIT_EXPORT extern const char *const _REMStoreDaemonDidLaunchNotificationName;
REMINDERKIT_EXPORT extern const char *const _REMStoreDidCompleteInitializeAllAccounts;
REMINDERKIT_EXPORT extern const char *const _REMStoreMustRefreshNotificationName;
REMINDERKIT_EXPORT extern const char *const _REMStoreShouldNotifyOfInteractionWithPeopleNotificationName;
REMINDERKIT_EXPORT extern const void *kPreviousRecurrentNewDueDatesPerBatch;
REMINDERKIT_EXPORT extern const void *kREMCurrentRuntimeVersion;
REMINDERKIT_EXPORT extern const void *kREMNonceUnset;
REMINDERKIT_EXPORT extern const void *kREMSupportedVersionFor2022;
REMINDERKIT_EXPORT extern const void *kREMSupportedVersionFor2023;
REMINDERKIT_EXPORT extern const void *kREMSupportedVersionFor2024;
REMINDERKIT_EXPORT extern const void *kREMSupportedVersionFor2025C;
REMINDERKIT_EXPORT extern const void *kREMSupportedVersionFor2025Seed1;
REMINDERKIT_EXPORT extern const void *kREMSupportedVersionUnset;

/* GUESS: unprobed version symbols; placeholders matching this stub's version 1.0.0. */
REMINDERKIT_EXPORT extern const double ReminderKitVersionNumber;
REMINDERKIT_EXPORT extern const unsigned char ReminderKitVersionString[];

/* Not exported by macOS; superclasses the guest probe saw. */
@interface CRRegister : NSObject @end
@interface TTMergeableString : NSObject @end
@interface TTMergeableUndoString : TTMergeableString @end
@interface TTVersionedDocument : NSObject @end
REMINDERKIT_EXPORT @interface CRArray : NSObject @end
REMINDERKIT_EXPORT @interface CRCoder : NSObject @end
REMINDERKIT_EXPORT @interface CRConstant : NSObject @end
REMINDERKIT_EXPORT @interface CRDocument : NSObject @end
REMINDERKIT_EXPORT @interface CRObject : NSObject @end
REMINDERKIT_EXPORT @interface CRSet : NSObject @end
REMINDERKIT_EXPORT @interface CRTimestamp : NSObject @end
REMINDERKIT_EXPORT @interface CRTombstoneOrderedSet : NSObject @end
REMINDERKIT_EXPORT @interface CRVectorTimestamp : NSObject @end
REMINDERKIT_EXPORT @interface CRVectorTimestampElement : NSObject @end
REMINDERKIT_EXPORT @interface REMAccount : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountCapabilities : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountGroupContext : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountGroupContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountPinnedListsContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountSortDescriptor : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountTemplatesContext : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountTemplatesContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountTypeHost : NSObject @end
REMINDERKIT_EXPORT @interface REMAccountsDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMAlarm : NSObject @end
REMINDERKIT_EXPORT @interface REMAlarmTrigger : NSObject @end
REMINDERKIT_EXPORT @interface REMAppStoreDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMAppleAccountUtilities : NSObject @end
REMINDERKIT_EXPORT @interface REMAssignment : NSObject @end
REMINDERKIT_EXPORT @interface REMAttachment : NSObject @end
REMINDERKIT_EXPORT @interface REMAutoCategorizationActivity : NSObject @end
REMINDERKIT_EXPORT @interface REMAuxiliaryChangeInfoFetchResult : NSObject @end
REMINDERKIT_EXPORT @interface REMAuxiliaryChangeInfoType : NSObject @end
REMINDERKIT_EXPORT @interface REMBaseSection : NSObject @end
REMINDERKIT_EXPORT @interface REMBaseSectionChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMBaseSectionStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMBundleLookupObject : NSObject @end
REMINDERKIT_EXPORT @interface REMCRMergeableOrderedSet : NSObject @end
REMINDERKIT_EXPORT @interface REMCRMergeableStringDocument : NSObject @end
REMINDERKIT_EXPORT @interface REMCRReminderIDList : NSObject @end
REMINDERKIT_EXPORT @interface REMCRUndo : NSObject @end
REMINDERKIT_EXPORT @interface REMCalDAVNotification : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeObject : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeSet : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeToken : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeTombstone : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeTracking : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeTrackingState : NSObject @end
REMINDERKIT_EXPORT @interface REMChangeTransaction : NSObject @end
REMINDERKIT_EXPORT @interface REMChangedKeysObserver : NSObject @end
REMINDERKIT_EXPORT @interface REMClockElementList : NSObject @end
REMINDERKIT_EXPORT @interface REMCloudContainer : NSObject @end
REMINDERKIT_EXPORT @interface REMColor : NSObject @end
REMINDERKIT_EXPORT @interface REMContactRepresentation : NSObject @end
REMINDERKIT_EXPORT @interface REMDAAssignmentTombstone : NSObject @end
REMINDERKIT_EXPORT @interface REMDAChangeTrackingHelper : NSObject @end
REMINDERKIT_EXPORT @interface REMDAHashtagTombstone : NSObject @end
REMINDERKIT_EXPORT @interface REMDAShareeTombstone : NSObject @end
REMINDERKIT_EXPORT @interface REMDataAccessBehaviorManager : NSObject @end
REMINDERKIT_EXPORT @interface REMDatabaseMigrationAccountInfo : NSObject @end
REMINDERKIT_EXPORT @interface REMDatabaseMigrationContext : NSObject @end
REMINDERKIT_EXPORT @interface REMDispatchQueue : NSObject @end
REMINDERKIT_EXPORT @interface REMDisplayDate : NSObject @end
REMINDERKIT_EXPORT @interface REMDisplayDateUtils : NSObject @end
REMINDERKIT_EXPORT @interface REMDisplayNameUtils : NSObject @end
REMINDERKIT_EXPORT @interface REMDistributedEvaluationCollectionOptions : NSObject @end
REMINDERKIT_EXPORT @interface REMDueDateDeltaAlert : NSObject @end
REMINDERKIT_EXPORT @interface REMDueDateDeltaAlertChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMDueDateDeltaInterval : NSObject @end
REMINDERKIT_EXPORT @interface REMEnableObjectiveCpp : NSObject @end
REMINDERKIT_EXPORT @interface REMError : NSObject @end
REMINDERKIT_EXPORT @interface REMEventKitBridgingDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMExporting : NSObject @end
REMINDERKIT_EXPORT @interface REMExternalSyncMetadataUtils : NSObject @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistFamilyGroceryListEligibility : NSObject @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistSharedGroceryList : NSObject @end
REMINDERKIT_EXPORT @interface REMFetchMetadata : NSObject @end
REMINDERKIT_EXPORT @interface REMFetchRequest : NSObject @end
REMINDERKIT_EXPORT @interface REMFetchResult : NSObject @end
REMINDERKIT_EXPORT @interface REMFetchResultToken : NSObject @end
REMINDERKIT_EXPORT @interface REMFindMyDeviceInformation : NSObject @end
REMINDERKIT_EXPORT @interface REMGrocerySuggestedSection : NSObject @end
REMINDERKIT_EXPORT @interface REMGrocerySuggestions : NSObject @end
REMINDERKIT_EXPORT @interface REMHashtag : NSObject @end
REMINDERKIT_EXPORT @interface REMHashtagLabel : NSObject @end
REMINDERKIT_EXPORT @interface REMICloudIsOffDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMList : NSObject @end
REMINDERKIT_EXPORT @interface REMListAppearanceContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListAppearanceContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListAutoCategorizeContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListAutoCategorizeContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListBadge : NSObject @end
REMINDERKIT_EXPORT @interface REMListCalDAVNotificationContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListCalDAVNotificationContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListGroceryContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListGroceryContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListPredicateDescriptor : NSObject @end
REMINDERKIT_EXPORT @interface REMListSectionContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListSectionContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListSectionsDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMListShareeContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListShareeContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListSortDescriptor : NSObject @end
REMINDERKIT_EXPORT @interface REMListStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMListSublistContext : NSObject @end
REMINDERKIT_EXPORT @interface REMListSublistContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMListsDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMLog : NSObject @end
REMINDERKIT_EXPORT @interface REMLogStore : NSObject @end
REMINDERKIT_EXPORT @interface REMManualOrdering : NSObject @end
REMINDERKIT_EXPORT @interface REMMembership : NSObject @end
REMINDERKIT_EXPORT @interface REMMemberships : NSObject @end
REMINDERKIT_EXPORT @interface REMMigrationResult : NSObject @end
REMINDERKIT_EXPORT @interface REMMutableCRMergeableOrderedSet : NSObject @end
REMINDERKIT_EXPORT @interface REMMutableCRMergeableStringDocument : NSObject @end
REMINDERKIT_EXPORT @interface REMMutableCRUndo : NSObject @end
REMINDERKIT_EXPORT @interface REMObjectID : NSObject @end
REMINDERKIT_EXPORT @interface REMOrderedIdentifierMap : NSObject @end
REMINDERKIT_EXPORT @interface REMPaths : NSObject @end
REMINDERKIT_EXPORT @interface REMRadarUtilities : NSObject @end
REMINDERKIT_EXPORT @interface REMRecurrenceDayOfWeek : NSObject @end
REMINDERKIT_EXPORT @interface REMRecurrenceEnd : NSObject @end
REMINDERKIT_EXPORT @interface REMRecurrenceRule : NSObject @end
REMINDERKIT_EXPORT @interface REMRecurrenceRuleFormatter : NSObject @end
REMINDERKIT_EXPORT @interface REMReminder : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderAssignmentContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderAssignmentContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderAttachmentContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderAttachmentContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderDueDateDeltaAlertContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderDueDateDeltaAlertContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderExtractionInput : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderExtractionOutput : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderFetchMetadataDueDateCount : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderFetchOptions : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderFlaggedContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderFlaggedContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderHashtagContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderHashtagContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderPredicateDescriptor : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderSortDescriptor : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderSubtaskContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderSubtaskContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderUrgentAlarmContext : NSObject @end
REMINDERKIT_EXPORT @interface REMReminderUrgentAlarmContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMRemindersDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMReplicaEntry : NSObject @end
REMINDERKIT_EXPORT @interface REMReplicaIDHelper : NSObject @end
REMINDERKIT_EXPORT @interface REMReplicaIDSource : NSObject @end
REMINDERKIT_EXPORT @interface REMReplicaManager : NSObject @end
REMINDERKIT_EXPORT @interface REMReplicaManagerSerializedData : NSObject @end
REMINDERKIT_EXPORT @interface REMResolutionToken : NSObject @end
REMINDERKIT_EXPORT @interface REMResolutionTokenMap : NSObject @end
REMINDERKIT_EXPORT @interface REMSaveRequest : NSObject @end
REMINDERKIT_EXPORT @interface REMSaveRequestTrackedValueContainer : NSObject @end
REMINDERKIT_EXPORT @interface REMSecondaryGroceryLocale : NSObject @end
REMINDERKIT_EXPORT @interface REMSharedEntitySyncActivity : NSObject @end
REMINDERKIT_EXPORT @interface REMSharedToMeReminderPlaceholder : NSObject @end
REMINDERKIT_EXPORT @interface REMSharee : NSObject @end
REMINDERKIT_EXPORT @interface REMSignpost : NSObject @end
REMINDERKIT_EXPORT @interface REMSiriSearchLimitedDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartList : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListCustomContext : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListCustomContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListSectionContext : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListSectionContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListSectionsDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMSmartListsDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMSnoozeTimeUtils : NSObject @end
REMINDERKIT_EXPORT @interface REMStore : NSObject @end
REMINDERKIT_EXPORT @interface REMStoreContainerToken : NSObject @end
REMINDERKIT_EXPORT @interface REMStoreInvocationValueStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMStoreSwiftInvocation : NSObject @end
REMINDERKIT_EXPORT @interface REMStoreSwiftInvocationResult : NSObject @end
REMINDERKIT_EXPORT @interface REMStructuredLocation : NSObject @end
REMINDERKIT_EXPORT @interface REMSuggestedAttributesPerformer : NSObject @end
REMINDERKIT_EXPORT @interface REMSystemUtilities : NSObject @end
REMINDERKIT_EXPORT @interface REMTTHashtag : NSObject @end
REMINDERKIT_EXPORT @interface REMTTParagraphStyle : NSObject @end
REMINDERKIT_EXPORT @interface REMTTStyle : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplate : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateConfiguration : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateContentAttributes : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplatePublicLink : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplatePublicLinkConfiguration : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateSectionContext : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateSectionContextChangeItem : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateSectionsDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplateStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMTemplatesDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMTextMemberships : NSObject @end
REMINDERKIT_EXPORT @interface REMTimestampedUUID : NSObject @end
REMINDERKIT_EXPORT @interface REMTipKitDataView : NSObject @end
REMINDERKIT_EXPORT @interface REMUrgentPresentationAlarm : NSObject @end
REMINDERKIT_EXPORT @interface REMUrgentPresentationAlarmStatePerUser : NSObject @end
REMINDERKIT_EXPORT @interface REMUserActivity : NSObject @end
REMINDERKIT_EXPORT @interface REMUserDefaults : NSObject @end
REMINDERKIT_EXPORT @interface REMUserDefaultsObserver : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCChangeTrackingPerformerInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCClientInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCDaemonController : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerExportedObject : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerPerformerResolver : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCDaemonInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCDebugPerformerInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCIndexingPerformerInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCStorageClasses : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCStorePerformerInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCSuggestedAttributesPerformerInterface : NSObject @end
REMINDERKIT_EXPORT @interface REMXPCSyncInterfacePerformerInterface : NSObject @end
REMINDERKIT_EXPORT @interface TTArray : NSObject @end
REMINDERKIT_EXPORT @interface TTParagraphStyle : NSObject @end
REMINDERKIT_EXPORT @interface TTREMHashtag : NSObject @end
REMINDERKIT_EXPORT @interface TTVectorTimestamp : NSObject @end
REMINDERKIT_EXPORT @interface TTVectorTimestampElement : NSObject @end
REMINDERKIT_EXPORT @interface _REMAppStoreReviewCloudConfigurationStorage : NSObject @end
REMINDERKIT_EXPORT @interface _REMChangeTrackingClientID : NSObject @end
REMINDERKIT_EXPORT @interface _REMChangedObjectIDStorage : NSObject @end
REMINDERKIT_EXPORT @interface _REMDACalDAVSyncReplicaManagerProvider : NSObject @end
REMINDERKIT_EXPORT @interface _REMDefaultReplicaManagerProvider : NSObject @end
REMINDERKIT_EXPORT @interface _REMFetchExecutor : NSObject @end
REMINDERKIT_EXPORT @interface _REMICloudIsOffCloudConfigurationStorage : NSObject @end
REMINDERKIT_EXPORT @interface _REMInProgressSaveRequestsContainer : NSObject @end
REMINDERKIT_EXPORT @interface _REMNSPersistentHistoryChangeStorage : NSObject @end
REMINDERKIT_EXPORT @interface _REMNSPersistentHistoryTransactionStorage : NSObject @end
REMINDERKIT_EXPORT @interface CRCoderArchiver : CRCoder @end
REMINDERKIT_EXPORT @interface CRCoderUnarchiver : CRCoder @end
REMINDERKIT_EXPORT @interface CRRegisterLatest : CRRegister @end
REMINDERKIT_EXPORT @interface CRRegisterMultiValue : CRRegister @end
REMINDERKIT_EXPORT @interface CRTTCompatibleDocument : CRDocument @end
REMINDERKIT_EXPORT @interface REMAlarmContactTrigger : REMAlarmTrigger @end
REMINDERKIT_EXPORT @interface REMAlarmDateTrigger : REMAlarmTrigger @end
REMINDERKIT_EXPORT @interface REMAlarmDueDateDeltaAlertTrigger : REMAlarmTrigger @end
REMINDERKIT_EXPORT @interface REMAlarmLocationTrigger : REMAlarmTrigger @end
REMINDERKIT_EXPORT @interface REMAlarmTimeIntervalTrigger : REMAlarmTrigger @end
REMINDERKIT_EXPORT @interface REMAlarmVehicleTrigger : REMAlarmTrigger @end
REMINDERKIT_EXPORT @interface REMAuxiliaryReminderChangeDeleteInfo : REMAuxiliaryChangeInfoType @end
REMINDERKIT_EXPORT @interface REMAuxiliaryReminderChangeMoveInfo : REMAuxiliaryChangeInfoType @end
REMINDERKIT_EXPORT @interface REMCRMutableAttributedString : NSMutableAttributedString @end
REMINDERKIT_EXPORT @interface REMDaemonUserDefaults : REMUserDefaults @end
REMINDERKIT_EXPORT @interface REMFileAttachment : REMAttachment @end
REMINDERKIT_EXPORT @interface REMListFetchExecutor : _REMFetchExecutor @end
REMINDERKIT_EXPORT @interface REMListFetchMetadata : REMFetchMetadata @end
REMINDERKIT_EXPORT @interface REMListSection : REMBaseSection @end
REMINDERKIT_EXPORT @interface REMListSectionChangeItem : REMBaseSectionChangeItem @end
REMINDERKIT_EXPORT @interface REMListSectionStorage : REMBaseSectionStorage @end
REMINDERKIT_EXPORT @interface REMMutableCalDAVNotification : REMCalDAVNotification @end
REMINDERKIT_EXPORT @interface REMNSPersistentHistoryChange : REMChangeObject @end
REMINDERKIT_EXPORT @interface REMNSPersistentHistoryChangeTombstone : REMChangeTombstone @end
REMINDERKIT_EXPORT @interface REMNSPersistentHistoryToken : REMChangeToken @end
REMINDERKIT_EXPORT @interface REMNSPersistentHistoryTransaction : REMChangeTransaction @end
REMINDERKIT_EXPORT @interface REMReminderFetchExecutor : _REMFetchExecutor @end
REMINDERKIT_EXPORT @interface REMReminderFetchMetadata : REMFetchMetadata @end
REMINDERKIT_EXPORT @interface REMSmartListSection : REMBaseSection @end
REMINDERKIT_EXPORT @interface REMSmartListSectionChangeItem : REMBaseSectionChangeItem @end
REMINDERKIT_EXPORT @interface REMSmartListSectionStorage : REMBaseSectionStorage @end
REMINDERKIT_EXPORT @interface REMStoreInvocation : REMStoreInvocationValueStorage @end
REMINDERKIT_EXPORT @interface REMStoreInvocationResult : REMStoreInvocationValueStorage @end
REMINDERKIT_EXPORT @interface REMTemplateSection : REMBaseSection @end
REMINDERKIT_EXPORT @interface REMTemplateSectionChangeItem : REMBaseSectionChangeItem @end
REMINDERKIT_EXPORT @interface REMTemplateSectionStorage : REMBaseSectionStorage @end
REMINDERKIT_EXPORT @interface REMURLAttachment : REMAttachment @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerPerformerResolver_changeTracking : REMXPCDaemonControllerPerformerResolver @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerPerformerResolver_debug : REMXPCDaemonControllerPerformerResolver @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerPerformerResolver_indexing : REMXPCDaemonControllerPerformerResolver @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerPerformerResolver_store : REMXPCDaemonControllerPerformerResolver @end
REMINDERKIT_EXPORT @interface REMXPCDaemonControllerPerformerResolver_sync : REMXPCDaemonControllerPerformerResolver @end
REMINDERKIT_EXPORT @interface TTMergeableAttributedString : TTMergeableUndoString @end
REMINDERKIT_EXPORT @interface TTMergeableStringVersionedDocument : TTVersionedDocument @end
REMINDERKIT_EXPORT @interface _REMChangeUniversalToken : REMChangeToken @end
REMINDERKIT_EXPORT @interface CRRegisterMultiValueLeast : CRRegisterMultiValue @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocationREMObjectIDOnlyResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocation_fetchActiveCloudKitAccountObjectIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocation_fetchAll : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocation_fetchByExternalIdentifier : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocation_fetchByObjectID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAccountsDataViewInvocation_fetchPrimaryActiveCloudKitAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAppStoreDataViewConfigurationsInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMAppStoreDataViewInvocation_fetchCreatedOrCompletedRemindersCount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAppStoreDataViewInvocation_fetchICCloudConfigurationProperties : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMAssignmentsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMAssignmentsDataViewInvocation_fetchByObjectID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMEventKitBridgingDataViewInvocation_fetchCompletedRemindersWithCompletionDate : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMEventKitBridgingDataViewInvocation_fetchIncompleteRemindersWithDueDate : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMEventKitBridgingDataViewInvocation_fetchLists : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMEventKitBridgingDataViewInvocation_fetchReminders : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistDataViewInvocation_fetchFamilyGroceryListEligibility : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistDataViewInvocation_fetchSharedGroceryLists : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistFamilyGroceryListEligibilityInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMFamilyChecklistSharedGroceryListInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMHashtagsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMHashtagsDataViewInvocation_fetchByObjectID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMICloudIsOffDataViewConfigurationsInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMICloudIsOffDataViewFetchHasAnyCKDirtyObjectInAccountInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMICloudIsOffDataViewInvocation_fetchHasAnyDirtyCloudObjectInAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMICloudIsOffDataViewInvocation_fetchICCloudConfigurationProperties : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMImageAttachment : REMFileAttachment @end
REMINDERKIT_EXPORT @interface REMListSectionsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMListSectionsDataViewInvocation_fetchByObjectIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListSectionsDataViewInvocation_fetchListSectionsCountInList : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListSectionsDataViewInvocation_fetchListSectionsInList : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_changeTrackingFetchByObjectIDIncludingConcealed : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_dataAccessFetchByExternalIdentifier : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_dataAccessFetchByObjectID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_dataAccessFetchListsInAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_debugFetchPhantomLists : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchByObjectIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchByTemplateObjectID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchDefaultList : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchDefaultListRequiringCloudKit : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchGroceryListsWithRequiringOneOrMoreIncompleteReminders : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchListsAndSublistsInAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchListsInAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchListsInGroup : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_fetchUserSelectableDefaultLists : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMListsDataViewInvocation_userActivityFetchByExternalIdentifier : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByBatchCreationID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByDACalendarItemUniqueIdentifier : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByExternalIdentifier : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByListID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByObjectID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByParentReminderID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByParentReminderIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchByPredicateDescriptor : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchReminderIDsByParentReminderID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchRemindersCountByBatchCreationID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchRemindersCountByListID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchRemindersCountByParentReminderID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchRemindersWithLocationAlarms : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMRemindersDataViewInvocation_fetchSubtasksMasksByParentReminderID : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSiriSearchLimitedDataViewInvocation_fetchReminders : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSmartListSectionsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMSmartListSectionsDataViewInvocation_fetchByObjectIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSmartListSectionsDataViewInvocation_fetchSmartListSectionsInSmartList : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSmartListsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMSmartListsDataViewInvocation_fetchAllCustomSmartLists : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSmartListsDataViewInvocation_fetchCustomSmartListsInAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSmartListsDataViewInvocation_fetchCustomSmartListsInGroup : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMSmartListsDataViewInvocation_fetchSmartList : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTemplateSectionsDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMTemplateSectionsDataViewInvocation_fetchByObjectIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTemplateSectionsDataViewInvocation_fetchTemplateSectionsInTemplate : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTemplatesDataViewInvocationResult : REMStoreInvocationResult @end
REMINDERKIT_EXPORT @interface REMTemplatesDataViewInvocation_fetchByObjectIDs : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTemplatesDataViewInvocation_fetchTemplatesInAccount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchCompletedRemindersCount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchCompletedRemindersCountInList : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchCustomSmartListsCount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchHashtagsCount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchListsCount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchListsWithCustomBadgeCount : REMStoreInvocation @end
REMINDERKIT_EXPORT @interface REMTipKitDataViewInvocation_fetchUncompletedRemindersCount : REMStoreInvocation @end

#endif
