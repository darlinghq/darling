/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef SYNAPSE_H
#define SYNAPSE_H

#import <Foundation/Foundation.h>

#ifndef SYNAPSE_EXPORT
#define SYNAPSE_EXPORT __attribute__((visibility("default")))
#endif

SYNAPSE_EXPORT extern NSString * const SYBacklinkIndicatorAppBundleIdentifier;
SYNAPSE_EXPORT extern NSString * const SYContentItemLinkPreviewDidFinishLoadingNotification;
SYNAPSE_EXPORT extern NSString * const SYContentItemSourceIdentifierWeb;
SYNAPSE_EXPORT extern NSString * const SYContentItemUTI;
SYNAPSE_EXPORT extern NSString * const SYDefaultsDomain;
SYNAPSE_EXPORT extern NSString * const SYDefaultsIndicatorCoverageKey;
SYNAPSE_EXPORT extern NSString * const SYErrorDomain;
SYNAPSE_EXPORT extern NSString * const SYNotesActivationServiceName;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityInfoKeyDomainID;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityInfoKeyNoteID;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityKeyAutoInsertLinkToCurrentUserActivity;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityKeyContentItemData;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityKeyContentItemImageData;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityKeyContentItemImageFileURLs;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityKeyContentItemURLs;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityKeyPreferNewDocument;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityTypeCreateLink;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityTypeEditNote;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityTypeInsertData;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityTypeInsertImage;
SYNAPSE_EXPORT extern NSString * const SYNotesUserActivityTypeShowBacklink;
SYNAPSE_EXPORT extern NSString * const SYSearchableItemCustomKeyIsLinkItem;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodAddHighlight;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodBacklink;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodHotCorner;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodKeyboard;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodNewHighlight;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodSwipe;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodSwipeFinger;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodSwipePencil;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodSwipeWithPIP;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodSwipeWithPIPFinger;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperActivationMethodSwipeWithPIPPencil;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperDismissMethodDone;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperDismissMethodHotCorner;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperDismissMethodKeyboard;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperDismissMethodReturnToApp;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperDismissMethodSwipe;
SYNAPSE_EXPORT extern NSString * const SYSystemPaperDismissMethodTimeout;

/* GUESS: signatures unknown. */
SYNAPSE_EXPORT void *SYEquivalentUserActivities(void);
SYNAPSE_EXPORT void *SYIsLinkableUserActivity(void);
SYNAPSE_EXPORT void *SYIsPhone(void);
SYNAPSE_EXPORT void *SYIsQuickNoteAvailable(void);
SYNAPSE_EXPORT void *SYIsQuickNoteOnPhoneEnabled(void);
SYNAPSE_EXPORT void *SYIsReturnToSenderAllowed(void);
SYNAPSE_EXPORT void *SYIsReturnToSenderEnabled(void);
SYNAPSE_EXPORT void *SYMakeEditNoteUserActivity(void);


SYNAPSE_EXPORT @interface SYActivityObserver : NSObject @end
SYNAPSE_EXPORT @interface SYActivityObserverContext : NSObject @end
SYNAPSE_EXPORT @interface SYAddLinkContextClient : NSObject @end
SYNAPSE_EXPORT @interface SYAddLinkContextService : NSObject @end
SYNAPSE_EXPORT @interface SYBacklinkIndicatorClient : NSObject @end
SYNAPSE_EXPORT @interface SYBacklinkIndicatorService : NSObject @end
SYNAPSE_EXPORT @interface SYBacklinkIndicatorUsage : NSObject @end
SYNAPSE_EXPORT @interface SYBacklinkMonitor : NSObject @end
SYNAPSE_EXPORT @interface SYBacklinkMonitorClient : NSObject @end
SYNAPSE_EXPORT @interface SYBacklinkMonitorService : NSObject @end
SYNAPSE_EXPORT @interface SYContentItem : NSObject @end
SYNAPSE_EXPORT @interface SYContentItemManager : NSObject @end
SYNAPSE_EXPORT @interface SYDefaults : NSObject @end
SYNAPSE_EXPORT @interface SYDefaultsClient : NSObject @end
SYNAPSE_EXPORT @interface SYDocument : NSObject @end
SYNAPSE_EXPORT @interface SYDocumentAttributes : NSObject @end
SYNAPSE_EXPORT @interface SYDocumentSender : NSObject @end
SYNAPSE_EXPORT @interface SYDocumentSenderAvatar : NSObject @end
SYNAPSE_EXPORT @interface SYDocumentWorkflows : NSObject @end
SYNAPSE_EXPORT @interface SYDocumentWorkflowsClient : NSObject @end
SYNAPSE_EXPORT @interface SYDocumentWorkflowsService : NSObject @end
SYNAPSE_EXPORT @interface SYFeatureEligibility : NSObject @end
SYNAPSE_EXPORT @interface SYFileExtendedAttributes : NSObject @end
SYNAPSE_EXPORT @interface SYFormFillingDocumentAttributes : NSObject @end
SYNAPSE_EXPORT @interface SYItemIndexingManager : NSObject @end
SYNAPSE_EXPORT @interface SYLastModifiedDocumentAttributes : NSObject @end
SYNAPSE_EXPORT @interface SYLinkContextClient : NSObject @end
SYNAPSE_EXPORT @interface SYLinkContextService : NSObject @end
SYNAPSE_EXPORT @interface SYLinkableContentItemFinder : NSObject @end
SYNAPSE_EXPORT @interface SYNotesActivationCommand : NSObject @end
SYNAPSE_EXPORT @interface SYNotesActivationObserver : NSObject @end
SYNAPSE_EXPORT @interface SYNotesActivationRequest : NSObject @end
SYNAPSE_EXPORT @interface SYNotesActivationService : NSObject @end
SYNAPSE_EXPORT @interface SYReturnToDocumentRequest : NSObject @end
SYNAPSE_EXPORT @interface SYReturnToSenderRequest : NSObject @end
SYNAPSE_EXPORT @interface SYSystemPaperAnalytics : NSObject @end

#endif
