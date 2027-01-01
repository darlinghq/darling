/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef COREDUET_H
#define COREDUET_H

#import <Foundation/Foundation.h>
#import <CloudKit/CloudKit.h>
#import <CoreData/CoreData.h>
#import <ProtocolBuffer/PBCodable.h>

#ifndef COREDUET_EXPORT
#define COREDUET_EXPORT __attribute__((visibility("default")))
#endif

COREDUET_EXPORT extern NSString * const ErrorDomain;
COREDUET_EXPORT extern NSString * const PSStoreChangedNotification;
COREDUET_EXPORT extern NSString * const _CDAppActivitiesKey;
COREDUET_EXPORT extern NSString * const _CDAppIntentNotification;
COREDUET_EXPORT extern NSString * const _CDAppIntentsBundleIDKey;
COREDUET_EXPORT extern NSString * const _CDAppIntentsDeletedGroupIdentifiersKey;
COREDUET_EXPORT extern NSString * const _CDAppIntentsDeletedIdentifiersKey;
COREDUET_EXPORT extern NSString * const _CDAppIntentsKey;
COREDUET_EXPORT extern NSString * const _CDAppRelevantShortcutsBundleIDKey;
COREDUET_EXPORT extern NSString * const _CDAppRelevantShortcutsKey;
COREDUET_EXPORT extern NSString * const _CDInteractionMachServiceName;
COREDUET_EXPORT extern NSString * const _CDInteractionStoreDeleteAllInteractionsNotification;
COREDUET_EXPORT extern NSString * const _CDInteractionStoreDeletedInteractionsNotification;
COREDUET_EXPORT extern NSString * const _CDInteractionStoreRecordedInteractionsNotification;
COREDUET_EXPORT extern NSString * const _CDInteractionStoreRecordedShareSheetInteractionDistributedNotification;
COREDUET_EXPORT extern NSString * const _CDInteractionUserMachServiceName;
COREDUET_EXPORT extern NSString * const _CDInteractionsKey;
COREDUET_EXPORT extern NSString * const _CDSocialInteractionAdvisorMacMailBundleId;
COREDUET_EXPORT extern NSString * const _CDSocialInteractionAdvisorMobileMailBundleId;
COREDUET_EXPORT extern NSString * const _CDSpotlightDeletionTypeDomainIdentifiers;
COREDUET_EXPORT extern NSString * const _CDSpotlightDeletionTypeIdentifiers;
COREDUET_EXPORT extern NSString * const _CKEventRecordCreationDateKey;
COREDUET_EXPORT extern NSString * const _CKEventRecordEncryptedEventKey;
COREDUET_EXPORT extern NSString * const _CKEventRecordStreamNameKey;
COREDUET_EXPORT extern NSString * const _CKEventRecordType;
COREDUET_EXPORT extern NSString * const _DKBiomeEventQueryKey;
COREDUET_EXPORT extern NSString * const _DKChangeSetTypeAddition;
COREDUET_EXPORT extern NSString * const _DKChangeSetTypeDeletion;
COREDUET_EXPORT extern NSString * const _DKCloudDeviceCountChangedNotification;
COREDUET_EXPORT extern NSString * const _DKCloudSyncAvailablityChangedNotification;
COREDUET_EXPORT extern NSString * const _DKCloudTransportAvailablityChangedNotification;
COREDUET_EXPORT extern NSString * const _DKDataProtectionClassA;
COREDUET_EXPORT extern NSString * const _DKDataProtectionClassC;
COREDUET_EXPORT extern NSString * const _DKDataProtectionClassD;
COREDUET_EXPORT extern NSString * const _DKErrorDomain;
COREDUET_EXPORT extern NSString * const _DKEventPropertyNameObjectStringValue;
COREDUET_EXPORT extern NSString * const _DKFetchDatabaseChangesServerChangeTokenKey;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceEventTrigger;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceFirstParty;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceIntentSuggestion;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceInternalRequested;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceRemoteRequested;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceSiri;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceThirdParty;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceTimerTrigger;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceUnknown;
COREDUET_EXPORT extern NSString * const _DKHomeKitSourceUser;
COREDUET_EXPORT extern NSString * const _DKKnowledgeStorageDidAgeOutEventsNotification;
COREDUET_EXPORT extern NSString * const _DKKnowledgeStorageDidDeleteEventsNotification;
COREDUET_EXPORT extern NSString * const _DKKnowledgeStorageDidInsertEventsNotification;
COREDUET_EXPORT extern NSString * const _DKKnowledgeStorageDidInsertLocalEventsNotification;
COREDUET_EXPORT extern NSString * const _DKKnowledgeStorageDidTombstoneEventsNotification;
COREDUET_EXPORT extern NSString * const _DKMachServiceName;
COREDUET_EXPORT extern NSString * const _DKRapportTransportAvailablityChangedNotification;
COREDUET_EXPORT extern NSString * const _DKSync2CoordinatorDidIdleNotification;
COREDUET_EXPORT extern NSString * const _DKSync2PolicyDidChangeNotification;
COREDUET_EXPORT extern NSString * const _DKSync3PolicyDidChangeNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidAddRemoteEventsNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidApplyRemoteAdditionChangeSetNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidApplyRemoteDeletionChangeSetNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidCreateAdditionChangeSetNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidCreateDeletionChangeSetNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidDeleteRemoteEventsNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidInsertLocalAdditionEventsNotification;
COREDUET_EXPORT extern NSString * const _DKSyncCoordinatorDidInsertLocalDeletionEventsNotification;
COREDUET_EXPORT extern NSString * const _DKSyncEventStatsCollection;
COREDUET_EXPORT extern NSString * const _DKSyncOperationEventStatsCollectionName;
COREDUET_EXPORT extern NSString * const _DKSyncOperationStateDidChangeNotification;
COREDUET_EXPORT extern NSString * const _DKSyncPolicyDidChangeNotification;
COREDUET_EXPORT extern NSString * const _DKSyncUrgencyDidChangeNotification;
COREDUET_EXPORT extern NSString * const _DKTombstoneEligibleForPredictionIdentifier;
COREDUET_EXPORT extern NSString * const _DKUserLocalMachServiceName;
COREDUET_EXPORT extern NSString * const _DKZoneIDsWithAdditionChangesKey;
COREDUET_EXPORT extern NSString * const _DKZoneIDsWithDeletionChangesKey;
COREDUET_EXPORT extern NSString * const kCDConsumerIdentifierShareSheet;
COREDUET_EXPORT extern NSString * const kCDContextErrorDomain;
COREDUET_EXPORT extern NSString * const kCDESPDataCollectionKey;
COREDUET_EXPORT extern NSString * const kCDESPEphemeralityInSecondsKey;
COREDUET_EXPORT extern NSString * const kCDESPEventDescriptionKey;
COREDUET_EXPORT extern NSString * const kCDESPEventFormattedNameKey;
COREDUET_EXPORT extern NSString * const kCDESPEventNameKey;
COREDUET_EXPORT extern NSString * const kCDESPEventTypeKey;
COREDUET_EXPORT extern NSString * const kCDESPIsHistorical;
COREDUET_EXPORT extern NSString * const kCDESPIsInstant;
COREDUET_EXPORT extern NSString * const kCDESPKnowledgeBaseEventNameKey;
COREDUET_EXPORT extern NSString * const kCDESPKnowledgeBaseMetadataClassKey;
COREDUET_EXPORT extern NSString * const kCDESPMonitorClassKey;
COREDUET_EXPORT extern NSString * const kCDESPPlatformsKey;
COREDUET_EXPORT extern NSString * const kCDESPPollingPeriod;
COREDUET_EXPORT extern NSString * const kCDESPRateLimitCountKey;
COREDUET_EXPORT extern NSString * const kCDESPRateLimitPeriodInSecondsKey;
COREDUET_EXPORT extern NSString * const kCDESPSetupOnDemandKey;
COREDUET_EXPORT extern NSString * const kCDESPShouldSaveCurrentEventOnShutdown;
COREDUET_EXPORT extern NSString * const kCDESPTimestampPrecisionInSecondsKey;
COREDUET_EXPORT extern NSString * const kCDESPTotalNumberOfEventsLimitKey;
COREDUET_EXPORT extern NSString * const kCDErrorDomain;
COREDUET_EXPORT extern NSString * const kCDPSimpleModelImprovedScoringFunction;
COREDUET_EXPORT extern NSString * const kCDPSimpleModelMinimumNumberOfInteractions;
COREDUET_EXPORT extern NSString * const kCDPSimpleModelMinimumSeedProportion;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuExpirationTimeKey;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuStatusGood;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuStatusKey;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuStatusNextDayPredictionNotAvailable;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuStatusTemporarilyNotAvailable;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuSuEndKey;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuSuStartKey;
COREDUET_EXPORT extern NSString * const kCDSleepAutoSuUnlockKey;
COREDUET_EXPORT extern NSString * const kCDSleepPredictionTuningParameterLongLambdaKey;
COREDUET_EXPORT extern NSString * const kCDSleepPredictionTuningParameterLongOverShortRatioKey;
COREDUET_EXPORT extern NSString * const kCDSleepPredictionTuningParameterShortLambdaKey;
COREDUET_EXPORT extern NSString * const kCDSleepPredictionTuningParameters;
COREDUET_EXPORT extern NSString * const kCDSleepUnrestrictedEndKey;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeAppleTV;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeHomePod;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeMac;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeWatch;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeiPad;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeiPhone;
COREDUET_EXPORT extern NSString * const kDKSync3PolicyDeviceTypeiPod;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureDigitalHealth;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureDigitalHealthClient;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureEucalyptus;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureIDSMessageGating;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureOptimizedBatteryCharging;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureSiriPortrait;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureSupergreen;
COREDUET_EXPORT extern NSString * const kDKSyncedFeatureTips;
COREDUET_EXPORT extern NSString * const kPSStoreChangedMechanismsKey;
COREDUET_EXPORT extern NSString * const kSocialInteractionAdvisorLambda;
COREDUET_EXPORT extern NSString * const kSocialInteractionAdvisorW0;

/* GUESS: signatures unknown. */
COREDUET_EXPORT void *CDPerfMetricEndTiming(void);
COREDUET_EXPORT void *CDPerfMetricEndTimingAndIncrementErrorCount(void);
COREDUET_EXPORT void *CDPerfMetricEndTimingAndSetResultCount(void);
COREDUET_EXPORT void *CDPerfMetricEndTimingAndSetResultCountMaybeIncrementErrorCount(void);
COREDUET_EXPORT void *CDPerfMetricStartTiming(void);
COREDUET_EXPORT void *CDSizeMetricAddSize(void);
COREDUET_EXPORT void *CloudFamilyAnalysisPETCloudFamilyAnalysisEventReadFrom(void);
COREDUET_EXPORT void *CloudFamilyAnalysisPETContactEventReadFrom(void);
COREDUET_EXPORT void *CloudFamilyAnalysisPETContactEventsReadFrom(void);
COREDUET_EXPORT void *FTCPPETInteractionLogEventReadFrom(void);
COREDUET_EXPORT void *FTCPPETInteractionReadFrom(void);
COREDUET_EXPORT void *FTCPPETParticipantReadFrom(void);
COREDUET_EXPORT void *InteractionAnalysisPETInteractionEventReadFrom(void);
COREDUET_EXPORT void *InteractionAnalysisPETInteractionEventsReadFrom(void);
COREDUET_EXPORT void *MailIntelligencePETContactEventReadFrom(void);
COREDUET_EXPORT void *MailIntelligencePETContactEventsReadFrom(void);
COREDUET_EXPORT void *MailIntelligencePETMailIntelligenceAnalysisEventReadFrom(void);
COREDUET_EXPORT void *PersonLinkingLinkedPairEventReadFrom(void);
COREDUET_EXPORT void *PersonLinkingPersonPairReadFrom(void);
COREDUET_EXPORT void *PersonLinkingPersonReadFrom(void);
COREDUET_EXPORT void *VisionSignalGradingEntryReadFrom(void);
COREDUET_EXPORT void *VisionSignalGradingVisionGradeEventReadFrom(void);
COREDUET_EXPORT void *VisionSignalGradingVisionGradeReadFrom(void);
COREDUET_EXPORT void *_CDCurrentOrXPCProcessName(void);
COREDUET_EXPORT void *_CDCurrentProcessName(void);
COREDUET_EXPORT void *_CDDomainAvailabilityDescription(void);
COREDUET_EXPORT void *_CDFormattedDate(void);
COREDUET_EXPORT void *_CDInteractionNSXPCInterface(void);
COREDUET_EXPORT void *_CDLoggingUUIDAsInteger(void);
COREDUET_EXPORT void *_CDNormalizedStringFromQueryString(void);
COREDUET_EXPORT void *_CDPerfMetricInitialize(void);
COREDUET_EXPORT void *_CDPrettyPrintCollection(void);
COREDUET_EXPORT void *_CDProcessNameForXPCConnection(void);
COREDUET_EXPORT void *_CDSizeMetricInitialize(void);
COREDUET_EXPORT void *_CDStartDateCompare(void);
COREDUET_EXPORT void *_CDTargetBundleIdForBundleId(void);
COREDUET_EXPORT void *_DKDaemonInterface(void);
COREDUET_EXPORT void *_DKPRChangeSetReadFrom(void);
COREDUET_EXPORT void *_DKPRCompressedChangeSetReadFrom(void);
COREDUET_EXPORT void *_DKPREventDataReadFrom(void);
COREDUET_EXPORT void *_DKPREventReadFrom(void);
COREDUET_EXPORT void *_DKPRMetadataEntryReadFrom(void);
COREDUET_EXPORT void *_DKPRMetadataReadFrom(void);
COREDUET_EXPORT void *_DKPRSourceReadFrom(void);
COREDUET_EXPORT void *_DKPRStreamReadFrom(void);
COREDUET_EXPORT void *_DKPRValueReadFrom(void);
COREDUET_EXPORT void *_DKPRValueTypeReadFrom(void);
COREDUET_EXPORT void *_DKPrivacySensitiveMetadataKeys(void);
COREDUET_EXPORT void *_DKStringContainsPrivacySensitiveMetadataKey(void);
COREDUET_EXPORT void *_DKSyncLoggingWindowsDescription(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_deprecated_api(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_deregister_begin(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_deregister_end(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_evaluateCallback_begin(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_evaluateCallback_end(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_get_object_begin(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_get_object_end(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_register_begin(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_register_end(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_set_object_begin(void);
COREDUET_EXPORT void *_cdcontextstore_signpost_set_object_end(void);
COREDUET_EXPORT void *_cdknowledge_isInternal(void);
COREDUET_EXPORT void *_cdknowledge_signpost_count_begin(void);
COREDUET_EXPORT void *_cdknowledge_signpost_count_end(void);
COREDUET_EXPORT void *_cdknowledge_signpost_delete_begin(void);
COREDUET_EXPORT void *_cdknowledge_signpost_delete_end(void);
COREDUET_EXPORT void *_cdknowledge_signpost_event_count(void);
COREDUET_EXPORT void *_cdknowledge_signpost_query_begin(void);
COREDUET_EXPORT void *_cdknowledge_signpost_query_end(void);
COREDUET_EXPORT void *_cdknowledge_signpost_save_begin(void);
COREDUET_EXPORT void *_cdknowledge_signpost_save_end(void);
COREDUET_EXPORT void *_isTimeRestrictionOverwritten(void);
COREDUET_EXPORT void *_streamNameFromStreams(void);
COREDUET_EXPORT void *bucket_name_for_timing(void);
COREDUET_EXPORT void *cd_dispatch_async_xpc(void);
COREDUET_EXPORT void *ceilDateWithOffset(void);
COREDUET_EXPORT void *contactIdTypeToString(void);
COREDUET_EXPORT void *convert1dReversedBitPatternTo2dArray(void);
COREDUET_EXPORT void *convert2dArrayTo1dReversedBitPattern(void);
COREDUET_EXPORT void *cumulateSleepWakeProbability(void);
COREDUET_EXPORT void *directionToString(void);
COREDUET_EXPORT void *findAutoSuPlanByProbability(void);
COREDUET_EXPORT void *floorDateWithOffset(void);
COREDUET_EXPORT void *getMaxInterval(void);
COREDUET_EXPORT void *get_memory_usage(void);
COREDUET_EXPORT void *mechanismToString(void);
COREDUET_EXPORT void *meetingStatusToString(void);
COREDUET_EXPORT void *reasonToString(void);
COREDUET_EXPORT void *resolve(void);
COREDUET_EXPORT void *setClassesForCDInteractionXPCInterface(void);
COREDUET_EXPORT void *sleepPrediction(void);
COREDUET_EXPORT void *sleepPredictionWithParams(void);
COREDUET_EXPORT void *sleepPredictionWithParams1(void);
COREDUET_EXPORT void *sleepPredictionWithParams2(void);
COREDUET_EXPORT void *validatePastDetection(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
COREDUET_EXPORT extern const void *DaysPerBatch;
COREDUET_EXPORT extern const void *MaxBatches;
COREDUET_EXPORT extern const char *const _CDInteractionStoreInteractionDeletedXPCEventStreamName;
COREDUET_EXPORT extern const char *const _CDInteractionStoreInteractionRecordedXPCEventStreamName;
COREDUET_EXPORT extern const void *_CDInteractionUserConnectionOptions;
COREDUET_EXPORT extern const char *const _CDPeriodicSchedulerDefaultQueueName;
COREDUET_EXPORT extern const char *const _CDReceiverXPCEventStreamName;
COREDUET_EXPORT extern const void *_DKAlarmStateCategoryValue;
COREDUET_EXPORT extern const void *_DKAudioRouteCategoryValue;
COREDUET_EXPORT extern const void *_DKEventQueryAllDevices;
COREDUET_EXPORT extern const void *_DKEventQueryOnlyLocalDevice;
COREDUET_EXPORT extern const void *_DKEventQueryOnlyRemoteDevices;
COREDUET_EXPORT extern const void *_DKEventQueryPerformanceTesting;
COREDUET_EXPORT extern const void *_DKKnowledgeStorageLoggingDistributedNotificationThrottleInSeconds;
COREDUET_EXPORT extern const void *_DKMotionCategoryValue;
COREDUET_EXPORT extern const void *_DKQueryLoggingEnabled;
COREDUET_EXPORT extern const void *_DKRoutineLocationCategoryValue;
COREDUET_EXPORT extern const void *_DKSyncCoordinatorLoggingDistributedNotificationThrottleInSeconds;
COREDUET_EXPORT extern const void *_DKTristateCategoryValue;
COREDUET_EXPORT extern const void *_DKUIOrientationCategoryValue;
COREDUET_EXPORT extern const void *active_memory_limit;
COREDUET_EXPORT extern const void *batchSize;
COREDUET_EXPORT extern const void *cacheSizeMultiplier;
COREDUET_EXPORT extern const void *dispatchDebounceTime;
COREDUET_EXPORT extern const void *earlyAggregate;
COREDUET_EXPORT extern const void *kCDBitmapActiveValue;
COREDUET_EXPORT extern const void *kCDBitmapInactiveValue;
COREDUET_EXPORT extern const void *kCDBitmapMissingValue;
COREDUET_EXPORT extern const void *kCDConstantHourSeconds;
COREDUET_EXPORT extern const void *kCDConstantNumSlotPerDay;
COREDUET_EXPORT extern const void *kCDConstantSleepDayAlignment;
COREDUET_EXPORT extern const void *kCDConstantSleepDaysPerWeek;
COREDUET_EXPORT extern const void *kCDConstantSleepLongLambda;
COREDUET_EXPORT extern const void *kCDConstantSleepLongMaxCount;
COREDUET_EXPORT extern const void *kCDConstantSleepLongMinCount;
COREDUET_EXPORT extern const void *kCDConstantSleepLongOverShortRatio;
COREDUET_EXPORT extern const void *kCDConstantSleepRequestedDays;
COREDUET_EXPORT extern const void *kCDConstantSleepShortLambda;
COREDUET_EXPORT extern const void *kCDConstantSleepShortMaxCount;
COREDUET_EXPORT extern const void *kCDConstantSleepShortMinCount;
COREDUET_EXPORT extern const void *kCDFailedToArchiveObjectError;
COREDUET_EXPORT extern const void *kCDInternalFailureError;
COREDUET_EXPORT extern const void *kCDInvalidArgumentError;
COREDUET_EXPORT extern const void *kCDInvalidEventError;
COREDUET_EXPORT extern const void *kCDLockeventUnlockedValue;
COREDUET_EXPORT extern const void *kCDMinumumPredictedSleepTime;
COREDUET_EXPORT extern const void *kCDMissingDelegateError;
COREDUET_EXPORT extern const void *kCDMissingPublisherError;
COREDUET_EXPORT extern const void *kCDProbabilityThreshold;
COREDUET_EXPORT extern const void *kCDTemporaryError;
COREDUET_EXPORT extern const void *kCDUnknownClientError;
COREDUET_EXPORT extern const void *kCDUnknownProxyError;
COREDUET_EXPORT extern const void *kCDXPCSendError;
COREDUET_EXPORT extern const char *const kComplicationPushLimitsResetNotification;
COREDUET_EXPORT extern const void *kQueryTimeout;
COREDUET_EXPORT extern const void *recordInteractionsAsync;

COREDUET_EXPORT @interface CDMonitorManager : NSObject @end
COREDUET_EXPORT @interface _CDAdvisedInteraction : NSObject @end
COREDUET_EXPORT @interface _CDAttachment : NSObject @end
COREDUET_EXPORT @interface _CDAutoSuCache : NSObject @end
COREDUET_EXPORT @interface _CDAutoSuConfig : NSObject @end
COREDUET_EXPORT @interface _CDCacheCandidate : NSObject @end
COREDUET_EXPORT @interface _CDCachedPeopleSuggestion : NSObject @end
COREDUET_EXPORT @interface _CDCandidateInteractionTaxonomy : NSObject @end
COREDUET_EXPORT @interface _CDComplications : NSObject @end
COREDUET_EXPORT @interface _CDConstants : NSObject @end
COREDUET_EXPORT @interface _CDContact : NSObject @end
COREDUET_EXPORT @interface _CDContactChangeHistoryEventVisitor : NSObject @end
COREDUET_EXPORT @interface _CDContactResolver : NSObject @end
COREDUET_EXPORT @interface _CDContactStatistics : NSObject @end
COREDUET_EXPORT @interface _CDDataCollection : NSObject @end
COREDUET_EXPORT @interface _CDDataCollectionAnonymizer : NSObject @end
COREDUET_EXPORT @interface _CDDataCollectionSession : NSObject @end
COREDUET_EXPORT @interface _CDDataCollectionUtilities : NSObject @end
COREDUET_EXPORT @interface _CDDateRange : NSObject @end
COREDUET_EXPORT @interface _CDDecommissionUtils : NSObject @end
COREDUET_EXPORT @interface _CDDeviceInfo : NSObject @end
COREDUET_EXPORT @interface _CDEntitlementsUtilities : NSObject @end
COREDUET_EXPORT @interface _CDErrorUtilities : NSObject @end
COREDUET_EXPORT @interface _CDEventHandlerForActivityLevel : NSObject @end
COREDUET_EXPORT @interface _CDEventHandlerForAppInFocus : NSObject @end
COREDUET_EXPORT @interface _CDEventHandlerForDefaultPairedNearby : NSObject @end
COREDUET_EXPORT @interface _CDEventHandlerForWatchNearby : NSObject @end
COREDUET_EXPORT @interface _CDEventIndexerBookmark : NSObject @end
COREDUET_EXPORT @interface _CDEventIndexerContext : NSObject @end
COREDUET_EXPORT @interface _CDEventStream : NSObject @end
COREDUET_EXPORT @interface _CDEventStreamProperties : NSObject @end
COREDUET_EXPORT @interface _CDEventStreams : NSObject @end
COREDUET_EXPORT @interface _CDEventStreamsRegister : NSObject @end
COREDUET_EXPORT @interface _CDFileUtility : NSObject @end
COREDUET_EXPORT @interface _CDGenericInteractionRanker : NSObject @end
COREDUET_EXPORT @interface _CDHashUtilities : NSObject @end
COREDUET_EXPORT @interface _CDHomeManagerUtilities : NSObject @end
COREDUET_EXPORT @interface _CDInBedDetection : NSObject @end
COREDUET_EXPORT @interface _CDInBedDetector : NSObject @end
COREDUET_EXPORT @interface _CDInteraction : NSObject @end
COREDUET_EXPORT @interface _CDInteractionAdviceEngine : NSObject @end
COREDUET_EXPORT @interface _CDInteractionAdvisor : NSObject @end
COREDUET_EXPORT @interface _CDInteractionAdvisorSettings : NSObject @end
COREDUET_EXPORT @interface _CDInteractionAdvisorSimple : NSObject @end
COREDUET_EXPORT @interface _CDInteractionAdvisorUtils : NSObject @end
COREDUET_EXPORT @interface _CDInteractionCache : NSObject @end
COREDUET_EXPORT @interface _CDInteractionFeedbackLogger : NSObject @end
COREDUET_EXPORT @interface _CDInteractionHarvester : NSObject @end
COREDUET_EXPORT @interface _CDInteractionPolicies : NSObject @end
COREDUET_EXPORT @interface _CDInteractionPolicy : NSObject @end
COREDUET_EXPORT @interface _CDInteractionRank : NSObject @end
COREDUET_EXPORT @interface _CDInteractionRecorder : NSObject @end
COREDUET_EXPORT @interface _CDInteractionStore : NSObject @end
COREDUET_EXPORT @interface _CDInteractionStoreNotificationReceiver : NSObject @end
COREDUET_EXPORT @interface _CDInteractionStoreNotifier : NSObject @end
COREDUET_EXPORT @interface _CDLastInFirstOutLock : NSObject @end
COREDUET_EXPORT @interface _CDLogging : NSObject @end
COREDUET_EXPORT @interface _CDMDSearchQueryDelegate : NSObject @end
COREDUET_EXPORT @interface _CDMailIntelligencePETDataCollectionUtilities : NSObject @end
COREDUET_EXPORT @interface _CDMemoryUsageInterval : NSObject @end
COREDUET_EXPORT @interface _CDMemoryUsageIntervalTracker : NSObject @end
COREDUET_EXPORT @interface _CDMultiLevelRateLimiter : NSObject @end
COREDUET_EXPORT @interface _CDObservationCenter : NSObject @end
COREDUET_EXPORT @interface _CDOpenDirectoryUtilities : NSObject @end
COREDUET_EXPORT @interface _CDPInteractionStoreDataHarvester : NSObject @end
COREDUET_EXPORT @interface _CDPModelTuning : NSObject @end
COREDUET_EXPORT @interface _CDPModelTuningState : NSObject @end
COREDUET_EXPORT @interface _CDPPredictionResult : NSObject @end
COREDUET_EXPORT @interface _CDPSerializedDataHarvester : NSObject @end
COREDUET_EXPORT @interface _CDPSimpleDataPoint : NSObject @end
COREDUET_EXPORT @interface _CDPSimpleModel : NSObject @end
COREDUET_EXPORT @interface _CDPSimpleModelParameterManager : NSObject @end
COREDUET_EXPORT @interface _CDPSimpleModelParameterManagerAccountState : NSObject @end
COREDUET_EXPORT @interface _CDPSimpleModelParameterManagerTuningValue : NSObject @end
COREDUET_EXPORT @interface _CDPaths : NSObject @end
COREDUET_EXPORT @interface _CDPeopleSuggester : NSObject @end
COREDUET_EXPORT @interface _CDPeopleSuggesterContext : NSObject @end
COREDUET_EXPORT @interface _CDPeopleSuggesterSettings : NSObject @end
COREDUET_EXPORT @interface _CDPerfMetric : NSObject @end
COREDUET_EXPORT @interface _CDPerfMetricFamily : NSObject @end
COREDUET_EXPORT @interface _CDPeriodicScheduler : NSObject @end
COREDUET_EXPORT @interface _CDPeriodicSchedulerJob : NSObject @end
COREDUET_EXPORT @interface _CDPersistedCoalescingTimer : NSObject @end
COREDUET_EXPORT @interface _CDPersonLinkingDataCollectionTask : NSObject @end
COREDUET_EXPORT @interface _CDPortraitMetadataKey : NSObject @end
COREDUET_EXPORT @interface _CDPortraitStreams : NSObject @end
COREDUET_EXPORT @interface _CDPrivacyPolicy : NSObject @end
COREDUET_EXPORT @interface _CDQueryInteractionAdvisor : NSObject @end
COREDUET_EXPORT @interface _CDRateLimiter : NSObject @end
COREDUET_EXPORT @interface _CDReceiverNotifier : NSObject @end
COREDUET_EXPORT @interface _CDSerializableKeyedData : NSObject @end
COREDUET_EXPORT @interface _CDServerRequest : NSObject @end
COREDUET_EXPORT @interface _CDSharedMemoryKeyValueStore : NSObject @end
COREDUET_EXPORT @interface _CDSiriLearningSettings : NSObject @end
COREDUET_EXPORT @interface _CDSizeMetric : NSObject @end
COREDUET_EXPORT @interface _CDSizeMetricFamily : NSObject @end
COREDUET_EXPORT @interface _CDSleepForAutoSu : NSObject @end
COREDUET_EXPORT @interface _CDSleepPredictor : NSObject @end
COREDUET_EXPORT @interface _CDSleepPredictorMath : NSObject @end
COREDUET_EXPORT @interface _CDSocialInteractionAdvisor : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightCachedContact : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightCoalescedDeletionManager : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightCoalescedDeletionOperation : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightContactResolver : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightDeletionOperation : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightEventIndexer : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightEventIndexerDataSource : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightItemRecorder : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightItemRecorderOperation : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightItemUtils : NSObject @end
COREDUET_EXPORT @interface _CDSpotlightQuerier : NSObject @end
COREDUET_EXPORT @interface _CDStringTokenizer : NSObject @end
COREDUET_EXPORT @interface _CDSuggestedPerson : NSObject @end
COREDUET_EXPORT @interface _CDTemporalInteractionAdvisor : NSObject @end
COREDUET_EXPORT @interface _CDUncachedSentinel : NSObject @end
COREDUET_EXPORT @interface _CDUserActivityCache : NSObject @end
COREDUET_EXPORT @interface _CDVisionSignalGradingDataCollectionTask : NSObject @end
COREDUET_EXPORT @interface _CDXPCCodecs : NSObject @end
COREDUET_EXPORT @interface _CDXPCEventPublisher : NSObject @end
COREDUET_EXPORT @interface _CDXPCEventSubscriber : NSObject @end
COREDUET_EXPORT @interface _DKActivityThrottler : NSObject @end
COREDUET_EXPORT @interface _DKAirPlayPredictionCategory : NSObject @end
COREDUET_EXPORT @interface _DKAirPlayPredictionMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKAlarmMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKAlarmStateCategory : NSObject @end
COREDUET_EXPORT @interface _DKAnyDoubleQuantity : NSObject @end
COREDUET_EXPORT @interface _DKAnyIntegerCategory : NSObject @end
COREDUET_EXPORT @interface _DKAnyStringIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKAppClipUsageMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKAppInstallMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKAppMediaUsageMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKApplicationActivityMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKApplicationMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKAudioMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKAudioRouteCategory : NSObject @end
COREDUET_EXPORT @interface _DKBacklightMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKBatteryPercentageQuantity : NSObject @end
COREDUET_EXPORT @interface _DKBatterySaverMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKBehavioralRuleFeaturesMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKBiomePredicateScanner : NSObject @end
COREDUET_EXPORT @interface _DKBiomePredicateValueScanner : NSObject @end
COREDUET_EXPORT @interface _DKBiomeQuery : NSObject @end
COREDUET_EXPORT @interface _DKBiomeStreamCache : NSObject @end
COREDUET_EXPORT @interface _DKBluetoothMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKBoolCategory : NSObject @end
COREDUET_EXPORT @interface _DKBulletinBoardMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKBundleIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKCKError : NSObject @end
COREDUET_EXPORT @interface _DKCalendarMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKCallMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKChangeSet : NSObject @end
COREDUET_EXPORT @interface _DKCloudUtilities : NSObject @end
COREDUET_EXPORT @interface _DKCompatibility : NSObject @end
COREDUET_EXPORT @interface _DKContactsPrivacyMaintainer : NSObject @end
COREDUET_EXPORT @interface _DKCoreDataStorage : NSObject @end
COREDUET_EXPORT @interface _DKCustomCategory : NSObject @end
COREDUET_EXPORT @interface _DKCustomIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKCustomQuantity : NSObject @end
COREDUET_EXPORT @interface _DKDataProtectionMonitor : NSObject @end
COREDUET_EXPORT @interface _DKDataProtectionStateMonitor : NSObject @end
COREDUET_EXPORT @interface _DKDebugMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDeviceActivityLevelFeedbackMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDeviceActivityStandingQuery : NSObject @end
COREDUET_EXPORT @interface _DKDeviceBatteryPercentageMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDeviceIdMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDeviceIsPluggedInMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDeviceStandbyTimerMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDigitalHealthMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDiscoverabilitySignalsMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDiscoverabilityUsageMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKDiskSubsystemIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKEntityCategory : NSObject @end
COREDUET_EXPORT @interface _DKEventAdapter : NSObject @end
COREDUET_EXPORT @interface _DKEventCKConverter : NSObject @end
COREDUET_EXPORT @interface _DKEventData : NSObject @end
COREDUET_EXPORT @interface _DKEventResultStatsCounter : NSObject @end
COREDUET_EXPORT @interface _DKEventStatsCollection : NSObject @end
COREDUET_EXPORT @interface _DKEventStatsCounter : NSObject @end
COREDUET_EXPORT @interface _DKEventStatsCounterInternal : NSObject @end
COREDUET_EXPORT @interface _DKEventStatsTimerCounter : NSObject @end
COREDUET_EXPORT @interface _DKEventStatsUtilities : NSObject @end
COREDUET_EXPORT @interface _DKEventStream : NSObject @end
COREDUET_EXPORT @interface _DKEventTypeResultStatsCounter : NSObject @end
COREDUET_EXPORT @interface _DKEventTypeStatsCounter : NSObject @end
COREDUET_EXPORT @interface _DKEventTypeStatsTimerCounter : NSObject @end
COREDUET_EXPORT @interface _DKFamilyPredictionMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKHistogram : NSObject @end
COREDUET_EXPORT @interface _DKHomeKitAccessoryControlIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKHomeKitHomeAppViewIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKHomeKitSceneIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKIntentMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKKeyValueStore : NSObject @end
COREDUET_EXPORT @interface _DKKnowledgeStorage : NSObject @end
COREDUET_EXPORT @interface _DKKnowledgeStorageLogging : NSObject @end
COREDUET_EXPORT @interface _DKKnowledgeStorageSimpleKeyValueStore : NSObject @end
COREDUET_EXPORT @interface _DKKnowledgeStore : NSObject @end
COREDUET_EXPORT @interface _DKKnowledgeSyncStorageAssertion : NSObject @end
COREDUET_EXPORT @interface _DKLocalChanges : NSObject @end
COREDUET_EXPORT @interface _DKLocationApplicationActivityMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKLocationIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKLocationMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKMapsShareEtaFeedbackMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKMetadata : NSObject @end
COREDUET_EXPORT @interface _DKMetadataHomeAppView : NSObject @end
COREDUET_EXPORT @interface _DKMetadataHomeKitAccessoryControl : NSObject @end
COREDUET_EXPORT @interface _DKMetadataHomeKitScene : NSObject @end
COREDUET_EXPORT @interface _DKMetadataPersistenceLookupTable : NSObject @end
COREDUET_EXPORT @interface _DKMicroLocationMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKMotionCategory : NSObject @end
COREDUET_EXPORT @interface _DKMotionMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKNotificationEventIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKNotificationUsageMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKNowPlayingMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKObject : NSObject @end
COREDUET_EXPORT @interface _DKObjectFromMOCache : NSObject @end
COREDUET_EXPORT @interface _DKObjectMOConverter : NSObject @end
COREDUET_EXPORT @interface _DKObjectType : NSObject @end
COREDUET_EXPORT @interface _DKObserverEntry : NSObject @end
COREDUET_EXPORT @interface _DKOrientationMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKPeopleSuggesterOutputForSiriNLMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKPeriodMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKPhotosEventStreams : NSObject @end
COREDUET_EXPORT @interface _DKPhotosMetadataKeys : NSObject @end
COREDUET_EXPORT @interface _DKPlatform : NSObject @end
COREDUET_EXPORT @interface _DKPredicateValidator : NSObject @end
COREDUET_EXPORT @interface _DKPredictionQueryFeedback : NSObject @end
COREDUET_EXPORT @interface _DKPredictionTimeline : NSObject @end
COREDUET_EXPORT @interface _DKPredictor : NSObject @end
COREDUET_EXPORT @interface _DKPreferences : NSObject @end
COREDUET_EXPORT @interface _DKPrivacyMaintainer : NSObject @end
COREDUET_EXPORT @interface _DKPrivacyPolicyEnforcer : NSObject @end
COREDUET_EXPORT @interface _DKProtobufMetadata : NSObject @end
COREDUET_EXPORT @interface _DKQuery : NSObject @end
COREDUET_EXPORT @interface _DKRateLimitPolicyEnforcer : NSObject @end
COREDUET_EXPORT @interface _DKRelevantShortcutMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKResourceIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKRoutineLocationCategory : NSObject @end
COREDUET_EXPORT @interface _DKSafariHistoryMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKSearchFeedbackMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKShareSheetFeedbackMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKShareSheetSuggestLessFeedbackMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKSiriIntentEventMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKSiriServiceMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKSource : NSObject @end
COREDUET_EXPORT @interface _DKSourceMOConverter : NSObject @end
COREDUET_EXPORT @interface _DKStandingQueryExecutor : NSObject @end
COREDUET_EXPORT @interface _DKStarkMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKSync2Policy : NSObject @end
COREDUET_EXPORT @interface _DKSync2State : NSObject @end
COREDUET_EXPORT @interface _DKSync3FeaturePolicy : NSObject @end
COREDUET_EXPORT @interface _DKSync3Policy : NSObject @end
COREDUET_EXPORT @interface _DKSync3TransportPolicy : NSObject @end
COREDUET_EXPORT @interface _DKSyncChanges : NSObject @end
COREDUET_EXPORT @interface _DKSyncCloudKitKnowledgeStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncContext : NSObject @end
COREDUET_EXPORT @interface _DKSyncContextObject : NSObject @end
COREDUET_EXPORT @interface _DKSyncContextObjectFactory : NSObject @end
COREDUET_EXPORT @interface _DKSyncCoordinatorLogging : NSObject @end
COREDUET_EXPORT @interface _DKSyncDeletedEventIDs : NSObject @end
COREDUET_EXPORT @interface _DKSyncDownCloudKitKnowledgeStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncErrors : NSObject @end
COREDUET_EXPORT @interface _DKSyncHistory : NSObject @end
COREDUET_EXPORT @interface _DKSyncLocalKnowledgeStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncMetadataStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncPeer : NSObject @end
COREDUET_EXPORT @interface _DKSyncPeerInfo : NSObject @end
COREDUET_EXPORT @interface _DKSyncPeerObserver : NSObject @end
COREDUET_EXPORT @interface _DKSyncPolicy : NSObject @end
COREDUET_EXPORT @interface _DKSyncPowerlog : NSObject @end
COREDUET_EXPORT @interface _DKSyncRapportCommonStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncRapportStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncSerializer : NSObject @end
COREDUET_EXPORT @interface _DKSyncToggle : NSObject @end
COREDUET_EXPORT @interface _DKSyncType : NSObject @end
COREDUET_EXPORT @interface _DKSyncUpCloudKitKnowledgeStorage : NSObject @end
COREDUET_EXPORT @interface _DKSyncUrgencyTracker : NSObject @end
COREDUET_EXPORT @interface _DKSyncWindow : NSObject @end
COREDUET_EXPORT @interface _DKSyncedFeatures : NSObject @end
COREDUET_EXPORT @interface _DKSystemEventStreams : NSObject @end
COREDUET_EXPORT @interface _DKThrottledActivity : NSObject @end
COREDUET_EXPORT @interface _DKTimerMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKTitleIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKTombstoneMetadataKey : NSObject @end
COREDUET_EXPORT @interface _DKTombstoneNotifier : NSObject @end
COREDUET_EXPORT @interface _DKTombstonePolicy : NSObject @end
COREDUET_EXPORT @interface _DKTombstoneRequirement : NSObject @end
COREDUET_EXPORT @interface _DKTopicIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKTristateCategory : NSObject @end
COREDUET_EXPORT @interface _DKUIOrientationCategory : NSObject @end
COREDUET_EXPORT @interface _DKUUIDIdentifier : NSObject @end
COREDUET_EXPORT @interface _DKXPCKnowledgeStore : NSObject @end
COREDUET_EXPORT @interface CloudFamilyAnalysisPETCloudFamilyAnalysisEvent : PBCodable @end
COREDUET_EXPORT @interface CloudFamilyAnalysisPETContactEvent : PBCodable @end
COREDUET_EXPORT @interface CloudFamilyAnalysisPETContactEvents : PBCodable @end
COREDUET_EXPORT @interface FTCPPETInteraction : PBCodable @end
COREDUET_EXPORT @interface FTCPPETInteractionLogEvent : PBCodable @end
COREDUET_EXPORT @interface FTCPPETParticipant : PBCodable @end
COREDUET_EXPORT @interface InteractionAnalysisPETInteractionEvent : PBCodable @end
COREDUET_EXPORT @interface InteractionAnalysisPETInteractionEvents : PBCodable @end
COREDUET_EXPORT @interface MailIntelligencePETContactEvent : PBCodable @end
COREDUET_EXPORT @interface MailIntelligencePETContactEvents : PBCodable @end
COREDUET_EXPORT @interface MailIntelligencePETMailIntelligenceAnalysisEvent : PBCodable @end
COREDUET_EXPORT @interface PersonLinkingLinkedPairEvent : PBCodable @end
COREDUET_EXPORT @interface PersonLinkingPerson : PBCodable @end
COREDUET_EXPORT @interface PersonLinkingPersonPair : PBCodable @end
COREDUET_EXPORT @interface VisionSignalGradingEntry : PBCodable @end
COREDUET_EXPORT @interface VisionSignalGradingVisionGrade : PBCodable @end
COREDUET_EXPORT @interface VisionSignalGradingVisionGradeEvent : PBCodable @end
COREDUET_EXPORT @interface _CDAttachmentRecord : NSManagedObject @end
COREDUET_EXPORT @interface _CDContactRecord : NSManagedObject @end
COREDUET_EXPORT @interface _CDEntityMetadataKey : _CDPortraitMetadataKey @end
COREDUET_EXPORT @interface _CDInteractionRecord : NSManagedObject @end
COREDUET_EXPORT @interface _CDKeywordRecord : NSManagedObject @end
COREDUET_EXPORT @interface _CDMutablePerfMetric : _CDPerfMetric @end
COREDUET_EXPORT @interface _CDMutableSizeMetric : _CDSizeMetric @end
COREDUET_EXPORT @interface _CDRateAndTotalLimiter : _CDRateLimiter @end
COREDUET_EXPORT @interface _CDTopicMetadataKey : _CDPortraitMetadataKey @end
COREDUET_EXPORT @interface _CDVersionRecord : NSManagedObject @end
COREDUET_EXPORT @interface _DKAppActivityStreamTombstoneRequirement : _DKTombstoneRequirement @end
COREDUET_EXPORT @interface _DKAppIntentsStreamTombstoneRequirement : _DKTombstoneRequirement @end
COREDUET_EXPORT @interface _DKAppUsageTombstoneRequirement : _DKTombstoneRequirement @end
COREDUET_EXPORT @interface _DKCategory : _DKObject @end
COREDUET_EXPORT @interface _DKCategoryCache : NSCache @end
COREDUET_EXPORT @interface _DKCategoryType : _DKObjectType @end
COREDUET_EXPORT @interface _DKChangeSetMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKCustomMetadataMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKEligibleForPredictionTombstoneRequirement : _DKTombstoneRequirement @end
COREDUET_EXPORT @interface _DKEvent : _DKObject @end
COREDUET_EXPORT @interface _DKEventQuery : _DKQuery @end
COREDUET_EXPORT @interface _DKEventStreamCache : NSCache @end
COREDUET_EXPORT @interface _DKFetchDatabaseChangesOperation : CKFetchDatabaseChangesOperation @end
COREDUET_EXPORT @interface _DKFetchRecordZoneChangesOperation : CKFetchRecordZoneChangesOperation @end
COREDUET_EXPORT @interface _DKFetchRecordZonesOperation : CKFetchRecordZonesOperation @end
COREDUET_EXPORT @interface _DKHistogramMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKHistogramQuery : _DKQuery @end
COREDUET_EXPORT @interface _DKHistogramValueMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKIdentifier : _DKObject @end
COREDUET_EXPORT @interface _DKIdentifierType : _DKObjectType @end
COREDUET_EXPORT @interface _DKKeyValueMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKModifyRecordZonesOperation : CKModifyRecordZonesOperation @end
COREDUET_EXPORT @interface _DKModifyRecordsOperation : CKModifyRecordsOperation @end
COREDUET_EXPORT @interface _DKObjectMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKPRChangeSet : PBCodable @end
COREDUET_EXPORT @interface _DKPRCompressedChangeSet : PBCodable @end
COREDUET_EXPORT @interface _DKPREvent : PBCodable @end
COREDUET_EXPORT @interface _DKPREventData : PBCodable @end
COREDUET_EXPORT @interface _DKPRMetadata : PBCodable @end
COREDUET_EXPORT @interface _DKPRMetadataEntry : PBCodable @end
COREDUET_EXPORT @interface _DKPRSource : PBCodable @end
COREDUET_EXPORT @interface _DKPRStream : PBCodable @end
COREDUET_EXPORT @interface _DKPRValue : PBCodable @end
COREDUET_EXPORT @interface _DKPRValueType : PBCodable @end
COREDUET_EXPORT @interface _DKQuantity : _DKObject @end
COREDUET_EXPORT @interface _DKQuantityType : _DKObjectType @end
COREDUET_EXPORT @interface _DKQueryOperation : CKQueryOperation @end
COREDUET_EXPORT @interface _DKSourceMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKStructuredMetadataMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKSync2Coordinator : _DKSyncContextObject @end
COREDUET_EXPORT @interface _DKSyncOperation : NSOperation @end
COREDUET_EXPORT @interface _DKSyncPeerMO : NSManagedObject @end
COREDUET_EXPORT @interface _DKSyncPeerStatusTracker : _DKSyncContextObject @end
COREDUET_EXPORT @interface _DKSyncRapportContextStorage : _DKSyncRapportStorage @end
COREDUET_EXPORT @interface _DKSyncRapportKnowledgeStorage : _DKSyncRapportStorage @end
COREDUET_EXPORT @interface _DKSyncStreamsTombstoneRequirement : _DKTombstoneRequirement @end
COREDUET_EXPORT @interface _DKCategoryMO : _DKObjectMO @end
COREDUET_EXPORT @interface _DKEventMO : _DKObjectMO @end
COREDUET_EXPORT @interface _DKIdentifierMO : _DKObjectMO @end
COREDUET_EXPORT @interface _DKPredictionQuery : _DKEventQuery @end
COREDUET_EXPORT @interface _DKQuantityMO : _DKObjectMO @end
COREDUET_EXPORT @interface _DKSyncBlockOperation : _DKSyncOperation @end
COREDUET_EXPORT @interface _DKSyncCompositeOperation : _DKSyncOperation @end
COREDUET_EXPORT @interface _DKPerformSyncDownOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncDownPeerAdditionsOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncDownPeerDeletionsOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncDownPeerOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncUpChangeOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncUpHistoryAdditionsOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncUpHistoryDeletionsOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKPerformSyncUpHistoryOperation : _DKSyncCompositeOperation @end
COREDUET_EXPORT @interface _DKSyncBlockCompositeOperation : _DKSyncCompositeOperation @end

#endif
