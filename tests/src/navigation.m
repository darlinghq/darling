// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of Navigation that applications import, and results of its C functions, as macOS 26.7.3 gives them.
// Build on a Mac: clang navigation.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// A superclass and the classes that derive from it
static const char *const classes[][2] = {
	{ "CLLocation",
		"MNLocation " },
	{ "GEORouteAttributes",
		"MNRouteAttributes " },
	{ "MNIPCMessage",
		"MNIPCGuidanceStateReply MNIPCLaneGuidanceMessage MNIPCShieldInfoMessage MNIPCTrafficIncidentAlertMessage "
		"MNIPCTransitAlightMessage " },
	{ "MNRealtimeUpdate",
		"MNRealtimeTransitUpdate " },
	{ "MNTransitInstruction",
		"MNTransitStepInstruction MNTransitWalkingSegmentInstruction " },
	{ "NSObject",
		"MNComparison MNDirectionsRequestDetails MNDisplayETAInfo MNFilePaths MNGuidanceARInfo MNGuidanceLaneInfo "
		"MNGuidanceSignDescription MNGuidanceSignInfo MNHybridLocationProvider MNIPCMessage MNLPRRuleHelper "
		"MNNavigationService MNNavigationServiceDirectionsRequestTicket MNRouteDivergenceFinder MNRouteEditor "
		"MNRouteEditorRequest MNRouteEditorRequestTicket MNRouteProximitySensor MNStartNavigationDetails "
		"MNSuggestedNavigationModeFinder MNTraceBookmarkRecorder MNTraceLoader MNTraceRecordingData MNTrafficIncidentAlert " },
};

// Functions and data
static const char symbols[] =
	"CLCoordinateEqualToCoordinateEpsilon MNErrorDomain MNHeadphonesAreInUse MNInstructionsCalculateDistanceUnits "
	"MNInstructionsShortPromptTypeForManeuver MNLocaleDidChangeNotification MNNavigationServiceStateAsString "
	"MNNavigationServiceStateChangedFromNavigatingToStopped MNNavigationServiceStateChangedToNavigating "
	"MNNavigationServiceStateIsNavigating MNTransportTypeSupportsTurnByTurn NavigationConfig_AutomaticallyEndOnArrival "
	"NavigationConfig_AutomaticallyEndOnVehicleDisconnectAfterArrival NavigationConfig_CarPlay_RouteHandoffActive "
	"NavigationConfig_DebugNavigationIncludeRealtimeUpdates NavigationConfig_Dodgeball_AlertDisplayDurationSeconds "
	"NavigationConfig_Dodgeball_DirectionsFakeIncidentAlert "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentHideTriggerPointAllowTruncating "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentHideTriggerPointDistanceOffset "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentPersistAcrossUpdates "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentProgressBarDistanceOffset "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentProgressBarDurationSeconds "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentShowTriggerPointAllowTruncating "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentShowTriggerPointDistanceOffset "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentTriggerRangeDisplayTime "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentTriggerRangeMinDisplayTime "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentTriggerRangePriority "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentTriggerRangeUseHideAtPoint "
	"NavigationConfig_Dodgeball_Directions_FakeIncidentUseProgressBar "
	"NavigationConfig_Dodgeball_DropDodgeballDistanceRatio NavigationConfig_Dodgeball_ETAUFakeIncidentAlert "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentDescription "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentHideTriggerPointAllowTruncating "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentHideTriggerPointDistanceOffset "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentPersistAcrossUpdates "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentProgressBarDistanceOffset "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentProgressBarDurationSeconds "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentShowTriggerPointAllowTruncating "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentShowTriggerPointDistanceOffset "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentTitle "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentTriggerRangeDisplayTime "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentTriggerRangeMinDisplayTime "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentTriggerRangePriority "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentTriggerRangeUseHideAtPoint "
	"NavigationConfig_Dodgeball_ETAU_FakeIncidentUseProgressBar "
	"NavigationConfig_Dodgeball_FakeIncidentAlertDefaultButtonIndex "
	"NavigationConfig_Dodgeball_FakeIncidentAlertShouldShowDismissButton "
	"NavigationConfig_Dodgeball_FakeIncidentSimulateVotingButtons NavigationConfig_Dodgeball_FakeIncidentUseTriggerRanges "
	"NavigationConfig_Dodgeball_FakeIncidentVotingButtonDisplay NavigationConfig_Dodgeball_OverridePriorityField "
	"NavigationConfig_Dodgeball_OverridePriorityFieldValue NavigationConfig_ETAResponseFailureAlert "
	"NavigationConfig_ETAUpdateInterval NavigationConfig_ETA_DisplayETALogging NavigationConfig_ETA_UseClientRounding "
	"NavigationConfig_EVChargingMonitorMaximumTime NavigationConfig_EVChargingMonitorMinimumTime "
	"NavigationConfig_EnableDodgeball NavigationConfig_EnableNavigationTransportModeSwitching "
	"NavigationConfig_IgnoreCourseAccuracy NavigationConfig_InitialETARequestDelay "
	"NavigationConfig_LocationProjectionTimeSeconds NavigationConfig_LocationTracking_Walking_CustomRoute_RerouteDistance "
	"NavigationConfig_LocationTracking_Walking_CustomRoute_RerouteDistanceBeforeOnRoute "
	"NavigationConfig_LogRoutes_RoutePreview_AlternateRoutes NavigationConfig_LogRoutes_RoutePreview_MainRoute "
	"NavigationConfig_MPRDepartureAutoAdvanceSensitivity NavigationConfig_MPRDepartureAutoAdvanceUsingArrivalRegion "
	"NavigationConfig_MPRDepartureAutoAdvanceWithNoArrivalRegion NavigationConfig_MPRDepartureDistanceFromWaypointPoints "
	"NavigationConfig_MPRDepartureDistanceToCenter NavigationConfig_MPRDepartureNumLocationsForArrivalRegion "
	"NavigationConfig_MPRDepartureTimeAtWaypoint "
	"NavigationConfig_MapMatching_NewMapMatcher_AsyncConnectedRoadSimilaritySearch "
	"NavigationConfig_MapMatching_NewMapMatcher_AsyncConnectedRoadSimilaritySearchDepth "
	"NavigationConfig_MapMatching_NewMapMatcher_DeadReckonConnectedRouteMatch "
	"NavigationConfig_MapMatching_UseNewMapMatcher NavigationConfig_NavigationDebugPanelMuteVoice "
	"NavigationConfig_NavigationDingInstead NavigationConfig_NavigationDisableServerTTS "
	"NavigationConfig_NavigationShowLiveAlternateRoutesInTrenchMode "
	"NavigationConfig_Parking_BackgroundWalkingRouteMinRerouteDistance "
	"NavigationConfig_Parking_BackgroundWalkingRouteMinTimeBetweenReroutes NavigationConfig_Parking_EasyParkingDetection "
	"NavigationConfig_PreNavigation_CustomRoute_AllowMidRouteStart "
	"NavigationConfig_PreNavigation_CustomRoute_MaxNumberOfAnchors "
	"NavigationConfig_PreNavigation_CustomRoute_MidRouteStartDistanceThreshold "
	"NavigationConfig_ReportAndVerifyIncidentsWhileNavigating "
	"NavigationConfig_ShouldShowRadarPromptForRoutingServiceErrors NavigationConfig_ShouldUseSpokenGuidanceDebugVolume "
	"NavigationConfig_SimulationEnabled NavigationConfig_SimulationKeepLocationAfterEndingNavigation "
	"NavigationConfig_SimulationMinimumSpeed NavigationConfig_SimulationMoveToIntermediateWaypoints "
	"NavigationConfig_SimulationSearchForParking NavigationConfig_SimulationShouldShowPrompt "
	"NavigationConfig_SimulationSimulateGeoFences NavigationConfig_SimulationSpeedMultiplier "
	"NavigationConfig_SimulationSpeedOverride NavigationConfig_SimulationStartDistanceBeforeWaypoint "
	"NavigationConfig_SimulationStartWaypoint NavigationConfig_SimulationType "
	"NavigationConfig_SimulationWaitAtWaypointDuration "
	"NavigationConfig_Simulation_FollowCurrentRouteThenOffRoute_OffRouteAfterThreshold "
	"NavigationConfig_Simulation_FollowCurrentRouteThenOffRoute_OffRouteDistanceTarget "
	"NavigationConfig_SpokenGuidanceChimeBeforeInstruction NavigationConfig_SpokenGuidanceDebugVolume "
	"NavigationConfig_SpokenGuidanceLevel_Cycling NavigationConfig_SpokenGuidanceLevel_Driving "
	"NavigationConfig_SpokenGuidanceLevel_Walking NavigationConfig_SpokenGuidanceMaxVolume "
	"NavigationConfig_SpokenGuidanceMinVolume NavigationConfig_SpokenGuidancePauseSpokenAudio "
	"NavigationConfig_SpokenGuidanceUseHFP NavigationConfig_SpokenGuidanceVolumeUserChoice "
	"NavigationConfig_TracePlaybackDefaultSpeedMultiplier NavigationConfig_TracePlaybackInitialRouteSource "
	"NavigationConfig_TracePlaybackShouldLoadETAUpdatesFromTrace "
	"NavigationConfig_TracePlaybackShouldLoadReroutesFromTrace "
	"NavigationConfig_TracePlaybackShouldLoadWaypointReroutesFromTrace NavigationConfig_TracePlaybackShouldSendAnalytics "
	"NavigationConfig_TracePlaybackShouldSimulateNetworkConditions "
	"NavigationConfig_TracePlaybackShouldUpdateRouteWhenJumping "
	"NavigationConfig_TracePlayback_NavigationUpdates_ChangeRoute "
	"NavigationConfig_TracePlayback_NavigationUpdates_DepartWaypoint NavigationConfig_TraceRecordingCopyToCrashReporter "
	"NavigationConfig_TraceRecordingCreateSymbolicLinkToLatestTrace NavigationConfig_TraceRecordingEnabled "
	"NavigationConfig_TraceRecordingRoutePreviewGuidanceEnabled NavigationConfig_TransitMockWeakSignalNotifications "
	"NavigationConfig_UseCLDrivingMapMatchedLocations NavigationConfig_UseCLPedestrianMapMatchedLocations "
	"OBJC_METACLASS_$_MNIPCMessage OBJC_METACLASS_$_MNNavigationServiceDirectionsRequestTicket ";

static const char *const strings[] = {
	"MNErrorInternalDescriptionKey",
	"MNErrorInterruptionDatesKey",
	"MNRouteEditorErrorUnsupportedCountriesKey",
};

typedef struct { double latitude, longitude; } Coordinate;

static void *framework;
static int failures;

static void expect(BOOL condition, const char *what)
{
	if (condition) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		for (NSString *each in [[NSString stringWithUTF8String:classes[i][1]] componentsSeparatedByString:@" "]) {
			if (![each length]) continue;
			Class class = (Class)dlsym(framework, [[@"OBJC_CLASS_$_" stringByAppendingString:each] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][0]), [each UTF8String]);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(class && ![class performSelector:@selector(darlingTestMessage)], [each UTF8String]);
#endif
		}
	}
	for (NSString *each in [[NSString stringWithUTF8String:symbols] componentsSeparatedByString:@" "])
		if ([each length]) expect(dlsym(framework, [each UTF8String]) != NULL, [each UTF8String]);
	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *const *value = dlsym(framework, strings[i]);
		expect(value && [*value isEqualToString:[NSString stringWithUTF8String:strings[i]]], strings[i]);
	}
}

static void testFunctions(void)
{
	static NSString *const states[] = {
		@"Stopped", @"Predicting", @"Preparing", @"RoutePreviewGuidance", @"FullGuidanceTurnByTurn", @"LowGuidanceTurnByTurn",
		@"Stepping", @"Stopped",
	};
	static const unsigned char prompts[] = {
		0, 18, 34, 1, 18, 1, 2, 2, 2, 2, 2, 34, 2, 2, 2, 2, 4, 3, 4, 2, 18, 34, 2, 2, 2,
		19, 18, 18, 34, 18, 34, 2, 2, 20, 36, 18, 2, 2, 2, 4, 2, 34, 34, 34, 34, 34, 34, 34, 34, 34,
		34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 18, 34, 18, 34, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
		2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
	};
	NSString *(*nameOf)(long) = dlsym(framework, "MNNavigationServiceStateAsString");
	BOOL (*navigating)(long) = dlsym(framework, "MNNavigationServiceStateIsNavigating");
	BOOL (*started)(long, long) = dlsym(framework, "MNNavigationServiceStateChangedToNavigating");
	BOOL (*stopped)(long, long) = dlsym(framework, "MNNavigationServiceStateChangedFromNavigatingToStopped");
	BOOL (*turns)(long) = dlsym(framework, "MNTransportTypeSupportsTurnByTurn");
	long (*prompt)(long) = dlsym(framework, "MNInstructionsShortPromptTypeForManeuver");
	BOOL (*equal)(Coordinate, Coordinate, double) = dlsym(framework, "CLCoordinateEqualToCoordinateEpsilon");
	NSString *(*locale)(void) = dlsym(framework, "MNLocaleDidChangeNotification");
	if (!nameOf || !navigating || !started || !stopped || !turns || !prompt || !equal || !locale) return; // already a failure

	for (long i = 0; i < 8; i++) {
		expect([nameOf(i) isEqualToString:states[i]], "name of a state");
		expect(navigating(i) == (i > 3), "navigating");
		expect(turns(i) == (i == 0 || i == 2 || i == 3), "turn by turn");
		for (long k = 0; k < 8; k++) {
			expect(started(i, k) == (i <= 3 && k > 3), "change to navigating");
			expect(stopped(i, k) == (i > 3 && k == 0), "change to stopped");
		}
	}
	// QUIRKs in MNFunctions.m: numbers that are no state count as navigating, but are called "Stopped" (7 above).
	expect(navigating(-1), "a state that does not exist");
	for (long i = 0; i < 100; i++) expect(prompt(i) == prompts[i], "prompt type");
	expect(prompt(-1) == 2, "prompt type of no maneuver");

	Coordinate zero = { 0, 0 }, near = { 0.0099, 0 }, far = { 0.01, 0 }, east = { 0, 179.995 }, west = { 0, -180 };
	expect(equal(zero, near, 0.01) && !equal(zero, far, 0.01), "the distance itself is too far");
	// QUIRK in MNFunctions.m: 180 and -180 degrees are not seen as the same place.
	expect(!equal(zero, zero, 0) && !equal(east, west, 0.01), "no distance, and the date line");
	expect([locale() isEqualToString:@"MNLocaleDidChangeNotification"], "locale notification");
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	framework = dlopen("/System/Library/PrivateFrameworks/Navigation.framework/Navigation", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
	testNames();
	testFunctions();

	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
