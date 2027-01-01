/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreDuet/CoreDuet.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreDuet.m must be compiled with MRC (-fno-objc-arc)"
#endif

COREDUET_EXPORT NSString * const ErrorDomain = @"com.apple.coreduet.people";
COREDUET_EXPORT NSString * const PSStoreChangedNotification = @"PSStoreChangedNotification";
COREDUET_EXPORT NSString * const _CDAppActivitiesKey = @"_CDAppActivitiesKey";
COREDUET_EXPORT NSString * const _CDAppIntentNotification = @"_CDAppIntentNotification";
COREDUET_EXPORT NSString * const _CDAppIntentsBundleIDKey = @"_CDAppIntentsBundleIDKey";
COREDUET_EXPORT NSString * const _CDAppIntentsDeletedGroupIdentifiersKey = @"_CDAppIntentsDeletedGroupIdentifiersKey";
COREDUET_EXPORT NSString * const _CDAppIntentsDeletedIdentifiersKey = @"_CDAppIntentsDeletedIdentifiersKey";
COREDUET_EXPORT NSString * const _CDAppIntentsKey = @"_CDAppIntentsKey";
COREDUET_EXPORT NSString * const _CDAppRelevantShortcutsBundleIDKey = @"_CDAppRelevantShortcutsBundleIDKey";
COREDUET_EXPORT NSString * const _CDAppRelevantShortcutsKey = @"_CDAppRelevantShortcutsKey";
COREDUET_EXPORT NSString * const _CDInteractionMachServiceName = @"com.apple.coreduetd.people";
COREDUET_EXPORT NSString * const _CDInteractionStoreDeleteAllInteractionsNotification = @"_CDInteractionStoreDeleteAllInteractionsNotification";
COREDUET_EXPORT NSString * const _CDInteractionStoreDeletedInteractionsNotification = @"_CDInteractionStoreDeletedInteractionsNotification";
COREDUET_EXPORT NSString * const _CDInteractionStoreRecordedInteractionsNotification = @"_CDInteractionStoreRecordedInteractionsNotification";
COREDUET_EXPORT NSString * const _CDInteractionStoreRecordedShareSheetInteractionDistributedNotification = @"_CDInteractionStoreRecordedShareSheetInteractionNotification";
COREDUET_EXPORT NSString * const _CDInteractionUserMachServiceName = @"com.apple.coreduetd.people.user";
COREDUET_EXPORT NSString * const _CDInteractionsKey = @"_CDInteractionsKey";
COREDUET_EXPORT NSString * const _CDSocialInteractionAdvisorMacMailBundleId = @"com.apple.mail";
COREDUET_EXPORT NSString * const _CDSocialInteractionAdvisorMobileMailBundleId = @"com.apple.mobilemail";
COREDUET_EXPORT NSString * const _CDSpotlightDeletionTypeDomainIdentifiers = @"domainIdentifiers";
COREDUET_EXPORT NSString * const _CDSpotlightDeletionTypeIdentifiers = @"identifiers";
COREDUET_EXPORT NSString * const _CKEventRecordCreationDateKey = @"eventCreationDate";
COREDUET_EXPORT NSString * const _CKEventRecordEncryptedEventKey = @"encryptedEvent";
COREDUET_EXPORT NSString * const _CKEventRecordStreamNameKey = @"streamName";
COREDUET_EXPORT NSString * const _CKEventRecordType = @"DKEvent";
COREDUET_EXPORT NSString * const _DKBiomeEventQueryKey = @"_DKEventQuery";
COREDUET_EXPORT NSString * const _DKChangeSetTypeAddition = @"addition";
COREDUET_EXPORT NSString * const _DKChangeSetTypeDeletion = @"deletion";
COREDUET_EXPORT NSString * const _DKCloudDeviceCountChangedNotification = @"_DKCloudDeviceCountChangedNotification";
COREDUET_EXPORT NSString * const _DKCloudSyncAvailablityChangedNotification = @"_DKCloudSyncAvailablityChangedNotification";
COREDUET_EXPORT NSString * const _DKCloudTransportAvailablityChangedNotification = @"_DKCloudTransportAvailablityChangedNotification";
COREDUET_EXPORT NSString * const _DKDataProtectionClassA = @"NSFileProtectionComplete";
COREDUET_EXPORT NSString * const _DKDataProtectionClassC = @"NSFileProtectionCompleteUntilFirstUserAuthentication";
COREDUET_EXPORT NSString * const _DKDataProtectionClassD = @"NSFileProtectionNone";
COREDUET_EXPORT NSString * const _DKErrorDomain = @"com.apple.coreduet.knowledge";
COREDUET_EXPORT NSString * const _DKEventPropertyNameObjectStringValue = @"valueString";
COREDUET_EXPORT NSString * const _DKFetchDatabaseChangesServerChangeTokenKey = @"FetchDatabaseChangesServerChangeToken";
COREDUET_EXPORT NSString * const _DKHomeKitSourceEventTrigger = @"event-trigger";
COREDUET_EXPORT NSString * const _DKHomeKitSourceFirstParty = @"first-party";
COREDUET_EXPORT NSString * const _DKHomeKitSourceIntentSuggestion = @"intent-suggestion";
COREDUET_EXPORT NSString * const _DKHomeKitSourceInternalRequested = @"internal-requested";
COREDUET_EXPORT NSString * const _DKHomeKitSourceRemoteRequested = @"remote-requested";
COREDUET_EXPORT NSString * const _DKHomeKitSourceSiri = @"siri";
COREDUET_EXPORT NSString * const _DKHomeKitSourceThirdParty = @"third-party";
COREDUET_EXPORT NSString * const _DKHomeKitSourceTimerTrigger = @"timer-trigger";
COREDUET_EXPORT NSString * const _DKHomeKitSourceUnknown = @"unknown";
COREDUET_EXPORT NSString * const _DKHomeKitSourceUser = @"user";
COREDUET_EXPORT NSString * const _DKKnowledgeStorageDidAgeOutEventsNotification = @"_DKKnowledgeStorageDidAgeOutEventsNotification";
COREDUET_EXPORT NSString * const _DKKnowledgeStorageDidDeleteEventsNotification = @"_DKKnowledgeStorageDidDeleteEventsNotification";
COREDUET_EXPORT NSString * const _DKKnowledgeStorageDidInsertEventsNotification = @"_DKKnowledgeStorageDidInsertEventsNotification";
COREDUET_EXPORT NSString * const _DKKnowledgeStorageDidInsertLocalEventsNotification = @"_DKKnowledgeStorageDidInsertLocalEventsNotification";
COREDUET_EXPORT NSString * const _DKKnowledgeStorageDidTombstoneEventsNotification = @"_DKKnowledgeStorageDidTombstoneEventsNotification";
COREDUET_EXPORT NSString * const _DKMachServiceName = @"com.apple.coreduetd.knowledge";
COREDUET_EXPORT NSString * const _DKRapportTransportAvailablityChangedNotification = @"_DKRapportTransportAvailablityChangedNotification";
COREDUET_EXPORT NSString * const _DKSync2CoordinatorDidIdleNotification = @"_DKSync2CoordinatorDidIdleNotification";
COREDUET_EXPORT NSString * const _DKSync2PolicyDidChangeNotification = @"_DKSync2PolicyDidChangeNotification";
COREDUET_EXPORT NSString * const _DKSync3PolicyDidChangeNotification = @"_DKSync3PolicyDidChangeNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidAddRemoteEventsNotification = @"_DKSyncCoordinatorDidAddRemoteEventsNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidApplyRemoteAdditionChangeSetNotification = @"_DKSyncCoordinatorDidApplyRemoteAdditionChangeSetNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidApplyRemoteDeletionChangeSetNotification = @"_DKSyncCoordinatorDidApplyRemoteDeletionChangeSetNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidCreateAdditionChangeSetNotification = @"_DKSyncCoordinatorDidCreateAdditionChangeSetNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidCreateDeletionChangeSetNotification = @"_DKSyncCoordinatorDidCreateDeletionChangeSetNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidDeleteRemoteEventsNotification = @"_DKSyncCoordinatorDidDeleteRemoteEventsNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidInsertLocalAdditionEventsNotification = @"_DKSyncCoordinatorDidInsertLocalAdditionEventsNotification";
COREDUET_EXPORT NSString * const _DKSyncCoordinatorDidInsertLocalDeletionEventsNotification = @"_DKSyncCoordinatorDidInsertLocalDeletionEventsNotification";
COREDUET_EXPORT NSString * const _DKSyncEventStatsCollection = @"knowledge_sync";
COREDUET_EXPORT NSString * const _DKSyncOperationEventStatsCollectionName = @"coreduet_sync2";
COREDUET_EXPORT NSString * const _DKSyncOperationStateDidChangeNotification = @"_DKSyncOperationStateDidChangeNotification";
COREDUET_EXPORT NSString * const _DKSyncPolicyDidChangeNotification = @"_DKSyncPolicyDidChangeNotification";
COREDUET_EXPORT NSString * const _DKSyncUrgencyDidChangeNotification = @"_DKSyncUrgencyDidChangeNotification";
COREDUET_EXPORT NSString * const _DKTombstoneEligibleForPredictionIdentifier = @"_DKTombstoneEligibleForPredictionIdentifier";
COREDUET_EXPORT NSString * const _DKUserLocalMachServiceName = @"com.apple.coreduetd.knowledge.user";
COREDUET_EXPORT NSString * const _DKZoneIDsWithAdditionChangesKey = @"ZoneIDsWithAdditionChanges";
COREDUET_EXPORT NSString * const _DKZoneIDsWithDeletionChangesKey = @"ZoneIDsWithDeletionChanges";
COREDUET_EXPORT NSString * const kCDConsumerIdentifierShareSheet = @"com.apple.peoplesuggester.consumer.sharesheet";
COREDUET_EXPORT NSString * const kCDContextErrorDomain = @"com.apple.coreduetd.context";
COREDUET_EXPORT NSString * const kCDESPDataCollectionKey = @"DataCollection";
COREDUET_EXPORT NSString * const kCDESPEphemeralityInSecondsKey = @"EphemeralityInSeconds";
COREDUET_EXPORT NSString * const kCDESPEventDescriptionKey = @"EventDescription";
COREDUET_EXPORT NSString * const kCDESPEventFormattedNameKey = @"EventFormattedName";
COREDUET_EXPORT NSString * const kCDESPEventNameKey = @"EventName";
COREDUET_EXPORT NSString * const kCDESPEventTypeKey = @"EventType";
COREDUET_EXPORT NSString * const kCDESPIsHistorical = @"IsHistorical";
COREDUET_EXPORT NSString * const kCDESPIsInstant = @"IsInstant";
COREDUET_EXPORT NSString * const kCDESPKnowledgeBaseEventNameKey = @"KnowledgeBaseEventName";
COREDUET_EXPORT NSString * const kCDESPKnowledgeBaseMetadataClassKey = @"KnowledgeBaseMetadataClass";
COREDUET_EXPORT NSString * const kCDESPMonitorClassKey = @"MonitorClass";
COREDUET_EXPORT NSString * const kCDESPPlatformsKey = @"Platforms";
COREDUET_EXPORT NSString * const kCDESPPollingPeriod = @"PollingPeriod";
COREDUET_EXPORT NSString * const kCDESPRateLimitCountKey = @"RateLimitCount";
COREDUET_EXPORT NSString * const kCDESPRateLimitPeriodInSecondsKey = @"RateLimitPeriodInSeconds";
COREDUET_EXPORT NSString * const kCDESPSetupOnDemandKey = @"SetupOnDemand";
COREDUET_EXPORT NSString * const kCDESPShouldSaveCurrentEventOnShutdown = @"ShouldSaveCurrentEventOnShutdown";
COREDUET_EXPORT NSString * const kCDESPTimestampPrecisionInSecondsKey = @"TimestampPrecisionInSeconds";
COREDUET_EXPORT NSString * const kCDESPTotalNumberOfEventsLimitKey = @"TotalNumberOfEventsLimit";
COREDUET_EXPORT NSString * const kCDErrorDomain = @"com.apple.coreduetd";
COREDUET_EXPORT NSString * const kCDPSimpleModelImprovedScoringFunction = @"com.apple.coreduetd.people.social.improved_scoring";
COREDUET_EXPORT NSString * const kCDPSimpleModelMinimumNumberOfInteractions = @"com.apple.coreduetd.people.social.min_nbr_of_interactions";
COREDUET_EXPORT NSString * const kCDPSimpleModelMinimumSeedProportion = @"com.apple.coreduetd.people.social.min_seed_proportion";
COREDUET_EXPORT NSString * const kCDSleepAutoSuExpirationTimeKey = @"expiration_time";
COREDUET_EXPORT NSString * const kCDSleepAutoSuStatusGood = @"ok";
COREDUET_EXPORT NSString * const kCDSleepAutoSuStatusKey = @"sleep_query_status";
COREDUET_EXPORT NSString * const kCDSleepAutoSuStatusNextDayPredictionNotAvailable = @"next_day_prediction_not_available";
COREDUET_EXPORT NSString * const kCDSleepAutoSuStatusTemporarilyNotAvailable = @"temporarily_not_available";
COREDUET_EXPORT NSString * const kCDSleepAutoSuSuEndKey = @"su_end";
COREDUET_EXPORT NSString * const kCDSleepAutoSuSuStartKey = @"su_start";
COREDUET_EXPORT NSString * const kCDSleepAutoSuUnlockKey = @"unlock_start";
COREDUET_EXPORT NSString * const kCDSleepPredictionTuningParameterLongLambdaKey = @"kSleepTuningLong";
COREDUET_EXPORT NSString * const kCDSleepPredictionTuningParameterLongOverShortRatioKey = @"kSleepTuningRatio";
COREDUET_EXPORT NSString * const kCDSleepPredictionTuningParameterShortLambdaKey = @"kSleepTuningShort";
COREDUET_EXPORT NSString * const kCDSleepPredictionTuningParameters = @"kSleepTuningParameters";
COREDUET_EXPORT NSString * const kCDSleepUnrestrictedEndKey = @"unrestricted_sleep_end";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeAppleTV = @"AppleTV";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeHomePod = @"HomePod";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeMac = @"Mac";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeWatch = @"Watch";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeiPad = @"iPad";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeiPhone = @"iPhone";
COREDUET_EXPORT NSString * const kDKSync3PolicyDeviceTypeiPod = @"iPod";
COREDUET_EXPORT NSString * const kDKSyncedFeatureDigitalHealth = @"DigitalHealth";
COREDUET_EXPORT NSString * const kDKSyncedFeatureDigitalHealthClient = @"UsageTracking";
COREDUET_EXPORT NSString * const kDKSyncedFeatureEucalyptus = @"Eucalyptus";
COREDUET_EXPORT NSString * const kDKSyncedFeatureIDSMessageGating = @"IDSMessageGating";
COREDUET_EXPORT NSString * const kDKSyncedFeatureOptimizedBatteryCharging = @"OptimizedBatteryCharging";
COREDUET_EXPORT NSString * const kDKSyncedFeatureSiriPortrait = @"SiriPortrait";
COREDUET_EXPORT NSString * const kDKSyncedFeatureSupergreen = @"Supergreen";
COREDUET_EXPORT NSString * const kDKSyncedFeatureTips = @"Tips";
COREDUET_EXPORT NSString * const kPSStoreChangedMechanismsKey = @"kPSStoreChangedMechanismsKey";
COREDUET_EXPORT NSString * const kSocialInteractionAdvisorLambda = @"SocialInteractionAdvisorLambda";
COREDUET_EXPORT NSString * const kSocialInteractionAdvisorW0 = @"SocialInteractionAdvisorW0";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define COREDUET_STUB_FN(fn) COREDUET_EXPORT void *fn(void) { return NULL; }
COREDUET_STUB_FN(CDPerfMetricEndTiming)
COREDUET_STUB_FN(CDPerfMetricEndTimingAndIncrementErrorCount)
COREDUET_STUB_FN(CDPerfMetricEndTimingAndSetResultCount)
COREDUET_STUB_FN(CDPerfMetricEndTimingAndSetResultCountMaybeIncrementErrorCount)
COREDUET_STUB_FN(CDPerfMetricStartTiming)
COREDUET_STUB_FN(CDSizeMetricAddSize)
COREDUET_STUB_FN(CloudFamilyAnalysisPETCloudFamilyAnalysisEventReadFrom)
COREDUET_STUB_FN(CloudFamilyAnalysisPETContactEventReadFrom)
COREDUET_STUB_FN(CloudFamilyAnalysisPETContactEventsReadFrom)
COREDUET_STUB_FN(FTCPPETInteractionLogEventReadFrom)
COREDUET_STUB_FN(FTCPPETInteractionReadFrom)
COREDUET_STUB_FN(FTCPPETParticipantReadFrom)
COREDUET_STUB_FN(InteractionAnalysisPETInteractionEventReadFrom)
COREDUET_STUB_FN(InteractionAnalysisPETInteractionEventsReadFrom)
COREDUET_STUB_FN(MailIntelligencePETContactEventReadFrom)
COREDUET_STUB_FN(MailIntelligencePETContactEventsReadFrom)
COREDUET_STUB_FN(MailIntelligencePETMailIntelligenceAnalysisEventReadFrom)
COREDUET_STUB_FN(PersonLinkingLinkedPairEventReadFrom)
COREDUET_STUB_FN(PersonLinkingPersonPairReadFrom)
COREDUET_STUB_FN(PersonLinkingPersonReadFrom)
COREDUET_STUB_FN(VisionSignalGradingEntryReadFrom)
COREDUET_STUB_FN(VisionSignalGradingVisionGradeEventReadFrom)
COREDUET_STUB_FN(VisionSignalGradingVisionGradeReadFrom)
COREDUET_STUB_FN(_CDCurrentOrXPCProcessName)
COREDUET_STUB_FN(_CDCurrentProcessName)
COREDUET_STUB_FN(_CDDomainAvailabilityDescription)
COREDUET_STUB_FN(_CDFormattedDate)
COREDUET_STUB_FN(_CDInteractionNSXPCInterface)
COREDUET_STUB_FN(_CDLoggingUUIDAsInteger)
COREDUET_STUB_FN(_CDNormalizedStringFromQueryString)
COREDUET_STUB_FN(_CDPerfMetricInitialize)
COREDUET_STUB_FN(_CDPrettyPrintCollection)
COREDUET_STUB_FN(_CDProcessNameForXPCConnection)
COREDUET_STUB_FN(_CDSizeMetricInitialize)
COREDUET_STUB_FN(_CDStartDateCompare)
COREDUET_STUB_FN(_CDTargetBundleIdForBundleId)
COREDUET_STUB_FN(_DKDaemonInterface)
COREDUET_STUB_FN(_DKPRChangeSetReadFrom)
COREDUET_STUB_FN(_DKPRCompressedChangeSetReadFrom)
COREDUET_STUB_FN(_DKPREventDataReadFrom)
COREDUET_STUB_FN(_DKPREventReadFrom)
COREDUET_STUB_FN(_DKPRMetadataEntryReadFrom)
COREDUET_STUB_FN(_DKPRMetadataReadFrom)
COREDUET_STUB_FN(_DKPRSourceReadFrom)
COREDUET_STUB_FN(_DKPRStreamReadFrom)
COREDUET_STUB_FN(_DKPRValueReadFrom)
COREDUET_STUB_FN(_DKPRValueTypeReadFrom)
COREDUET_STUB_FN(_DKPrivacySensitiveMetadataKeys)
COREDUET_STUB_FN(_DKStringContainsPrivacySensitiveMetadataKey)
COREDUET_STUB_FN(_DKSyncLoggingWindowsDescription)
COREDUET_STUB_FN(_cdcontextstore_signpost_deprecated_api)
COREDUET_STUB_FN(_cdcontextstore_signpost_deregister_begin)
COREDUET_STUB_FN(_cdcontextstore_signpost_deregister_end)
COREDUET_STUB_FN(_cdcontextstore_signpost_evaluateCallback_begin)
COREDUET_STUB_FN(_cdcontextstore_signpost_evaluateCallback_end)
COREDUET_STUB_FN(_cdcontextstore_signpost_get_object_begin)
COREDUET_STUB_FN(_cdcontextstore_signpost_get_object_end)
COREDUET_STUB_FN(_cdcontextstore_signpost_register_begin)
COREDUET_STUB_FN(_cdcontextstore_signpost_register_end)
COREDUET_STUB_FN(_cdcontextstore_signpost_set_object_begin)
COREDUET_STUB_FN(_cdcontextstore_signpost_set_object_end)
COREDUET_STUB_FN(_cdknowledge_isInternal)
COREDUET_STUB_FN(_cdknowledge_signpost_count_begin)
COREDUET_STUB_FN(_cdknowledge_signpost_count_end)
COREDUET_STUB_FN(_cdknowledge_signpost_delete_begin)
COREDUET_STUB_FN(_cdknowledge_signpost_delete_end)
COREDUET_STUB_FN(_cdknowledge_signpost_event_count)
COREDUET_STUB_FN(_cdknowledge_signpost_query_begin)
COREDUET_STUB_FN(_cdknowledge_signpost_query_end)
COREDUET_STUB_FN(_cdknowledge_signpost_save_begin)
COREDUET_STUB_FN(_cdknowledge_signpost_save_end)
COREDUET_STUB_FN(_isTimeRestrictionOverwritten)
COREDUET_STUB_FN(_streamNameFromStreams)
COREDUET_STUB_FN(bucket_name_for_timing)
COREDUET_STUB_FN(cd_dispatch_async_xpc)
COREDUET_STUB_FN(ceilDateWithOffset)
COREDUET_STUB_FN(contactIdTypeToString)
COREDUET_STUB_FN(convert1dReversedBitPatternTo2dArray)
COREDUET_STUB_FN(convert2dArrayTo1dReversedBitPattern)
COREDUET_STUB_FN(cumulateSleepWakeProbability)
COREDUET_STUB_FN(directionToString)
COREDUET_STUB_FN(findAutoSuPlanByProbability)
COREDUET_STUB_FN(floorDateWithOffset)
COREDUET_STUB_FN(getMaxInterval)
COREDUET_STUB_FN(get_memory_usage)
COREDUET_STUB_FN(mechanismToString)
COREDUET_STUB_FN(meetingStatusToString)
COREDUET_STUB_FN(reasonToString)
COREDUET_STUB_FN(resolve)
COREDUET_STUB_FN(setClassesForCDInteractionXPCInterface)
COREDUET_STUB_FN(sleepPrediction)
COREDUET_STUB_FN(sleepPredictionWithParams)
COREDUET_STUB_FN(sleepPredictionWithParams1)
COREDUET_STUB_FN(sleepPredictionWithParams2)
COREDUET_STUB_FN(validatePastDetection)
#undef COREDUET_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
COREDUET_EXPORT const void *DaysPerBatch = NULL;
COREDUET_EXPORT const void *MaxBatches = NULL;
COREDUET_EXPORT const char *const _CDInteractionStoreInteractionDeletedXPCEventStreamName = "com.apple.coreduetinteraction.interaction-deleted";
COREDUET_EXPORT const char *const _CDInteractionStoreInteractionRecordedXPCEventStreamName = "com.apple.coreduetinteraction.interaction-recorded";
COREDUET_EXPORT const void *_CDInteractionUserConnectionOptions = NULL;
COREDUET_EXPORT const char *const _CDPeriodicSchedulerDefaultQueueName = "com.apple.coreduet.job.defaultQueue";
COREDUET_EXPORT const char *const _CDReceiverXPCEventStreamName = "com.apple.coreduet.xpc.receiver";
COREDUET_EXPORT const void *_DKAlarmStateCategoryValue = NULL;
COREDUET_EXPORT const void *_DKAudioRouteCategoryValue = NULL;
COREDUET_EXPORT const void *_DKEventQueryAllDevices = NULL;
COREDUET_EXPORT const void *_DKEventQueryOnlyLocalDevice = NULL;
COREDUET_EXPORT const void *_DKEventQueryOnlyRemoteDevices = NULL;
COREDUET_EXPORT const void *_DKEventQueryPerformanceTesting = NULL;
COREDUET_EXPORT const void *_DKKnowledgeStorageLoggingDistributedNotificationThrottleInSeconds = NULL;
COREDUET_EXPORT const void *_DKMotionCategoryValue = NULL;
COREDUET_EXPORT const void *_DKQueryLoggingEnabled = NULL;
COREDUET_EXPORT const void *_DKRoutineLocationCategoryValue = NULL;
COREDUET_EXPORT const void *_DKSyncCoordinatorLoggingDistributedNotificationThrottleInSeconds = NULL;
COREDUET_EXPORT const void *_DKTristateCategoryValue = NULL;
COREDUET_EXPORT const void *_DKUIOrientationCategoryValue = NULL;
COREDUET_EXPORT const void *active_memory_limit = NULL;
COREDUET_EXPORT const void *batchSize = NULL;
COREDUET_EXPORT const void *cacheSizeMultiplier = NULL;
COREDUET_EXPORT const void *dispatchDebounceTime = NULL;
COREDUET_EXPORT const void *earlyAggregate = NULL;
COREDUET_EXPORT const void *kCDBitmapActiveValue = NULL;
COREDUET_EXPORT const void *kCDBitmapInactiveValue = NULL;
COREDUET_EXPORT const void *kCDBitmapMissingValue = NULL;
COREDUET_EXPORT const void *kCDConstantHourSeconds = NULL;
COREDUET_EXPORT const void *kCDConstantNumSlotPerDay = NULL;
COREDUET_EXPORT const void *kCDConstantSleepDayAlignment = NULL;
COREDUET_EXPORT const void *kCDConstantSleepDaysPerWeek = NULL;
COREDUET_EXPORT const void *kCDConstantSleepLongLambda = NULL;
COREDUET_EXPORT const void *kCDConstantSleepLongMaxCount = NULL;
COREDUET_EXPORT const void *kCDConstantSleepLongMinCount = NULL;
COREDUET_EXPORT const void *kCDConstantSleepLongOverShortRatio = NULL;
COREDUET_EXPORT const void *kCDConstantSleepRequestedDays = NULL;
COREDUET_EXPORT const void *kCDConstantSleepShortLambda = NULL;
COREDUET_EXPORT const void *kCDConstantSleepShortMaxCount = NULL;
COREDUET_EXPORT const void *kCDConstantSleepShortMinCount = NULL;
COREDUET_EXPORT const void *kCDFailedToArchiveObjectError = NULL;
COREDUET_EXPORT const void *kCDInternalFailureError = NULL;
COREDUET_EXPORT const void *kCDInvalidArgumentError = NULL;
COREDUET_EXPORT const void *kCDInvalidEventError = NULL;
COREDUET_EXPORT const void *kCDLockeventUnlockedValue = NULL;
COREDUET_EXPORT const void *kCDMinumumPredictedSleepTime = NULL;
COREDUET_EXPORT const void *kCDMissingDelegateError = NULL;
COREDUET_EXPORT const void *kCDMissingPublisherError = NULL;
COREDUET_EXPORT const void *kCDProbabilityThreshold = NULL;
COREDUET_EXPORT const void *kCDTemporaryError = NULL;
COREDUET_EXPORT const void *kCDUnknownClientError = NULL;
COREDUET_EXPORT const void *kCDUnknownProxyError = NULL;
COREDUET_EXPORT const void *kCDXPCSendError = NULL;
COREDUET_EXPORT const char *const kComplicationPushLimitsResetNotification = "com.apple.coreduet.complications.pushLimits";
COREDUET_EXPORT const void *kQueryTimeout = NULL;
COREDUET_EXPORT const void *recordInteractionsAsync = NULL;

static inline void CoreDuetForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define COREDUET_FWD_CLASS(Cls) \
	COREDUET_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { CoreDuetForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { CoreDuetForwardInvocation(self, inv); } \
	@end

COREDUET_FWD_CLASS(CDMonitorManager)
COREDUET_FWD_CLASS(_CDAdvisedInteraction)
COREDUET_FWD_CLASS(_CDAttachment)
COREDUET_FWD_CLASS(_CDAutoSuCache)
COREDUET_FWD_CLASS(_CDAutoSuConfig)
COREDUET_FWD_CLASS(_CDCacheCandidate)
COREDUET_FWD_CLASS(_CDCachedPeopleSuggestion)
COREDUET_FWD_CLASS(_CDCandidateInteractionTaxonomy)
COREDUET_FWD_CLASS(_CDComplications)
COREDUET_FWD_CLASS(_CDConstants)
COREDUET_FWD_CLASS(_CDContact)
COREDUET_FWD_CLASS(_CDContactChangeHistoryEventVisitor)
COREDUET_FWD_CLASS(_CDContactResolver)
COREDUET_FWD_CLASS(_CDContactStatistics)
COREDUET_FWD_CLASS(_CDDataCollection)
COREDUET_FWD_CLASS(_CDDataCollectionAnonymizer)
COREDUET_FWD_CLASS(_CDDataCollectionSession)
COREDUET_FWD_CLASS(_CDDataCollectionUtilities)
COREDUET_FWD_CLASS(_CDDateRange)
COREDUET_FWD_CLASS(_CDDecommissionUtils)
COREDUET_FWD_CLASS(_CDDeviceInfo)
COREDUET_FWD_CLASS(_CDEntitlementsUtilities)
COREDUET_FWD_CLASS(_CDErrorUtilities)
COREDUET_FWD_CLASS(_CDEventHandlerForActivityLevel)
COREDUET_FWD_CLASS(_CDEventHandlerForAppInFocus)
COREDUET_FWD_CLASS(_CDEventHandlerForDefaultPairedNearby)
COREDUET_FWD_CLASS(_CDEventHandlerForWatchNearby)
COREDUET_FWD_CLASS(_CDEventIndexerBookmark)
COREDUET_FWD_CLASS(_CDEventIndexerContext)
COREDUET_FWD_CLASS(_CDEventStream)
COREDUET_FWD_CLASS(_CDEventStreamProperties)
COREDUET_FWD_CLASS(_CDEventStreams)
COREDUET_FWD_CLASS(_CDEventStreamsRegister)
COREDUET_FWD_CLASS(_CDFileUtility)
COREDUET_FWD_CLASS(_CDGenericInteractionRanker)
COREDUET_FWD_CLASS(_CDHashUtilities)
COREDUET_FWD_CLASS(_CDHomeManagerUtilities)
COREDUET_FWD_CLASS(_CDInBedDetection)
COREDUET_FWD_CLASS(_CDInBedDetector)
COREDUET_FWD_CLASS(_CDInteraction)
COREDUET_FWD_CLASS(_CDInteractionAdviceEngine)
COREDUET_FWD_CLASS(_CDInteractionAdvisor)
COREDUET_FWD_CLASS(_CDInteractionAdvisorSettings)
COREDUET_FWD_CLASS(_CDInteractionAdvisorSimple)
COREDUET_FWD_CLASS(_CDInteractionAdvisorUtils)
COREDUET_FWD_CLASS(_CDInteractionCache)
COREDUET_FWD_CLASS(_CDInteractionFeedbackLogger)
COREDUET_FWD_CLASS(_CDInteractionHarvester)
COREDUET_FWD_CLASS(_CDInteractionPolicies)
COREDUET_FWD_CLASS(_CDInteractionPolicy)
COREDUET_FWD_CLASS(_CDInteractionRank)
COREDUET_FWD_CLASS(_CDInteractionRecorder)
COREDUET_FWD_CLASS(_CDInteractionStore)
COREDUET_FWD_CLASS(_CDInteractionStoreNotificationReceiver)
COREDUET_FWD_CLASS(_CDInteractionStoreNotifier)
COREDUET_FWD_CLASS(_CDLastInFirstOutLock)
COREDUET_FWD_CLASS(_CDLogging)
COREDUET_FWD_CLASS(_CDMDSearchQueryDelegate)
COREDUET_FWD_CLASS(_CDMailIntelligencePETDataCollectionUtilities)
COREDUET_FWD_CLASS(_CDMemoryUsageInterval)
COREDUET_FWD_CLASS(_CDMemoryUsageIntervalTracker)
COREDUET_FWD_CLASS(_CDMultiLevelRateLimiter)
COREDUET_FWD_CLASS(_CDObservationCenter)
COREDUET_FWD_CLASS(_CDOpenDirectoryUtilities)
COREDUET_FWD_CLASS(_CDPInteractionStoreDataHarvester)
COREDUET_FWD_CLASS(_CDPModelTuning)
COREDUET_FWD_CLASS(_CDPModelTuningState)
COREDUET_FWD_CLASS(_CDPPredictionResult)
COREDUET_FWD_CLASS(_CDPSerializedDataHarvester)
COREDUET_FWD_CLASS(_CDPSimpleDataPoint)
COREDUET_FWD_CLASS(_CDPSimpleModel)
COREDUET_FWD_CLASS(_CDPSimpleModelParameterManager)
COREDUET_FWD_CLASS(_CDPSimpleModelParameterManagerAccountState)
COREDUET_FWD_CLASS(_CDPSimpleModelParameterManagerTuningValue)
COREDUET_FWD_CLASS(_CDPaths)
COREDUET_FWD_CLASS(_CDPeopleSuggester)
COREDUET_FWD_CLASS(_CDPeopleSuggesterContext)
COREDUET_FWD_CLASS(_CDPeopleSuggesterSettings)
COREDUET_FWD_CLASS(_CDPerfMetric)
COREDUET_FWD_CLASS(_CDPerfMetricFamily)
COREDUET_FWD_CLASS(_CDPeriodicScheduler)
COREDUET_FWD_CLASS(_CDPeriodicSchedulerJob)
COREDUET_FWD_CLASS(_CDPersistedCoalescingTimer)
COREDUET_FWD_CLASS(_CDPersonLinkingDataCollectionTask)
COREDUET_FWD_CLASS(_CDPortraitMetadataKey)
COREDUET_FWD_CLASS(_CDPortraitStreams)
COREDUET_FWD_CLASS(_CDPrivacyPolicy)
COREDUET_FWD_CLASS(_CDQueryInteractionAdvisor)
COREDUET_FWD_CLASS(_CDRateLimiter)
COREDUET_FWD_CLASS(_CDReceiverNotifier)
COREDUET_FWD_CLASS(_CDSerializableKeyedData)
COREDUET_FWD_CLASS(_CDServerRequest)
COREDUET_FWD_CLASS(_CDSharedMemoryKeyValueStore)
COREDUET_FWD_CLASS(_CDSiriLearningSettings)
COREDUET_FWD_CLASS(_CDSizeMetric)
COREDUET_FWD_CLASS(_CDSizeMetricFamily)
COREDUET_FWD_CLASS(_CDSleepForAutoSu)
COREDUET_FWD_CLASS(_CDSleepPredictor)
COREDUET_FWD_CLASS(_CDSleepPredictorMath)
COREDUET_FWD_CLASS(_CDSocialInteractionAdvisor)
COREDUET_FWD_CLASS(_CDSpotlightCachedContact)
COREDUET_FWD_CLASS(_CDSpotlightCoalescedDeletionManager)
COREDUET_FWD_CLASS(_CDSpotlightCoalescedDeletionOperation)
COREDUET_FWD_CLASS(_CDSpotlightContactResolver)
COREDUET_FWD_CLASS(_CDSpotlightDeletionOperation)
COREDUET_FWD_CLASS(_CDSpotlightEventIndexer)
COREDUET_FWD_CLASS(_CDSpotlightEventIndexerDataSource)
COREDUET_FWD_CLASS(_CDSpotlightItemRecorder)
COREDUET_FWD_CLASS(_CDSpotlightItemRecorderOperation)
COREDUET_FWD_CLASS(_CDSpotlightItemUtils)
COREDUET_FWD_CLASS(_CDSpotlightQuerier)
COREDUET_FWD_CLASS(_CDStringTokenizer)
COREDUET_FWD_CLASS(_CDSuggestedPerson)
COREDUET_FWD_CLASS(_CDTemporalInteractionAdvisor)
COREDUET_FWD_CLASS(_CDUncachedSentinel)
COREDUET_FWD_CLASS(_CDUserActivityCache)
COREDUET_FWD_CLASS(_CDVisionSignalGradingDataCollectionTask)
COREDUET_FWD_CLASS(_CDXPCCodecs)
COREDUET_FWD_CLASS(_CDXPCEventPublisher)
COREDUET_FWD_CLASS(_CDXPCEventSubscriber)
COREDUET_FWD_CLASS(_DKActivityThrottler)
COREDUET_FWD_CLASS(_DKAirPlayPredictionCategory)
COREDUET_FWD_CLASS(_DKAirPlayPredictionMetadataKey)
COREDUET_FWD_CLASS(_DKAlarmMetadataKey)
COREDUET_FWD_CLASS(_DKAlarmStateCategory)
COREDUET_FWD_CLASS(_DKAnyDoubleQuantity)
COREDUET_FWD_CLASS(_DKAnyIntegerCategory)
COREDUET_FWD_CLASS(_DKAnyStringIdentifier)
COREDUET_FWD_CLASS(_DKAppClipUsageMetadataKey)
COREDUET_FWD_CLASS(_DKAppInstallMetadataKey)
COREDUET_FWD_CLASS(_DKAppMediaUsageMetadataKey)
COREDUET_FWD_CLASS(_DKApplicationActivityMetadataKey)
COREDUET_FWD_CLASS(_DKApplicationMetadataKey)
COREDUET_FWD_CLASS(_DKAudioMetadataKey)
COREDUET_FWD_CLASS(_DKAudioRouteCategory)
COREDUET_FWD_CLASS(_DKBacklightMetadataKey)
COREDUET_FWD_CLASS(_DKBatteryPercentageQuantity)
COREDUET_FWD_CLASS(_DKBatterySaverMetadataKey)
COREDUET_FWD_CLASS(_DKBehavioralRuleFeaturesMetadataKey)
COREDUET_FWD_CLASS(_DKBiomePredicateScanner)
COREDUET_FWD_CLASS(_DKBiomePredicateValueScanner)
COREDUET_FWD_CLASS(_DKBiomeQuery)
COREDUET_FWD_CLASS(_DKBiomeStreamCache)
COREDUET_FWD_CLASS(_DKBluetoothMetadataKey)
COREDUET_FWD_CLASS(_DKBoolCategory)
COREDUET_FWD_CLASS(_DKBulletinBoardMetadataKey)
COREDUET_FWD_CLASS(_DKBundleIdentifier)
COREDUET_FWD_CLASS(_DKCKError)
COREDUET_FWD_CLASS(_DKCalendarMetadataKey)
COREDUET_FWD_CLASS(_DKCallMetadataKey)
COREDUET_FWD_CLASS(_DKChangeSet)
COREDUET_FWD_CLASS(_DKCloudUtilities)
COREDUET_FWD_CLASS(_DKCompatibility)
COREDUET_FWD_CLASS(_DKContactsPrivacyMaintainer)
COREDUET_FWD_CLASS(_DKCoreDataStorage)
COREDUET_FWD_CLASS(_DKCustomCategory)
COREDUET_FWD_CLASS(_DKCustomIdentifier)
COREDUET_FWD_CLASS(_DKCustomQuantity)
COREDUET_FWD_CLASS(_DKDataProtectionMonitor)
COREDUET_FWD_CLASS(_DKDataProtectionStateMonitor)
COREDUET_FWD_CLASS(_DKDebugMetadataKey)
COREDUET_FWD_CLASS(_DKDeviceActivityLevelFeedbackMetadataKey)
COREDUET_FWD_CLASS(_DKDeviceActivityStandingQuery)
COREDUET_FWD_CLASS(_DKDeviceBatteryPercentageMetadataKey)
COREDUET_FWD_CLASS(_DKDeviceIdMetadataKey)
COREDUET_FWD_CLASS(_DKDeviceIsPluggedInMetadataKey)
COREDUET_FWD_CLASS(_DKDeviceStandbyTimerMetadataKey)
COREDUET_FWD_CLASS(_DKDigitalHealthMetadataKey)
COREDUET_FWD_CLASS(_DKDiscoverabilitySignalsMetadataKey)
COREDUET_FWD_CLASS(_DKDiscoverabilityUsageMetadataKey)
COREDUET_FWD_CLASS(_DKDiskSubsystemIdentifier)
COREDUET_FWD_CLASS(_DKEntityCategory)
COREDUET_FWD_CLASS(_DKEventAdapter)
COREDUET_FWD_CLASS(_DKEventCKConverter)
COREDUET_FWD_CLASS(_DKEventData)
COREDUET_FWD_CLASS(_DKEventResultStatsCounter)
COREDUET_FWD_CLASS(_DKEventStatsCollection)
COREDUET_FWD_CLASS(_DKEventStatsCounter)
COREDUET_FWD_CLASS(_DKEventStatsCounterInternal)
COREDUET_FWD_CLASS(_DKEventStatsTimerCounter)
COREDUET_FWD_CLASS(_DKEventStatsUtilities)
COREDUET_FWD_CLASS(_DKEventStream)
COREDUET_FWD_CLASS(_DKEventTypeResultStatsCounter)
COREDUET_FWD_CLASS(_DKEventTypeStatsCounter)
COREDUET_FWD_CLASS(_DKEventTypeStatsTimerCounter)
COREDUET_FWD_CLASS(_DKFamilyPredictionMetadataKey)
COREDUET_FWD_CLASS(_DKHistogram)
COREDUET_FWD_CLASS(_DKHomeKitAccessoryControlIdentifier)
COREDUET_FWD_CLASS(_DKHomeKitHomeAppViewIdentifier)
COREDUET_FWD_CLASS(_DKHomeKitSceneIdentifier)
COREDUET_FWD_CLASS(_DKIntentMetadataKey)
COREDUET_FWD_CLASS(_DKKeyValueStore)
COREDUET_FWD_CLASS(_DKKnowledgeStorage)
COREDUET_FWD_CLASS(_DKKnowledgeStorageLogging)
COREDUET_FWD_CLASS(_DKKnowledgeStorageSimpleKeyValueStore)
COREDUET_FWD_CLASS(_DKKnowledgeStore)
COREDUET_FWD_CLASS(_DKKnowledgeSyncStorageAssertion)
COREDUET_FWD_CLASS(_DKLocalChanges)
COREDUET_FWD_CLASS(_DKLocationApplicationActivityMetadataKey)
COREDUET_FWD_CLASS(_DKLocationIdentifier)
COREDUET_FWD_CLASS(_DKLocationMetadataKey)
COREDUET_FWD_CLASS(_DKMapsShareEtaFeedbackMetadataKey)
COREDUET_FWD_CLASS(_DKMetadata)
COREDUET_FWD_CLASS(_DKMetadataHomeAppView)
COREDUET_FWD_CLASS(_DKMetadataHomeKitAccessoryControl)
COREDUET_FWD_CLASS(_DKMetadataHomeKitScene)
COREDUET_FWD_CLASS(_DKMetadataPersistenceLookupTable)
COREDUET_FWD_CLASS(_DKMicroLocationMetadataKey)
COREDUET_FWD_CLASS(_DKMotionCategory)
COREDUET_FWD_CLASS(_DKMotionMetadataKey)
COREDUET_FWD_CLASS(_DKNotificationEventIdentifier)
COREDUET_FWD_CLASS(_DKNotificationUsageMetadataKey)
COREDUET_FWD_CLASS(_DKNowPlayingMetadataKey)
COREDUET_FWD_CLASS(_DKObject)
COREDUET_FWD_CLASS(_DKObjectFromMOCache)
COREDUET_FWD_CLASS(_DKObjectMOConverter)
COREDUET_FWD_CLASS(_DKObjectType)
COREDUET_FWD_CLASS(_DKObserverEntry)
COREDUET_FWD_CLASS(_DKOrientationMetadataKey)
COREDUET_FWD_CLASS(_DKPeopleSuggesterOutputForSiriNLMetadataKey)
COREDUET_FWD_CLASS(_DKPeriodMetadataKey)
COREDUET_FWD_CLASS(_DKPhotosEventStreams)
COREDUET_FWD_CLASS(_DKPhotosMetadataKeys)
COREDUET_FWD_CLASS(_DKPlatform)
COREDUET_FWD_CLASS(_DKPredicateValidator)
COREDUET_FWD_CLASS(_DKPredictionQueryFeedback)
COREDUET_FWD_CLASS(_DKPredictionTimeline)
COREDUET_FWD_CLASS(_DKPredictor)
COREDUET_FWD_CLASS(_DKPreferences)
COREDUET_FWD_CLASS(_DKPrivacyMaintainer)
COREDUET_FWD_CLASS(_DKPrivacyPolicyEnforcer)
COREDUET_FWD_CLASS(_DKProtobufMetadata)
COREDUET_FWD_CLASS(_DKQuery)
COREDUET_FWD_CLASS(_DKRateLimitPolicyEnforcer)
COREDUET_FWD_CLASS(_DKRelevantShortcutMetadataKey)
COREDUET_FWD_CLASS(_DKResourceIdentifier)
COREDUET_FWD_CLASS(_DKRoutineLocationCategory)
COREDUET_FWD_CLASS(_DKSafariHistoryMetadataKey)
COREDUET_FWD_CLASS(_DKSearchFeedbackMetadataKey)
COREDUET_FWD_CLASS(_DKShareSheetFeedbackMetadataKey)
COREDUET_FWD_CLASS(_DKShareSheetSuggestLessFeedbackMetadataKey)
COREDUET_FWD_CLASS(_DKSiriIntentEventMetadataKey)
COREDUET_FWD_CLASS(_DKSiriServiceMetadataKey)
COREDUET_FWD_CLASS(_DKSource)
COREDUET_FWD_CLASS(_DKSourceMOConverter)
COREDUET_FWD_CLASS(_DKStandingQueryExecutor)
COREDUET_FWD_CLASS(_DKStarkMetadataKey)
COREDUET_FWD_CLASS(_DKSync2Policy)
COREDUET_FWD_CLASS(_DKSync2State)
COREDUET_FWD_CLASS(_DKSync3FeaturePolicy)
COREDUET_FWD_CLASS(_DKSync3Policy)
COREDUET_FWD_CLASS(_DKSync3TransportPolicy)
COREDUET_FWD_CLASS(_DKSyncChanges)
COREDUET_FWD_CLASS(_DKSyncCloudKitKnowledgeStorage)
COREDUET_FWD_CLASS(_DKSyncContext)
COREDUET_FWD_CLASS(_DKSyncContextObject)
COREDUET_FWD_CLASS(_DKSyncContextObjectFactory)
COREDUET_FWD_CLASS(_DKSyncCoordinatorLogging)
COREDUET_FWD_CLASS(_DKSyncDeletedEventIDs)
COREDUET_FWD_CLASS(_DKSyncDownCloudKitKnowledgeStorage)
COREDUET_FWD_CLASS(_DKSyncErrors)
COREDUET_FWD_CLASS(_DKSyncHistory)
COREDUET_FWD_CLASS(_DKSyncLocalKnowledgeStorage)
COREDUET_FWD_CLASS(_DKSyncMetadataStorage)
COREDUET_FWD_CLASS(_DKSyncPeer)
COREDUET_FWD_CLASS(_DKSyncPeerInfo)
COREDUET_FWD_CLASS(_DKSyncPeerObserver)
COREDUET_FWD_CLASS(_DKSyncPolicy)
COREDUET_FWD_CLASS(_DKSyncPowerlog)
COREDUET_FWD_CLASS(_DKSyncRapportCommonStorage)
COREDUET_FWD_CLASS(_DKSyncRapportStorage)
COREDUET_FWD_CLASS(_DKSyncSerializer)
COREDUET_FWD_CLASS(_DKSyncToggle)
COREDUET_FWD_CLASS(_DKSyncType)
COREDUET_FWD_CLASS(_DKSyncUpCloudKitKnowledgeStorage)
COREDUET_FWD_CLASS(_DKSyncUrgencyTracker)
COREDUET_FWD_CLASS(_DKSyncWindow)
COREDUET_FWD_CLASS(_DKSyncedFeatures)
COREDUET_FWD_CLASS(_DKSystemEventStreams)
COREDUET_FWD_CLASS(_DKThrottledActivity)
COREDUET_FWD_CLASS(_DKTimerMetadataKey)
COREDUET_FWD_CLASS(_DKTitleIdentifier)
COREDUET_FWD_CLASS(_DKTombstoneMetadataKey)
COREDUET_FWD_CLASS(_DKTombstoneNotifier)
COREDUET_FWD_CLASS(_DKTombstonePolicy)
COREDUET_FWD_CLASS(_DKTombstoneRequirement)
COREDUET_FWD_CLASS(_DKTopicIdentifier)
COREDUET_FWD_CLASS(_DKTristateCategory)
COREDUET_FWD_CLASS(_DKUIOrientationCategory)
COREDUET_FWD_CLASS(_DKUUIDIdentifier)
COREDUET_FWD_CLASS(_DKXPCKnowledgeStore)
COREDUET_FWD_CLASS(CloudFamilyAnalysisPETCloudFamilyAnalysisEvent)
COREDUET_FWD_CLASS(CloudFamilyAnalysisPETContactEvent)
COREDUET_FWD_CLASS(CloudFamilyAnalysisPETContactEvents)
COREDUET_FWD_CLASS(FTCPPETInteraction)
COREDUET_FWD_CLASS(FTCPPETInteractionLogEvent)
COREDUET_FWD_CLASS(FTCPPETParticipant)
COREDUET_FWD_CLASS(InteractionAnalysisPETInteractionEvent)
COREDUET_FWD_CLASS(InteractionAnalysisPETInteractionEvents)
COREDUET_FWD_CLASS(MailIntelligencePETContactEvent)
COREDUET_FWD_CLASS(MailIntelligencePETContactEvents)
COREDUET_FWD_CLASS(MailIntelligencePETMailIntelligenceAnalysisEvent)
COREDUET_FWD_CLASS(PersonLinkingLinkedPairEvent)
COREDUET_FWD_CLASS(PersonLinkingPerson)
COREDUET_FWD_CLASS(PersonLinkingPersonPair)
COREDUET_FWD_CLASS(VisionSignalGradingEntry)
COREDUET_FWD_CLASS(VisionSignalGradingVisionGrade)
COREDUET_FWD_CLASS(VisionSignalGradingVisionGradeEvent)
COREDUET_FWD_CLASS(_CDAttachmentRecord)
COREDUET_FWD_CLASS(_CDContactRecord)
COREDUET_FWD_CLASS(_CDEntityMetadataKey)
COREDUET_FWD_CLASS(_CDInteractionRecord)
COREDUET_FWD_CLASS(_CDKeywordRecord)
COREDUET_FWD_CLASS(_CDMutablePerfMetric)
COREDUET_FWD_CLASS(_CDMutableSizeMetric)
COREDUET_FWD_CLASS(_CDRateAndTotalLimiter)
COREDUET_FWD_CLASS(_CDTopicMetadataKey)
COREDUET_FWD_CLASS(_CDVersionRecord)
COREDUET_FWD_CLASS(_DKAppActivityStreamTombstoneRequirement)
COREDUET_FWD_CLASS(_DKAppIntentsStreamTombstoneRequirement)
COREDUET_FWD_CLASS(_DKAppUsageTombstoneRequirement)
COREDUET_FWD_CLASS(_DKCategory)
COREDUET_FWD_CLASS(_DKCategoryCache)
COREDUET_FWD_CLASS(_DKCategoryType)
COREDUET_FWD_CLASS(_DKChangeSetMO)
COREDUET_FWD_CLASS(_DKCustomMetadataMO)
COREDUET_FWD_CLASS(_DKEligibleForPredictionTombstoneRequirement)
COREDUET_FWD_CLASS(_DKEvent)
COREDUET_FWD_CLASS(_DKEventQuery)
COREDUET_FWD_CLASS(_DKEventStreamCache)
COREDUET_FWD_CLASS(_DKFetchDatabaseChangesOperation)
COREDUET_FWD_CLASS(_DKFetchRecordZoneChangesOperation)
COREDUET_FWD_CLASS(_DKFetchRecordZonesOperation)
COREDUET_FWD_CLASS(_DKHistogramMO)
COREDUET_FWD_CLASS(_DKHistogramQuery)
COREDUET_FWD_CLASS(_DKHistogramValueMO)
COREDUET_FWD_CLASS(_DKIdentifier)
COREDUET_FWD_CLASS(_DKIdentifierType)
COREDUET_FWD_CLASS(_DKKeyValueMO)
COREDUET_FWD_CLASS(_DKModifyRecordZonesOperation)
COREDUET_FWD_CLASS(_DKModifyRecordsOperation)
COREDUET_FWD_CLASS(_DKObjectMO)
COREDUET_FWD_CLASS(_DKPRChangeSet)
COREDUET_FWD_CLASS(_DKPRCompressedChangeSet)
COREDUET_FWD_CLASS(_DKPREvent)
COREDUET_FWD_CLASS(_DKPREventData)
COREDUET_FWD_CLASS(_DKPRMetadata)
COREDUET_FWD_CLASS(_DKPRMetadataEntry)
COREDUET_FWD_CLASS(_DKPRSource)
COREDUET_FWD_CLASS(_DKPRStream)
COREDUET_FWD_CLASS(_DKPRValue)
COREDUET_FWD_CLASS(_DKPRValueType)
COREDUET_FWD_CLASS(_DKQuantity)
COREDUET_FWD_CLASS(_DKQuantityType)
COREDUET_FWD_CLASS(_DKQueryOperation)
COREDUET_FWD_CLASS(_DKSourceMO)
COREDUET_FWD_CLASS(_DKStructuredMetadataMO)
COREDUET_FWD_CLASS(_DKSync2Coordinator)
COREDUET_FWD_CLASS(_DKSyncOperation)
COREDUET_FWD_CLASS(_DKSyncPeerMO)
COREDUET_FWD_CLASS(_DKSyncPeerStatusTracker)
COREDUET_FWD_CLASS(_DKSyncRapportContextStorage)
COREDUET_FWD_CLASS(_DKSyncRapportKnowledgeStorage)
COREDUET_FWD_CLASS(_DKSyncStreamsTombstoneRequirement)
COREDUET_FWD_CLASS(_DKCategoryMO)
COREDUET_FWD_CLASS(_DKEventMO)
COREDUET_FWD_CLASS(_DKIdentifierMO)
COREDUET_FWD_CLASS(_DKPredictionQuery)
COREDUET_FWD_CLASS(_DKQuantityMO)
COREDUET_FWD_CLASS(_DKSyncBlockOperation)
COREDUET_FWD_CLASS(_DKSyncCompositeOperation)
COREDUET_FWD_CLASS(_DKPerformSyncDownOperation)
COREDUET_FWD_CLASS(_DKPerformSyncDownPeerAdditionsOperation)
COREDUET_FWD_CLASS(_DKPerformSyncDownPeerDeletionsOperation)
COREDUET_FWD_CLASS(_DKPerformSyncDownPeerOperation)
COREDUET_FWD_CLASS(_DKPerformSyncUpChangeOperation)
COREDUET_FWD_CLASS(_DKPerformSyncUpHistoryAdditionsOperation)
COREDUET_FWD_CLASS(_DKPerformSyncUpHistoryDeletionsOperation)
COREDUET_FWD_CLASS(_DKPerformSyncUpHistoryOperation)
COREDUET_FWD_CLASS(_DKSyncBlockCompositeOperation)

#undef COREDUET_FWD_CLASS
