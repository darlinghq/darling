/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <NotesAnalytics/NotesAnalytics.h>

NSString *const ICNAAppSessionDidRestartNotification = @"ICNAAppSessionDidRestartNotification";
NSString *const ICNAAppSessionWillRestartNotification = @"ICNAAppSessionWillRestartNotification";
NSString *const ICNAEventReporterLostSessionNotification = @"ICNAEventReporterLostSessionNotification";
NSString *const kICInternalSettingsAllowSnapshotEveryLaunch = @"kICInternalSettingsAllowSnapshotEveryLaunch";
NSString *const kICNADebugDataName = @"kICNADebugDataName";
NSString *const kICNASubtrackerNameAppDelegate = @"kICNASubtrackerNameAppDelegate";
NSString *const kICNASubtrackerNameDeleteDecisionController = @"kICNASubtrackerNameDeleteDecisionController";

@implementation ICNAController {
	id _appDelegate;
}

+ (instancetype)sharedController
{
	static id instance;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		instance = [[self alloc] init];
	});
	return instance;
}

- (id)appDelegate
{
	return _appDelegate;
}

- (void)setAppDelegate:(id)appDelegate
{
	_appDelegate = appDelegate;
}

- (void)startAppSession
{
}

- (void)startSessionWithReferralURL:(id)referralURL referralApplication:(id)referralApplication
{
	(void)referralURL;
	(void)referralApplication;
}
@end

@implementation ICNAEventReporter
+ (BOOL)isOptedInForAnalytics
{
	return NO;
}
@end

@implementation ICNAOptedInObject
@end

@implementation ICNASnapshotBackgroundTask {
	id _analyticsController;
	id _eventReporter;
	id _snapshotReporter;
}

- (instancetype)initWithAnalyticsController:(id)controller eventReporter:(id)eventReporter snapshotReporter:(id)snapshotReporter
{
	if ((self = [super init])) {
		_analyticsController = [controller retain];
		_eventReporter = [eventReporter retain];
		_snapshotReporter = [snapshotReporter retain];
	}
	return self;
}

- (void)dealloc
{
	[_analyticsController release];
	[_eventReporter release];
	[_snapshotReporter release];
	[super dealloc];
}
@end

@implementation ICNASnapshotReporter
+ (instancetype)sharedReporter
{
	static id instance;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		instance = [[self alloc] init];
	});
	return instance;
}

- (void)submitMiniSnapshot
{
}
@end
