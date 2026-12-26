/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef INAPPMESSAGESCORE_H
#define INAPPMESSAGESCORE_H

#import <Foundation/Foundation.h>

#ifndef INAPPMESSAGESCORE_EXPORT
#define INAPPMESSAGESCORE_EXPORT __attribute__((visibility("default")))
#endif

INAPPMESSAGESCORE_EXPORT extern NSString * const IAMApplicationDidBecomeActiveEventName;
INAPPMESSAGESCORE_EXPORT extern NSString * const IAMWebProcessShouldDismissPresentationBeforeOpen;
INAPPMESSAGESCORE_EXPORT extern NSString * const IAMWebProcessShouldDismissPresentationBeforePerformingAction;

/* GUESS: presence-only in Rung 4 probe; true types, constness, and values unknown. */
INAPPMESSAGESCORE_EXPORT extern const void * const IAMLogCategoryDefault;
INAPPMESSAGESCORE_EXPORT extern const void * const IAMLogCategoryDefault_Oversize;
INAPPMESSAGESCORE_EXPORT extern const double InAppMessagesCoreVersionNumber;
INAPPMESSAGESCORE_EXPORT extern const unsigned char InAppMessagesCoreVersionString[];

INAPPMESSAGESCORE_EXPORT @interface IAMAction : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMContent : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMEvent : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMFigaroEvent : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMImage : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMImpression : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMMessage : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMPresentationPolicy : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMTempTestMessages : NSObject @end
INAPPMESSAGESCORE_EXPORT @interface IAMCountableEvent : IAMEvent @end
INAPPMESSAGESCORE_EXPORT @interface IAMValueEvent : IAMEvent @end
INAPPMESSAGESCORE_EXPORT @interface IAMApplicationDidBecomeActiveEvent : IAMCountableEvent @end

#endif
