// CFLAGS: -Isrc/private-frameworks/NotesAnalytics/include -fno-objc-arc -Wall -Wextra -framework Foundation -F/System/Library/PrivateFrameworks -framework NotesAnalytics -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <Foundation/Foundation.h>
#import <NotesAnalytics/NotesAnalytics.h>
#include <stdio.h>

static int failures;
static int trackedDeallocated;

@interface TrackedObject : NSObject
@end

@implementation TrackedObject
- (void)dealloc
{
	++trackedDeallocated;
	[super dealloc];
}
@end

static void expect(BOOL ok, const char *what)
{
	if (!ok) {
		printf("FAIL: %s\n", what);
		failures++;
	}
}

static void checkMethods(void)
{
	ICNAController *controller = [ICNAController sharedController];
	expect(controller != nil && controller == [ICNAController sharedController], "analytics controller");
	expect([controller appDelegate] == nil, "app delegate starts nil");
	id delegate = [[[NSObject alloc] init] autorelease];
	[controller setAppDelegate:delegate];
	expect([controller appDelegate] == delegate, "app delegate is kept");
	[controller setAppDelegate:nil];
	expect([controller appDelegate] == nil, "app delegate clears");
	[controller startAppSession];
	[controller startSessionWithReferralURL:nil referralApplication:nil];
	expect(![ICNAEventReporter isOptedInForAnalytics], "no analytics opt-in");
	ICNASnapshotReporter *reporter = [ICNASnapshotReporter sharedReporter];
	expect(reporter != nil && reporter == [ICNASnapshotReporter sharedReporter], "shared snapshot reporter");
	[reporter submitMiniSnapshot];
	trackedDeallocated = 0;
	TrackedObject *tController = [[TrackedObject alloc] init];
	TrackedObject *tEvent = [[TrackedObject alloc] init];
	TrackedObject *tSnapshot = [[TrackedObject alloc] init];
	ICNASnapshotBackgroundTask *task = [[ICNASnapshotBackgroundTask alloc] initWithAnalyticsController:tController eventReporter:tEvent snapshotReporter:tSnapshot];
	[tController release];
	[tEvent release];
	[tSnapshot release];
	expect(task != nil
	    && [task valueForKey:@"analyticsController"] == tController
	    && [task valueForKey:@"eventReporter"] == tEvent
	    && [task valueForKey:@"snapshotReporter"] == tSnapshot
	    && trackedDeallocated == 0, "snapshot background task retains arguments");
	[task release];
	expect(trackedDeallocated == 3, "snapshot background task releases arguments on dealloc");
	ICNASnapshotBackgroundTask *nilTask = [[[ICNASnapshotBackgroundTask alloc] initWithAnalyticsController:nil eventReporter:nil snapshotReporter:nil] autorelease];
	expect(nilTask != nil && [nilTask valueForKey:@"analyticsController"] == nil, "snapshot background task handles nil arguments");
}

int main(void)
{
	@autoreleasepool {
		expect(ICNAAppSessionDidRestartNotification != nil && [ICNAAppSessionDidRestartNotification isEqualToString:@"ICNAAppSessionDidRestartNotification"], "ICNAAppSessionDidRestartNotification");
		expect(ICNAAppSessionWillRestartNotification != nil && [ICNAAppSessionWillRestartNotification isEqualToString:@"ICNAAppSessionWillRestartNotification"], "ICNAAppSessionWillRestartNotification");
		expect(ICNAEventReporterLostSessionNotification != nil && [ICNAEventReporterLostSessionNotification isEqualToString:@"ICNAEventReporterLostSessionNotification"], "ICNAEventReporterLostSessionNotification");
		expect(kICInternalSettingsAllowSnapshotEveryLaunch != nil && [kICInternalSettingsAllowSnapshotEveryLaunch isEqualToString:@"kICInternalSettingsAllowSnapshotEveryLaunch"], "kICInternalSettingsAllowSnapshotEveryLaunch");
		expect(kICNADebugDataName != nil && [kICNADebugDataName isEqualToString:@"kICNADebugDataName"], "kICNADebugDataName");
		expect(kICNASubtrackerNameAppDelegate != nil && [kICNASubtrackerNameAppDelegate isEqualToString:@"kICNASubtrackerNameAppDelegate"], "kICNASubtrackerNameAppDelegate");
		expect(kICNASubtrackerNameDeleteDecisionController != nil && [kICNASubtrackerNameDeleteDecisionController isEqualToString:@"kICNASubtrackerNameDeleteDecisionController"], "kICNASubtrackerNameDeleteDecisionController");
		expect([[[[ICNAController alloc] init] autorelease] isKindOfClass:[NSObject class]], "ICNAController");
		expect([[[[ICNAEventReporter alloc] init] autorelease] isKindOfClass:[NSObject class]], "ICNAEventReporter");
		expect([[[[ICNAOptedInObject alloc] init] autorelease] isKindOfClass:[NSObject class]], "ICNAOptedInObject");
		expect([[[[ICNASnapshotBackgroundTask alloc] init] autorelease] isKindOfClass:[NSObject class]], "ICNASnapshotBackgroundTask");
		expect([[[[ICNASnapshotReporter alloc] init] autorelease] isKindOfClass:[NSObject class]], "ICNASnapshotReporter");
		checkMethods();
	}
	return failures ? 1 : 0;
}
