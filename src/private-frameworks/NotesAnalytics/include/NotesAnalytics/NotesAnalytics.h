/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* This framework records no usage data and sends nothing. */

#ifndef NOTESANALYTICS_H
#define NOTESANALYTICS_H

#import <Foundation/Foundation.h>

__attribute__((visibility("default"))) extern NSString *const ICNAAppSessionDidRestartNotification;
__attribute__((visibility("default"))) extern NSString *const ICNAAppSessionWillRestartNotification;
__attribute__((visibility("default"))) extern NSString *const ICNAEventReporterLostSessionNotification;
__attribute__((visibility("default"))) extern NSString *const kICInternalSettingsAllowSnapshotEveryLaunch;
__attribute__((visibility("default"))) extern NSString *const kICNADebugDataName;
__attribute__((visibility("default"))) extern NSString *const kICNASubtrackerNameAppDelegate;
__attribute__((visibility("default"))) extern NSString *const kICNASubtrackerNameDeleteDecisionController;

__attribute__((visibility("default")))
@interface ICNAController : NSObject
+ (instancetype)sharedController;
// The delegate is not retained.
- (id)appDelegate;
- (void)setAppDelegate:(id)appDelegate;
- (void)startAppSession;
- (void)startSessionWithReferralURL:(id)referralURL referralApplication:(id)referralApplication;
@end

__attribute__((visibility("default")))
@interface ICNAEventReporter : NSObject
+ (BOOL)isOptedInForAnalytics;
@end

__attribute__((visibility("default")))
@interface ICNAOptedInObject : NSObject
@end

__attribute__((visibility("default")))
@interface ICNASnapshotBackgroundTask : NSObject
- (instancetype)initWithAnalyticsController:(id)controller eventReporter:(id)eventReporter snapshotReporter:(id)snapshotReporter;
@end

__attribute__((visibility("default")))
@interface ICNASnapshotReporter : NSObject
+ (instancetype)sharedReporter;
- (void)submitMiniSnapshot;
@end

#endif
