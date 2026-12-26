/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef REMINDERKIT_H
#define REMINDERKIT_H

#import <Foundation/Foundation.h>

#ifndef REMINDERKIT_EXPORT
#define REMINDERKIT_EXPORT __attribute__((visibility("default")))
#endif

/* Not exported by macOS; superclasses the guest probe saw. */
@interface CRRegister : NSObject @end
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
REMINDERKIT_EXPORT @interface REMStoreInvocationValueStorage : NSObject @end
REMINDERKIT_EXPORT @interface REMUserDefaults : NSObject @end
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
REMINDERKIT_EXPORT @interface REMStoreInvocation : REMStoreInvocationValueStorage @end
REMINDERKIT_EXPORT @interface REMStoreInvocationResult : REMStoreInvocationValueStorage @end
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

#endif
