/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <CoreDuet/CoreDuet.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "CoreDuet.m must be compiled with MRC (-fno-objc-arc)"
#endif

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
COREDUET_FWD_CLASS(_CDPerfMetric)
COREDUET_FWD_CLASS(_CDPortraitMetadataKey)
COREDUET_FWD_CLASS(_CDSizeMetric)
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

#undef COREDUET_FWD_CLASS
