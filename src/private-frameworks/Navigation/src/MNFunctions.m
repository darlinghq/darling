// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Compared with the results of macOS 26.7.3, except the two stubs at the end (PROVENANCE.md, tests/src/navigation.m).

#import <Foundation/Foundation.h>
#include <math.h>

#define MN_EXPORT extern __attribute__((visibility("default")))

typedef struct { double latitude, longitude; } MNCoordinate;

typedef NS_ENUM(NSInteger, MNNavigationServiceState) {
	MNStopped, MNPredicting, MNPreparing, MNRoutePreviewGuidance, MNFullGuidanceTurnByTurn, MNLowGuidanceTurnByTurn, MNStepping,
};

// QUIRK: macOS 26.7.3 does not see that 180 and -180 degrees are the same place
// (black-box observation, tier 2: run 52034571341 in PROVENANCE.md, tests/src/navigation.m).
MN_EXPORT BOOL CLCoordinateEqualToCoordinateEpsilon(MNCoordinate a, MNCoordinate b, double epsilon)
{
	return fabs(a.latitude - b.latitude) < epsilon && fabs(a.longitude - b.longitude) < epsilon;
}

MN_EXPORT NSString *MNNavigationServiceStateAsString(MNNavigationServiceState state)
{
	switch (state) {
		case MNPredicting: return @"Predicting";
		case MNPreparing: return @"Preparing";
		case MNRoutePreviewGuidance: return @"RoutePreviewGuidance";
		case MNFullGuidanceTurnByTurn: return @"FullGuidanceTurnByTurn";
		case MNLowGuidanceTurnByTurn: return @"LowGuidanceTurnByTurn";
		case MNStepping: return @"Stepping";
		// QUIRK: macOS 26.7.3 also gives this for numbers that are no state, although they count as navigating
		// (black-box observation, tier 2: run 52032730897 in PROVENANCE.md, tests/src/navigation.m).
		default: return @"Stopped";
	}
}

// QUIRK: on macOS 26.7.3 numbers that are no state count as navigating
// (black-box observation, tier 2: run 52032730897 in PROVENANCE.md, tests/src/navigation.m).
MN_EXPORT BOOL MNNavigationServiceStateIsNavigating(MNNavigationServiceState state)
{
	return state < MNStopped || state > MNRoutePreviewGuidance;
}

MN_EXPORT BOOL MNNavigationServiceStateChangedToNavigating(MNNavigationServiceState from, MNNavigationServiceState to)
{
	return !MNNavigationServiceStateIsNavigating(from) && MNNavigationServiceStateIsNavigating(to);
}

MN_EXPORT BOOL MNNavigationServiceStateChangedFromNavigatingToStopped(MNNavigationServiceState from, MNNavigationServiceState to)
{
	return MNNavigationServiceStateIsNavigating(from) && to == MNStopped;
}

// What the numbers of the transport types mean is not known.
MN_EXPORT BOOL MNTransportTypeSupportsTurnByTurn(NSInteger type)
{
	return type == 0 || type == 2 || type == 3;
}

// What the numbers mean is not known.
MN_EXPORT NSInteger MNInstructionsShortPromptTypeForManeuver(NSInteger maneuver)
{
	static const unsigned char types[] = {
		0, 18, 34, 1, 18, 1, 2, 2, 2, 2, 2, 34, 2, 2, 2, 2, 4, 3, 4, 2,
		18, 34, 2, 2, 2, 19, 18, 18, 34, 18, 34, 2, 2, 20, 36, 18, 2, 2, 2, 4,
		2, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34, 34,
		18, 34, 18, 34,
	};
	return maneuver >= 0 && maneuver < (NSInteger)sizeof(types) ? types[maneuver] : 2;
}

MN_EXPORT NSString *MNLocaleDidChangeNotification(void)
{
	return @"MNLocaleDidChangeNotification";
}

// Stub: Darling does not ask the audio devices.
MN_EXPORT BOOL MNHeadphonesAreInUse(void)
{
	NSLog(@"Navigation: %s is a stub", __func__);
	return NO;
}

// Stub: what macOS returns is not known.
MN_EXPORT NSInteger MNInstructionsCalculateDistanceUnits(void)
{
	NSLog(@"Navigation: %s is a stub", __func__);
	return 0;
}
