/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef LOOKUP_H
#define LOOKUP_H

#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>

#ifndef LOOKUP_EXPORT
#define LOOKUP_EXPORT __attribute__((visibility("default")))
#endif

LOOKUP_EXPORT extern NSString * const LUNotificationPopoverWillClose;
LOOKUP_EXPORT extern NSString * const LUTermOptionDisableSearchTermIndicator;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeyClippingRect;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeyLanguage;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeyPartOfSpeech;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeyScaleFactor;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeySearchContext;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeySearchDomain;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeySelectionType;
LOOKUP_EXPORT extern NSString * const LUTermOptionKeyTriggerType;

/* GUESS: presence-only in Rung 4 probe; true kinds, signatures, and values unknown. */
LOOKUP_EXPORT void *LUCanConnectToService(void);
LOOKUP_EXPORT extern const double LULookupVersionNumber;
LOOKUP_EXPORT extern const unsigned char LULookupVersionString[];

LOOKUP_EXPORT @interface LULookupDefinitionModule : NSObject @end
LOOKUP_EXPORT @interface LULookupRemoteViewController : NSViewController @end
LOOKUP_EXPORT @interface LUPresenter : NSObject @end
LOOKUP_EXPORT @interface LUTextAccessor : NSObject @end

#endif
