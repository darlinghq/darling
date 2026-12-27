/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Synapse/Synapse.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "Synapse.m must be compiled with MRC (-fno-objc-arc)"
#endif

SYNAPSE_EXPORT NSString * const SYBacklinkIndicatorAppBundleIdentifier = @"com.apple.BacklinkIndicator";
SYNAPSE_EXPORT NSString * const SYContentItemLinkPreviewDidFinishLoadingNotification = @"SYContentItemLinkPreviewDidFinishLoading";
SYNAPSE_EXPORT NSString * const SYContentItemSourceIdentifierWeb = @"com.apple.synapse.itemSourceID.web";
SYNAPSE_EXPORT NSString * const SYContentItemUTI = @"com.apple.synapse.item";
SYNAPSE_EXPORT NSString * const SYDefaultsDomain = @"com.apple.Synapse";
SYNAPSE_EXPORT NSString * const SYDefaultsIndicatorCoverageKey = @"indicatorCoverage";
SYNAPSE_EXPORT NSString * const SYErrorDomain = @"com.apple.synapse";
SYNAPSE_EXPORT NSString * const SYNotesActivationServiceName = @"com.apple.synapse.notes-activation-service";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityInfoKeyDomainID = @"domainIdentifier";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityInfoKeyNoteID = @"uuid";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityKeyAutoInsertLinkToCurrentUserActivity = @"SYAutoInsertLinkToCurrentUserActivity";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityKeyContentItemData = @"SYContentItemData";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityKeyContentItemImageData = @"SYContentItemImageData";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityKeyContentItemImageFileURLs = @"SYContentItemImageFileURLs";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityKeyContentItemURLs = @"SYContentItemURLs";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityKeyPreferNewDocument = @"SYLinkPreferNewDocument";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityTypeCreateLink = @"com.apple.notes.activity.create-link";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityTypeEditNote = @"com.apple.notes.activity.edit-note";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityTypeInsertData = @"com.apple.notes.activity.insert-data";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityTypeInsertImage = @"com.apple.notes.activity.insert-image";
SYNAPSE_EXPORT NSString * const SYNotesUserActivityTypeShowBacklink = @"com.apple.notes.activity.show-backlink";
SYNAPSE_EXPORT NSString * const SYSearchableItemCustomKeyIsLinkItem = @"sy_isLinkItem";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodAddHighlight = @"addHighlight";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodBacklink = @"backlink";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodHotCorner = @"hotCorner";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodKeyboard = @"keyboard";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodNewHighlight = @"newHighlight";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodSwipe = @"swipe";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodSwipeFinger = @"swipeFinger";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodSwipePencil = @"swipePencil";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodSwipeWithPIP = @"swipeWithPIP";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodSwipeWithPIPFinger = @"swipeWithPIPFinger";
SYNAPSE_EXPORT NSString * const SYSystemPaperActivationMethodSwipeWithPIPPencil = @"swipeWithPIPPencil";
SYNAPSE_EXPORT NSString * const SYSystemPaperDismissMethodDone = @"done";
SYNAPSE_EXPORT NSString * const SYSystemPaperDismissMethodHotCorner = @"hotCorner";
SYNAPSE_EXPORT NSString * const SYSystemPaperDismissMethodKeyboard = @"keyboard";
SYNAPSE_EXPORT NSString * const SYSystemPaperDismissMethodReturnToApp = @"returnToApp";
SYNAPSE_EXPORT NSString * const SYSystemPaperDismissMethodSwipe = @"swipe";
SYNAPSE_EXPORT NSString * const SYSystemPaperDismissMethodTimeout = @"timeout";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define SYNAPSE_STUB_FN(fn) SYNAPSE_EXPORT void *fn(void) { return NULL; }
SYNAPSE_STUB_FN(SYEquivalentUserActivities)
SYNAPSE_STUB_FN(SYIsLinkableUserActivity)
SYNAPSE_STUB_FN(SYIsPhone)
SYNAPSE_STUB_FN(SYIsQuickNoteAvailable)
SYNAPSE_STUB_FN(SYIsQuickNoteOnPhoneEnabled)
SYNAPSE_STUB_FN(SYIsReturnToSenderAllowed)
SYNAPSE_STUB_FN(SYIsReturnToSenderEnabled)
SYNAPSE_STUB_FN(SYMakeEditNoteUserActivity)
#undef SYNAPSE_STUB_FN

static inline void SynapseForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define SYNAPSE_FWD_CLASS(Cls) \
	SYNAPSE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { SynapseForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { SynapseForwardInvocation(self, inv); } \
	@end

SYNAPSE_FWD_CLASS(SYActivityObserver)
SYNAPSE_FWD_CLASS(SYActivityObserverContext)
SYNAPSE_FWD_CLASS(SYAddLinkContextClient)
SYNAPSE_FWD_CLASS(SYAddLinkContextService)
SYNAPSE_FWD_CLASS(SYBacklinkIndicatorClient)
SYNAPSE_FWD_CLASS(SYBacklinkIndicatorService)
SYNAPSE_FWD_CLASS(SYBacklinkIndicatorUsage)
SYNAPSE_FWD_CLASS(SYBacklinkMonitor)
SYNAPSE_FWD_CLASS(SYBacklinkMonitorClient)
SYNAPSE_FWD_CLASS(SYBacklinkMonitorService)
SYNAPSE_FWD_CLASS(SYContentItem)
SYNAPSE_FWD_CLASS(SYContentItemManager)
SYNAPSE_FWD_CLASS(SYDefaults)
SYNAPSE_FWD_CLASS(SYDefaultsClient)
SYNAPSE_FWD_CLASS(SYDocument)
SYNAPSE_FWD_CLASS(SYDocumentAttributes)
SYNAPSE_FWD_CLASS(SYDocumentSender)
SYNAPSE_FWD_CLASS(SYDocumentSenderAvatar)
SYNAPSE_FWD_CLASS(SYDocumentWorkflows)
SYNAPSE_FWD_CLASS(SYDocumentWorkflowsClient)
SYNAPSE_FWD_CLASS(SYDocumentWorkflowsService)
SYNAPSE_FWD_CLASS(SYFeatureEligibility)
SYNAPSE_FWD_CLASS(SYFileExtendedAttributes)
SYNAPSE_FWD_CLASS(SYFormFillingDocumentAttributes)
SYNAPSE_FWD_CLASS(SYItemIndexingManager)
SYNAPSE_FWD_CLASS(SYLastModifiedDocumentAttributes)
SYNAPSE_FWD_CLASS(SYLinkContextClient)
SYNAPSE_FWD_CLASS(SYLinkContextService)
SYNAPSE_FWD_CLASS(SYLinkableContentItemFinder)
SYNAPSE_FWD_CLASS(SYNotesActivationCommand)
SYNAPSE_FWD_CLASS(SYNotesActivationObserver)
SYNAPSE_FWD_CLASS(SYNotesActivationRequest)
SYNAPSE_FWD_CLASS(SYNotesActivationService)
SYNAPSE_FWD_CLASS(SYReturnToDocumentRequest)
SYNAPSE_FWD_CLASS(SYReturnToSenderRequest)
SYNAPSE_FWD_CLASS(SYSystemPaperAnalytics)

#undef SYNAPSE_FWD_CLASS
