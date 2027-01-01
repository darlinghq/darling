// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>

#define EXPORT extern __attribute__((visibility("default")))
#pragma clang diagnostic ignored "-Wextern-initializer"
#define STUB(name) EXPORT void *name(void) { NSLog(@"MapsSupport: %s is a stub", #name); return NULL; }

// Settings. Their contents are not known, here they are two empty pointers.
#define SETTING(name) EXPORT const void *const name[2] = { NULL, NULL };

SETTING(GEOConfigMSPDefaultArrivingSoonInterval)
SETTING(GEOConfigMSPSenderLiveStrategyETAUpdateIntervalThrottle)
SETTING(GEOConfigMSPSenderMinimalStrategyETAUpdateIntervalThrottle)
SETTING(GEOConfigMSPSharedTripServerEnabled)
SETTING(GEOConfigMSPShareETAIncludeMockClosedTripWithPastETAForUITesting)
SETTING(GEOConfigMSPShareETAIncludeMockMPRMiddleOfRouteTripForUITesting)
SETTING(GEOConfigMSPShareETAIncludeMockMPRTripForUITesting)
SETTING(GEOConfigMSPShareETAIncludeMockSkyTripForUITesting)
SETTING(GEOConfigMSPShareETAIncludeMockTripForUITesting)
SETTING(GEOConfigMSPShareETASupportedReceivingTransportTypes)
SETTING(GEOConfigMSPShareETASuppressSharingRoutingPathLegs)
SETTING(GEOConfigMSPShareETASuppressSharingWaypointRoutes)
SETTING(MapsSupportConfig_ClimateShowAirQualityIndex)
SETTING(MapsSupportConfig_ClimateShowWeatherConditions)

EXPORT NSString *const MSPSharedTripErrorDomain = @"com.apple.Maps.SharedTrip";
EXPORT NSString *const MSPSharedTripServiceRCS = @"RCS";
EXPORT NSString *const MSPSharedTripServiceSMS = @"SMS";

// Darling has no service for sharing a trip, so it is not available.
EXPORT BOOL MSPSharedTripReceivingAvailable(void)
{
	return NO;
}

EXPORT BOOL MSPSharedTripSharingAvailable(void)
{
	return NO;
}

// The three kinds of transport that macOS supports. Which ones they are is not known.
static BOOL isSupported(NSInteger transportType)
{
	return transportType == 1 || transportType == 2 || transportType == 5;
}

EXPORT BOOL MSPSharedTripReceiverDetailViewSupportedForTransportType(NSInteger transportType)
{
	return isSupported(transportType);
}

EXPORT BOOL MSPSharedTripSharingSupportedForTransportType(NSInteger transportType)
{
	return isSupported(transportType);
}

@interface MSPMapsPaths : NSObject
@end

EXPORT NSBundle *MSPBundle(void)
{
	return [NSBundle bundleForClass:[MSPMapsPaths class]];
}

// Stubs: what these do with an object is not known. Those with a completion block do not call it, its arguments are not known.
STUB(MSPHistoryEntryGetStorage)
STUB(MSPHistoryEntryMakeFromStorage)
STUB(MSPSharedTripServiceNameForRawServiceName)
STUB(MSPUGCFetchClientCertificate)
STUB(MSPUGCFetchClientCertificateWithCompletion)
STUB(MSPUGCPerformLogDiscardForCurrentSessionWithCompletion)
STUB(MSPUGCPerformLogDiscardForSessionWithCompletion)
