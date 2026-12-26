/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef COREDUET_H
#define COREDUET_H

#import <Foundation/Foundation.h>
#import <CoreData/CoreData.h>
#import <ProtocolBuffer/PBCodable.h>

#ifndef COREDUET_EXPORT
#define COREDUET_EXPORT __attribute__((visibility("default")))
#endif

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
COREDUET_EXPORT @interface _CDPerfMetric : NSObject @end
COREDUET_EXPORT @interface _CDPortraitMetadataKey : NSObject @end
COREDUET_EXPORT @interface _CDSizeMetric : NSObject @end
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

#endif
