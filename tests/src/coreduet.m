// CFLAGS: -Isrc/private-frameworks/CoreDuet/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework CoreDuet -framework CloudKit -framework CoreData -framework ProtocolBuffer -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for CoreDuet.framework (MRC). */

#if !defined(__LP64__)
#error "coreduet.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#import <CoreDuet/CoreDuet.h>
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
#error "coreduet.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/CoreDuet.framework/Versions/A/CoreDuet";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_CDPerfMetricEndTiming", "_CDPerfMetricEndTimingAndIncrementErrorCount", "_CDPerfMetricEndTimingAndSetResultCount",
	"_CDPerfMetricEndTimingAndSetResultCountMaybeIncrementErrorCount", "_CDPerfMetricStartTiming", "_CDSizeMetricAddSize",
	"_CloudFamilyAnalysisPETCloudFamilyAnalysisEventReadFrom", "_CloudFamilyAnalysisPETContactEventReadFrom",
	"_CloudFamilyAnalysisPETContactEventsReadFrom", "_DaysPerBatch", "_ErrorDomain", "_FTCPPETInteractionLogEventReadFrom", "_FTCPPETInteractionReadFrom",
	"_FTCPPETParticipantReadFrom", "_InteractionAnalysisPETInteractionEventReadFrom", "_InteractionAnalysisPETInteractionEventsReadFrom",
	"_MailIntelligencePETContactEventReadFrom", "_MailIntelligencePETContactEventsReadFrom", "_MailIntelligencePETMailIntelligenceAnalysisEventReadFrom",
	"_MaxBatches", "_OBJC_CLASS_$_CDMonitorManager", "_OBJC_CLASS_$_CloudFamilyAnalysisPETCloudFamilyAnalysisEvent",
	"_OBJC_CLASS_$_CloudFamilyAnalysisPETContactEvent", "_OBJC_CLASS_$_CloudFamilyAnalysisPETContactEvents", "_OBJC_CLASS_$_FTCPPETInteraction",
	"_OBJC_CLASS_$_FTCPPETInteractionLogEvent", "_OBJC_CLASS_$_FTCPPETParticipant", "_OBJC_CLASS_$_InteractionAnalysisPETInteractionEvent",
	"_OBJC_CLASS_$_InteractionAnalysisPETInteractionEvents", "_OBJC_CLASS_$_MailIntelligencePETContactEvent",
	"_OBJC_CLASS_$_MailIntelligencePETContactEvents", "_OBJC_CLASS_$_MailIntelligencePETMailIntelligenceAnalysisEvent",
	"_OBJC_CLASS_$_PersonLinkingLinkedPairEvent", "_OBJC_CLASS_$_PersonLinkingPerson", "_OBJC_CLASS_$_PersonLinkingPersonPair",
	"_OBJC_CLASS_$_VisionSignalGradingEntry", "_OBJC_CLASS_$_VisionSignalGradingVisionGrade", "_OBJC_CLASS_$_VisionSignalGradingVisionGradeEvent",
	"_OBJC_CLASS_$__CDAdvisedInteraction", "_OBJC_CLASS_$__CDAttachment", "_OBJC_CLASS_$__CDAttachmentRecord", "_OBJC_CLASS_$__CDAutoSuCache",
	"_OBJC_CLASS_$__CDAutoSuConfig", "_OBJC_CLASS_$__CDCacheCandidate", "_OBJC_CLASS_$__CDCachedPeopleSuggestion",
	"_OBJC_CLASS_$__CDCandidateInteractionTaxonomy", "_OBJC_CLASS_$__CDComplications", "_OBJC_CLASS_$__CDConstants", "_OBJC_CLASS_$__CDContact",
	"_OBJC_CLASS_$__CDContactChangeHistoryEventVisitor", "_OBJC_CLASS_$__CDContactRecord", "_OBJC_CLASS_$__CDContactResolver",
	"_OBJC_CLASS_$__CDContactStatistics", "_OBJC_CLASS_$__CDDataCollection", "_OBJC_CLASS_$__CDDataCollectionAnonymizer",
	"_OBJC_CLASS_$__CDDataCollectionSession", "_OBJC_CLASS_$__CDDataCollectionUtilities", "_OBJC_CLASS_$__CDDateRange",
	"_OBJC_CLASS_$__CDDecommissionUtils", "_OBJC_CLASS_$__CDDeviceInfo", "_OBJC_CLASS_$__CDEntitlementsUtilities", "_OBJC_CLASS_$__CDEntityMetadataKey",
	"_OBJC_CLASS_$__CDErrorUtilities", "_OBJC_CLASS_$__CDEventHandlerForActivityLevel", "_OBJC_CLASS_$__CDEventHandlerForAppInFocus",
	"_OBJC_CLASS_$__CDEventHandlerForDefaultPairedNearby", "_OBJC_CLASS_$__CDEventHandlerForWatchNearby", "_OBJC_CLASS_$__CDEventIndexerBookmark",
	"_OBJC_CLASS_$__CDEventIndexerContext", "_OBJC_CLASS_$__CDEventStream", "_OBJC_CLASS_$__CDEventStreamProperties", "_OBJC_CLASS_$__CDEventStreams",
	"_OBJC_CLASS_$__CDEventStreamsRegister", "_OBJC_CLASS_$__CDFileUtility", "_OBJC_CLASS_$__CDGenericInteractionRanker", "_OBJC_CLASS_$__CDHashUtilities",
	"_OBJC_CLASS_$__CDHomeManagerUtilities", "_OBJC_CLASS_$__CDInBedDetection", "_OBJC_CLASS_$__CDInBedDetector", "_OBJC_CLASS_$__CDInteraction",
	"_OBJC_CLASS_$__CDInteractionAdviceEngine", "_OBJC_CLASS_$__CDInteractionAdvisor", "_OBJC_CLASS_$__CDInteractionAdvisorSettings",
	"_OBJC_CLASS_$__CDInteractionAdvisorSimple", "_OBJC_CLASS_$__CDInteractionAdvisorUtils", "_OBJC_CLASS_$__CDInteractionCache",
	"_OBJC_CLASS_$__CDInteractionFeedbackLogger", "_OBJC_CLASS_$__CDInteractionHarvester", "_OBJC_CLASS_$__CDInteractionPolicies",
	"_OBJC_CLASS_$__CDInteractionPolicy", "_OBJC_CLASS_$__CDInteractionRank", "_OBJC_CLASS_$__CDInteractionRecord", "_OBJC_CLASS_$__CDInteractionRecorder",
	"_OBJC_CLASS_$__CDInteractionStore", "_OBJC_CLASS_$__CDInteractionStoreNotificationReceiver", "_OBJC_CLASS_$__CDInteractionStoreNotifier",
	"_OBJC_CLASS_$__CDKeywordRecord", "_OBJC_CLASS_$__CDLastInFirstOutLock", "_OBJC_CLASS_$__CDLogging", "_OBJC_CLASS_$__CDMDSearchQueryDelegate",
	"_OBJC_CLASS_$__CDMailIntelligencePETDataCollectionUtilities", "_OBJC_CLASS_$__CDMemoryUsageInterval", "_OBJC_CLASS_$__CDMemoryUsageIntervalTracker",
	"_OBJC_CLASS_$__CDMultiLevelRateLimiter", "_OBJC_CLASS_$__CDMutablePerfMetric", "_OBJC_CLASS_$__CDMutableSizeMetric",
	"_OBJC_CLASS_$__CDObservationCenter", "_OBJC_CLASS_$__CDOpenDirectoryUtilities", "_OBJC_CLASS_$__CDPInteractionStoreDataHarvester",
	"_OBJC_CLASS_$__CDPModelTuning", "_OBJC_CLASS_$__CDPModelTuningState", "_OBJC_CLASS_$__CDPPredictionResult",
	"_OBJC_CLASS_$__CDPSerializedDataHarvester", "_OBJC_CLASS_$__CDPSimpleDataPoint", "_OBJC_CLASS_$__CDPSimpleModel",
	"_OBJC_CLASS_$__CDPSimpleModelParameterManager", "_OBJC_CLASS_$__CDPSimpleModelParameterManagerAccountState",
	"_OBJC_CLASS_$__CDPSimpleModelParameterManagerTuningValue", "_OBJC_CLASS_$__CDPaths", "_OBJC_CLASS_$__CDPeopleSuggester",
	"_OBJC_CLASS_$__CDPeopleSuggesterContext", "_OBJC_CLASS_$__CDPeopleSuggesterSettings", "_OBJC_CLASS_$__CDPerfMetric",
	"_OBJC_CLASS_$__CDPerfMetricFamily", "_OBJC_CLASS_$__CDPeriodicScheduler", "_OBJC_CLASS_$__CDPeriodicSchedulerJob",
	"_OBJC_CLASS_$__CDPersistedCoalescingTimer", "_OBJC_CLASS_$__CDPersonLinkingDataCollectionTask", "_OBJC_CLASS_$__CDPortraitMetadataKey",
	"_OBJC_CLASS_$__CDPortraitStreams", "_OBJC_CLASS_$__CDPrivacyPolicy", "_OBJC_CLASS_$__CDQueryInteractionAdvisor",
	"_OBJC_CLASS_$__CDRateAndTotalLimiter", "_OBJC_CLASS_$__CDRateLimiter", "_OBJC_CLASS_$__CDReceiverNotifier", "_OBJC_CLASS_$__CDSerializableKeyedData",
	"_OBJC_CLASS_$__CDServerRequest", "_OBJC_CLASS_$__CDSharedMemoryKeyValueStore", "_OBJC_CLASS_$__CDSiriLearningSettings", "_OBJC_CLASS_$__CDSizeMetric",
	"_OBJC_CLASS_$__CDSizeMetricFamily", "_OBJC_CLASS_$__CDSleepForAutoSu", "_OBJC_CLASS_$__CDSleepPredictor", "_OBJC_CLASS_$__CDSleepPredictorMath",
	"_OBJC_CLASS_$__CDSocialInteractionAdvisor", "_OBJC_CLASS_$__CDSpotlightCachedContact", "_OBJC_CLASS_$__CDSpotlightCoalescedDeletionManager",
	"_OBJC_CLASS_$__CDSpotlightCoalescedDeletionOperation", "_OBJC_CLASS_$__CDSpotlightContactResolver", "_OBJC_CLASS_$__CDSpotlightDeletionOperation",
	"_OBJC_CLASS_$__CDSpotlightEventIndexer", "_OBJC_CLASS_$__CDSpotlightEventIndexerDataSource", "_OBJC_CLASS_$__CDSpotlightItemRecorder",
	"_OBJC_CLASS_$__CDSpotlightItemRecorderOperation", "_OBJC_CLASS_$__CDSpotlightItemUtils", "_OBJC_CLASS_$__CDSpotlightQuerier",
	"_OBJC_CLASS_$__CDStringTokenizer", "_OBJC_CLASS_$__CDSuggestedPerson", "_OBJC_CLASS_$__CDTemporalInteractionAdvisor",
	"_OBJC_CLASS_$__CDTopicMetadataKey", "_OBJC_CLASS_$__CDUncachedSentinel", "_OBJC_CLASS_$__CDUserActivityCache", "_OBJC_CLASS_$__CDVersionRecord",
	"_OBJC_CLASS_$__CDVisionSignalGradingDataCollectionTask", "_OBJC_CLASS_$__CDXPCCodecs", "_OBJC_CLASS_$__CDXPCEventPublisher",
	"_OBJC_CLASS_$__CDXPCEventSubscriber", "_OBJC_CLASS_$__DKActivityThrottler", "_OBJC_CLASS_$__DKAirPlayPredictionCategory",
	"_OBJC_CLASS_$__DKAirPlayPredictionMetadataKey", "_OBJC_CLASS_$__DKAlarmMetadataKey", "_OBJC_CLASS_$__DKAlarmStateCategory",
	"_OBJC_CLASS_$__DKAnyDoubleQuantity", "_OBJC_CLASS_$__DKAnyIntegerCategory", "_OBJC_CLASS_$__DKAnyStringIdentifier",
	"_OBJC_CLASS_$__DKAppActivityStreamTombstoneRequirement", "_OBJC_CLASS_$__DKAppClipUsageMetadataKey", "_OBJC_CLASS_$__DKAppInstallMetadataKey",
	"_OBJC_CLASS_$__DKAppIntentsStreamTombstoneRequirement", "_OBJC_CLASS_$__DKAppMediaUsageMetadataKey", "_OBJC_CLASS_$__DKAppUsageTombstoneRequirement",
	"_OBJC_CLASS_$__DKApplicationActivityMetadataKey", "_OBJC_CLASS_$__DKApplicationMetadataKey", "_OBJC_CLASS_$__DKAudioMetadataKey",
	"_OBJC_CLASS_$__DKAudioRouteCategory", "_OBJC_CLASS_$__DKBacklightMetadataKey", "_OBJC_CLASS_$__DKBatteryPercentageQuantity",
	"_OBJC_CLASS_$__DKBatterySaverMetadataKey", "_OBJC_CLASS_$__DKBehavioralRuleFeaturesMetadataKey", "_OBJC_CLASS_$__DKBiomePredicateScanner",
	"_OBJC_CLASS_$__DKBiomePredicateValueScanner", "_OBJC_CLASS_$__DKBiomeQuery", "_OBJC_CLASS_$__DKBiomeStreamCache",
	"_OBJC_CLASS_$__DKBluetoothMetadataKey", "_OBJC_CLASS_$__DKBoolCategory", "_OBJC_CLASS_$__DKBulletinBoardMetadataKey",
	"_OBJC_CLASS_$__DKBundleIdentifier", "_OBJC_CLASS_$__DKCKError", "_OBJC_CLASS_$__DKCalendarMetadataKey", "_OBJC_CLASS_$__DKCallMetadataKey",
	"_OBJC_CLASS_$__DKCategory", "_OBJC_CLASS_$__DKCategoryCache", "_OBJC_CLASS_$__DKCategoryMO", "_OBJC_CLASS_$__DKCategoryType",
	"_OBJC_CLASS_$__DKChangeSet", "_OBJC_CLASS_$__DKChangeSetMO", "_OBJC_CLASS_$__DKCloudUtilities", "_OBJC_CLASS_$__DKCompatibility",
	"_OBJC_CLASS_$__DKContactsPrivacyMaintainer", "_OBJC_CLASS_$__DKCoreDataStorage", "_OBJC_CLASS_$__DKCustomCategory",
	"_OBJC_CLASS_$__DKCustomIdentifier", "_OBJC_CLASS_$__DKCustomMetadataMO", "_OBJC_CLASS_$__DKCustomQuantity", "_OBJC_CLASS_$__DKDataProtectionMonitor",
	"_OBJC_CLASS_$__DKDataProtectionStateMonitor", "_OBJC_CLASS_$__DKDebugMetadataKey", "_OBJC_CLASS_$__DKDeviceActivityLevelFeedbackMetadataKey",
	"_OBJC_CLASS_$__DKDeviceActivityStandingQuery", "_OBJC_CLASS_$__DKDeviceBatteryPercentageMetadataKey", "_OBJC_CLASS_$__DKDeviceIdMetadataKey",
	"_OBJC_CLASS_$__DKDeviceIsPluggedInMetadataKey", "_OBJC_CLASS_$__DKDeviceStandbyTimerMetadataKey", "_OBJC_CLASS_$__DKDigitalHealthMetadataKey",
	"_OBJC_CLASS_$__DKDiscoverabilitySignalsMetadataKey", "_OBJC_CLASS_$__DKDiscoverabilityUsageMetadataKey", "_OBJC_CLASS_$__DKDiskSubsystemIdentifier",
	"_OBJC_CLASS_$__DKEligibleForPredictionTombstoneRequirement", "_OBJC_CLASS_$__DKEntityCategory", "_OBJC_CLASS_$__DKEvent",
	"_OBJC_CLASS_$__DKEventAdapter", "_OBJC_CLASS_$__DKEventCKConverter", "_OBJC_CLASS_$__DKEventData", "_OBJC_CLASS_$__DKEventMO",
	"_OBJC_CLASS_$__DKEventQuery", "_OBJC_CLASS_$__DKEventResultStatsCounter", "_OBJC_CLASS_$__DKEventStatsCollection",
	"_OBJC_CLASS_$__DKEventStatsCounter", "_OBJC_CLASS_$__DKEventStatsCounterInternal", "_OBJC_CLASS_$__DKEventStatsTimerCounter",
	"_OBJC_CLASS_$__DKEventStatsUtilities", "_OBJC_CLASS_$__DKEventStream", "_OBJC_CLASS_$__DKEventStreamCache",
	"_OBJC_CLASS_$__DKEventTypeResultStatsCounter", "_OBJC_CLASS_$__DKEventTypeStatsCounter", "_OBJC_CLASS_$__DKEventTypeStatsTimerCounter",
	"_OBJC_CLASS_$__DKFamilyPredictionMetadataKey", "_OBJC_CLASS_$__DKFetchDatabaseChangesOperation", "_OBJC_CLASS_$__DKFetchRecordZoneChangesOperation",
	"_OBJC_CLASS_$__DKFetchRecordZonesOperation", "_OBJC_CLASS_$__DKHistogram", "_OBJC_CLASS_$__DKHistogramMO", "_OBJC_CLASS_$__DKHistogramQuery",
	"_OBJC_CLASS_$__DKHistogramValueMO", "_OBJC_CLASS_$__DKHomeKitAccessoryControlIdentifier", "_OBJC_CLASS_$__DKHomeKitHomeAppViewIdentifier",
	"_OBJC_CLASS_$__DKHomeKitSceneIdentifier", "_OBJC_CLASS_$__DKIdentifier", "_OBJC_CLASS_$__DKIdentifierMO", "_OBJC_CLASS_$__DKIdentifierType",
	"_OBJC_CLASS_$__DKIntentMetadataKey", "_OBJC_CLASS_$__DKKeyValueMO", "_OBJC_CLASS_$__DKKeyValueStore", "_OBJC_CLASS_$__DKKnowledgeStorage",
	"_OBJC_CLASS_$__DKKnowledgeStorageLogging", "_OBJC_CLASS_$__DKKnowledgeStorageSimpleKeyValueStore", "_OBJC_CLASS_$__DKKnowledgeStore",
	"_OBJC_CLASS_$__DKKnowledgeSyncStorageAssertion", "_OBJC_CLASS_$__DKLocalChanges", "_OBJC_CLASS_$__DKLocationApplicationActivityMetadataKey",
	"_OBJC_CLASS_$__DKLocationIdentifier", "_OBJC_CLASS_$__DKLocationMetadataKey", "_OBJC_CLASS_$__DKMapsShareEtaFeedbackMetadataKey",
	"_OBJC_CLASS_$__DKMetadata", "_OBJC_CLASS_$__DKMetadataHomeAppView", "_OBJC_CLASS_$__DKMetadataHomeKitAccessoryControl",
	"_OBJC_CLASS_$__DKMetadataHomeKitScene", "_OBJC_CLASS_$__DKMetadataPersistenceLookupTable", "_OBJC_CLASS_$__DKMicroLocationMetadataKey",
	"_OBJC_CLASS_$__DKModifyRecordZonesOperation", "_OBJC_CLASS_$__DKModifyRecordsOperation", "_OBJC_CLASS_$__DKMotionCategory",
	"_OBJC_CLASS_$__DKMotionMetadataKey", "_OBJC_CLASS_$__DKNotificationEventIdentifier", "_OBJC_CLASS_$__DKNotificationUsageMetadataKey",
	"_OBJC_CLASS_$__DKNowPlayingMetadataKey", "_OBJC_CLASS_$__DKObject", "_OBJC_CLASS_$__DKObjectFromMOCache", "_OBJC_CLASS_$__DKObjectMO",
	"_OBJC_CLASS_$__DKObjectMOConverter", "_OBJC_CLASS_$__DKObjectType", "_OBJC_CLASS_$__DKObserverEntry", "_OBJC_CLASS_$__DKOrientationMetadataKey",
	"_OBJC_CLASS_$__DKPRChangeSet", "_OBJC_CLASS_$__DKPRCompressedChangeSet", "_OBJC_CLASS_$__DKPREvent", "_OBJC_CLASS_$__DKPREventData",
	"_OBJC_CLASS_$__DKPRMetadata", "_OBJC_CLASS_$__DKPRMetadataEntry", "_OBJC_CLASS_$__DKPRSource", "_OBJC_CLASS_$__DKPRStream",
	"_OBJC_CLASS_$__DKPRValue", "_OBJC_CLASS_$__DKPRValueType", "_OBJC_CLASS_$__DKPeopleSuggesterOutputForSiriNLMetadataKey",
	"_OBJC_CLASS_$__DKPerformSyncDownOperation", "_OBJC_CLASS_$__DKPerformSyncDownPeerAdditionsOperation",
	"_OBJC_CLASS_$__DKPerformSyncDownPeerDeletionsOperation", "_OBJC_CLASS_$__DKPerformSyncDownPeerOperation",
	"_OBJC_CLASS_$__DKPerformSyncUpChangeOperation", "_OBJC_CLASS_$__DKPerformSyncUpHistoryAdditionsOperation",
	"_OBJC_CLASS_$__DKPerformSyncUpHistoryDeletionsOperation", "_OBJC_CLASS_$__DKPerformSyncUpHistoryOperation", "_OBJC_CLASS_$__DKPeriodMetadataKey",
	"_OBJC_CLASS_$__DKPhotosEventStreams", "_OBJC_CLASS_$__DKPhotosMetadataKeys", "_OBJC_CLASS_$__DKPlatform", "_OBJC_CLASS_$__DKPredicateValidator",
	"_OBJC_CLASS_$__DKPredictionQuery", "_OBJC_CLASS_$__DKPredictionQueryFeedback", "_OBJC_CLASS_$__DKPredictionTimeline", "_OBJC_CLASS_$__DKPredictor",
	"_OBJC_CLASS_$__DKPreferences", "_OBJC_CLASS_$__DKPrivacyMaintainer", "_OBJC_CLASS_$__DKPrivacyPolicyEnforcer", "_OBJC_CLASS_$__DKProtobufMetadata",
	"_OBJC_CLASS_$__DKQuantity", "_OBJC_CLASS_$__DKQuantityMO", "_OBJC_CLASS_$__DKQuantityType", "_OBJC_CLASS_$__DKQuery",
	"_OBJC_CLASS_$__DKQueryOperation", "_OBJC_CLASS_$__DKRateLimitPolicyEnforcer", "_OBJC_CLASS_$__DKRelevantShortcutMetadataKey",
	"_OBJC_CLASS_$__DKResourceIdentifier", "_OBJC_CLASS_$__DKRoutineLocationCategory", "_OBJC_CLASS_$__DKSafariHistoryMetadataKey",
	"_OBJC_CLASS_$__DKSearchFeedbackMetadataKey", "_OBJC_CLASS_$__DKShareSheetFeedbackMetadataKey",
	"_OBJC_CLASS_$__DKShareSheetSuggestLessFeedbackMetadataKey", "_OBJC_CLASS_$__DKSiriIntentEventMetadataKey", "_OBJC_CLASS_$__DKSiriServiceMetadataKey",
	"_OBJC_CLASS_$__DKSource", "_OBJC_CLASS_$__DKSourceMO", "_OBJC_CLASS_$__DKSourceMOConverter", "_OBJC_CLASS_$__DKStandingQueryExecutor",
	"_OBJC_CLASS_$__DKStarkMetadataKey", "_OBJC_CLASS_$__DKStructuredMetadataMO", "_OBJC_CLASS_$__DKSync2Coordinator", "_OBJC_CLASS_$__DKSync2Policy",
	"_OBJC_CLASS_$__DKSync2State", "_OBJC_CLASS_$__DKSync3FeaturePolicy", "_OBJC_CLASS_$__DKSync3Policy", "_OBJC_CLASS_$__DKSync3TransportPolicy",
	"_OBJC_CLASS_$__DKSyncBlockCompositeOperation", "_OBJC_CLASS_$__DKSyncBlockOperation", "_OBJC_CLASS_$__DKSyncChanges",
	"_OBJC_CLASS_$__DKSyncCloudKitKnowledgeStorage", "_OBJC_CLASS_$__DKSyncCompositeOperation", "_OBJC_CLASS_$__DKSyncContext",
	"_OBJC_CLASS_$__DKSyncContextObject", "_OBJC_CLASS_$__DKSyncContextObjectFactory", "_OBJC_CLASS_$__DKSyncCoordinatorLogging",
	"_OBJC_CLASS_$__DKSyncDeletedEventIDs", "_OBJC_CLASS_$__DKSyncDownCloudKitKnowledgeStorage", "_OBJC_CLASS_$__DKSyncErrors",
	"_OBJC_CLASS_$__DKSyncHistory", "_OBJC_CLASS_$__DKSyncLocalKnowledgeStorage", "_OBJC_CLASS_$__DKSyncMetadataStorage", "_OBJC_CLASS_$__DKSyncOperation",
	"_OBJC_CLASS_$__DKSyncPeer", "_OBJC_CLASS_$__DKSyncPeerInfo", "_OBJC_CLASS_$__DKSyncPeerMO", "_OBJC_CLASS_$__DKSyncPeerObserver",
	"_OBJC_CLASS_$__DKSyncPeerStatusTracker", "_OBJC_CLASS_$__DKSyncPolicy", "_OBJC_CLASS_$__DKSyncPowerlog", "_OBJC_CLASS_$__DKSyncRapportCommonStorage",
	"_OBJC_CLASS_$__DKSyncRapportContextStorage", "_OBJC_CLASS_$__DKSyncRapportKnowledgeStorage", "_OBJC_CLASS_$__DKSyncRapportStorage",
	"_OBJC_CLASS_$__DKSyncSerializer", "_OBJC_CLASS_$__DKSyncStreamsTombstoneRequirement", "_OBJC_CLASS_$__DKSyncToggle", "_OBJC_CLASS_$__DKSyncType",
	"_OBJC_CLASS_$__DKSyncUpCloudKitKnowledgeStorage", "_OBJC_CLASS_$__DKSyncUrgencyTracker", "_OBJC_CLASS_$__DKSyncWindow",
	"_OBJC_CLASS_$__DKSyncedFeatures", "_OBJC_CLASS_$__DKSystemEventStreams", "_OBJC_CLASS_$__DKThrottledActivity", "_OBJC_CLASS_$__DKTimerMetadataKey",
	"_OBJC_CLASS_$__DKTitleIdentifier", "_OBJC_CLASS_$__DKTombstoneMetadataKey", "_OBJC_CLASS_$__DKTombstoneNotifier", "_OBJC_CLASS_$__DKTombstonePolicy",
	"_OBJC_CLASS_$__DKTombstoneRequirement", "_OBJC_CLASS_$__DKTopicIdentifier", "_OBJC_CLASS_$__DKTristateCategory",
	"_OBJC_CLASS_$__DKUIOrientationCategory", "_OBJC_CLASS_$__DKUUIDIdentifier", "_OBJC_CLASS_$__DKXPCKnowledgeStore",
	"_OBJC_METACLASS_$_CDMonitorManager", "_OBJC_METACLASS_$_CloudFamilyAnalysisPETCloudFamilyAnalysisEvent",
	"_OBJC_METACLASS_$_CloudFamilyAnalysisPETContactEvent", "_OBJC_METACLASS_$_CloudFamilyAnalysisPETContactEvents",
	"_OBJC_METACLASS_$_FTCPPETInteraction", "_OBJC_METACLASS_$_FTCPPETInteractionLogEvent", "_OBJC_METACLASS_$_FTCPPETParticipant",
	"_OBJC_METACLASS_$_InteractionAnalysisPETInteractionEvent", "_OBJC_METACLASS_$_InteractionAnalysisPETInteractionEvents",
	"_OBJC_METACLASS_$_MailIntelligencePETContactEvent", "_OBJC_METACLASS_$_MailIntelligencePETContactEvents",
	"_OBJC_METACLASS_$_MailIntelligencePETMailIntelligenceAnalysisEvent", "_OBJC_METACLASS_$_PersonLinkingLinkedPairEvent",
	"_OBJC_METACLASS_$_PersonLinkingPerson", "_OBJC_METACLASS_$_PersonLinkingPersonPair", "_OBJC_METACLASS_$_VisionSignalGradingEntry",
	"_OBJC_METACLASS_$_VisionSignalGradingVisionGrade", "_OBJC_METACLASS_$_VisionSignalGradingVisionGradeEvent", "_OBJC_METACLASS_$__CDAdvisedInteraction",
	"_OBJC_METACLASS_$__CDAttachment", "_OBJC_METACLASS_$__CDAttachmentRecord", "_OBJC_METACLASS_$__CDAutoSuCache", "_OBJC_METACLASS_$__CDAutoSuConfig",
	"_OBJC_METACLASS_$__CDCacheCandidate", "_OBJC_METACLASS_$__CDCachedPeopleSuggestion", "_OBJC_METACLASS_$__CDCandidateInteractionTaxonomy",
	"_OBJC_METACLASS_$__CDComplications", "_OBJC_METACLASS_$__CDConstants", "_OBJC_METACLASS_$__CDContact",
	"_OBJC_METACLASS_$__CDContactChangeHistoryEventVisitor", "_OBJC_METACLASS_$__CDContactRecord", "_OBJC_METACLASS_$__CDContactResolver",
	"_OBJC_METACLASS_$__CDContactStatistics", "_OBJC_METACLASS_$__CDDataCollection", "_OBJC_METACLASS_$__CDDataCollectionAnonymizer",
	"_OBJC_METACLASS_$__CDDataCollectionSession", "_OBJC_METACLASS_$__CDDataCollectionUtilities", "_OBJC_METACLASS_$__CDDateRange",
	"_OBJC_METACLASS_$__CDDecommissionUtils", "_OBJC_METACLASS_$__CDDeviceInfo", "_OBJC_METACLASS_$__CDEntitlementsUtilities",
	"_OBJC_METACLASS_$__CDEntityMetadataKey", "_OBJC_METACLASS_$__CDErrorUtilities", "_OBJC_METACLASS_$__CDEventHandlerForActivityLevel",
	"_OBJC_METACLASS_$__CDEventHandlerForAppInFocus", "_OBJC_METACLASS_$__CDEventHandlerForDefaultPairedNearby",
	"_OBJC_METACLASS_$__CDEventHandlerForWatchNearby", "_OBJC_METACLASS_$__CDEventIndexerBookmark", "_OBJC_METACLASS_$__CDEventIndexerContext",
	"_OBJC_METACLASS_$__CDEventStream", "_OBJC_METACLASS_$__CDEventStreamProperties", "_OBJC_METACLASS_$__CDEventStreams",
	"_OBJC_METACLASS_$__CDEventStreamsRegister", "_OBJC_METACLASS_$__CDFileUtility", "_OBJC_METACLASS_$__CDGenericInteractionRanker",
	"_OBJC_METACLASS_$__CDHashUtilities", "_OBJC_METACLASS_$__CDHomeManagerUtilities", "_OBJC_METACLASS_$__CDInBedDetection",
	"_OBJC_METACLASS_$__CDInBedDetector", "_OBJC_METACLASS_$__CDInteraction", "_OBJC_METACLASS_$__CDInteractionAdviceEngine",
	"_OBJC_METACLASS_$__CDInteractionAdvisor", "_OBJC_METACLASS_$__CDInteractionAdvisorSettings", "_OBJC_METACLASS_$__CDInteractionAdvisorSimple",
	"_OBJC_METACLASS_$__CDInteractionAdvisorUtils", "_OBJC_METACLASS_$__CDInteractionCache", "_OBJC_METACLASS_$__CDInteractionFeedbackLogger",
	"_OBJC_METACLASS_$__CDInteractionHarvester", "_OBJC_METACLASS_$__CDInteractionPolicies", "_OBJC_METACLASS_$__CDInteractionPolicy",
	"_OBJC_METACLASS_$__CDInteractionRank", "_OBJC_METACLASS_$__CDInteractionRecord", "_OBJC_METACLASS_$__CDInteractionRecorder",
	"_OBJC_METACLASS_$__CDInteractionStore", "_OBJC_METACLASS_$__CDInteractionStoreNotificationReceiver", "_OBJC_METACLASS_$__CDInteractionStoreNotifier",
	"_OBJC_METACLASS_$__CDKeywordRecord", "_OBJC_METACLASS_$__CDLastInFirstOutLock", "_OBJC_METACLASS_$__CDLogging",
	"_OBJC_METACLASS_$__CDMDSearchQueryDelegate", "_OBJC_METACLASS_$__CDMailIntelligencePETDataCollectionUtilities",
	"_OBJC_METACLASS_$__CDMemoryUsageInterval", "_OBJC_METACLASS_$__CDMemoryUsageIntervalTracker", "_OBJC_METACLASS_$__CDMultiLevelRateLimiter",
	"_OBJC_METACLASS_$__CDMutablePerfMetric", "_OBJC_METACLASS_$__CDMutableSizeMetric", "_OBJC_METACLASS_$__CDObservationCenter",
	"_OBJC_METACLASS_$__CDOpenDirectoryUtilities", "_OBJC_METACLASS_$__CDPInteractionStoreDataHarvester", "_OBJC_METACLASS_$__CDPModelTuning",
	"_OBJC_METACLASS_$__CDPModelTuningState", "_OBJC_METACLASS_$__CDPPredictionResult", "_OBJC_METACLASS_$__CDPSerializedDataHarvester",
	"_OBJC_METACLASS_$__CDPSimpleDataPoint", "_OBJC_METACLASS_$__CDPSimpleModel", "_OBJC_METACLASS_$__CDPSimpleModelParameterManager",
	"_OBJC_METACLASS_$__CDPSimpleModelParameterManagerAccountState", "_OBJC_METACLASS_$__CDPSimpleModelParameterManagerTuningValue",
	"_OBJC_METACLASS_$__CDPaths", "_OBJC_METACLASS_$__CDPeopleSuggester", "_OBJC_METACLASS_$__CDPeopleSuggesterContext",
	"_OBJC_METACLASS_$__CDPeopleSuggesterSettings", "_OBJC_METACLASS_$__CDPerfMetric", "_OBJC_METACLASS_$__CDPerfMetricFamily",
	"_OBJC_METACLASS_$__CDPeriodicScheduler", "_OBJC_METACLASS_$__CDPeriodicSchedulerJob", "_OBJC_METACLASS_$__CDPersistedCoalescingTimer",
	"_OBJC_METACLASS_$__CDPersonLinkingDataCollectionTask", "_OBJC_METACLASS_$__CDPortraitMetadataKey", "_OBJC_METACLASS_$__CDPortraitStreams",
	"_OBJC_METACLASS_$__CDPrivacyPolicy", "_OBJC_METACLASS_$__CDQueryInteractionAdvisor", "_OBJC_METACLASS_$__CDRateAndTotalLimiter",
	"_OBJC_METACLASS_$__CDRateLimiter", "_OBJC_METACLASS_$__CDReceiverNotifier", "_OBJC_METACLASS_$__CDSerializableKeyedData",
	"_OBJC_METACLASS_$__CDServerRequest", "_OBJC_METACLASS_$__CDSharedMemoryKeyValueStore", "_OBJC_METACLASS_$__CDSiriLearningSettings",
	"_OBJC_METACLASS_$__CDSizeMetric", "_OBJC_METACLASS_$__CDSizeMetricFamily", "_OBJC_METACLASS_$__CDSleepForAutoSu",
	"_OBJC_METACLASS_$__CDSleepPredictor", "_OBJC_METACLASS_$__CDSleepPredictorMath", "_OBJC_METACLASS_$__CDSocialInteractionAdvisor",
	"_OBJC_METACLASS_$__CDSpotlightCachedContact", "_OBJC_METACLASS_$__CDSpotlightCoalescedDeletionManager",
	"_OBJC_METACLASS_$__CDSpotlightCoalescedDeletionOperation", "_OBJC_METACLASS_$__CDSpotlightContactResolver",
	"_OBJC_METACLASS_$__CDSpotlightDeletionOperation", "_OBJC_METACLASS_$__CDSpotlightEventIndexer",
	"_OBJC_METACLASS_$__CDSpotlightEventIndexerDataSource", "_OBJC_METACLASS_$__CDSpotlightItemRecorder",
	"_OBJC_METACLASS_$__CDSpotlightItemRecorderOperation", "_OBJC_METACLASS_$__CDSpotlightItemUtils", "_OBJC_METACLASS_$__CDSpotlightQuerier",
	"_OBJC_METACLASS_$__CDStringTokenizer", "_OBJC_METACLASS_$__CDSuggestedPerson", "_OBJC_METACLASS_$__CDTemporalInteractionAdvisor",
	"_OBJC_METACLASS_$__CDTopicMetadataKey", "_OBJC_METACLASS_$__CDUncachedSentinel", "_OBJC_METACLASS_$__CDUserActivityCache",
	"_OBJC_METACLASS_$__CDVersionRecord", "_OBJC_METACLASS_$__CDVisionSignalGradingDataCollectionTask", "_OBJC_METACLASS_$__CDXPCCodecs",
	"_OBJC_METACLASS_$__CDXPCEventPublisher", "_OBJC_METACLASS_$__CDXPCEventSubscriber", "_OBJC_METACLASS_$__DKActivityThrottler",
	"_OBJC_METACLASS_$__DKAirPlayPredictionCategory", "_OBJC_METACLASS_$__DKAirPlayPredictionMetadataKey", "_OBJC_METACLASS_$__DKAlarmMetadataKey",
	"_OBJC_METACLASS_$__DKAlarmStateCategory", "_OBJC_METACLASS_$__DKAnyDoubleQuantity", "_OBJC_METACLASS_$__DKAnyIntegerCategory",
	"_OBJC_METACLASS_$__DKAnyStringIdentifier", "_OBJC_METACLASS_$__DKAppActivityStreamTombstoneRequirement",
	"_OBJC_METACLASS_$__DKAppClipUsageMetadataKey", "_OBJC_METACLASS_$__DKAppInstallMetadataKey",
	"_OBJC_METACLASS_$__DKAppIntentsStreamTombstoneRequirement", "_OBJC_METACLASS_$__DKAppMediaUsageMetadataKey",
	"_OBJC_METACLASS_$__DKAppUsageTombstoneRequirement", "_OBJC_METACLASS_$__DKApplicationActivityMetadataKey",
	"_OBJC_METACLASS_$__DKApplicationMetadataKey", "_OBJC_METACLASS_$__DKAudioMetadataKey", "_OBJC_METACLASS_$__DKAudioRouteCategory",
	"_OBJC_METACLASS_$__DKBacklightMetadataKey", "_OBJC_METACLASS_$__DKBatteryPercentageQuantity", "_OBJC_METACLASS_$__DKBatterySaverMetadataKey",
	"_OBJC_METACLASS_$__DKBehavioralRuleFeaturesMetadataKey", "_OBJC_METACLASS_$__DKBiomePredicateScanner",
	"_OBJC_METACLASS_$__DKBiomePredicateValueScanner", "_OBJC_METACLASS_$__DKBiomeQuery", "_OBJC_METACLASS_$__DKBiomeStreamCache",
	"_OBJC_METACLASS_$__DKBluetoothMetadataKey", "_OBJC_METACLASS_$__DKBoolCategory", "_OBJC_METACLASS_$__DKBulletinBoardMetadataKey",
	"_OBJC_METACLASS_$__DKBundleIdentifier", "_OBJC_METACLASS_$__DKCKError", "_OBJC_METACLASS_$__DKCalendarMetadataKey",
	"_OBJC_METACLASS_$__DKCallMetadataKey", "_OBJC_METACLASS_$__DKCategory", "_OBJC_METACLASS_$__DKCategoryCache", "_OBJC_METACLASS_$__DKCategoryMO",
	"_OBJC_METACLASS_$__DKCategoryType", "_OBJC_METACLASS_$__DKChangeSet", "_OBJC_METACLASS_$__DKChangeSetMO", "_OBJC_METACLASS_$__DKCloudUtilities",
	"_OBJC_METACLASS_$__DKCompatibility", "_OBJC_METACLASS_$__DKContactsPrivacyMaintainer", "_OBJC_METACLASS_$__DKCoreDataStorage",
	"_OBJC_METACLASS_$__DKCustomCategory", "_OBJC_METACLASS_$__DKCustomIdentifier", "_OBJC_METACLASS_$__DKCustomMetadataMO",
	"_OBJC_METACLASS_$__DKCustomQuantity", "_OBJC_METACLASS_$__DKDataProtectionMonitor", "_OBJC_METACLASS_$__DKDataProtectionStateMonitor",
	"_OBJC_METACLASS_$__DKDebugMetadataKey", "_OBJC_METACLASS_$__DKDeviceActivityLevelFeedbackMetadataKey",
	"_OBJC_METACLASS_$__DKDeviceActivityStandingQuery", "_OBJC_METACLASS_$__DKDeviceBatteryPercentageMetadataKey",
	"_OBJC_METACLASS_$__DKDeviceIdMetadataKey", "_OBJC_METACLASS_$__DKDeviceIsPluggedInMetadataKey", "_OBJC_METACLASS_$__DKDeviceStandbyTimerMetadataKey",
	"_OBJC_METACLASS_$__DKDigitalHealthMetadataKey", "_OBJC_METACLASS_$__DKDiscoverabilitySignalsMetadataKey",
	"_OBJC_METACLASS_$__DKDiscoverabilityUsageMetadataKey", "_OBJC_METACLASS_$__DKDiskSubsystemIdentifier",
	"_OBJC_METACLASS_$__DKEligibleForPredictionTombstoneRequirement", "_OBJC_METACLASS_$__DKEntityCategory", "_OBJC_METACLASS_$__DKEvent",
	"_OBJC_METACLASS_$__DKEventAdapter", "_OBJC_METACLASS_$__DKEventCKConverter", "_OBJC_METACLASS_$__DKEventData", "_OBJC_METACLASS_$__DKEventMO",
	"_OBJC_METACLASS_$__DKEventQuery", "_OBJC_METACLASS_$__DKEventResultStatsCounter", "_OBJC_METACLASS_$__DKEventStatsCollection",
	"_OBJC_METACLASS_$__DKEventStatsCounter", "_OBJC_METACLASS_$__DKEventStatsCounterInternal", "_OBJC_METACLASS_$__DKEventStatsTimerCounter",
	"_OBJC_METACLASS_$__DKEventStatsUtilities", "_OBJC_METACLASS_$__DKEventStream", "_OBJC_METACLASS_$__DKEventStreamCache",
	"_OBJC_METACLASS_$__DKEventTypeResultStatsCounter", "_OBJC_METACLASS_$__DKEventTypeStatsCounter", "_OBJC_METACLASS_$__DKEventTypeStatsTimerCounter",
	"_OBJC_METACLASS_$__DKFamilyPredictionMetadataKey", "_OBJC_METACLASS_$__DKFetchDatabaseChangesOperation",
	"_OBJC_METACLASS_$__DKFetchRecordZoneChangesOperation", "_OBJC_METACLASS_$__DKFetchRecordZonesOperation", "_OBJC_METACLASS_$__DKHistogram",
	"_OBJC_METACLASS_$__DKHistogramMO", "_OBJC_METACLASS_$__DKHistogramQuery", "_OBJC_METACLASS_$__DKHistogramValueMO",
	"_OBJC_METACLASS_$__DKHomeKitAccessoryControlIdentifier", "_OBJC_METACLASS_$__DKHomeKitHomeAppViewIdentifier",
	"_OBJC_METACLASS_$__DKHomeKitSceneIdentifier", "_OBJC_METACLASS_$__DKIdentifier", "_OBJC_METACLASS_$__DKIdentifierMO",
	"_OBJC_METACLASS_$__DKIdentifierType", "_OBJC_METACLASS_$__DKIntentMetadataKey", "_OBJC_METACLASS_$__DKKeyValueMO",
	"_OBJC_METACLASS_$__DKKeyValueStore", "_OBJC_METACLASS_$__DKKnowledgeStorage", "_OBJC_METACLASS_$__DKKnowledgeStorageLogging",
	"_OBJC_METACLASS_$__DKKnowledgeStorageSimpleKeyValueStore", "_OBJC_METACLASS_$__DKKnowledgeStore",
	"_OBJC_METACLASS_$__DKKnowledgeSyncStorageAssertion", "_OBJC_METACLASS_$__DKLocalChanges",
	"_OBJC_METACLASS_$__DKLocationApplicationActivityMetadataKey", "_OBJC_METACLASS_$__DKLocationIdentifier", "_OBJC_METACLASS_$__DKLocationMetadataKey",
	"_OBJC_METACLASS_$__DKMapsShareEtaFeedbackMetadataKey", "_OBJC_METACLASS_$__DKMetadata", "_OBJC_METACLASS_$__DKMetadataHomeAppView",
	"_OBJC_METACLASS_$__DKMetadataHomeKitAccessoryControl", "_OBJC_METACLASS_$__DKMetadataHomeKitScene",
	"_OBJC_METACLASS_$__DKMetadataPersistenceLookupTable", "_OBJC_METACLASS_$__DKMicroLocationMetadataKey",
	"_OBJC_METACLASS_$__DKModifyRecordZonesOperation", "_OBJC_METACLASS_$__DKModifyRecordsOperation", "_OBJC_METACLASS_$__DKMotionCategory",
	"_OBJC_METACLASS_$__DKMotionMetadataKey", "_OBJC_METACLASS_$__DKNotificationEventIdentifier", "_OBJC_METACLASS_$__DKNotificationUsageMetadataKey",
	"_OBJC_METACLASS_$__DKNowPlayingMetadataKey", "_OBJC_METACLASS_$__DKObject", "_OBJC_METACLASS_$__DKObjectFromMOCache", "_OBJC_METACLASS_$__DKObjectMO",
	"_OBJC_METACLASS_$__DKObjectMOConverter", "_OBJC_METACLASS_$__DKObjectType", "_OBJC_METACLASS_$__DKObserverEntry",
	"_OBJC_METACLASS_$__DKOrientationMetadataKey", "_OBJC_METACLASS_$__DKPRChangeSet", "_OBJC_METACLASS_$__DKPRCompressedChangeSet",
	"_OBJC_METACLASS_$__DKPREvent", "_OBJC_METACLASS_$__DKPREventData", "_OBJC_METACLASS_$__DKPRMetadata", "_OBJC_METACLASS_$__DKPRMetadataEntry",
	"_OBJC_METACLASS_$__DKPRSource", "_OBJC_METACLASS_$__DKPRStream", "_OBJC_METACLASS_$__DKPRValue", "_OBJC_METACLASS_$__DKPRValueType",
	"_OBJC_METACLASS_$__DKPeopleSuggesterOutputForSiriNLMetadataKey", "_OBJC_METACLASS_$__DKPerformSyncDownOperation",
	"_OBJC_METACLASS_$__DKPerformSyncDownPeerAdditionsOperation", "_OBJC_METACLASS_$__DKPerformSyncDownPeerDeletionsOperation",
	"_OBJC_METACLASS_$__DKPerformSyncDownPeerOperation", "_OBJC_METACLASS_$__DKPerformSyncUpChangeOperation",
	"_OBJC_METACLASS_$__DKPerformSyncUpHistoryAdditionsOperation", "_OBJC_METACLASS_$__DKPerformSyncUpHistoryDeletionsOperation",
	"_OBJC_METACLASS_$__DKPerformSyncUpHistoryOperation", "_OBJC_METACLASS_$__DKPeriodMetadataKey", "_OBJC_METACLASS_$__DKPhotosEventStreams",
	"_OBJC_METACLASS_$__DKPhotosMetadataKeys", "_OBJC_METACLASS_$__DKPlatform", "_OBJC_METACLASS_$__DKPredicateValidator",
	"_OBJC_METACLASS_$__DKPredictionQuery", "_OBJC_METACLASS_$__DKPredictionQueryFeedback", "_OBJC_METACLASS_$__DKPredictionTimeline",
	"_OBJC_METACLASS_$__DKPredictor", "_OBJC_METACLASS_$__DKPreferences", "_OBJC_METACLASS_$__DKPrivacyMaintainer",
	"_OBJC_METACLASS_$__DKPrivacyPolicyEnforcer", "_OBJC_METACLASS_$__DKProtobufMetadata", "_OBJC_METACLASS_$__DKQuantity",
	"_OBJC_METACLASS_$__DKQuantityMO", "_OBJC_METACLASS_$__DKQuantityType", "_OBJC_METACLASS_$__DKQuery", "_OBJC_METACLASS_$__DKQueryOperation",
	"_OBJC_METACLASS_$__DKRateLimitPolicyEnforcer", "_OBJC_METACLASS_$__DKRelevantShortcutMetadataKey", "_OBJC_METACLASS_$__DKResourceIdentifier",
	"_OBJC_METACLASS_$__DKRoutineLocationCategory", "_OBJC_METACLASS_$__DKSafariHistoryMetadataKey", "_OBJC_METACLASS_$__DKSearchFeedbackMetadataKey",
	"_OBJC_METACLASS_$__DKShareSheetFeedbackMetadataKey", "_OBJC_METACLASS_$__DKShareSheetSuggestLessFeedbackMetadataKey",
	"_OBJC_METACLASS_$__DKSiriIntentEventMetadataKey", "_OBJC_METACLASS_$__DKSiriServiceMetadataKey", "_OBJC_METACLASS_$__DKSource",
	"_OBJC_METACLASS_$__DKSourceMO", "_OBJC_METACLASS_$__DKSourceMOConverter", "_OBJC_METACLASS_$__DKStandingQueryExecutor",
	"_OBJC_METACLASS_$__DKStarkMetadataKey", "_OBJC_METACLASS_$__DKStructuredMetadataMO", "_OBJC_METACLASS_$__DKSync2Coordinator",
	"_OBJC_METACLASS_$__DKSync2Policy", "_OBJC_METACLASS_$__DKSync2State", "_OBJC_METACLASS_$__DKSync3FeaturePolicy", "_OBJC_METACLASS_$__DKSync3Policy",
	"_OBJC_METACLASS_$__DKSync3TransportPolicy", "_OBJC_METACLASS_$__DKSyncBlockCompositeOperation", "_OBJC_METACLASS_$__DKSyncBlockOperation",
	"_OBJC_METACLASS_$__DKSyncChanges", "_OBJC_METACLASS_$__DKSyncCloudKitKnowledgeStorage", "_OBJC_METACLASS_$__DKSyncCompositeOperation",
	"_OBJC_METACLASS_$__DKSyncContext", "_OBJC_METACLASS_$__DKSyncContextObject", "_OBJC_METACLASS_$__DKSyncContextObjectFactory",
	"_OBJC_METACLASS_$__DKSyncCoordinatorLogging", "_OBJC_METACLASS_$__DKSyncDeletedEventIDs", "_OBJC_METACLASS_$__DKSyncDownCloudKitKnowledgeStorage",
	"_OBJC_METACLASS_$__DKSyncErrors", "_OBJC_METACLASS_$__DKSyncHistory", "_OBJC_METACLASS_$__DKSyncLocalKnowledgeStorage",
	"_OBJC_METACLASS_$__DKSyncMetadataStorage", "_OBJC_METACLASS_$__DKSyncOperation", "_OBJC_METACLASS_$__DKSyncPeer", "_OBJC_METACLASS_$__DKSyncPeerInfo",
	"_OBJC_METACLASS_$__DKSyncPeerMO", "_OBJC_METACLASS_$__DKSyncPeerObserver", "_OBJC_METACLASS_$__DKSyncPeerStatusTracker",
	"_OBJC_METACLASS_$__DKSyncPolicy", "_OBJC_METACLASS_$__DKSyncPowerlog", "_OBJC_METACLASS_$__DKSyncRapportCommonStorage",
	"_OBJC_METACLASS_$__DKSyncRapportContextStorage", "_OBJC_METACLASS_$__DKSyncRapportKnowledgeStorage", "_OBJC_METACLASS_$__DKSyncRapportStorage",
	"_OBJC_METACLASS_$__DKSyncSerializer", "_OBJC_METACLASS_$__DKSyncStreamsTombstoneRequirement", "_OBJC_METACLASS_$__DKSyncToggle",
	"_OBJC_METACLASS_$__DKSyncType", "_OBJC_METACLASS_$__DKSyncUpCloudKitKnowledgeStorage", "_OBJC_METACLASS_$__DKSyncUrgencyTracker",
	"_OBJC_METACLASS_$__DKSyncWindow", "_OBJC_METACLASS_$__DKSyncedFeatures", "_OBJC_METACLASS_$__DKSystemEventStreams",
	"_OBJC_METACLASS_$__DKThrottledActivity", "_OBJC_METACLASS_$__DKTimerMetadataKey", "_OBJC_METACLASS_$__DKTitleIdentifier",
	"_OBJC_METACLASS_$__DKTombstoneMetadataKey", "_OBJC_METACLASS_$__DKTombstoneNotifier", "_OBJC_METACLASS_$__DKTombstonePolicy",
	"_OBJC_METACLASS_$__DKTombstoneRequirement", "_OBJC_METACLASS_$__DKTopicIdentifier", "_OBJC_METACLASS_$__DKTristateCategory",
	"_OBJC_METACLASS_$__DKUIOrientationCategory", "_OBJC_METACLASS_$__DKUUIDIdentifier", "_OBJC_METACLASS_$__DKXPCKnowledgeStore",
	"_PSStoreChangedNotification", "_PersonLinkingLinkedPairEventReadFrom", "_PersonLinkingPersonPairReadFrom", "_PersonLinkingPersonReadFrom",
	"_VisionSignalGradingEntryReadFrom", "_VisionSignalGradingVisionGradeEventReadFrom", "_VisionSignalGradingVisionGradeReadFrom", "__CDAppActivitiesKey",
	"__CDAppIntentNotification", "__CDAppIntentsBundleIDKey", "__CDAppIntentsDeletedGroupIdentifiersKey", "__CDAppIntentsDeletedIdentifiersKey",
	"__CDAppIntentsKey", "__CDAppRelevantShortcutsBundleIDKey", "__CDAppRelevantShortcutsKey", "__CDCurrentOrXPCProcessName", "__CDCurrentProcessName",
	"__CDDomainAvailabilityDescription", "__CDFormattedDate", "__CDInteractionMachServiceName", "__CDInteractionNSXPCInterface",
	"__CDInteractionStoreDeleteAllInteractionsNotification", "__CDInteractionStoreDeletedInteractionsNotification",
	"__CDInteractionStoreInteractionDeletedXPCEventStreamName", "__CDInteractionStoreInteractionRecordedXPCEventStreamName",
	"__CDInteractionStoreRecordedInteractionsNotification", "__CDInteractionStoreRecordedShareSheetInteractionDistributedNotification",
	"__CDInteractionUserConnectionOptions", "__CDInteractionUserMachServiceName", "__CDInteractionsKey", "__CDLoggingUUIDAsInteger",
	"__CDNormalizedStringFromQueryString", "__CDPerfMetricInitialize", "__CDPeriodicSchedulerDefaultQueueName", "__CDPrettyPrintCollection",
	"__CDProcessNameForXPCConnection", "__CDReceiverXPCEventStreamName", "__CDSizeMetricInitialize", "__CDSocialInteractionAdvisorMacMailBundleId",
	"__CDSocialInteractionAdvisorMobileMailBundleId", "__CDSpotlightDeletionTypeDomainIdentifiers", "__CDSpotlightDeletionTypeIdentifiers",
	"__CDStartDateCompare", "__CDTargetBundleIdForBundleId", "__CKEventRecordCreationDateKey", "__CKEventRecordEncryptedEventKey",
	"__CKEventRecordStreamNameKey", "__CKEventRecordType", "__DKAlarmStateCategoryValue", "__DKAudioRouteCategoryValue", "__DKBiomeEventQueryKey",
	"__DKChangeSetTypeAddition", "__DKChangeSetTypeDeletion", "__DKCloudDeviceCountChangedNotification", "__DKCloudSyncAvailablityChangedNotification",
	"__DKCloudTransportAvailablityChangedNotification", "__DKDaemonInterface", "__DKDataProtectionClassA", "__DKDataProtectionClassC",
	"__DKDataProtectionClassD", "__DKErrorDomain", "__DKEventPropertyNameObjectStringValue", "__DKEventQueryAllDevices", "__DKEventQueryOnlyLocalDevice",
	"__DKEventQueryOnlyRemoteDevices", "__DKEventQueryPerformanceTesting", "__DKFetchDatabaseChangesServerChangeTokenKey", "__DKHomeKitSourceEventTrigger",
	"__DKHomeKitSourceFirstParty", "__DKHomeKitSourceIntentSuggestion", "__DKHomeKitSourceInternalRequested", "__DKHomeKitSourceRemoteRequested",
	"__DKHomeKitSourceSiri", "__DKHomeKitSourceThirdParty", "__DKHomeKitSourceTimerTrigger", "__DKHomeKitSourceUnknown", "__DKHomeKitSourceUser",
	"__DKKnowledgeStorageDidAgeOutEventsNotification", "__DKKnowledgeStorageDidDeleteEventsNotification",
	"__DKKnowledgeStorageDidInsertEventsNotification", "__DKKnowledgeStorageDidInsertLocalEventsNotification",
	"__DKKnowledgeStorageDidTombstoneEventsNotification", "__DKKnowledgeStorageLoggingDistributedNotificationThrottleInSeconds", "__DKMachServiceName",
	"__DKMotionCategoryValue", "__DKPRChangeSetReadFrom", "__DKPRCompressedChangeSetReadFrom", "__DKPREventDataReadFrom", "__DKPREventReadFrom",
	"__DKPRMetadataEntryReadFrom", "__DKPRMetadataReadFrom", "__DKPRSourceReadFrom", "__DKPRStreamReadFrom", "__DKPRValueReadFrom",
	"__DKPRValueTypeReadFrom", "__DKPrivacySensitiveMetadataKeys", "__DKQueryLoggingEnabled", "__DKRapportTransportAvailablityChangedNotification",
	"__DKRoutineLocationCategoryValue", "__DKStringContainsPrivacySensitiveMetadataKey", "__DKSync2CoordinatorDidIdleNotification",
	"__DKSync2PolicyDidChangeNotification", "__DKSync3PolicyDidChangeNotification", "__DKSyncCoordinatorDidAddRemoteEventsNotification",
	"__DKSyncCoordinatorDidApplyRemoteAdditionChangeSetNotification", "__DKSyncCoordinatorDidApplyRemoteDeletionChangeSetNotification",
	"__DKSyncCoordinatorDidCreateAdditionChangeSetNotification", "__DKSyncCoordinatorDidCreateDeletionChangeSetNotification",
	"__DKSyncCoordinatorDidDeleteRemoteEventsNotification", "__DKSyncCoordinatorDidInsertLocalAdditionEventsNotification",
	"__DKSyncCoordinatorDidInsertLocalDeletionEventsNotification", "__DKSyncCoordinatorLoggingDistributedNotificationThrottleInSeconds",
	"__DKSyncEventStatsCollection", "__DKSyncLoggingWindowsDescription", "__DKSyncOperationEventStatsCollectionName",
	"__DKSyncOperationStateDidChangeNotification", "__DKSyncPolicyDidChangeNotification", "__DKSyncUrgencyDidChangeNotification",
	"__DKTombstoneEligibleForPredictionIdentifier", "__DKTristateCategoryValue", "__DKUIOrientationCategoryValue", "__DKUserLocalMachServiceName",
	"__DKZoneIDsWithAdditionChangesKey", "__DKZoneIDsWithDeletionChangesKey", "__cdcontextstore_signpost_deprecated_api",
	"__cdcontextstore_signpost_deregister_begin", "__cdcontextstore_signpost_deregister_end", "__cdcontextstore_signpost_evaluateCallback_begin",
	"__cdcontextstore_signpost_evaluateCallback_end", "__cdcontextstore_signpost_get_object_begin", "__cdcontextstore_signpost_get_object_end",
	"__cdcontextstore_signpost_register_begin", "__cdcontextstore_signpost_register_end", "__cdcontextstore_signpost_set_object_begin",
	"__cdcontextstore_signpost_set_object_end", "__cdknowledge_isInternal", "__cdknowledge_signpost_count_begin", "__cdknowledge_signpost_count_end",
	"__cdknowledge_signpost_delete_begin", "__cdknowledge_signpost_delete_end", "__cdknowledge_signpost_event_count", "__cdknowledge_signpost_query_begin",
	"__cdknowledge_signpost_query_end", "__cdknowledge_signpost_save_begin", "__cdknowledge_signpost_save_end", "__isTimeRestrictionOverwritten",
	"__streamNameFromStreams", "_active_memory_limit", "_batchSize", "_bucket_name_for_timing", "_cacheSizeMultiplier", "_cd_dispatch_async_xpc",
	"_ceilDateWithOffset", "_contactIdTypeToString", "_convert1dReversedBitPatternTo2dArray", "_convert2dArrayTo1dReversedBitPattern",
	"_cumulateSleepWakeProbability", "_directionToString", "_dispatchDebounceTime", "_earlyAggregate", "_findAutoSuPlanByProbability",
	"_floorDateWithOffset", "_getMaxInterval", "_get_memory_usage", "_kCDBitmapActiveValue", "_kCDBitmapInactiveValue", "_kCDBitmapMissingValue",
	"_kCDConstantHourSeconds", "_kCDConstantNumSlotPerDay", "_kCDConstantSleepDayAlignment", "_kCDConstantSleepDaysPerWeek", "_kCDConstantSleepLongLambda",
	"_kCDConstantSleepLongMaxCount", "_kCDConstantSleepLongMinCount", "_kCDConstantSleepLongOverShortRatio", "_kCDConstantSleepRequestedDays",
	"_kCDConstantSleepShortLambda", "_kCDConstantSleepShortMaxCount", "_kCDConstantSleepShortMinCount", "_kCDConsumerIdentifierShareSheet",
	"_kCDContextErrorDomain", "_kCDESPDataCollectionKey", "_kCDESPEphemeralityInSecondsKey", "_kCDESPEventDescriptionKey", "_kCDESPEventFormattedNameKey",
	"_kCDESPEventNameKey", "_kCDESPEventTypeKey", "_kCDESPIsHistorical", "_kCDESPIsInstant", "_kCDESPKnowledgeBaseEventNameKey",
	"_kCDESPKnowledgeBaseMetadataClassKey", "_kCDESPMonitorClassKey", "_kCDESPPlatformsKey", "_kCDESPPollingPeriod", "_kCDESPRateLimitCountKey",
	"_kCDESPRateLimitPeriodInSecondsKey", "_kCDESPSetupOnDemandKey", "_kCDESPShouldSaveCurrentEventOnShutdown", "_kCDESPTimestampPrecisionInSecondsKey",
	"_kCDESPTotalNumberOfEventsLimitKey", "_kCDErrorDomain", "_kCDFailedToArchiveObjectError", "_kCDInternalFailureError", "_kCDInvalidArgumentError",
	"_kCDInvalidEventError", "_kCDLockeventUnlockedValue", "_kCDMinumumPredictedSleepTime", "_kCDMissingDelegateError", "_kCDMissingPublisherError",
	"_kCDPSimpleModelImprovedScoringFunction", "_kCDPSimpleModelMinimumNumberOfInteractions", "_kCDPSimpleModelMinimumSeedProportion",
	"_kCDProbabilityThreshold", "_kCDSleepAutoSuExpirationTimeKey", "_kCDSleepAutoSuStatusGood", "_kCDSleepAutoSuStatusKey",
	"_kCDSleepAutoSuStatusNextDayPredictionNotAvailable", "_kCDSleepAutoSuStatusTemporarilyNotAvailable", "_kCDSleepAutoSuSuEndKey",
	"_kCDSleepAutoSuSuStartKey", "_kCDSleepAutoSuUnlockKey", "_kCDSleepPredictionTuningParameterLongLambdaKey",
	"_kCDSleepPredictionTuningParameterLongOverShortRatioKey", "_kCDSleepPredictionTuningParameterShortLambdaKey", "_kCDSleepPredictionTuningParameters",
	"_kCDSleepUnrestrictedEndKey", "_kCDTemporaryError", "_kCDUnknownClientError", "_kCDUnknownProxyError", "_kCDXPCSendError",
	"_kComplicationPushLimitsResetNotification", "_kDKSync3PolicyDeviceTypeAppleTV", "_kDKSync3PolicyDeviceTypeHomePod", "_kDKSync3PolicyDeviceTypeMac",
	"_kDKSync3PolicyDeviceTypeWatch", "_kDKSync3PolicyDeviceTypeiPad", "_kDKSync3PolicyDeviceTypeiPhone", "_kDKSync3PolicyDeviceTypeiPod",
	"_kDKSyncedFeatureDigitalHealth", "_kDKSyncedFeatureDigitalHealthClient", "_kDKSyncedFeatureEucalyptus", "_kDKSyncedFeatureIDSMessageGating",
	"_kDKSyncedFeatureOptimizedBatteryCharging", "_kDKSyncedFeatureSiriPortrait", "_kDKSyncedFeatureSupergreen", "_kDKSyncedFeatureTips",
	"_kPSStoreChangedMechanismsKey", "_kQueryTimeout", "_kSocialInteractionAdvisorLambda", "_kSocialInteractionAdvisorW0", "_mechanismToString",
	"_meetingStatusToString", "_reasonToString", "_recordInteractionsAsync", "_resolve", "_setClassesForCDInteractionXPCInterface", "_sleepPrediction",
	"_sleepPredictionWithParams", "_sleepPredictionWithParams1", "_sleepPredictionWithParams2", "_validatePastDetection",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"ErrorDomain", "com.apple.coreduet.people"}, {"PSStoreChangedNotification", "PSStoreChangedNotification"},
	{"_CDAppActivitiesKey", "_CDAppActivitiesKey"}, {"_CDAppIntentNotification", "_CDAppIntentNotification"},
	{"_CDAppIntentsBundleIDKey", "_CDAppIntentsBundleIDKey"}, {"_CDAppIntentsDeletedGroupIdentifiersKey", "_CDAppIntentsDeletedGroupIdentifiersKey"},
	{"_CDAppIntentsDeletedIdentifiersKey", "_CDAppIntentsDeletedIdentifiersKey"}, {"_CDAppIntentsKey", "_CDAppIntentsKey"},
	{"_CDAppRelevantShortcutsBundleIDKey", "_CDAppRelevantShortcutsBundleIDKey"}, {"_CDAppRelevantShortcutsKey", "_CDAppRelevantShortcutsKey"},
	{"_CDInteractionMachServiceName", "com.apple.coreduetd.people"},
	{"_CDInteractionStoreDeleteAllInteractionsNotification", "_CDInteractionStoreDeleteAllInteractionsNotification"},
	{"_CDInteractionStoreDeletedInteractionsNotification", "_CDInteractionStoreDeletedInteractionsNotification"},
	{"_CDInteractionStoreRecordedInteractionsNotification", "_CDInteractionStoreRecordedInteractionsNotification"},
	{"_CDInteractionStoreRecordedShareSheetInteractionDistributedNotification", "_CDInteractionStoreRecordedShareSheetInteractionNotification"},
	{"_CDInteractionUserMachServiceName", "com.apple.coreduetd.people.user"}, {"_CDInteractionsKey", "_CDInteractionsKey"},
	{"_CDSocialInteractionAdvisorMacMailBundleId", "com.apple.mail"}, {"_CDSocialInteractionAdvisorMobileMailBundleId", "com.apple.mobilemail"},
	{"_CDSpotlightDeletionTypeDomainIdentifiers", "domainIdentifiers"}, {"_CDSpotlightDeletionTypeIdentifiers", "identifiers"},
	{"_CKEventRecordCreationDateKey", "eventCreationDate"}, {"_CKEventRecordEncryptedEventKey", "encryptedEvent"},
	{"_CKEventRecordStreamNameKey", "streamName"}, {"_CKEventRecordType", "DKEvent"}, {"_DKBiomeEventQueryKey", "_DKEventQuery"},
	{"_DKChangeSetTypeAddition", "addition"}, {"_DKChangeSetTypeDeletion", "deletion"},
	{"_DKCloudDeviceCountChangedNotification", "_DKCloudDeviceCountChangedNotification"},
	{"_DKCloudSyncAvailablityChangedNotification", "_DKCloudSyncAvailablityChangedNotification"},
	{"_DKCloudTransportAvailablityChangedNotification", "_DKCloudTransportAvailablityChangedNotification"},
	{"_DKDataProtectionClassA", "NSFileProtectionComplete"}, {"_DKDataProtectionClassC", "NSFileProtectionCompleteUntilFirstUserAuthentication"},
	{"_DKDataProtectionClassD", "NSFileProtectionNone"}, {"_DKErrorDomain", "com.apple.coreduet.knowledge"},
	{"_DKEventPropertyNameObjectStringValue", "valueString"}, {"_DKFetchDatabaseChangesServerChangeTokenKey", "FetchDatabaseChangesServerChangeToken"},
	{"_DKHomeKitSourceEventTrigger", "event-trigger"}, {"_DKHomeKitSourceFirstParty", "first-party"},
	{"_DKHomeKitSourceIntentSuggestion", "intent-suggestion"}, {"_DKHomeKitSourceInternalRequested", "internal-requested"},
	{"_DKHomeKitSourceRemoteRequested", "remote-requested"}, {"_DKHomeKitSourceSiri", "siri"}, {"_DKHomeKitSourceThirdParty", "third-party"},
	{"_DKHomeKitSourceTimerTrigger", "timer-trigger"}, {"_DKHomeKitSourceUnknown", "unknown"}, {"_DKHomeKitSourceUser", "user"},
	{"_DKKnowledgeStorageDidAgeOutEventsNotification", "_DKKnowledgeStorageDidAgeOutEventsNotification"},
	{"_DKKnowledgeStorageDidDeleteEventsNotification", "_DKKnowledgeStorageDidDeleteEventsNotification"},
	{"_DKKnowledgeStorageDidInsertEventsNotification", "_DKKnowledgeStorageDidInsertEventsNotification"},
	{"_DKKnowledgeStorageDidInsertLocalEventsNotification", "_DKKnowledgeStorageDidInsertLocalEventsNotification"},
	{"_DKKnowledgeStorageDidTombstoneEventsNotification", "_DKKnowledgeStorageDidTombstoneEventsNotification"},
	{"_DKMachServiceName", "com.apple.coreduetd.knowledge"},
	{"_DKRapportTransportAvailablityChangedNotification", "_DKRapportTransportAvailablityChangedNotification"},
	{"_DKSync2CoordinatorDidIdleNotification", "_DKSync2CoordinatorDidIdleNotification"},
	{"_DKSync2PolicyDidChangeNotification", "_DKSync2PolicyDidChangeNotification"},
	{"_DKSync3PolicyDidChangeNotification", "_DKSync3PolicyDidChangeNotification"},
	{"_DKSyncCoordinatorDidAddRemoteEventsNotification", "_DKSyncCoordinatorDidAddRemoteEventsNotification"},
	{"_DKSyncCoordinatorDidApplyRemoteAdditionChangeSetNotification", "_DKSyncCoordinatorDidApplyRemoteAdditionChangeSetNotification"},
	{"_DKSyncCoordinatorDidApplyRemoteDeletionChangeSetNotification", "_DKSyncCoordinatorDidApplyRemoteDeletionChangeSetNotification"},
	{"_DKSyncCoordinatorDidCreateAdditionChangeSetNotification", "_DKSyncCoordinatorDidCreateAdditionChangeSetNotification"},
	{"_DKSyncCoordinatorDidCreateDeletionChangeSetNotification", "_DKSyncCoordinatorDidCreateDeletionChangeSetNotification"},
	{"_DKSyncCoordinatorDidDeleteRemoteEventsNotification", "_DKSyncCoordinatorDidDeleteRemoteEventsNotification"},
	{"_DKSyncCoordinatorDidInsertLocalAdditionEventsNotification", "_DKSyncCoordinatorDidInsertLocalAdditionEventsNotification"},
	{"_DKSyncCoordinatorDidInsertLocalDeletionEventsNotification", "_DKSyncCoordinatorDidInsertLocalDeletionEventsNotification"},
	{"_DKSyncEventStatsCollection", "knowledge_sync"}, {"_DKSyncOperationEventStatsCollectionName", "coreduet_sync2"},
	{"_DKSyncOperationStateDidChangeNotification", "_DKSyncOperationStateDidChangeNotification"},
	{"_DKSyncPolicyDidChangeNotification", "_DKSyncPolicyDidChangeNotification"},
	{"_DKSyncUrgencyDidChangeNotification", "_DKSyncUrgencyDidChangeNotification"},
	{"_DKTombstoneEligibleForPredictionIdentifier", "_DKTombstoneEligibleForPredictionIdentifier"},
	{"_DKUserLocalMachServiceName", "com.apple.coreduetd.knowledge.user"}, {"_DKZoneIDsWithAdditionChangesKey", "ZoneIDsWithAdditionChanges"},
	{"_DKZoneIDsWithDeletionChangesKey", "ZoneIDsWithDeletionChanges"},
	{"kCDConsumerIdentifierShareSheet", "com.apple.peoplesuggester.consumer.sharesheet"}, {"kCDContextErrorDomain", "com.apple.coreduetd.context"},
	{"kCDESPDataCollectionKey", "DataCollection"}, {"kCDESPEphemeralityInSecondsKey", "EphemeralityInSeconds"},
	{"kCDESPEventDescriptionKey", "EventDescription"}, {"kCDESPEventFormattedNameKey", "EventFormattedName"}, {"kCDESPEventNameKey", "EventName"},
	{"kCDESPEventTypeKey", "EventType"}, {"kCDESPIsHistorical", "IsHistorical"}, {"kCDESPIsInstant", "IsInstant"},
	{"kCDESPKnowledgeBaseEventNameKey", "KnowledgeBaseEventName"}, {"kCDESPKnowledgeBaseMetadataClassKey", "KnowledgeBaseMetadataClass"},
	{"kCDESPMonitorClassKey", "MonitorClass"}, {"kCDESPPlatformsKey", "Platforms"}, {"kCDESPPollingPeriod", "PollingPeriod"},
	{"kCDESPRateLimitCountKey", "RateLimitCount"}, {"kCDESPRateLimitPeriodInSecondsKey", "RateLimitPeriodInSeconds"},
	{"kCDESPSetupOnDemandKey", "SetupOnDemand"}, {"kCDESPShouldSaveCurrentEventOnShutdown", "ShouldSaveCurrentEventOnShutdown"},
	{"kCDESPTimestampPrecisionInSecondsKey", "TimestampPrecisionInSeconds"}, {"kCDESPTotalNumberOfEventsLimitKey", "TotalNumberOfEventsLimit"},
	{"kCDErrorDomain", "com.apple.coreduetd"}, {"kCDPSimpleModelImprovedScoringFunction", "com.apple.coreduetd.people.social.improved_scoring"},
	{"kCDPSimpleModelMinimumNumberOfInteractions", "com.apple.coreduetd.people.social.min_nbr_of_interactions"},
	{"kCDPSimpleModelMinimumSeedProportion", "com.apple.coreduetd.people.social.min_seed_proportion"},
	{"kCDSleepAutoSuExpirationTimeKey", "expiration_time"}, {"kCDSleepAutoSuStatusGood", "ok"}, {"kCDSleepAutoSuStatusKey", "sleep_query_status"},
	{"kCDSleepAutoSuStatusNextDayPredictionNotAvailable", "next_day_prediction_not_available"},
	{"kCDSleepAutoSuStatusTemporarilyNotAvailable", "temporarily_not_available"}, {"kCDSleepAutoSuSuEndKey", "su_end"},
	{"kCDSleepAutoSuSuStartKey", "su_start"}, {"kCDSleepAutoSuUnlockKey", "unlock_start"},
	{"kCDSleepPredictionTuningParameterLongLambdaKey", "kSleepTuningLong"},
	{"kCDSleepPredictionTuningParameterLongOverShortRatioKey", "kSleepTuningRatio"},
	{"kCDSleepPredictionTuningParameterShortLambdaKey", "kSleepTuningShort"}, {"kCDSleepPredictionTuningParameters", "kSleepTuningParameters"},
	{"kCDSleepUnrestrictedEndKey", "unrestricted_sleep_end"}, {"kDKSync3PolicyDeviceTypeAppleTV", "AppleTV"},
	{"kDKSync3PolicyDeviceTypeHomePod", "HomePod"}, {"kDKSync3PolicyDeviceTypeMac", "Mac"}, {"kDKSync3PolicyDeviceTypeWatch", "Watch"},
	{"kDKSync3PolicyDeviceTypeiPad", "iPad"}, {"kDKSync3PolicyDeviceTypeiPhone", "iPhone"}, {"kDKSync3PolicyDeviceTypeiPod", "iPod"},
	{"kDKSyncedFeatureDigitalHealth", "DigitalHealth"}, {"kDKSyncedFeatureDigitalHealthClient", "UsageTracking"},
	{"kDKSyncedFeatureEucalyptus", "Eucalyptus"}, {"kDKSyncedFeatureIDSMessageGating", "IDSMessageGating"},
	{"kDKSyncedFeatureOptimizedBatteryCharging", "OptimizedBatteryCharging"}, {"kDKSyncedFeatureSiriPortrait", "SiriPortrait"},
	{"kDKSyncedFeatureSupergreen", "Supergreen"}, {"kDKSyncedFeatureTips", "Tips"}, {"kPSStoreChangedMechanismsKey", "kPSStoreChangedMechanismsKey"},
	{"kSocialInteractionAdvisorLambda", "SocialInteractionAdvisorLambda"}, {"kSocialInteractionAdvisorW0", "SocialInteractionAdvisorW0"},
};

static const char *const kFunctions[] = {
	"CDPerfMetricEndTiming", "CDPerfMetricEndTimingAndIncrementErrorCount", "CDPerfMetricEndTimingAndSetResultCount",
	"CDPerfMetricEndTimingAndSetResultCountMaybeIncrementErrorCount", "CDPerfMetricStartTiming", "CDSizeMetricAddSize",
	"CloudFamilyAnalysisPETCloudFamilyAnalysisEventReadFrom", "CloudFamilyAnalysisPETContactEventReadFrom", "CloudFamilyAnalysisPETContactEventsReadFrom",
	"FTCPPETInteractionLogEventReadFrom", "FTCPPETInteractionReadFrom", "FTCPPETParticipantReadFrom", "InteractionAnalysisPETInteractionEventReadFrom",
	"InteractionAnalysisPETInteractionEventsReadFrom", "MailIntelligencePETContactEventReadFrom", "MailIntelligencePETContactEventsReadFrom",
	"MailIntelligencePETMailIntelligenceAnalysisEventReadFrom", "PersonLinkingLinkedPairEventReadFrom", "PersonLinkingPersonPairReadFrom",
	"PersonLinkingPersonReadFrom", "VisionSignalGradingEntryReadFrom", "VisionSignalGradingVisionGradeEventReadFrom",
	"VisionSignalGradingVisionGradeReadFrom", "_CDCurrentOrXPCProcessName", "_CDCurrentProcessName", "_CDDomainAvailabilityDescription",
	"_CDFormattedDate", "_CDInteractionNSXPCInterface", "_CDLoggingUUIDAsInteger", "_CDNormalizedStringFromQueryString", "_CDPerfMetricInitialize",
	"_CDPrettyPrintCollection", "_CDProcessNameForXPCConnection", "_CDSizeMetricInitialize", "_CDStartDateCompare", "_CDTargetBundleIdForBundleId",
	"_DKDaemonInterface", "_DKPRChangeSetReadFrom", "_DKPRCompressedChangeSetReadFrom", "_DKPREventDataReadFrom", "_DKPREventReadFrom",
	"_DKPRMetadataEntryReadFrom", "_DKPRMetadataReadFrom", "_DKPRSourceReadFrom", "_DKPRStreamReadFrom", "_DKPRValueReadFrom", "_DKPRValueTypeReadFrom",
	"_DKPrivacySensitiveMetadataKeys", "_DKStringContainsPrivacySensitiveMetadataKey", "_DKSyncLoggingWindowsDescription",
	"_cdcontextstore_signpost_deprecated_api", "_cdcontextstore_signpost_deregister_begin", "_cdcontextstore_signpost_deregister_end",
	"_cdcontextstore_signpost_evaluateCallback_begin", "_cdcontextstore_signpost_evaluateCallback_end", "_cdcontextstore_signpost_get_object_begin",
	"_cdcontextstore_signpost_get_object_end", "_cdcontextstore_signpost_register_begin", "_cdcontextstore_signpost_register_end",
	"_cdcontextstore_signpost_set_object_begin", "_cdcontextstore_signpost_set_object_end", "_cdknowledge_isInternal", "_cdknowledge_signpost_count_begin",
	"_cdknowledge_signpost_count_end", "_cdknowledge_signpost_delete_begin", "_cdknowledge_signpost_delete_end", "_cdknowledge_signpost_event_count",
	"_cdknowledge_signpost_query_begin", "_cdknowledge_signpost_query_end", "_cdknowledge_signpost_save_begin", "_cdknowledge_signpost_save_end",
	"_isTimeRestrictionOverwritten", "_streamNameFromStreams", "bucket_name_for_timing", "cd_dispatch_async_xpc", "ceilDateWithOffset",
	"contactIdTypeToString", "convert1dReversedBitPatternTo2dArray", "convert2dArrayTo1dReversedBitPattern", "cumulateSleepWakeProbability",
	"directionToString", "findAutoSuPlanByProbability", "floorDateWithOffset", "getMaxInterval", "get_memory_usage", "mechanismToString",
	"meetingStatusToString", "reasonToString", "resolve", "setClassesForCDInteractionXPCInterface", "sleepPrediction", "sleepPredictionWithParams",
	"sleepPredictionWithParams1", "sleepPredictionWithParams2", "validatePastDetection",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 380,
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
				else if (strstr(nm, "/CloudKit.framework/") && ends_with(nm, "/CloudKit")) ++has_ext;
				else if (strstr(nm, "/CoreData.framework/") && ends_with(nm, "/CoreData")) ++has_ext;
				else if (strstr(nm, "/ProtocolBuffer.framework/") && ends_with(nm, "/ProtocolBuffer")) ++has_ext;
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
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 6 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 3 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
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
	{"CloudFamilyAnalysisPETCloudFamilyAnalysisEvent", "PBCodable"},
	{"CloudFamilyAnalysisPETContactEvent", "PBCodable"},
	{"CloudFamilyAnalysisPETContactEvents", "PBCodable"},
	{"FTCPPETInteraction", "PBCodable"},
	{"FTCPPETInteractionLogEvent", "PBCodable"},
	{"FTCPPETParticipant", "PBCodable"},
	{"InteractionAnalysisPETInteractionEvent", "PBCodable"},
	{"InteractionAnalysisPETInteractionEvents", "PBCodable"},
	{"MailIntelligencePETContactEvent", "PBCodable"},
	{"MailIntelligencePETContactEvents", "PBCodable"},
	{"MailIntelligencePETMailIntelligenceAnalysisEvent", "PBCodable"},
	{"PersonLinkingLinkedPairEvent", "PBCodable"},
	{"PersonLinkingPerson", "PBCodable"},
	{"PersonLinkingPersonPair", "PBCodable"},
	{"VisionSignalGradingEntry", "PBCodable"},
	{"VisionSignalGradingVisionGrade", "PBCodable"},
	{"VisionSignalGradingVisionGradeEvent", "PBCodable"},
	{"_CDAttachmentRecord", "NSManagedObject"},
	{"_CDContactRecord", "NSManagedObject"},
	{"_CDEntityMetadataKey", "_CDPortraitMetadataKey"},
	{"_CDInteractionRecord", "NSManagedObject"},
	{"_CDKeywordRecord", "NSManagedObject"},
	{"_CDMutablePerfMetric", "_CDPerfMetric"},
	{"_CDMutableSizeMetric", "_CDSizeMetric"},
	{"_CDRateAndTotalLimiter", "_CDRateLimiter"},
	{"_CDTopicMetadataKey", "_CDPortraitMetadataKey"},
	{"_CDVersionRecord", "NSManagedObject"},
	{"_DKAppActivityStreamTombstoneRequirement", "_DKTombstoneRequirement"},
	{"_DKAppIntentsStreamTombstoneRequirement", "_DKTombstoneRequirement"},
	{"_DKAppUsageTombstoneRequirement", "_DKTombstoneRequirement"},
	{"_DKCategory", "_DKObject"},
	{"_DKCategoryCache", "NSCache"},
	{"_DKCategoryMO", "_DKObjectMO"},
	{"_DKCategoryType", "_DKObjectType"},
	{"_DKChangeSetMO", "NSManagedObject"},
	{"_DKCustomMetadataMO", "NSManagedObject"},
	{"_DKEligibleForPredictionTombstoneRequirement", "_DKTombstoneRequirement"},
	{"_DKEvent", "_DKObject"},
	{"_DKEventMO", "_DKObjectMO"},
	{"_DKEventQuery", "_DKQuery"},
	{"_DKEventStreamCache", "NSCache"},
	{"_DKFetchDatabaseChangesOperation", "CKFetchDatabaseChangesOperation"},
	{"_DKFetchRecordZoneChangesOperation", "CKFetchRecordZoneChangesOperation"},
	{"_DKFetchRecordZonesOperation", "CKFetchRecordZonesOperation"},
	{"_DKHistogramMO", "NSManagedObject"},
	{"_DKHistogramQuery", "_DKQuery"},
	{"_DKHistogramValueMO", "NSManagedObject"},
	{"_DKIdentifier", "_DKObject"},
	{"_DKIdentifierMO", "_DKObjectMO"},
	{"_DKIdentifierType", "_DKObjectType"},
	{"_DKKeyValueMO", "NSManagedObject"},
	{"_DKModifyRecordZonesOperation", "CKModifyRecordZonesOperation"},
	{"_DKModifyRecordsOperation", "CKModifyRecordsOperation"},
	{"_DKObjectMO", "NSManagedObject"},
	{"_DKPRChangeSet", "PBCodable"},
	{"_DKPRCompressedChangeSet", "PBCodable"},
	{"_DKPREvent", "PBCodable"},
	{"_DKPREventData", "PBCodable"},
	{"_DKPRMetadata", "PBCodable"},
	{"_DKPRMetadataEntry", "PBCodable"},
	{"_DKPRSource", "PBCodable"},
	{"_DKPRStream", "PBCodable"},
	{"_DKPRValue", "PBCodable"},
	{"_DKPRValueType", "PBCodable"},
	{"_DKPerformSyncDownOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncDownPeerAdditionsOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncDownPeerDeletionsOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncDownPeerOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncUpChangeOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncUpHistoryAdditionsOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncUpHistoryDeletionsOperation", "_DKSyncCompositeOperation"},
	{"_DKPerformSyncUpHistoryOperation", "_DKSyncCompositeOperation"},
	{"_DKPredictionQuery", "_DKEventQuery"},
	{"_DKQuantity", "_DKObject"},
	{"_DKQuantityMO", "_DKObjectMO"},
	{"_DKQuantityType", "_DKObjectType"},
	{"_DKQueryOperation", "CKQueryOperation"},
	{"_DKSourceMO", "NSManagedObject"},
	{"_DKStructuredMetadataMO", "NSManagedObject"},
	{"_DKSync2Coordinator", "_DKSyncContextObject"},
	{"_DKSyncBlockCompositeOperation", "_DKSyncCompositeOperation"},
	{"_DKSyncBlockOperation", "_DKSyncOperation"},
	{"_DKSyncCompositeOperation", "_DKSyncOperation"},
	{"_DKSyncOperation", "NSOperation"},
	{"_DKSyncPeerMO", "NSManagedObject"},
	{"_DKSyncPeerStatusTracker", "_DKSyncContextObject"},
	{"_DKSyncRapportContextStorage", "_DKSyncRapportStorage"},
	{"_DKSyncRapportKnowledgeStorage", "_DKSyncRapportStorage"},
	{"_DKSyncStreamsTombstoneRequirement", "_DKTombstoneRequirement"},
};

/* A managed object needs an entity; plain init returns nil. */
static id new_managed_object(Class cls)
{
	NSEntityDescription *entity = [[[NSEntityDescription alloc] init] autorelease];
	[entity setName:NSStringFromClass(cls)];
	[entity setManagedObjectClassName:NSStringFromClass(cls)];
	return [[cls alloc] initWithEntity:entity insertIntoManagedObjectContext:nil];
}

static int check_c_strings(void)
{
	const struct { const char *name, *val, *want; } s[] = {
		{"_CDInteractionStoreInteractionDeletedXPCEventStreamName", _CDInteractionStoreInteractionDeletedXPCEventStreamName, "com.apple.coreduetinteraction.interaction-deleted"},
		{"_CDInteractionStoreInteractionRecordedXPCEventStreamName", _CDInteractionStoreInteractionRecordedXPCEventStreamName, "com.apple.coreduetinteraction.interaction-recorded"},
		{"_CDPeriodicSchedulerDefaultQueueName", _CDPeriodicSchedulerDefaultQueueName, "com.apple.coreduet.job.defaultQueue"},
		{"_CDReceiverXPCEventStreamName", _CDReceiverXPCEventStreamName, "com.apple.coreduet.xpc.receiver"},
		{"kComplicationPushLimitsResetNotification", kComplicationPushLimitsResetNotification, "com.apple.coreduet.complications.pushLimits"},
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
	id inst = [cls isSubclassOfClass:[NSManagedObject class]] ? new_managed_object(cls) : [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"cduetPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"cduetPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"cduetPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"cduetPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"cduetClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"cduetClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"cduetClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"cduetClosedInstIndSel"), 0, name);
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
		f += check_c_strings();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL coreduet_test: %d\n", f); return 1; }
		printf("PASS: coreduet_test\n");
		return 0;
	}
}
