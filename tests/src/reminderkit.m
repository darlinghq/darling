// CFLAGS: -Isrc/private-frameworks/ReminderKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework ReminderKit -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for ReminderKit.framework (MRC). */

#if !defined(__LP64__)
#error "reminderkit.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <ReminderKit/ReminderKit.h>
#include <dlfcn.h>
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
#error "reminderkit.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/ReminderKit.framework/Versions/A/ReminderKit";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CompletedRemindersCount", "_CompletedRemindersCountInList", "_CustomSmartListsCount", "_DADREMAccountSetPersonIDAuthorKey",
	"_DADREMDAChangeTrackingHelperClientName", "_DADREMSaveRequestAuthorKey", "_HashtagsCount", "_ListsCount", "_ListsWithCustomBadgeCount",
	"_NSStringFromPriorityLevel", "_NSStringFromREMAccountType", "_NSStringFromREMFetchRequestType", "_NewBase64Decode", "_NewBase64Encode",
	"_OBJC_CLASS_$_CRArray", "_OBJC_CLASS_$_CRCoder", "_OBJC_CLASS_$_CRCoderArchiver", "_OBJC_CLASS_$_CRCoderUnarchiver", "_OBJC_CLASS_$_CRConstant",
	"_OBJC_CLASS_$_CRDocument", "_OBJC_CLASS_$_CRObject", "_OBJC_CLASS_$_CRRegisterLatest", "_OBJC_CLASS_$_CRRegisterMultiValue",
	"_OBJC_CLASS_$_CRRegisterMultiValueLeast", "_OBJC_CLASS_$_CRSet", "_OBJC_CLASS_$_CRTTCompatibleDocument", "_OBJC_CLASS_$_CRTimestamp",
	"_OBJC_CLASS_$_CRTombstoneOrderedSet", "_OBJC_CLASS_$_CRVectorTimestamp", "_OBJC_CLASS_$_CRVectorTimestampElement", "_OBJC_CLASS_$_REMAccount",
	"_OBJC_CLASS_$_REMAccountCapabilities", "_OBJC_CLASS_$_REMAccountChangeItem", "_OBJC_CLASS_$_REMAccountGroupContext",
	"_OBJC_CLASS_$_REMAccountGroupContextChangeItem", "_OBJC_CLASS_$_REMAccountPinnedListsContextChangeItem", "_OBJC_CLASS_$_REMAccountSortDescriptor",
	"_OBJC_CLASS_$_REMAccountStorage", "_OBJC_CLASS_$_REMAccountTemplatesContext", "_OBJC_CLASS_$_REMAccountTemplatesContextChangeItem",
	"_OBJC_CLASS_$_REMAccountTypeHost", "_OBJC_CLASS_$_REMAccountsDataView", "_OBJC_CLASS_$_REMAccountsDataViewInvocationREMObjectIDOnlyResult",
	"_OBJC_CLASS_$_REMAccountsDataViewInvocationResult", "_OBJC_CLASS_$_REMAccountsDataViewInvocation_fetchActiveCloudKitAccountObjectIDs",
	"_OBJC_CLASS_$_REMAccountsDataViewInvocation_fetchAll", "_OBJC_CLASS_$_REMAccountsDataViewInvocation_fetchByExternalIdentifier",
	"_OBJC_CLASS_$_REMAccountsDataViewInvocation_fetchByObjectID", "_OBJC_CLASS_$_REMAccountsDataViewInvocation_fetchPrimaryActiveCloudKitAccount",
	"_OBJC_CLASS_$_REMAlarm", "_OBJC_CLASS_$_REMAlarmContactTrigger", "_OBJC_CLASS_$_REMAlarmDateTrigger",
	"_OBJC_CLASS_$_REMAlarmDueDateDeltaAlertTrigger", "_OBJC_CLASS_$_REMAlarmLocationTrigger", "_OBJC_CLASS_$_REMAlarmTimeIntervalTrigger",
	"_OBJC_CLASS_$_REMAlarmTrigger", "_OBJC_CLASS_$_REMAlarmVehicleTrigger", "_OBJC_CLASS_$_REMAppStoreDataView",
	"_OBJC_CLASS_$_REMAppStoreDataViewConfigurationsInvocationResult", "_OBJC_CLASS_$_REMAppStoreDataViewInvocation_fetchCreatedOrCompletedRemindersCount",
	"_OBJC_CLASS_$_REMAppStoreDataViewInvocation_fetchICCloudConfigurationProperties", "_OBJC_CLASS_$_REMAppleAccountUtilities",
	"_OBJC_CLASS_$_REMAssignment", "_OBJC_CLASS_$_REMAssignmentsDataViewInvocationResult",
	"_OBJC_CLASS_$_REMAssignmentsDataViewInvocation_fetchByObjectID", "_OBJC_CLASS_$_REMAttachment", "_OBJC_CLASS_$_REMAutoCategorizationActivity",
	"_OBJC_CLASS_$_REMAuxiliaryChangeInfoFetchResult", "_OBJC_CLASS_$_REMAuxiliaryChangeInfoType", "_OBJC_CLASS_$_REMAuxiliaryReminderChangeDeleteInfo",
	"_OBJC_CLASS_$_REMAuxiliaryReminderChangeMoveInfo", "_OBJC_CLASS_$_REMBaseSection", "_OBJC_CLASS_$_REMBaseSectionChangeItem",
	"_OBJC_CLASS_$_REMBaseSectionStorage", "_OBJC_CLASS_$_REMBundleLookupObject", "_OBJC_CLASS_$_REMCRMergeableOrderedSet",
	"_OBJC_CLASS_$_REMCRMergeableStringDocument", "_OBJC_CLASS_$_REMCRMutableAttributedString", "_OBJC_CLASS_$_REMCRReminderIDList",
	"_OBJC_CLASS_$_REMCRUndo", "_OBJC_CLASS_$_REMCalDAVNotification", "_OBJC_CLASS_$_REMChangeObject", "_OBJC_CLASS_$_REMChangeSet",
	"_OBJC_CLASS_$_REMChangeToken", "_OBJC_CLASS_$_REMChangeTombstone", "_OBJC_CLASS_$_REMChangeTracking", "_OBJC_CLASS_$_REMChangeTrackingState",
	"_OBJC_CLASS_$_REMChangeTransaction", "_OBJC_CLASS_$_REMChangedKeysObserver", "_OBJC_CLASS_$_REMClockElementList", "_OBJC_CLASS_$_REMCloudContainer",
	"_OBJC_CLASS_$_REMColor", "_OBJC_CLASS_$_REMContactRepresentation", "_OBJC_CLASS_$_REMDAAssignmentTombstone",
	"_OBJC_CLASS_$_REMDAChangeTrackingHelper", "_OBJC_CLASS_$_REMDAHashtagTombstone", "_OBJC_CLASS_$_REMDAShareeTombstone",
	"_OBJC_CLASS_$_REMDaemonUserDefaults", "_OBJC_CLASS_$_REMDataAccessBehaviorManager", "_OBJC_CLASS_$_REMDatabaseMigrationAccountInfo",
	"_OBJC_CLASS_$_REMDatabaseMigrationContext", "_OBJC_CLASS_$_REMDispatchQueue", "_OBJC_CLASS_$_REMDisplayDate", "_OBJC_CLASS_$_REMDisplayDateUtils",
	"_OBJC_CLASS_$_REMDisplayNameUtils", "_OBJC_CLASS_$_REMDistributedEvaluationCollectionOptions", "_OBJC_CLASS_$_REMDueDateDeltaAlert",
	"_OBJC_CLASS_$_REMDueDateDeltaAlertChangeItem", "_OBJC_CLASS_$_REMDueDateDeltaInterval", "_OBJC_CLASS_$_REMEnableObjectiveCpp",
	"_OBJC_CLASS_$_REMError", "_OBJC_CLASS_$_REMEventKitBridgingDataView",
	"_OBJC_CLASS_$_REMEventKitBridgingDataViewInvocation_fetchCompletedRemindersWithCompletionDate",
	"_OBJC_CLASS_$_REMEventKitBridgingDataViewInvocation_fetchIncompleteRemindersWithDueDate",
	"_OBJC_CLASS_$_REMEventKitBridgingDataViewInvocation_fetchLists", "_OBJC_CLASS_$_REMEventKitBridgingDataViewInvocation_fetchReminders",
	"_OBJC_CLASS_$_REMExporting", "_OBJC_CLASS_$_REMExternalSyncMetadataUtils", "_OBJC_CLASS_$_REMFamilyChecklistDataView",
	"_OBJC_CLASS_$_REMFamilyChecklistDataViewInvocation_fetchFamilyGroceryListEligibility",
	"_OBJC_CLASS_$_REMFamilyChecklistDataViewInvocation_fetchSharedGroceryLists", "_OBJC_CLASS_$_REMFamilyChecklistFamilyGroceryListEligibility",
	"_OBJC_CLASS_$_REMFamilyChecklistFamilyGroceryListEligibilityInvocationResult", "_OBJC_CLASS_$_REMFamilyChecklistSharedGroceryList",
	"_OBJC_CLASS_$_REMFamilyChecklistSharedGroceryListInvocationResult", "_OBJC_CLASS_$_REMFetchMetadata", "_OBJC_CLASS_$_REMFetchRequest",
	"_OBJC_CLASS_$_REMFetchResult", "_OBJC_CLASS_$_REMFetchResultToken", "_OBJC_CLASS_$_REMFileAttachment", "_OBJC_CLASS_$_REMFindMyDeviceInformation",
	"_OBJC_CLASS_$_REMGrocerySuggestedSection", "_OBJC_CLASS_$_REMGrocerySuggestions", "_OBJC_CLASS_$_REMHashtag", "_OBJC_CLASS_$_REMHashtagLabel",
	"_OBJC_CLASS_$_REMHashtagsDataViewInvocationResult", "_OBJC_CLASS_$_REMHashtagsDataViewInvocation_fetchByObjectID",
	"_OBJC_CLASS_$_REMICloudIsOffDataView", "_OBJC_CLASS_$_REMICloudIsOffDataViewConfigurationsInvocationResult",
	"_OBJC_CLASS_$_REMICloudIsOffDataViewFetchHasAnyCKDirtyObjectInAccountInvocationResult",
	"_OBJC_CLASS_$_REMICloudIsOffDataViewInvocation_fetchHasAnyDirtyCloudObjectInAccount",
	"_OBJC_CLASS_$_REMICloudIsOffDataViewInvocation_fetchICCloudConfigurationProperties", "_OBJC_CLASS_$_REMImageAttachment", "_OBJC_CLASS_$_REMList",
	"_OBJC_CLASS_$_REMListAppearanceContext", "_OBJC_CLASS_$_REMListAppearanceContextChangeItem", "_OBJC_CLASS_$_REMListAutoCategorizeContext",
	"_OBJC_CLASS_$_REMListAutoCategorizeContextChangeItem", "_OBJC_CLASS_$_REMListBadge", "_OBJC_CLASS_$_REMListCalDAVNotificationContext",
	"_OBJC_CLASS_$_REMListCalDAVNotificationContextChangeItem", "_OBJC_CLASS_$_REMListChangeItem", "_OBJC_CLASS_$_REMListFetchExecutor",
	"_OBJC_CLASS_$_REMListFetchMetadata", "_OBJC_CLASS_$_REMListGroceryContext", "_OBJC_CLASS_$_REMListGroceryContextChangeItem",
	"_OBJC_CLASS_$_REMListPredicateDescriptor", "_OBJC_CLASS_$_REMListSection", "_OBJC_CLASS_$_REMListSectionChangeItem",
	"_OBJC_CLASS_$_REMListSectionContext", "_OBJC_CLASS_$_REMListSectionContextChangeItem", "_OBJC_CLASS_$_REMListSectionStorage",
	"_OBJC_CLASS_$_REMListSectionsDataView", "_OBJC_CLASS_$_REMListSectionsDataViewInvocationResult",
	"_OBJC_CLASS_$_REMListSectionsDataViewInvocation_fetchByObjectIDs", "_OBJC_CLASS_$_REMListSectionsDataViewInvocation_fetchListSectionsCountInList",
	"_OBJC_CLASS_$_REMListSectionsDataViewInvocation_fetchListSectionsInList", "_OBJC_CLASS_$_REMListShareeContext",
	"_OBJC_CLASS_$_REMListShareeContextChangeItem", "_OBJC_CLASS_$_REMListSortDescriptor", "_OBJC_CLASS_$_REMListStorage",
	"_OBJC_CLASS_$_REMListSublistContext", "_OBJC_CLASS_$_REMListSublistContextChangeItem", "_OBJC_CLASS_$_REMListsDataView",
	"_OBJC_CLASS_$_REMListsDataViewInvocationResult", "_OBJC_CLASS_$_REMListsDataViewInvocation_changeTrackingFetchByObjectIDIncludingConcealed",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_dataAccessFetchByExternalIdentifier", "_OBJC_CLASS_$_REMListsDataViewInvocation_dataAccessFetchByObjectID",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_dataAccessFetchListsInAccount", "_OBJC_CLASS_$_REMListsDataViewInvocation_debugFetchPhantomLists",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_fetchByObjectIDs", "_OBJC_CLASS_$_REMListsDataViewInvocation_fetchByTemplateObjectID",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_fetchDefaultList", "_OBJC_CLASS_$_REMListsDataViewInvocation_fetchDefaultListRequiringCloudKit",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_fetchGroceryListsWithRequiringOneOrMoreIncompleteReminders",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_fetchListsAndSublistsInAccount", "_OBJC_CLASS_$_REMListsDataViewInvocation_fetchListsInAccount",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_fetchListsInGroup", "_OBJC_CLASS_$_REMListsDataViewInvocation_fetchUserSelectableDefaultLists",
	"_OBJC_CLASS_$_REMListsDataViewInvocation_userActivityFetchByExternalIdentifier", "_OBJC_CLASS_$_REMLog", "_OBJC_CLASS_$_REMLogStore",
	"_OBJC_CLASS_$_REMManualOrdering", "_OBJC_CLASS_$_REMMembership", "_OBJC_CLASS_$_REMMemberships", "_OBJC_CLASS_$_REMMigrationResult",
	"_OBJC_CLASS_$_REMMutableCRMergeableOrderedSet", "_OBJC_CLASS_$_REMMutableCRMergeableStringDocument", "_OBJC_CLASS_$_REMMutableCRUndo",
	"_OBJC_CLASS_$_REMMutableCalDAVNotification", "_OBJC_CLASS_$_REMNSPersistentHistoryChange", "_OBJC_CLASS_$_REMNSPersistentHistoryChangeTombstone",
	"_OBJC_CLASS_$_REMNSPersistentHistoryToken", "_OBJC_CLASS_$_REMNSPersistentHistoryTransaction", "_OBJC_CLASS_$_REMObjectID",
	"_OBJC_CLASS_$_REMOrderedIdentifierMap", "_OBJC_CLASS_$_REMPaths", "_OBJC_CLASS_$_REMRadarUtilities", "_OBJC_CLASS_$_REMRecurrenceDayOfWeek",
	"_OBJC_CLASS_$_REMRecurrenceEnd", "_OBJC_CLASS_$_REMRecurrenceRule", "_OBJC_CLASS_$_REMRecurrenceRuleFormatter", "_OBJC_CLASS_$_REMReminder",
	"_OBJC_CLASS_$_REMReminderAssignmentContext", "_OBJC_CLASS_$_REMReminderAssignmentContextChangeItem", "_OBJC_CLASS_$_REMReminderAttachmentContext",
	"_OBJC_CLASS_$_REMReminderAttachmentContextChangeItem", "_OBJC_CLASS_$_REMReminderChangeItem", "_OBJC_CLASS_$_REMReminderDueDateDeltaAlertContext",
	"_OBJC_CLASS_$_REMReminderDueDateDeltaAlertContextChangeItem", "_OBJC_CLASS_$_REMReminderExtractionInput", "_OBJC_CLASS_$_REMReminderExtractionOutput",
	"_OBJC_CLASS_$_REMReminderFetchExecutor", "_OBJC_CLASS_$_REMReminderFetchMetadata", "_OBJC_CLASS_$_REMReminderFetchMetadataDueDateCount",
	"_OBJC_CLASS_$_REMReminderFetchOptions", "_OBJC_CLASS_$_REMReminderFlaggedContext", "_OBJC_CLASS_$_REMReminderFlaggedContextChangeItem",
	"_OBJC_CLASS_$_REMReminderHashtagContext", "_OBJC_CLASS_$_REMReminderHashtagContextChangeItem", "_OBJC_CLASS_$_REMReminderPredicateDescriptor",
	"_OBJC_CLASS_$_REMReminderSortDescriptor", "_OBJC_CLASS_$_REMReminderStorage", "_OBJC_CLASS_$_REMReminderSubtaskContext",
	"_OBJC_CLASS_$_REMReminderSubtaskContextChangeItem", "_OBJC_CLASS_$_REMReminderUrgentAlarmContext",
	"_OBJC_CLASS_$_REMReminderUrgentAlarmContextChangeItem", "_OBJC_CLASS_$_REMRemindersDataView", "_OBJC_CLASS_$_REMRemindersDataViewInvocationResult",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByBatchCreationID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByDACalendarItemUniqueIdentifier",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByExternalIdentifier", "_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByListID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByObjectID", "_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByParentReminderID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByParentReminderIDs", "_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchByPredicateDescriptor",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchReminderIDsByParentReminderID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchRemindersCountByBatchCreationID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchRemindersCountByListID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchRemindersCountByParentReminderID",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchRemindersWithLocationAlarms",
	"_OBJC_CLASS_$_REMRemindersDataViewInvocation_fetchSubtasksMasksByParentReminderID", "_OBJC_CLASS_$_REMReplicaEntry",
	"_OBJC_CLASS_$_REMReplicaIDHelper", "_OBJC_CLASS_$_REMReplicaIDSource", "_OBJC_CLASS_$_REMReplicaManager",
	"_OBJC_CLASS_$_REMReplicaManagerSerializedData", "_OBJC_CLASS_$_REMResolutionToken", "_OBJC_CLASS_$_REMResolutionTokenMap",
	"_OBJC_CLASS_$_REMSaveRequest", "_OBJC_CLASS_$_REMSaveRequestTrackedValueContainer", "_OBJC_CLASS_$_REMSecondaryGroceryLocale",
	"_OBJC_CLASS_$_REMSharedEntitySyncActivity", "_OBJC_CLASS_$_REMSharedToMeReminderPlaceholder", "_OBJC_CLASS_$_REMSharee", "_OBJC_CLASS_$_REMSignpost",
	"_OBJC_CLASS_$_REMSiriSearchLimitedDataView", "_OBJC_CLASS_$_REMSiriSearchLimitedDataViewInvocation_fetchReminders", "_OBJC_CLASS_$_REMSmartList",
	"_OBJC_CLASS_$_REMSmartListChangeItem", "_OBJC_CLASS_$_REMSmartListCustomContext", "_OBJC_CLASS_$_REMSmartListCustomContextChangeItem",
	"_OBJC_CLASS_$_REMSmartListSection", "_OBJC_CLASS_$_REMSmartListSectionChangeItem", "_OBJC_CLASS_$_REMSmartListSectionContext",
	"_OBJC_CLASS_$_REMSmartListSectionContextChangeItem", "_OBJC_CLASS_$_REMSmartListSectionStorage", "_OBJC_CLASS_$_REMSmartListSectionsDataView",
	"_OBJC_CLASS_$_REMSmartListSectionsDataViewInvocationResult", "_OBJC_CLASS_$_REMSmartListSectionsDataViewInvocation_fetchByObjectIDs",
	"_OBJC_CLASS_$_REMSmartListSectionsDataViewInvocation_fetchSmartListSectionsInSmartList", "_OBJC_CLASS_$_REMSmartListStorage",
	"_OBJC_CLASS_$_REMSmartListsDataView", "_OBJC_CLASS_$_REMSmartListsDataViewInvocationResult",
	"_OBJC_CLASS_$_REMSmartListsDataViewInvocation_fetchAllCustomSmartLists",
	"_OBJC_CLASS_$_REMSmartListsDataViewInvocation_fetchCustomSmartListsInAccount",
	"_OBJC_CLASS_$_REMSmartListsDataViewInvocation_fetchCustomSmartListsInGroup", "_OBJC_CLASS_$_REMSmartListsDataViewInvocation_fetchSmartList",
	"_OBJC_CLASS_$_REMSnoozeTimeUtils", "_OBJC_CLASS_$_REMStore", "_OBJC_CLASS_$_REMStoreContainerToken", "_OBJC_CLASS_$_REMStoreInvocation",
	"_OBJC_CLASS_$_REMStoreInvocationResult", "_OBJC_CLASS_$_REMStoreInvocationValueStorage", "_OBJC_CLASS_$_REMStoreSwiftInvocation",
	"_OBJC_CLASS_$_REMStoreSwiftInvocationResult", "_OBJC_CLASS_$_REMStructuredLocation", "_OBJC_CLASS_$_REMSuggestedAttributesPerformer",
	"_OBJC_CLASS_$_REMSystemUtilities", "_OBJC_CLASS_$_REMTTHashtag", "_OBJC_CLASS_$_REMTTParagraphStyle", "_OBJC_CLASS_$_REMTTStyle",
	"_OBJC_CLASS_$_REMTemplate", "_OBJC_CLASS_$_REMTemplateChangeItem", "_OBJC_CLASS_$_REMTemplateConfiguration",
	"_OBJC_CLASS_$_REMTemplateContentAttributes", "_OBJC_CLASS_$_REMTemplatePublicLink", "_OBJC_CLASS_$_REMTemplatePublicLinkConfiguration",
	"_OBJC_CLASS_$_REMTemplateSection", "_OBJC_CLASS_$_REMTemplateSectionChangeItem", "_OBJC_CLASS_$_REMTemplateSectionContext",
	"_OBJC_CLASS_$_REMTemplateSectionContextChangeItem", "_OBJC_CLASS_$_REMTemplateSectionStorage", "_OBJC_CLASS_$_REMTemplateSectionsDataView",
	"_OBJC_CLASS_$_REMTemplateSectionsDataViewInvocationResult", "_OBJC_CLASS_$_REMTemplateSectionsDataViewInvocation_fetchByObjectIDs",
	"_OBJC_CLASS_$_REMTemplateSectionsDataViewInvocation_fetchTemplateSectionsInTemplate", "_OBJC_CLASS_$_REMTemplateStorage",
	"_OBJC_CLASS_$_REMTemplatesDataView", "_OBJC_CLASS_$_REMTemplatesDataViewInvocationResult",
	"_OBJC_CLASS_$_REMTemplatesDataViewInvocation_fetchByObjectIDs", "_OBJC_CLASS_$_REMTemplatesDataViewInvocation_fetchTemplatesInAccount",
	"_OBJC_CLASS_$_REMTextMemberships", "_OBJC_CLASS_$_REMTimestampedUUID", "_OBJC_CLASS_$_REMTipKitDataView",
	"_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchCompletedRemindersCount",
	"_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchCompletedRemindersCountInList", "_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchCustomSmartListsCount",
	"_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchHashtagsCount", "_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchListsCount",
	"_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchListsWithCustomBadgeCount", "_OBJC_CLASS_$_REMTipKitDataViewInvocation_fetchUncompletedRemindersCount",
	"_OBJC_CLASS_$_REMURLAttachment", "_OBJC_CLASS_$_REMUrgentPresentationAlarm", "_OBJC_CLASS_$_REMUrgentPresentationAlarmStatePerUser",
	"_OBJC_CLASS_$_REMUserActivity", "_OBJC_CLASS_$_REMUserDefaults", "_OBJC_CLASS_$_REMUserDefaultsObserver",
	"_OBJC_CLASS_$_REMXPCChangeTrackingPerformerInterface", "_OBJC_CLASS_$_REMXPCClientInterface", "_OBJC_CLASS_$_REMXPCDaemonController",
	"_OBJC_CLASS_$_REMXPCDaemonControllerExportedObject", "_OBJC_CLASS_$_REMXPCDaemonControllerPerformerResolver",
	"_OBJC_CLASS_$_REMXPCDaemonControllerPerformerResolver_changeTracking", "_OBJC_CLASS_$_REMXPCDaemonControllerPerformerResolver_debug",
	"_OBJC_CLASS_$_REMXPCDaemonControllerPerformerResolver_indexing", "_OBJC_CLASS_$_REMXPCDaemonControllerPerformerResolver_store",
	"_OBJC_CLASS_$_REMXPCDaemonControllerPerformerResolver_sync", "_OBJC_CLASS_$_REMXPCDaemonInterface", "_OBJC_CLASS_$_REMXPCDebugPerformerInterface",
	"_OBJC_CLASS_$_REMXPCIndexingPerformerInterface", "_OBJC_CLASS_$_REMXPCStorageClasses", "_OBJC_CLASS_$_REMXPCStorePerformerInterface",
	"_OBJC_CLASS_$_REMXPCSuggestedAttributesPerformerInterface", "_OBJC_CLASS_$_REMXPCSyncInterfacePerformerInterface", "_OBJC_CLASS_$_TTArray",
	"_OBJC_CLASS_$_TTMergeableAttributedString", "_OBJC_CLASS_$_TTMergeableStringVersionedDocument", "_OBJC_CLASS_$_TTParagraphStyle",
	"_OBJC_CLASS_$_TTREMHashtag", "_OBJC_CLASS_$_TTVectorTimestamp", "_OBJC_CLASS_$_TTVectorTimestampElement",
	"_OBJC_CLASS_$__REMAppStoreReviewCloudConfigurationStorage", "_OBJC_CLASS_$__REMChangeTrackingClientID", "_OBJC_CLASS_$__REMChangeUniversalToken",
	"_OBJC_CLASS_$__REMChangedObjectIDStorage", "_OBJC_CLASS_$__REMDACalDAVSyncReplicaManagerProvider", "_OBJC_CLASS_$__REMDefaultReplicaManagerProvider",
	"_OBJC_CLASS_$__REMFetchExecutor", "_OBJC_CLASS_$__REMICloudIsOffCloudConfigurationStorage", "_OBJC_CLASS_$__REMInProgressSaveRequestsContainer",
	"_OBJC_CLASS_$__REMNSPersistentHistoryChangeStorage", "_OBJC_CLASS_$__REMNSPersistentHistoryTransactionStorage", "_OBJC_METACLASS_$_CRArray",
	"_OBJC_METACLASS_$_CRCoder", "_OBJC_METACLASS_$_CRCoderArchiver", "_OBJC_METACLASS_$_CRCoderUnarchiver", "_OBJC_METACLASS_$_CRConstant",
	"_OBJC_METACLASS_$_CRDocument", "_OBJC_METACLASS_$_CRObject", "_OBJC_METACLASS_$_CRRegisterLatest", "_OBJC_METACLASS_$_CRRegisterMultiValue",
	"_OBJC_METACLASS_$_CRRegisterMultiValueLeast", "_OBJC_METACLASS_$_CRSet", "_OBJC_METACLASS_$_CRTTCompatibleDocument", "_OBJC_METACLASS_$_CRTimestamp",
	"_OBJC_METACLASS_$_CRTombstoneOrderedSet", "_OBJC_METACLASS_$_CRVectorTimestamp", "_OBJC_METACLASS_$_CRVectorTimestampElement",
	"_OBJC_METACLASS_$_REMAccount", "_OBJC_METACLASS_$_REMAccountCapabilities", "_OBJC_METACLASS_$_REMAccountChangeItem",
	"_OBJC_METACLASS_$_REMAccountGroupContext", "_OBJC_METACLASS_$_REMAccountGroupContextChangeItem",
	"_OBJC_METACLASS_$_REMAccountPinnedListsContextChangeItem", "_OBJC_METACLASS_$_REMAccountSortDescriptor", "_OBJC_METACLASS_$_REMAccountStorage",
	"_OBJC_METACLASS_$_REMAccountTemplatesContext", "_OBJC_METACLASS_$_REMAccountTemplatesContextChangeItem", "_OBJC_METACLASS_$_REMAccountTypeHost",
	"_OBJC_METACLASS_$_REMAccountsDataView", "_OBJC_METACLASS_$_REMAccountsDataViewInvocationREMObjectIDOnlyResult",
	"_OBJC_METACLASS_$_REMAccountsDataViewInvocationResult", "_OBJC_METACLASS_$_REMAccountsDataViewInvocation_fetchActiveCloudKitAccountObjectIDs",
	"_OBJC_METACLASS_$_REMAccountsDataViewInvocation_fetchAll", "_OBJC_METACLASS_$_REMAccountsDataViewInvocation_fetchByExternalIdentifier",
	"_OBJC_METACLASS_$_REMAccountsDataViewInvocation_fetchByObjectID", "_OBJC_METACLASS_$_REMAccountsDataViewInvocation_fetchPrimaryActiveCloudKitAccount",
	"_OBJC_METACLASS_$_REMAlarm", "_OBJC_METACLASS_$_REMAlarmContactTrigger", "_OBJC_METACLASS_$_REMAlarmDateTrigger",
	"_OBJC_METACLASS_$_REMAlarmDueDateDeltaAlertTrigger", "_OBJC_METACLASS_$_REMAlarmLocationTrigger", "_OBJC_METACLASS_$_REMAlarmTimeIntervalTrigger",
	"_OBJC_METACLASS_$_REMAlarmTrigger", "_OBJC_METACLASS_$_REMAlarmVehicleTrigger", "_OBJC_METACLASS_$_REMAppStoreDataView",
	"_OBJC_METACLASS_$_REMAppStoreDataViewConfigurationsInvocationResult",
	"_OBJC_METACLASS_$_REMAppStoreDataViewInvocation_fetchCreatedOrCompletedRemindersCount",
	"_OBJC_METACLASS_$_REMAppStoreDataViewInvocation_fetchICCloudConfigurationProperties", "_OBJC_METACLASS_$_REMAppleAccountUtilities",
	"_OBJC_METACLASS_$_REMAssignment", "_OBJC_METACLASS_$_REMAssignmentsDataViewInvocationResult",
	"_OBJC_METACLASS_$_REMAssignmentsDataViewInvocation_fetchByObjectID", "_OBJC_METACLASS_$_REMAttachment",
	"_OBJC_METACLASS_$_REMAutoCategorizationActivity", "_OBJC_METACLASS_$_REMAuxiliaryChangeInfoFetchResult",
	"_OBJC_METACLASS_$_REMAuxiliaryChangeInfoType", "_OBJC_METACLASS_$_REMAuxiliaryReminderChangeDeleteInfo",
	"_OBJC_METACLASS_$_REMAuxiliaryReminderChangeMoveInfo", "_OBJC_METACLASS_$_REMBaseSection", "_OBJC_METACLASS_$_REMBaseSectionChangeItem",
	"_OBJC_METACLASS_$_REMBaseSectionStorage", "_OBJC_METACLASS_$_REMBundleLookupObject", "_OBJC_METACLASS_$_REMCRMergeableOrderedSet",
	"_OBJC_METACLASS_$_REMCRMergeableStringDocument", "_OBJC_METACLASS_$_REMCRMutableAttributedString", "_OBJC_METACLASS_$_REMCRReminderIDList",
	"_OBJC_METACLASS_$_REMCRUndo", "_OBJC_METACLASS_$_REMCalDAVNotification", "_OBJC_METACLASS_$_REMChangeObject", "_OBJC_METACLASS_$_REMChangeSet",
	"_OBJC_METACLASS_$_REMChangeToken", "_OBJC_METACLASS_$_REMChangeTombstone", "_OBJC_METACLASS_$_REMChangeTracking",
	"_OBJC_METACLASS_$_REMChangeTrackingState", "_OBJC_METACLASS_$_REMChangeTransaction", "_OBJC_METACLASS_$_REMChangedKeysObserver",
	"_OBJC_METACLASS_$_REMClockElementList", "_OBJC_METACLASS_$_REMCloudContainer", "_OBJC_METACLASS_$_REMColor",
	"_OBJC_METACLASS_$_REMContactRepresentation", "_OBJC_METACLASS_$_REMDAAssignmentTombstone", "_OBJC_METACLASS_$_REMDAChangeTrackingHelper",
	"_OBJC_METACLASS_$_REMDAHashtagTombstone", "_OBJC_METACLASS_$_REMDAShareeTombstone", "_OBJC_METACLASS_$_REMDaemonUserDefaults",
	"_OBJC_METACLASS_$_REMDataAccessBehaviorManager", "_OBJC_METACLASS_$_REMDatabaseMigrationAccountInfo", "_OBJC_METACLASS_$_REMDatabaseMigrationContext",
	"_OBJC_METACLASS_$_REMDispatchQueue", "_OBJC_METACLASS_$_REMDisplayDate", "_OBJC_METACLASS_$_REMDisplayDateUtils",
	"_OBJC_METACLASS_$_REMDisplayNameUtils", "_OBJC_METACLASS_$_REMDistributedEvaluationCollectionOptions", "_OBJC_METACLASS_$_REMDueDateDeltaAlert",
	"_OBJC_METACLASS_$_REMDueDateDeltaAlertChangeItem", "_OBJC_METACLASS_$_REMDueDateDeltaInterval", "_OBJC_METACLASS_$_REMEnableObjectiveCpp",
	"_OBJC_METACLASS_$_REMError", "_OBJC_METACLASS_$_REMEventKitBridgingDataView",
	"_OBJC_METACLASS_$_REMEventKitBridgingDataViewInvocation_fetchCompletedRemindersWithCompletionDate",
	"_OBJC_METACLASS_$_REMEventKitBridgingDataViewInvocation_fetchIncompleteRemindersWithDueDate",
	"_OBJC_METACLASS_$_REMEventKitBridgingDataViewInvocation_fetchLists", "_OBJC_METACLASS_$_REMEventKitBridgingDataViewInvocation_fetchReminders",
	"_OBJC_METACLASS_$_REMExporting", "_OBJC_METACLASS_$_REMExternalSyncMetadataUtils", "_OBJC_METACLASS_$_REMFamilyChecklistDataView",
	"_OBJC_METACLASS_$_REMFamilyChecklistDataViewInvocation_fetchFamilyGroceryListEligibility",
	"_OBJC_METACLASS_$_REMFamilyChecklistDataViewInvocation_fetchSharedGroceryLists", "_OBJC_METACLASS_$_REMFamilyChecklistFamilyGroceryListEligibility",
	"_OBJC_METACLASS_$_REMFamilyChecklistFamilyGroceryListEligibilityInvocationResult", "_OBJC_METACLASS_$_REMFamilyChecklistSharedGroceryList",
	"_OBJC_METACLASS_$_REMFamilyChecklistSharedGroceryListInvocationResult", "_OBJC_METACLASS_$_REMFetchMetadata", "_OBJC_METACLASS_$_REMFetchRequest",
	"_OBJC_METACLASS_$_REMFetchResult", "_OBJC_METACLASS_$_REMFetchResultToken", "_OBJC_METACLASS_$_REMFileAttachment",
	"_OBJC_METACLASS_$_REMFindMyDeviceInformation", "_OBJC_METACLASS_$_REMGrocerySuggestedSection", "_OBJC_METACLASS_$_REMGrocerySuggestions",
	"_OBJC_METACLASS_$_REMHashtag", "_OBJC_METACLASS_$_REMHashtagLabel", "_OBJC_METACLASS_$_REMHashtagsDataViewInvocationResult",
	"_OBJC_METACLASS_$_REMHashtagsDataViewInvocation_fetchByObjectID", "_OBJC_METACLASS_$_REMICloudIsOffDataView",
	"_OBJC_METACLASS_$_REMICloudIsOffDataViewConfigurationsInvocationResult",
	"_OBJC_METACLASS_$_REMICloudIsOffDataViewFetchHasAnyCKDirtyObjectInAccountInvocationResult",
	"_OBJC_METACLASS_$_REMICloudIsOffDataViewInvocation_fetchHasAnyDirtyCloudObjectInAccount",
	"_OBJC_METACLASS_$_REMICloudIsOffDataViewInvocation_fetchICCloudConfigurationProperties", "_OBJC_METACLASS_$_REMImageAttachment",
	"_OBJC_METACLASS_$_REMList", "_OBJC_METACLASS_$_REMListAppearanceContext", "_OBJC_METACLASS_$_REMListAppearanceContextChangeItem",
	"_OBJC_METACLASS_$_REMListAutoCategorizeContext", "_OBJC_METACLASS_$_REMListAutoCategorizeContextChangeItem", "_OBJC_METACLASS_$_REMListBadge",
	"_OBJC_METACLASS_$_REMListCalDAVNotificationContext", "_OBJC_METACLASS_$_REMListCalDAVNotificationContextChangeItem",
	"_OBJC_METACLASS_$_REMListChangeItem", "_OBJC_METACLASS_$_REMListFetchExecutor", "_OBJC_METACLASS_$_REMListFetchMetadata",
	"_OBJC_METACLASS_$_REMListGroceryContext", "_OBJC_METACLASS_$_REMListGroceryContextChangeItem", "_OBJC_METACLASS_$_REMListPredicateDescriptor",
	"_OBJC_METACLASS_$_REMListSection", "_OBJC_METACLASS_$_REMListSectionChangeItem", "_OBJC_METACLASS_$_REMListSectionContext",
	"_OBJC_METACLASS_$_REMListSectionContextChangeItem", "_OBJC_METACLASS_$_REMListSectionStorage", "_OBJC_METACLASS_$_REMListSectionsDataView",
	"_OBJC_METACLASS_$_REMListSectionsDataViewInvocationResult", "_OBJC_METACLASS_$_REMListSectionsDataViewInvocation_fetchByObjectIDs",
	"_OBJC_METACLASS_$_REMListSectionsDataViewInvocation_fetchListSectionsCountInList",
	"_OBJC_METACLASS_$_REMListSectionsDataViewInvocation_fetchListSectionsInList", "_OBJC_METACLASS_$_REMListShareeContext",
	"_OBJC_METACLASS_$_REMListShareeContextChangeItem", "_OBJC_METACLASS_$_REMListSortDescriptor", "_OBJC_METACLASS_$_REMListStorage",
	"_OBJC_METACLASS_$_REMListSublistContext", "_OBJC_METACLASS_$_REMListSublistContextChangeItem", "_OBJC_METACLASS_$_REMListsDataView",
	"_OBJC_METACLASS_$_REMListsDataViewInvocationResult", "_OBJC_METACLASS_$_REMListsDataViewInvocation_changeTrackingFetchByObjectIDIncludingConcealed",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_dataAccessFetchByExternalIdentifier",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_dataAccessFetchByObjectID", "_OBJC_METACLASS_$_REMListsDataViewInvocation_dataAccessFetchListsInAccount",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_debugFetchPhantomLists", "_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchByObjectIDs",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchByTemplateObjectID", "_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchDefaultList",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchDefaultListRequiringCloudKit",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchGroceryListsWithRequiringOneOrMoreIncompleteReminders",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchListsAndSublistsInAccount", "_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchListsInAccount",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchListsInGroup", "_OBJC_METACLASS_$_REMListsDataViewInvocation_fetchUserSelectableDefaultLists",
	"_OBJC_METACLASS_$_REMListsDataViewInvocation_userActivityFetchByExternalIdentifier", "_OBJC_METACLASS_$_REMLog", "_OBJC_METACLASS_$_REMLogStore",
	"_OBJC_METACLASS_$_REMManualOrdering", "_OBJC_METACLASS_$_REMMembership", "_OBJC_METACLASS_$_REMMemberships", "_OBJC_METACLASS_$_REMMigrationResult",
	"_OBJC_METACLASS_$_REMMutableCRMergeableOrderedSet", "_OBJC_METACLASS_$_REMMutableCRMergeableStringDocument", "_OBJC_METACLASS_$_REMMutableCRUndo",
	"_OBJC_METACLASS_$_REMMutableCalDAVNotification", "_OBJC_METACLASS_$_REMNSPersistentHistoryChange",
	"_OBJC_METACLASS_$_REMNSPersistentHistoryChangeTombstone", "_OBJC_METACLASS_$_REMNSPersistentHistoryToken",
	"_OBJC_METACLASS_$_REMNSPersistentHistoryTransaction", "_OBJC_METACLASS_$_REMObjectID", "_OBJC_METACLASS_$_REMOrderedIdentifierMap",
	"_OBJC_METACLASS_$_REMPaths", "_OBJC_METACLASS_$_REMRadarUtilities", "_OBJC_METACLASS_$_REMRecurrenceDayOfWeek", "_OBJC_METACLASS_$_REMRecurrenceEnd",
	"_OBJC_METACLASS_$_REMRecurrenceRule", "_OBJC_METACLASS_$_REMRecurrenceRuleFormatter", "_OBJC_METACLASS_$_REMReminder",
	"_OBJC_METACLASS_$_REMReminderAssignmentContext", "_OBJC_METACLASS_$_REMReminderAssignmentContextChangeItem",
	"_OBJC_METACLASS_$_REMReminderAttachmentContext", "_OBJC_METACLASS_$_REMReminderAttachmentContextChangeItem",
	"_OBJC_METACLASS_$_REMReminderChangeItem", "_OBJC_METACLASS_$_REMReminderDueDateDeltaAlertContext",
	"_OBJC_METACLASS_$_REMReminderDueDateDeltaAlertContextChangeItem", "_OBJC_METACLASS_$_REMReminderExtractionInput",
	"_OBJC_METACLASS_$_REMReminderExtractionOutput", "_OBJC_METACLASS_$_REMReminderFetchExecutor", "_OBJC_METACLASS_$_REMReminderFetchMetadata",
	"_OBJC_METACLASS_$_REMReminderFetchMetadataDueDateCount", "_OBJC_METACLASS_$_REMReminderFetchOptions", "_OBJC_METACLASS_$_REMReminderFlaggedContext",
	"_OBJC_METACLASS_$_REMReminderFlaggedContextChangeItem", "_OBJC_METACLASS_$_REMReminderHashtagContext",
	"_OBJC_METACLASS_$_REMReminderHashtagContextChangeItem", "_OBJC_METACLASS_$_REMReminderPredicateDescriptor",
	"_OBJC_METACLASS_$_REMReminderSortDescriptor", "_OBJC_METACLASS_$_REMReminderStorage", "_OBJC_METACLASS_$_REMReminderSubtaskContext",
	"_OBJC_METACLASS_$_REMReminderSubtaskContextChangeItem", "_OBJC_METACLASS_$_REMReminderUrgentAlarmContext",
	"_OBJC_METACLASS_$_REMReminderUrgentAlarmContextChangeItem", "_OBJC_METACLASS_$_REMRemindersDataView",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocationResult", "_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByBatchCreationID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByDACalendarItemUniqueIdentifier",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByExternalIdentifier", "_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByListID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByObjectID", "_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByParentReminderID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByParentReminderIDs",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchByPredicateDescriptor",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchReminderIDsByParentReminderID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchRemindersCountByBatchCreationID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchRemindersCountByListID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchRemindersCountByParentReminderID",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchRemindersWithLocationAlarms",
	"_OBJC_METACLASS_$_REMRemindersDataViewInvocation_fetchSubtasksMasksByParentReminderID", "_OBJC_METACLASS_$_REMReplicaEntry",
	"_OBJC_METACLASS_$_REMReplicaIDHelper", "_OBJC_METACLASS_$_REMReplicaIDSource", "_OBJC_METACLASS_$_REMReplicaManager",
	"_OBJC_METACLASS_$_REMReplicaManagerSerializedData", "_OBJC_METACLASS_$_REMResolutionToken", "_OBJC_METACLASS_$_REMResolutionTokenMap",
	"_OBJC_METACLASS_$_REMSaveRequest", "_OBJC_METACLASS_$_REMSaveRequestTrackedValueContainer", "_OBJC_METACLASS_$_REMSecondaryGroceryLocale",
	"_OBJC_METACLASS_$_REMSharedEntitySyncActivity", "_OBJC_METACLASS_$_REMSharedToMeReminderPlaceholder", "_OBJC_METACLASS_$_REMSharee",
	"_OBJC_METACLASS_$_REMSignpost", "_OBJC_METACLASS_$_REMSiriSearchLimitedDataView",
	"_OBJC_METACLASS_$_REMSiriSearchLimitedDataViewInvocation_fetchReminders", "_OBJC_METACLASS_$_REMSmartList",
	"_OBJC_METACLASS_$_REMSmartListChangeItem", "_OBJC_METACLASS_$_REMSmartListCustomContext", "_OBJC_METACLASS_$_REMSmartListCustomContextChangeItem",
	"_OBJC_METACLASS_$_REMSmartListSection", "_OBJC_METACLASS_$_REMSmartListSectionChangeItem", "_OBJC_METACLASS_$_REMSmartListSectionContext",
	"_OBJC_METACLASS_$_REMSmartListSectionContextChangeItem", "_OBJC_METACLASS_$_REMSmartListSectionStorage",
	"_OBJC_METACLASS_$_REMSmartListSectionsDataView", "_OBJC_METACLASS_$_REMSmartListSectionsDataViewInvocationResult",
	"_OBJC_METACLASS_$_REMSmartListSectionsDataViewInvocation_fetchByObjectIDs",
	"_OBJC_METACLASS_$_REMSmartListSectionsDataViewInvocation_fetchSmartListSectionsInSmartList", "_OBJC_METACLASS_$_REMSmartListStorage",
	"_OBJC_METACLASS_$_REMSmartListsDataView", "_OBJC_METACLASS_$_REMSmartListsDataViewInvocationResult",
	"_OBJC_METACLASS_$_REMSmartListsDataViewInvocation_fetchAllCustomSmartLists",
	"_OBJC_METACLASS_$_REMSmartListsDataViewInvocation_fetchCustomSmartListsInAccount",
	"_OBJC_METACLASS_$_REMSmartListsDataViewInvocation_fetchCustomSmartListsInGroup", "_OBJC_METACLASS_$_REMSmartListsDataViewInvocation_fetchSmartList",
	"_OBJC_METACLASS_$_REMSnoozeTimeUtils", "_OBJC_METACLASS_$_REMStore", "_OBJC_METACLASS_$_REMStoreContainerToken",
	"_OBJC_METACLASS_$_REMStoreInvocation", "_OBJC_METACLASS_$_REMStoreInvocationResult", "_OBJC_METACLASS_$_REMStoreInvocationValueStorage",
	"_OBJC_METACLASS_$_REMStoreSwiftInvocation", "_OBJC_METACLASS_$_REMStoreSwiftInvocationResult", "_OBJC_METACLASS_$_REMStructuredLocation",
	"_OBJC_METACLASS_$_REMSuggestedAttributesPerformer", "_OBJC_METACLASS_$_REMSystemUtilities", "_OBJC_METACLASS_$_REMTTHashtag",
	"_OBJC_METACLASS_$_REMTTParagraphStyle", "_OBJC_METACLASS_$_REMTTStyle", "_OBJC_METACLASS_$_REMTemplate", "_OBJC_METACLASS_$_REMTemplateChangeItem",
	"_OBJC_METACLASS_$_REMTemplateConfiguration", "_OBJC_METACLASS_$_REMTemplateContentAttributes", "_OBJC_METACLASS_$_REMTemplatePublicLink",
	"_OBJC_METACLASS_$_REMTemplatePublicLinkConfiguration", "_OBJC_METACLASS_$_REMTemplateSection", "_OBJC_METACLASS_$_REMTemplateSectionChangeItem",
	"_OBJC_METACLASS_$_REMTemplateSectionContext", "_OBJC_METACLASS_$_REMTemplateSectionContextChangeItem", "_OBJC_METACLASS_$_REMTemplateSectionStorage",
	"_OBJC_METACLASS_$_REMTemplateSectionsDataView", "_OBJC_METACLASS_$_REMTemplateSectionsDataViewInvocationResult",
	"_OBJC_METACLASS_$_REMTemplateSectionsDataViewInvocation_fetchByObjectIDs",
	"_OBJC_METACLASS_$_REMTemplateSectionsDataViewInvocation_fetchTemplateSectionsInTemplate", "_OBJC_METACLASS_$_REMTemplateStorage",
	"_OBJC_METACLASS_$_REMTemplatesDataView", "_OBJC_METACLASS_$_REMTemplatesDataViewInvocationResult",
	"_OBJC_METACLASS_$_REMTemplatesDataViewInvocation_fetchByObjectIDs", "_OBJC_METACLASS_$_REMTemplatesDataViewInvocation_fetchTemplatesInAccount",
	"_OBJC_METACLASS_$_REMTextMemberships", "_OBJC_METACLASS_$_REMTimestampedUUID", "_OBJC_METACLASS_$_REMTipKitDataView",
	"_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchCompletedRemindersCount",
	"_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchCompletedRemindersCountInList",
	"_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchCustomSmartListsCount", "_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchHashtagsCount",
	"_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchListsCount", "_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchListsWithCustomBadgeCount",
	"_OBJC_METACLASS_$_REMTipKitDataViewInvocation_fetchUncompletedRemindersCount", "_OBJC_METACLASS_$_REMURLAttachment",
	"_OBJC_METACLASS_$_REMUrgentPresentationAlarm", "_OBJC_METACLASS_$_REMUrgentPresentationAlarmStatePerUser", "_OBJC_METACLASS_$_REMUserActivity",
	"_OBJC_METACLASS_$_REMUserDefaults", "_OBJC_METACLASS_$_REMUserDefaultsObserver", "_OBJC_METACLASS_$_REMXPCChangeTrackingPerformerInterface",
	"_OBJC_METACLASS_$_REMXPCClientInterface", "_OBJC_METACLASS_$_REMXPCDaemonController", "_OBJC_METACLASS_$_REMXPCDaemonControllerExportedObject",
	"_OBJC_METACLASS_$_REMXPCDaemonControllerPerformerResolver", "_OBJC_METACLASS_$_REMXPCDaemonControllerPerformerResolver_changeTracking",
	"_OBJC_METACLASS_$_REMXPCDaemonControllerPerformerResolver_debug", "_OBJC_METACLASS_$_REMXPCDaemonControllerPerformerResolver_indexing",
	"_OBJC_METACLASS_$_REMXPCDaemonControllerPerformerResolver_store", "_OBJC_METACLASS_$_REMXPCDaemonControllerPerformerResolver_sync",
	"_OBJC_METACLASS_$_REMXPCDaemonInterface", "_OBJC_METACLASS_$_REMXPCDebugPerformerInterface", "_OBJC_METACLASS_$_REMXPCIndexingPerformerInterface",
	"_OBJC_METACLASS_$_REMXPCStorageClasses", "_OBJC_METACLASS_$_REMXPCStorePerformerInterface",
	"_OBJC_METACLASS_$_REMXPCSuggestedAttributesPerformerInterface", "_OBJC_METACLASS_$_REMXPCSyncInterfacePerformerInterface",
	"_OBJC_METACLASS_$_TTArray", "_OBJC_METACLASS_$_TTMergeableAttributedString", "_OBJC_METACLASS_$_TTMergeableStringVersionedDocument",
	"_OBJC_METACLASS_$_TTParagraphStyle", "_OBJC_METACLASS_$_TTREMHashtag", "_OBJC_METACLASS_$_TTVectorTimestamp",
	"_OBJC_METACLASS_$_TTVectorTimestampElement", "_OBJC_METACLASS_$__REMAppStoreReviewCloudConfigurationStorage",
	"_OBJC_METACLASS_$__REMChangeTrackingClientID", "_OBJC_METACLASS_$__REMChangeUniversalToken", "_OBJC_METACLASS_$__REMChangedObjectIDStorage",
	"_OBJC_METACLASS_$__REMDACalDAVSyncReplicaManagerProvider", "_OBJC_METACLASS_$__REMDefaultReplicaManagerProvider",
	"_OBJC_METACLASS_$__REMFetchExecutor", "_OBJC_METACLASS_$__REMICloudIsOffCloudConfigurationStorage",
	"_OBJC_METACLASS_$__REMInProgressSaveRequestsContainer", "_OBJC_METACLASS_$__REMNSPersistentHistoryChangeStorage",
	"_OBJC_METACLASS_$__REMNSPersistentHistoryTransactionStorage", "_PropertyNameFromREMReminderChangeTrackingProperty",
	"_RDAutoCategorizationOperationAuthor", "_RDGroceryOperationAuthor", "_RDHashtagLabelUpdaterAuthor",
	"_RDNotificationConsumerLastBannerPresentationDateAuthor", "_RDSharedInlineTagAutoConvertAuthor", "_RDStagedLightweightMigrationAuthor",
	"_RDStalePinnedListsEventHandlerAuthor", "_RDStaleSharedToMeListMostRecentTargetTemplateIdentifierByCurrentUserEventHandlerAuthor",
	"_RDStoreControllerAccountIdentifierHashtagLabelsMigrationAuthor", "_RDStoreControllerAutoConvertSharedInlineTagsMigrationAuthor",
	"_RDStoreControllerBatchDeleteExpiredRemindersActivityAuthor", "_RDStoreControllerCKParentReminderIdentifierMigrationAuthor",
	"_RDStoreControllerCreateAccountStoreAuthor", "_RDStoreControllerDeduplicationActivityAuthor", "_RDStoreControllerDefaultValuesMigrationAuthor",
	"_RDStoreControllerDeleteAccountStoreAuthor", "_RDStoreControllerDiacriticsInsensitiveHashtagLabelsMigrationAuthor",
	"_RDStoreControllerDisplayDateUpdaterAuthor", "_RDStoreControllerICCloudContextAuthor", "_RDStoreControllerICCloudContextInternalAuthor",
	"_RDStoreControllerICCloudContextServerChangeTokenAuthor", "_RDStoreControllerIsPinnedByCurrentUserMigrationAuthor",
	"_RDStoreControllerJSONPropertiesMigrationAuthor", "_RDStoreControllerMostRecentTargetTemplateIdentifierByCurrentUserMigrationAuthor",
	"_RDStoreControllerOrphanedListMigrationAuthor", "_RDStoreControllerRemoveObsoleteDueDateDeltasMigrationAuthor",
	"_RDStoreControllerSuggestConversionToGroceryListActivityAuthor", "_RDStoreControllerUnsetCKDirtyFlagsInNonCKAccountsMigrationAuthor",
	"_RDStoreControllerUpdateAlternativeDueDatesOfCalDavRemindersMigrationAuthor", "_RDSyncActivityNotificationEngineAuthor", "_RDTemplateOperationAuthor",
	"_RDTodayNotificationLastBannerPresentationDateAuthor", "_RDUrgentAlarmConsumerLastBannerPresentationDateAuthor",
	"_REMACAccountPropertyDidChooseToMigrate", "_REMACAccountPropertyDidFinishMigration", "_REMAccountTypeMaskContainsType", "_REMAppBundleIdentifier",
	"_REMAppGroupBundleIdentifier", "_REMAppIntentsGroupEntityName", "_REMAppIntentsGroupTypeDisplayName", "_REMAppIntentsListEntityName",
	"_REMAppIntentsListTypeDisplayName", "_REMAppIntentsReminderEntityName", "_REMAppIntentsReminderTypeDisplayName", "_REMAppIntentsSectionEntityName",
	"_REMAppIntentsSectionTypeDisplayName", "_REMAppStoreCreatedOrCompletedRemindersLastMonthCountFetchResultKey", "_REMBundleGet", "_REMCFTypeCast",
	"_REMChangeErrorDomain", "_REMCheckedDynamicCast", "_REMCheckedProtocolCast", "_REMClassAndProtocolCast",
	"_REMDA_kCalDAVMobileAccountDelegatePrincipalPath", "_REMDaemonAPSNamedDelegatePort", "_REMDaemonBundleIdentifier", "_REMDaemonCoreSpotlightIndexName",
	"_REMDaemonExecutableName", "_REMDaemonMachServiceName", "_REMDaemonMachServiceName_userInteractive",
	"_REMDistributedEvaluationCollectionOptionsReminderTitleCategoryEmbeddingFilenameKey", "_REMDynamicCast", "_REMErrorDomain",
	"_REMErrorObjectIDEntityNameKey", "_REMErrorObjectIDUUIDKey", "_REMErrorRetryAfterKey", "_REMGetRealUIDFromRecurrenceUID",
	"_REMGetRecurrenceUIDFromRealUID", "_REMICSExportingEventKitSync", "_REMInternalDescriptionFromREMAccountType", "_REMInvalidICSAlarmDateComponents",
	"_REMIsInvalidICSAlarmDateComponents", "_REMListBadgeEmblemBookmarks1", "_REMListBadgeEmblemBookmarks2", "_REMListBadgeEmblemCelebration1",
	"_REMListBadgeEmblemCelebration2", "_REMListBadgeEmblemConcept1", "_REMListBadgeEmblemConcept2", "_REMListBadgeEmblemConcept3",
	"_REMListBadgeEmblemDefault", "_REMListBadgeEmblemEducation1", "_REMListBadgeEmblemEducation2", "_REMListBadgeEmblemEducation3",
	"_REMListBadgeEmblemEducation4", "_REMListBadgeEmblemEducation5", "_REMListBadgeEmblemFinance1", "_REMListBadgeEmblemFinance2",
	"_REMListBadgeEmblemFinance3", "_REMListBadgeEmblemFitness", "_REMListBadgeEmblemFood", "_REMListBadgeEmblemHealth1", "_REMListBadgeEmblemHealth2",
	"_REMListBadgeEmblemLifestyle1", "_REMListBadgeEmblemLifestyle2", "_REMListBadgeEmblemLocation1", "_REMListBadgeEmblemLocation2",
	"_REMListBadgeEmblemLocation3", "_REMListBadgeEmblemMedia1", "_REMListBadgeEmblemMedia2", "_REMListBadgeEmblemMedia3", "_REMListBadgeEmblemMedia4",
	"_REMListBadgeEmblemMedia5", "_REMListBadgeEmblemNature1", "_REMListBadgeEmblemNature2", "_REMListBadgeEmblemPeople1", "_REMListBadgeEmblemPeople2",
	"_REMListBadgeEmblemPeople3", "_REMListBadgeEmblemPet1", "_REMListBadgeEmblemPet2", "_REMListBadgeEmblemPet3", "_REMListBadgeEmblemShopping1",
	"_REMListBadgeEmblemShopping2", "_REMListBadgeEmblemShopping3", "_REMListBadgeEmblemShopping4", "_REMListBadgeEmblemSport1",
	"_REMListBadgeEmblemSport2", "_REMListBadgeEmblemSport3", "_REMListBadgeEmblemSport4", "_REMListBadgeEmblemSport5", "_REMListBadgeEmblemSport6",
	"_REMListBadgeEmblemSymbol1", "_REMListBadgeEmblemSymbol2", "_REMListBadgeEmblemSymbol3", "_REMListBadgeEmblemSymbol4", "_REMListBadgeEmblemSymbol5",
	"_REMListBadgeEmblemSymbol6", "_REMListBadgeEmblemSymbol7", "_REMListBadgeEmblemTransport1", "_REMListBadgeEmblemTransport2",
	"_REMListBadgeEmblemTransport3", "_REMListBadgeEmblemTransport4", "_REMListBadgeEmblemVacation", "_REMListBadgeEmblemWeather1",
	"_REMListBadgeEmblemWeather2", "_REMListBadgeEmblemWeather3", "_REMListBadgeEmblemWeather4", "_REMListBadgeEmblemWeather5", "_REMListBadgeEmblemWine",
	"_REMListBadgeEmblemWork1", "_REMListBadgeEmblemWork2", "_REMListBadgeEmblemWork3", "_REMListBadgeEmblemWork4", "_REMListBadgeEmblemWork5",
	"_REMListDefaultColorHexString", "_REMListSectionsDataViewFetchSectionsCountResultKey", "_REMLocalizedTimeOfDayCreationHour",
	"_REMMinimumSearchTermLengthBaseLanguageDefault", "_REMNSPersistentHistoryTrackingAuthor", "_REMObjectIDCRCoderTypeName", "_REMProtocolCast",
	"_REMRadarUtilitiesAlertMessageDefault", "_REMRadarUtilitiesBugDescriptionDefault", "_REMReminderCreationViewServiceBundleID",
	"_REMReminderDefaultPriorityForPriorityLevel", "_REMReminderICSObjectTypeIdentifier", "_REMReminderPriorityLevelForPriority",
	"_REMRemindersDataViewFetchReminderSubtasksMasksResultKey", "_REMRemindersDataViewFetchRemindersCountResultKey", "_REMReplicaManagerMaxSerializedSize",
	"_REMSettingsDefaultListIdentifier", "_REMSettingsGroceryAddLanguageIdentifier", "_REMSettingsGroceryLanguageListIdentifier",
	"_REMSettingsGroceryResetCategoriesIdentifier", "_REMSettingsIncludeDueTodayIdentifier", "_REMSettingsMuteNotificationsIdentifier",
	"_REMSettingsNavigationDeepLinkGeneralPath", "_REMSettingsShowAsOverdueIdentifier", "_REMSettingsShowSuggestionsIdentifier",
	"_REMSettingsTimeZoneIdentifier", "_REMSettingsTimeZoneOverrideIdentifier", "_REMSettingsTodayNotificationIdentifier",
	"_REMSettingsUrgentRemindersShowStopButtonAsCompleteIdentifier", "_REMSmartListTypeAll", "_REMSmartListTypeAssigned", "_REMSmartListTypeCompleted",
	"_REMSmartListTypeCustom", "_REMSmartListTypeFlagged", "_REMSmartListTypeScheduled", "_REMSmartListTypeSiriFoundInApps", "_REMSmartListTypeTagged",
	"_REMSmartListTypeToday", "_REMSmartListTypeUrgent", "_REMSortingStyleCreationDateNewestFirst", "_REMSortingStyleCreationDateOldestFirst",
	"_REMSortingStyleDefault", "_REMSortingStyleDisplayDateNewestFirst", "_REMSortingStyleDisplayDateOldestFirst", "_REMSortingStyleManual",
	"_REMSortingStylePriorityHighestFirst", "_REMSortingStylePriorityLowestFirst", "_REMSortingStyleTitleAscending", "_REMSortingStyleTitleDescending",
	"_REMSpecificCast", "_REMStoreDidChangeNotification", "_REMStoreSyncReasonAppDelegate", "_REMStoreSyncReasonDebugMenu",
	"_REMStoreSyncReasonSignificantTimeChanged", "_REMSymbolicColorIsSupportedByCK", "_REMSymbolicColorIsSupportedByDA", "_REMSymbolicColorNameBlue",
	"_REMSymbolicColorNameBrown", "_REMSymbolicColorNameCustom", "_REMSymbolicColorNameGray", "_REMSymbolicColorNameGreen", "_REMSymbolicColorNameIndigo",
	"_REMSymbolicColorNameLightBlue", "_REMSymbolicColorNameOrange", "_REMSymbolicColorNamePink", "_REMSymbolicColorNamePurple",
	"_REMSymbolicColorNameRed", "_REMSymbolicColorNameRose", "_REMSymbolicColorNameYellow", "_REMTTPresentationAttributeNameItemNumber",
	"_REMToolBundleIdentifier", "_REMUniversalAppBundleIdentifier", "_REMUnlocalizedDefaultListName", "_REMXPCSyncInterfaceSyncReasonAppDelegate",
	"_REMXPCSyncInterfaceSyncReasonDebugMenu", "_REMXPCSyncInterfaceSyncReasonFamilyChecklistCloudKitSync",
	"_REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitDeleteAll", "_REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitRestart",
	"_REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitSync", "_REMXPCSyncInterfaceSyncReasonSignificantTimeChanged",
	"_REMXPCSyncInterfaceSyncReasonUpdateAccounts", "_REMiCalendarDataFromICSCalendar", "_ReminderKitVersionNumber", "_ReminderKitVersionString",
	"_TTAttributeNameFont", "_TTAttributeNameFontHints", "_TTAttributeNameForegroundColor", "_TTAttributeNameParagraphStyle",
	"_TTAttributeNameStrikethrough", "_TTAttributeNameSuperscript", "_TTAttributeNameTimestamp", "_TTAttributeNameUnderline",
	"_TTNSAttachmentAttributeName", "_TTPresentationAttributeNameApproxMaxItemNumber", "_TTPresentationAttributeNameInsertDate",
	"_TTPresentationAttributeNameItemNumber", "_TTREMHashtagAttributeName", "_UncompletedRemindersCount", "__REMGetLocalizedString",
	"__REMStoreChangedNotificationName", "__REMStoreDaemonDidLaunchNotificationName", "__REMStoreDidCompleteInitializeAllAccounts",
	"__REMStoreMustRefreshNotificationName", "__REMStoreShouldNotifyOfInteractionWithPeopleNotificationName", "__auto_REMAccountTypeForPrimaryCloudKit",
	"_cloudBasedAccountTypes", "_cloudKitAccountTypes", "_kPreviousRecurrentNewDueDatesPerBatch", "_kREMCurrentRuntimeVersion", "_kREMNonceUnset",
	"_kREMObjectIDURLScheme", "_kREMSupportedVersionFor2022", "_kREMSupportedVersionFor2023", "_kREMSupportedVersionFor2024",
	"_kREMSupportedVersionFor2025C", "_kREMSupportedVersionFor2025Seed1", "_kREMSupportedVersionUnset", "_kStructuredLocationABIDKey",
	"_kStructuredLocationABIDKey_oldAndBusted", "_kStructuredLocationRadiusKey", "_kStructuredLocationRadiusKey_oldAndBusted",
	"_kStructuredLocationReferenceFrameKey", "_k_REM_ImportOptionConsiderDTENDForDueDate", "_rem_currentRuntimeVersion", "_rem_feature_enabled",
	"_rem_isEqualNonces", "_rem_isNonceUnset", "_rem_isUnsupportedVersionByRuntime", "_rem_logObject", "_rem_loggableSupportedVersionFrom",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"CompletedRemindersCount", "CompletedRemindersCountInList"}, {"CompletedRemindersCountInList", "CompletedRemindersCount"},
	{"CustomSmartListsCount", "CustomSmartListsCount"}, {"DADREMAccountSetPersonIDAuthorKey", "com.apple.remindd.dataaccess.accountSetPersonID.author"},
	{"DADREMDAChangeTrackingHelperClientName", "com.apple.remindd.dataaccess"},
	{"DADREMSaveRequestAuthorKey", "com.apple.remindd.dataaccess.REMSaveRequest.author"}, {"HashtagsCount", "HashtagsCount"}, {"ListsCount", "ListsCount"},
	{"ListsWithCustomBadgeCount", "ListsWithCustomBadgeCount"},
	{"RDAutoCategorizationOperationAuthor", "com.apple.remindd.RDAutoCategorizationOperation.author"},
	{"RDGroceryOperationAuthor", "com.apple.remindd.RDGroceryOperation.author"},
	{"RDHashtagLabelUpdaterAuthor", "com.apple.remindd.RDHashtagLabelUpdater.author"},
	{"RDNotificationConsumerLastBannerPresentationDateAuthor", "com.apple.remindd.notificationConsumer.lastBannerPresentationDate"},
	{"RDSharedInlineTagAutoConvertAuthor", "com.apple.remindd.RDSharedInlineTagAutoConvertEngine.author"},
	{"RDStagedLightweightMigrationAuthor", "com.apple.remindd.RDStagedLightweightMigrationAuthor.author"},
	{"RDStalePinnedListsEventHandlerAuthor", "com.apple.remindd.RDStalePinnedListsEventHandler.author"},
	{"RDStaleSharedToMeListMostRecentTargetTemplateIdentifierByCurrentUserEventHandlerAuthor", "com.apple.remindd.RDStaleSharedToMeListMostRecentTargetTemplateIdentifierByCurrentUserEventHandler.author"},
	{"RDStoreControllerAccountIdentifierHashtagLabelsMigrationAuthor", "RDStoreControllerAccountIdentifierHashtagLabelsMigrationAuthor"},
	{"RDStoreControllerAutoConvertSharedInlineTagsMigrationAuthor", "com.apple.remindd.RDStoreController.AutoConvertSharedInlineTagsMigration"},
	{"RDStoreControllerBatchDeleteExpiredRemindersActivityAuthor", "RDStoreController.BatchDeleteExpiredRemindersActivityAuthor"},
	{"RDStoreControllerCKParentReminderIdentifierMigrationAuthor", "com.apple.remindd.RDStoreController.CKParentReminderIdentifierMigration"},
	{"RDStoreControllerCreateAccountStoreAuthor", "com.apple.RDStoreController.createAccountStore"},
	{"RDStoreControllerDeduplicationActivityAuthor", "RDStoreController.DeduplicationActivityAuthor"},
	{"RDStoreControllerDefaultValuesMigrationAuthor", "com.apple.remindd.RDStoreController.defaultValuesMigration"},
	{"RDStoreControllerDeleteAccountStoreAuthor", "com.apple.RDStoreController.deleteAccountStore"},
	{"RDStoreControllerDiacriticsInsensitiveHashtagLabelsMigrationAuthor", "com.apple.remindd.RDStoreController.DiacriticsInsensitiveHashtagLabelsMigration"},
	{"RDStoreControllerDisplayDateUpdaterAuthor", "com.apple.remindd.RDDisplayDateUpdater"},
	{"RDStoreControllerICCloudContextAuthor", "com.apple.remindd.ICCloudContext"},
	{"RDStoreControllerICCloudContextInternalAuthor", "com.apple.remindd.ICCloudContext.internal"},
	{"RDStoreControllerICCloudContextServerChangeTokenAuthor", "com.apple.remindd.ICCloudContext.serverChangeToken"},
	{"RDStoreControllerIsPinnedByCurrentUserMigrationAuthor", "com.apple.remindd.RDStoreController.IsPinnedByCurrentUserMigrationAuthor"},
	{"RDStoreControllerJSONPropertiesMigrationAuthor", "com.apple.remindd.RDStoreController.JSONPropertiesMigration"},
	{"RDStoreControllerMostRecentTargetTemplateIdentifierByCurrentUserMigrationAuthor", "com.apple.remindd.RDStoreController.MostRecentTargetTemplateIdentifierByCurrentUserMigrationAuthor"},
	{"RDStoreControllerOrphanedListMigrationAuthor", "com.apple.remindd.RDStoreController.OrphanedListMigration"},
	{"RDStoreControllerRemoveObsoleteDueDateDeltasMigrationAuthor", "com.apple.remindd.RDStoreController.RemoveObsoleteDueDateDeltasMigrationAuthor"},
	{"RDStoreControllerSuggestConversionToGroceryListActivityAuthor", "RDStoreController.SuggestConversionToGroceryListActivityAuthor"},
	{"RDStoreControllerUnsetCKDirtyFlagsInNonCKAccountsMigrationAuthor", "RDStoreControllerUnsetCKDirtyFlagsInNonCKAccountsMigrationAuthor"},
	{"RDStoreControllerUpdateAlternativeDueDatesOfCalDavRemindersMigrationAuthor", "com.apple.remindd.RDStoreController.UpdateAlternativeDueDatesOfCalDavRemindersMigrationAuthor"},
	{"RDSyncActivityNotificationEngineAuthor", "com.apple.remindd.RDSyncActivityNotificationEngine.author"},
	{"RDTemplateOperationAuthor", "com.apple.remindd.RDTemplateOperation.author"},
	{"RDTodayNotificationLastBannerPresentationDateAuthor", "com.apple.remindd.todayEngine.notification.lastBannerPresentationDate"},
	{"RDUrgentAlarmConsumerLastBannerPresentationDateAuthor", "com.apple.remindd.urgentAlarmConsumer.lastBannerPresentationDate"},
	{"REMACAccountPropertyDidChooseToMigrate", "remindersIsUsingCloudKit"},
	{"REMACAccountPropertyDidFinishMigration", "remindersDidFinishMigrationToCloudKit"}, {"REMAppBundleIdentifier", "com.apple.reminders"},
	{"REMAppGroupBundleIdentifier", "group.com.apple.reminders"}, {"REMAppIntentsGroupEntityName", "GroupEntity"},
	{"REMAppIntentsGroupTypeDisplayName", "Group"}, {"REMAppIntentsListEntityName", "ListEntity"}, {"REMAppIntentsListTypeDisplayName", "List"},
	{"REMAppIntentsReminderEntityName", "ReminderEntity"}, {"REMAppIntentsReminderTypeDisplayName", "Reminder"},
	{"REMAppIntentsSectionEntityName", "SectionEntity"}, {"REMAppIntentsSectionTypeDisplayName", "Section"},
	{"REMAppStoreCreatedOrCompletedRemindersLastMonthCountFetchResultKey", "CreatedOrCompletedRemindersLastMonthCount"},
	{"REMChangeErrorDomain", "com.apple.ReminderKit.REMChangeErrorDomain"},
	{"REMDA_kCalDAVMobileAccountDelegatePrincipalPath", "CalDAVMobileAccountDelegatePrincipalPath"},
	{"REMDaemonAPSNamedDelegatePort", "com.apple.aps.remindd"}, {"REMDaemonBundleIdentifier", "com.apple.remindd"},
	{"REMDaemonCoreSpotlightIndexName", "com.apple.reminders.ReminderIndex"}, {"REMDaemonExecutableName", "remindd"},
	{"REMDaemonMachServiceName", "com.apple.remindd"}, {"REMDaemonMachServiceName_userInteractive", "com.apple.remindd.userInteractive"},
	{"REMDistributedEvaluationCollectionOptionsReminderTitleCategoryEmbeddingFilenameKey", "reminderTitleCategoryEmbeddingFilename"},
	{"REMErrorDomain", "com.apple.reminderkit"}, {"REMErrorObjectIDEntityNameKey", "REMErrorObjectIDEntityNameKey"},
	{"REMErrorObjectIDUUIDKey", "REMErrorObjectIDUUIDKey"}, {"REMErrorRetryAfterKey", "REMErrorRetryAfterKey"},
	{"REMListBadgeEmblemBookmarks1", "bookmarks1"}, {"REMListBadgeEmblemBookmarks2", "bookmarks2"}, {"REMListBadgeEmblemCelebration1", "celebration1"},
	{"REMListBadgeEmblemCelebration2", "celebration2"}, {"REMListBadgeEmblemConcept1", "concept1"}, {"REMListBadgeEmblemConcept2", "concept2"},
	{"REMListBadgeEmblemConcept3", "concept3"}, {"REMListBadgeEmblemDefault", "default"}, {"REMListBadgeEmblemEducation1", "education1"},
	{"REMListBadgeEmblemEducation2", "education2"}, {"REMListBadgeEmblemEducation3", "education3"}, {"REMListBadgeEmblemEducation4", "education4"},
	{"REMListBadgeEmblemEducation5", "education5"}, {"REMListBadgeEmblemFinance1", "finance1"}, {"REMListBadgeEmblemFinance2", "finance2"},
	{"REMListBadgeEmblemFinance3", "finance3"}, {"REMListBadgeEmblemFitness", "fitness"}, {"REMListBadgeEmblemFood", "food"},
	{"REMListBadgeEmblemHealth1", "health1"}, {"REMListBadgeEmblemHealth2", "health2"}, {"REMListBadgeEmblemLifestyle1", "lifestyle1"},
	{"REMListBadgeEmblemLifestyle2", "lifestyle2"}, {"REMListBadgeEmblemLocation1", "location1"}, {"REMListBadgeEmblemLocation2", "location2"},
	{"REMListBadgeEmblemLocation3", "location3"}, {"REMListBadgeEmblemMedia1", "media1"}, {"REMListBadgeEmblemMedia2", "media2"},
	{"REMListBadgeEmblemMedia3", "media3"}, {"REMListBadgeEmblemMedia4", "media4"}, {"REMListBadgeEmblemMedia5", "media5"},
	{"REMListBadgeEmblemNature1", "nature1"}, {"REMListBadgeEmblemNature2", "nature2"}, {"REMListBadgeEmblemPeople1", "people1"},
	{"REMListBadgeEmblemPeople2", "people2"}, {"REMListBadgeEmblemPeople3", "people3"}, {"REMListBadgeEmblemPet1", "pet1"},
	{"REMListBadgeEmblemPet2", "pet2"}, {"REMListBadgeEmblemPet3", "pet3"}, {"REMListBadgeEmblemShopping1", "shopping1"},
	{"REMListBadgeEmblemShopping2", "shopping2"}, {"REMListBadgeEmblemShopping3", "shopping3"}, {"REMListBadgeEmblemShopping4", "shopping4"},
	{"REMListBadgeEmblemSport1", "sport1"}, {"REMListBadgeEmblemSport2", "sport2"}, {"REMListBadgeEmblemSport3", "sport3"},
	{"REMListBadgeEmblemSport4", "sport4"}, {"REMListBadgeEmblemSport5", "sport5"}, {"REMListBadgeEmblemSport6", "sport6"},
	{"REMListBadgeEmblemSymbol1", "symbol1"}, {"REMListBadgeEmblemSymbol2", "symbol2"}, {"REMListBadgeEmblemSymbol3", "symbol3"},
	{"REMListBadgeEmblemSymbol4", "symbol4"}, {"REMListBadgeEmblemSymbol5", "symbol5"}, {"REMListBadgeEmblemSymbol6", "symbol6"},
	{"REMListBadgeEmblemSymbol7", "symbol7"}, {"REMListBadgeEmblemTransport1", "transport1"}, {"REMListBadgeEmblemTransport2", "transport2"},
	{"REMListBadgeEmblemTransport3", "transport3"}, {"REMListBadgeEmblemTransport4", "transport4"}, {"REMListBadgeEmblemVacation", "vacation"},
	{"REMListBadgeEmblemWeather1", "weather1"}, {"REMListBadgeEmblemWeather2", "weather2"}, {"REMListBadgeEmblemWeather3", "weather3"},
	{"REMListBadgeEmblemWeather4", "weather4"}, {"REMListBadgeEmblemWeather5", "weather5"}, {"REMListBadgeEmblemWine", "wine"},
	{"REMListBadgeEmblemWork1", "work1"}, {"REMListBadgeEmblemWork2", "work2"}, {"REMListBadgeEmblemWork3", "work3"}, {"REMListBadgeEmblemWork4", "work4"},
	{"REMListBadgeEmblemWork5", "work5"}, {"REMListDefaultColorHexString", "#007AFF"},
	{"REMListSectionsDataViewFetchSectionsCountResultKey", "SectionsCount"},
	{"REMMinimumSearchTermLengthBaseLanguageDefault", "REMMinimumSearchTermLengthBaseLanguageDefault"},
	{"REMNSPersistentHistoryTrackingAuthor", "com.apple.remindd.historyTracking"}, {"REMObjectIDCRCoderTypeName", "com.apple.CRDT.REMObjectID"},
	{"REMRadarUtilitiesAlertMessageDefault", "You encountered a serious bug in remindd. Will you please file a Radar?"},
	{"REMRadarUtilitiesBugDescriptionDefault", "Please run `remindtool diagnose --privacy normal` and attach the generated diagnose tar file to the radar (However, if you do not wish to disclose your reminders database, run `remindtool diagnose` instead so the database is excluded)."},
	{"REMReminderCreationViewServiceBundleID", "com.apple.ReminderKitUI.ReminderCreationViewService"},
	{"REMReminderICSObjectTypeIdentifier", "com.apple.reminders.ics"},
	{"REMRemindersDataViewFetchReminderSubtasksMasksResultKey", "ReminderSubtasksMasks"},
	{"REMRemindersDataViewFetchRemindersCountResultKey", "RemindersCount"}, {"REMSettingsDefaultListIdentifier", "DEFAULT_LIST"},
	{"REMSettingsGroceryAddLanguageIdentifier", "ADD_LANGUAGE"}, {"REMSettingsGroceryLanguageListIdentifier", "LANGUAGE_LIST"},
	{"REMSettingsGroceryResetCategoriesIdentifier", "RESET_CATEGORIES"}, {"REMSettingsIncludeDueTodayIdentifier", "INCLUDE_DUE_TODAY"},
	{"REMSettingsMuteNotificationsIdentifier", "MUTE_NOTIFICATIONS"},
	{"REMSettingsNavigationDeepLinkGeneralPath", "settings-navigation://com.apple.Settings.Apps/com.apple.reminders"},
	{"REMSettingsShowAsOverdueIdentifier", "SHOW_AS_OVERDUE"}, {"REMSettingsShowSuggestionsIdentifier", "SHOW_SUGGESTIONS"},
	{"REMSettingsTimeZoneIdentifier", "TIME_ZONE"}, {"REMSettingsTimeZoneOverrideIdentifier", "TIME_ZONE_OVERRIDE"},
	{"REMSettingsTodayNotificationIdentifier", "TODAY_NOTIFICATIONS"},
	{"REMSettingsUrgentRemindersShowStopButtonAsCompleteIdentifier", "URGENT_REMINDERS"}, {"REMSmartListTypeAll", "com.apple.reminders.smartlist.all"},
	{"REMSmartListTypeAssigned", "com.apple.reminders.smartlist.assigned"}, {"REMSmartListTypeCompleted", "com.apple.reminders.smartlist.completed"},
	{"REMSmartListTypeCustom", "com.apple.reminders.smartlist.custom"}, {"REMSmartListTypeFlagged", "com.apple.reminders.smartlist.flagged"},
	{"REMSmartListTypeScheduled", "com.apple.reminders.smartlist.scheduled"},
	{"REMSmartListTypeSiriFoundInApps", "com.apple.reminders.smartlist.siriFoundInApps"},
	{"REMSmartListTypeTagged", "com.apple.reminders.smartlist.tagged"}, {"REMSmartListTypeToday", "com.apple.reminders.smartlist.today"},
	{"REMSmartListTypeUrgent", "com.apple.reminders.smartlist.urgent"}, {"REMSortingStyleCreationDateNewestFirst", "creationDate_desc"},
	{"REMSortingStyleCreationDateOldestFirst", "creationDate_asc"}, {"REMSortingStyleDefault", "default"},
	{"REMSortingStyleDisplayDateNewestFirst", "displayDate_desc"}, {"REMSortingStyleDisplayDateOldestFirst", "displayDate_asc"},
	{"REMSortingStyleManual", "manual"}, {"REMSortingStylePriorityHighestFirst", "priority_desc"}, {"REMSortingStylePriorityLowestFirst", "priority_asc"},
	{"REMSortingStyleTitleAscending", "title_asc"}, {"REMSortingStyleTitleDescending", "title_desc"},
	{"REMStoreDidChangeNotification", "REMStoreDidChangeNotification"}, {"REMStoreSyncReasonAppDelegate", "AppDelegate"},
	{"REMStoreSyncReasonDebugMenu", "DebugMenu"}, {"REMStoreSyncReasonSignificantTimeChanged", "SignificantTimeChanged"},
	{"REMSymbolicColorNameBlue", "blue"}, {"REMSymbolicColorNameBrown", "brown"}, {"REMSymbolicColorNameCustom", "custom"},
	{"REMSymbolicColorNameGray", "gray"}, {"REMSymbolicColorNameGreen", "green"}, {"REMSymbolicColorNameIndigo", "indigo"},
	{"REMSymbolicColorNameLightBlue", "lightBlue"}, {"REMSymbolicColorNameOrange", "orange"}, {"REMSymbolicColorNamePink", "pink"},
	{"REMSymbolicColorNamePurple", "purple"}, {"REMSymbolicColorNameRed", "red"}, {"REMSymbolicColorNameRose", "rose"},
	{"REMSymbolicColorNameYellow", "yellow"}, {"REMTTPresentationAttributeNameItemNumber", "TPItemNumber"},
	{"REMToolBundleIdentifier", "com.apple.remindtool"}, {"REMUniversalAppBundleIdentifier", "com.apple.reminders"},
	{"REMUnlocalizedDefaultListName", "Reminders"}, {"REMXPCSyncInterfaceSyncReasonAppDelegate", "AppDelegate"},
	{"REMXPCSyncInterfaceSyncReasonDebugMenu", "DebugMenu"}, {"REMXPCSyncInterfaceSyncReasonFamilyChecklistCloudKitSync", "FamilyChecklist(CloudKitSync)"},
	{"REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitDeleteAll", "Remindtool(CloudKitDeleteAll)"},
	{"REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitRestart", "Remindtool(CloudKitRestart)"},
	{"REMXPCSyncInterfaceSyncReasonRemindtoolCloudKitSync", "Remindtool(CloudKitSync)"},
	{"REMXPCSyncInterfaceSyncReasonSignificantTimeChanged", "SignificantTimeChanged"}, {"REMXPCSyncInterfaceSyncReasonUpdateAccounts", "UpdateAccounts"},
	{"TTAttributeNameFont", "TTFont"}, {"TTAttributeNameFontHints", "TTHints"}, {"TTAttributeNameForegroundColor", "TTColor"},
	{"TTAttributeNameParagraphStyle", "TTStyle"}, {"TTAttributeNameStrikethrough", "TTStrikethrough"}, {"TTAttributeNameSuperscript", "NSSuperScript"},
	{"TTAttributeNameTimestamp", "TTTimestamp"}, {"TTAttributeNameUnderline", "TTUnderline"}, {"TTNSAttachmentAttributeName", "NSAttachment"},
	{"TTPresentationAttributeNameApproxMaxItemNumber", "TPMaxApproxItemNumber"}, {"TTPresentationAttributeNameInsertDate", "TPInsertDate"},
	{"TTPresentationAttributeNameItemNumber", "TPItemNumber"}, {"TTREMHashtagAttributeName", "_TTREMHashtag"},
	{"UncompletedRemindersCount", "UncompletedRemindersCount"}, {"kREMObjectIDURLScheme", "x-apple-reminderkit"},
	{"kStructuredLocationABIDKey", "X-APPLE-ABUID"}, {"kStructuredLocationABIDKey_oldAndBusted", "X-Apple-ABUID"},
	{"kStructuredLocationRadiusKey", "X-APPLE-RADIUS"}, {"kStructuredLocationRadiusKey_oldAndBusted", "X-Apple-Radius"},
	{"kStructuredLocationReferenceFrameKey", "X-APPLE-REFERENCEFRAME"},
	{"k_REM_ImportOptionConsiderDTENDForDueDate", "ImportOptionConsiderDTENDForDueDate"},
};

static const char *const kFunctions[] = {
	"NSStringFromREMAccountType", "NSStringFromREMFetchRequestType", "NewBase64Decode", "NewBase64Encode",
	"PropertyNameFromREMReminderChangeTrackingProperty", "REMAccountTypeMaskContainsType", "REMBundleGet", "REMCFTypeCast", "REMCheckedDynamicCast",
	"REMCheckedProtocolCast", "REMClassAndProtocolCast", "REMDynamicCast", "REMGetRealUIDFromRecurrenceUID", "REMGetRecurrenceUIDFromRealUID",
	"REMICSExportingEventKitSync", "REMInternalDescriptionFromREMAccountType", "REMInvalidICSAlarmDateComponents", "REMIsInvalidICSAlarmDateComponents",
	"REMLocalizedTimeOfDayCreationHour", "REMProtocolCast", "REMReminderDefaultPriorityForPriorityLevel", "REMReminderPriorityLevelForPriority",
	"REMSpecificCast", "REMSymbolicColorIsSupportedByCK", "REMSymbolicColorIsSupportedByDA", "REMiCalendarDataFromICSCalendar",
	"_REMGetLocalizedString", "_auto_REMAccountTypeForPrimaryCloudKit", "cloudBasedAccountTypes", "cloudKitAccountTypes", "rem_currentRuntimeVersion",
	"rem_feature_enabled", "rem_isEqualNonces", "rem_isNonceUnset", "rem_isUnsupportedVersionByRuntime", "rem_logObject",
	"rem_loggableSupportedVersionFrom",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 360,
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
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, nextdef = 0;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 3 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, extra_n, nextdef, csig_ok, csig_n);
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
	{"CRCoderArchiver", "CRCoder"},
	{"CRCoderUnarchiver", "CRCoder"},
	{"CRRegisterLatest", "CRRegister"},
	{"CRRegisterMultiValue", "CRRegister"},
	{"CRRegisterMultiValueLeast", "CRRegisterMultiValue"},
	{"CRTTCompatibleDocument", "CRDocument"},
	{"REMAccountsDataViewInvocationREMObjectIDOnlyResult", "REMStoreInvocationResult"},
	{"REMAccountsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMAccountsDataViewInvocation_fetchActiveCloudKitAccountObjectIDs", "REMStoreInvocation"},
	{"REMAccountsDataViewInvocation_fetchAll", "REMStoreInvocation"},
	{"REMAccountsDataViewInvocation_fetchByExternalIdentifier", "REMStoreInvocation"},
	{"REMAccountsDataViewInvocation_fetchByObjectID", "REMStoreInvocation"},
	{"REMAccountsDataViewInvocation_fetchPrimaryActiveCloudKitAccount", "REMStoreInvocation"},
	{"REMAlarmContactTrigger", "REMAlarmTrigger"},
	{"REMAlarmDateTrigger", "REMAlarmTrigger"},
	{"REMAlarmDueDateDeltaAlertTrigger", "REMAlarmTrigger"},
	{"REMAlarmLocationTrigger", "REMAlarmTrigger"},
	{"REMAlarmTimeIntervalTrigger", "REMAlarmTrigger"},
	{"REMAlarmVehicleTrigger", "REMAlarmTrigger"},
	{"REMAppStoreDataViewConfigurationsInvocationResult", "REMStoreInvocationResult"},
	{"REMAppStoreDataViewInvocation_fetchCreatedOrCompletedRemindersCount", "REMStoreInvocation"},
	{"REMAppStoreDataViewInvocation_fetchICCloudConfigurationProperties", "REMStoreInvocation"},
	{"REMAssignmentsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMAssignmentsDataViewInvocation_fetchByObjectID", "REMStoreInvocation"},
	{"REMAuxiliaryReminderChangeDeleteInfo", "REMAuxiliaryChangeInfoType"},
	{"REMAuxiliaryReminderChangeMoveInfo", "REMAuxiliaryChangeInfoType"},
	{"REMCRMutableAttributedString", "NSMutableAttributedString"},
	{"REMDaemonUserDefaults", "REMUserDefaults"},
	{"REMEventKitBridgingDataViewInvocation_fetchCompletedRemindersWithCompletionDate", "REMStoreInvocation"},
	{"REMEventKitBridgingDataViewInvocation_fetchIncompleteRemindersWithDueDate", "REMStoreInvocation"},
	{"REMEventKitBridgingDataViewInvocation_fetchLists", "REMStoreInvocation"},
	{"REMEventKitBridgingDataViewInvocation_fetchReminders", "REMStoreInvocation"},
	{"REMFamilyChecklistDataViewInvocation_fetchFamilyGroceryListEligibility", "REMStoreInvocation"},
	{"REMFamilyChecklistDataViewInvocation_fetchSharedGroceryLists", "REMStoreInvocation"},
	{"REMFamilyChecklistFamilyGroceryListEligibilityInvocationResult", "REMStoreInvocationResult"},
	{"REMFamilyChecklistSharedGroceryListInvocationResult", "REMStoreInvocationResult"},
	{"REMFileAttachment", "REMAttachment"},
	{"REMHashtagsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMHashtagsDataViewInvocation_fetchByObjectID", "REMStoreInvocation"},
	{"REMICloudIsOffDataViewConfigurationsInvocationResult", "REMStoreInvocationResult"},
	{"REMICloudIsOffDataViewFetchHasAnyCKDirtyObjectInAccountInvocationResult", "REMStoreInvocationResult"},
	{"REMICloudIsOffDataViewInvocation_fetchHasAnyDirtyCloudObjectInAccount", "REMStoreInvocation"},
	{"REMICloudIsOffDataViewInvocation_fetchICCloudConfigurationProperties", "REMStoreInvocation"},
	{"REMImageAttachment", "REMFileAttachment"},
	{"REMListFetchExecutor", "_REMFetchExecutor"},
	{"REMListFetchMetadata", "REMFetchMetadata"},
	{"REMListSection", "REMBaseSection"},
	{"REMListSectionChangeItem", "REMBaseSectionChangeItem"},
	{"REMListSectionStorage", "REMBaseSectionStorage"},
	{"REMListSectionsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMListSectionsDataViewInvocation_fetchByObjectIDs", "REMStoreInvocation"},
	{"REMListSectionsDataViewInvocation_fetchListSectionsCountInList", "REMStoreInvocation"},
	{"REMListSectionsDataViewInvocation_fetchListSectionsInList", "REMStoreInvocation"},
	{"REMListsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMListsDataViewInvocation_changeTrackingFetchByObjectIDIncludingConcealed", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_dataAccessFetchByExternalIdentifier", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_dataAccessFetchByObjectID", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_dataAccessFetchListsInAccount", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_debugFetchPhantomLists", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchByObjectIDs", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchByTemplateObjectID", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchDefaultList", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchDefaultListRequiringCloudKit", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchGroceryListsWithRequiringOneOrMoreIncompleteReminders", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchListsAndSublistsInAccount", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchListsInAccount", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchListsInGroup", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_fetchUserSelectableDefaultLists", "REMStoreInvocation"},
	{"REMListsDataViewInvocation_userActivityFetchByExternalIdentifier", "REMStoreInvocation"},
	{"REMMutableCalDAVNotification", "REMCalDAVNotification"},
	{"REMNSPersistentHistoryChange", "REMChangeObject"},
	{"REMNSPersistentHistoryChangeTombstone", "REMChangeTombstone"},
	{"REMNSPersistentHistoryToken", "REMChangeToken"},
	{"REMNSPersistentHistoryTransaction", "REMChangeTransaction"},
	{"REMReminderFetchExecutor", "_REMFetchExecutor"},
	{"REMReminderFetchMetadata", "REMFetchMetadata"},
	{"REMRemindersDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMRemindersDataViewInvocation_fetchByBatchCreationID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByDACalendarItemUniqueIdentifier", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByExternalIdentifier", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByListID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByObjectID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByParentReminderID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByParentReminderIDs", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchByPredicateDescriptor", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchReminderIDsByParentReminderID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchRemindersCountByBatchCreationID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchRemindersCountByListID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchRemindersCountByParentReminderID", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchRemindersWithLocationAlarms", "REMStoreInvocation"},
	{"REMRemindersDataViewInvocation_fetchSubtasksMasksByParentReminderID", "REMStoreInvocation"},
	{"REMSiriSearchLimitedDataViewInvocation_fetchReminders", "REMStoreInvocation"},
	{"REMSmartListSection", "REMBaseSection"},
	{"REMSmartListSectionChangeItem", "REMBaseSectionChangeItem"},
	{"REMSmartListSectionStorage", "REMBaseSectionStorage"},
	{"REMSmartListSectionsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMSmartListSectionsDataViewInvocation_fetchByObjectIDs", "REMStoreInvocation"},
	{"REMSmartListSectionsDataViewInvocation_fetchSmartListSectionsInSmartList", "REMStoreInvocation"},
	{"REMSmartListsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMSmartListsDataViewInvocation_fetchAllCustomSmartLists", "REMStoreInvocation"},
	{"REMSmartListsDataViewInvocation_fetchCustomSmartListsInAccount", "REMStoreInvocation"},
	{"REMSmartListsDataViewInvocation_fetchCustomSmartListsInGroup", "REMStoreInvocation"},
	{"REMSmartListsDataViewInvocation_fetchSmartList", "REMStoreInvocation"},
	{"REMStoreInvocation", "REMStoreInvocationValueStorage"},
	{"REMStoreInvocationResult", "REMStoreInvocationValueStorage"},
	{"REMTemplateSection", "REMBaseSection"},
	{"REMTemplateSectionChangeItem", "REMBaseSectionChangeItem"},
	{"REMTemplateSectionStorage", "REMBaseSectionStorage"},
	{"REMTemplateSectionsDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMTemplateSectionsDataViewInvocation_fetchByObjectIDs", "REMStoreInvocation"},
	{"REMTemplateSectionsDataViewInvocation_fetchTemplateSectionsInTemplate", "REMStoreInvocation"},
	{"REMTemplatesDataViewInvocationResult", "REMStoreInvocationResult"},
	{"REMTemplatesDataViewInvocation_fetchByObjectIDs", "REMStoreInvocation"},
	{"REMTemplatesDataViewInvocation_fetchTemplatesInAccount", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchCompletedRemindersCount", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchCompletedRemindersCountInList", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchCustomSmartListsCount", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchHashtagsCount", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchListsCount", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchListsWithCustomBadgeCount", "REMStoreInvocation"},
	{"REMTipKitDataViewInvocation_fetchUncompletedRemindersCount", "REMStoreInvocation"},
	{"REMURLAttachment", "REMAttachment"},
	{"REMXPCDaemonControllerPerformerResolver_changeTracking", "REMXPCDaemonControllerPerformerResolver"},
	{"REMXPCDaemonControllerPerformerResolver_debug", "REMXPCDaemonControllerPerformerResolver"},
	{"REMXPCDaemonControllerPerformerResolver_indexing", "REMXPCDaemonControllerPerformerResolver"},
	{"REMXPCDaemonControllerPerformerResolver_store", "REMXPCDaemonControllerPerformerResolver"},
	{"REMXPCDaemonControllerPerformerResolver_sync", "REMXPCDaemonControllerPerformerResolver"},
	{"TTMergeableAttributedString", "TTMergeableUndoString"},
	{"TTMergeableStringVersionedDocument", "TTVersionedDocument"},
	{"_REMChangeUniversalToken", "REMChangeToken"},
};

static int check_implemented_functions(void)
{
	int f = 0;
	NSString *const want[] = {@"none", @"none", @"low", @"medium", @"high"};
	for (NSInteger i = 0; i < 12; ++i)
		if (![NSStringFromPriorityLevel(i - 1) isEqual:i < 5 ? want[i] : @"none"]) { fprintf(stderr, "FAIL priority level %ld\n", (long)i - 1); ++f; }
	return f;
}

static int check_c_strings(void)
{
	const struct { const char *name, *val, *want; } s[] = {
		{"_REMStoreChangedNotificationName", _REMStoreChangedNotificationName, "com.apple.reminderkit.storeChanged"},
		{"_REMStoreDaemonDidLaunchNotificationName", _REMStoreDaemonDidLaunchNotificationName, "com.apple.reminderkit.daemonDidLaunch"},
		{"_REMStoreDidCompleteInitializeAllAccounts", _REMStoreDidCompleteInitializeAllAccounts, "com.apple.reminderkit.didCompleteInitializeAllAccounts"},
		{"_REMStoreMustRefreshNotificationName", _REMStoreMustRefreshNotificationName, "com.apple.reminderkit.storeMustRefresh"},
		{"_REMStoreShouldNotifyOfInteractionWithPeopleNotificationName", _REMStoreShouldNotifyOfInteractionWithPeopleNotificationName, "com.apple.reminderkit.shouldNotifyOfInteractionWithPeople"},
	};
	int f = 0;
	for (size_t i = 0; i < sizeof(s) / sizeof(s[0]); ++i)
		if (!s[i].val || strcmp(s[i].val, s[i].want) != 0) { fprintf(stderr, "FAIL C string %s\n", s[i].name); ++f; }
	return f;
}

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
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"remkPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"remkPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"remkPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"remkPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"remkClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"remkClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"remkClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"remkClosedInstIndSel"), 0, name);
	[inst release];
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
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		f += check_implemented_functions();
		f += check_c_strings();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL reminderkit_test: %d\n", f); return 1; }
		printf("PASS: reminderkit_test\n");
		return 0;
	}
}
