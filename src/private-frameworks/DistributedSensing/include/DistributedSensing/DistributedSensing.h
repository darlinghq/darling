/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef DISTRIBUTEDSENSING_H
#define DISTRIBUTEDSENSING_H

#import <Foundation/Foundation.h>

#ifndef DISTRIBUTEDSENSING_EXPORT
#define DISTRIBUTEDSENSING_EXPORT __attribute__((visibility("default")))
#endif

DISTRIBUTEDSENSING_EXPORT extern NSString * const DSErrorDomain;

DISTRIBUTEDSENSING_EXPORT @interface DSClientMotionDataOptions : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSCoreAnalyticsEventHandler : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSKeychainPersistence : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSListener : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSLogging : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSMotionListener : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSProvider : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSRapportDevice : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSSessionMetric : NSObject @end
DISTRIBUTEDSENSING_EXPORT @interface DSMotionStateListenerProxy : DSListener @end
DISTRIBUTEDSENSING_EXPORT @interface DSMotionProvider : DSProvider @end
DISTRIBUTEDSENSING_EXPORT @interface DSListenerDevice : DSRapportDevice @end
DISTRIBUTEDSENSING_EXPORT @interface DSProviderDevice : DSRapportDevice @end

#endif
