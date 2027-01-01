// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names that Maps and Podcasts import from six small private frameworks, and what their functions return on macOS 26.7.3.
// Build on a Mac: clang maps_small_libraries.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// A framework, a superclass and the classes that derive from it
static const char *const classes[][3] = {
	{ "GeoServices", "PBCodable",
		"GEOAnalyticsPipelineStateData " },
	{ "MapsSupport", "NSObject",
		"GCDTimer MSPFeedbackSubmissionTicket MSPLowFuelDetails MSPMapsInstallState MSPMapsPaths "
		"MSPMapsPushDaemonRemoteProxy MSPMutableHistoryEntry MSPSharedTripCapabilityLevelFetcher MSPSharedTripContact "
		"MSPSharedTripService " },
	{ "MapsSupport", "PBCodable",
		"MSPBookmarkStorage MSPDroppedPin MSPHistoryEntryStorage MSPPinStorage MSPPlaceBookmark MSPQuerySearch "
		"MSPTransitStorageLine MSPTransitStorageLineItem " },
	{ "MapsSupport", "MSPMutableHistoryEntry",
		"MSPMutableHistoryEntryPlaceDisplay MSPMutableHistoryEntryRoute MSPMutableHistoryEntrySearch " },
	{ "VirtualGarage", "PBCodable",
		"VGChargingNetworkStorage VGChargingNetworksStorage " },
	{ "VirtualGarage", "NSObject",
		"VGChargingNetwork VGChargingNetworkAvailabilityProvider VGVehicle VGVehicleState VGVirtualGarage "
		"VGVirtualGarageService " },
	{ "GeoAnalytics", "NSObject",
		"GEOAPEphemeralMapsPlaceIdsStateStore GEOAPEphemeralTapEventStateStore GEOAPPortal GEOAPServiceManager "
		"GEOAPUserActionDataModelInfoProviders GEOAPUserSessionSnapshot " },
	{ "GeoAnalytics", "GEOAnalyticsPipelineStateData",
		"GEOAPSharedStateData " },
	{ "SAObjects", "NSObject",
		"AceObject " },
	{ "SAObjects", "AceObject",
		"SABaseAceObject " },
	{ "SAObjects", "SABaseAceObject",
		"SADomainObject " },
	{ "SAObjects", "SADomainObject",
		"SAAbstractItemList SALocalSearchBusiness2 SALocalSearchMapItem SALocalSearchMapViewport SALocation " },
	{ "SAObjects", "SAAbstractItemList",
		"SALocalSearchMapItemList " },
	{ "PeopleSuggester", "NSObject",
		"_PSFeedbackAction _PSMapsFeedback _PSMapsPredictionContext _PSMapsSuggester " },
	{ "PeopleSuggester", "_PSFeedbackAction",
		"_PSMapsFeedbackAction " },
	{ "CoreRoutine", "NSObject",
		"RTLocationOfInterest RTRoutineManager " },
};

// A framework and its functions and settings
static const char *const symbols[][2] = {
	{ "MapsSupport",
		"GEOConfigMSPDefaultArrivingSoonInterval GEOConfigMSPSenderLiveStrategyETAUpdateIntervalThrottle "
		"GEOConfigMSPSenderMinimalStrategyETAUpdateIntervalThrottle GEOConfigMSPSharedTripServerEnabled "
		"GEOConfigMSPShareETAIncludeMockClosedTripWithPastETAForUITesting "
		"GEOConfigMSPShareETAIncludeMockMPRMiddleOfRouteTripForUITesting "
		"GEOConfigMSPShareETAIncludeMockMPRTripForUITesting GEOConfigMSPShareETAIncludeMockSkyTripForUITesting "
		"GEOConfigMSPShareETAIncludeMockTripForUITesting GEOConfigMSPShareETASupportedReceivingTransportTypes "
		"GEOConfigMSPShareETASuppressSharingRoutingPathLegs GEOConfigMSPShareETASuppressSharingWaypointRoutes "
		"MapsSupportConfig_ClimateShowAirQualityIndex MapsSupportConfig_ClimateShowWeatherConditions MSPBundle "
		"MSPHistoryEntryGetStorage MSPHistoryEntryMakeFromStorage "
		"MSPSharedTripReceiverDetailViewSupportedForTransportType MSPSharedTripReceivingAvailable "
		"MSPSharedTripServiceNameForRawServiceName MSPSharedTripSharingAvailable "
		"MSPSharedTripSharingSupportedForTransportType MSPUGCFetchClientCertificate "
		"MSPUGCFetchClientCertificateWithCompletion MSPUGCPerformLogDiscardForCurrentSessionWithCompletion "
		"MSPUGCPerformLogDiscardForSessionWithCompletion " },
	{ "VirtualGarage",
		"VirtualGarageConfig_EnableAutomaticVehicleUnpairing VirtualGarageConfig_EVRoutingAllowSteppingRoutes "
		"VirtualGarageConfig_EVRoutingEnableAutomaticVehicleDeselection "
		"VirtualGarageConfig_EVRoutingEnableIAP2Onboarding VirtualGarageConfig_EVRoutingForceShowLastSyncDate "
		"VirtualGarageConfig_EVRoutingIntentsRequestTimeout VirtualGarageConfig_EVRoutingOEMAppPullInterval "
		"VirtualGarageConfig_EVRoutingStreamUpdatesDuringNav VirtualGarageConfig_EVRoutingSynchronousVehicleStateUpdate "
		"VirtualGarageConfig_EVRoutingUseCarDisplaySimIdentifier VirtualGarageConfig_EVRoutingUseMapsSyncLiveUpdates "
		"GEOEvChargingConnectorTypeFromVGConnectorType IsEVRoutingSupported "
		"startHostingVirtualGarageServiceWithPersister stopHostingVirtualGarageService "
		"VGChargingConnectorTypeOptionsList VGChargingConnectorTypeOptionsPacked VGChargingConnectorTypeOptionsUnpacked "
		"VGChargingNetworkStorageFromVGChargingNetwork " },
	{ "GeoAnalytics",
		"GeoAnalyticsConfig_AnalyticsPipelineEvalModeEnabled GeoAnalyticsConfig__debug_KeepUploadFiles "
		"GeoAnalyticsConfig__debug_UploadCountersEnabled GeoAnalyticsConfig_UseriCloudAccountAvailable " },
};

static const char *const strings[][3] = {
	{ "MapsSupport", "MSPSharedTripErrorDomain", "com.apple.Maps.SharedTrip" },
	{ "MapsSupport", "MSPSharedTripServiceRCS", "RCS" },
	{ "MapsSupport", "MSPSharedTripServiceSMS", "SMS" },
	{ "SAObjects", "SALocalSearchMapItemMapItemTypeBUSINESS_ITEMValue", "BUSINESS_ITEM" },
	{ "SAObjects", "SALocalSearchMapItemMapItemTypeCURRENT_LOCATIONValue", "CURRENT_LOCATION" },
	{ "SAObjects", "SAMPEpisodePlaybackOrderAPPLICATION_DEFAULTValue", "APPLICATION_DEFAULT" },
	{ "SAObjects", "SAMPEpisodePlaybackOrderNEWEST_FIRSTValue", "NEWEST_FIRST" },
	{ "SAObjects", "SAMPEpisodePlaybackOrderOLDEST_FIRSTValue", "OLDEST_FIRST" },
	{ "CoreRoutine", "RTLocationsOfInterestDidChangeNotification", "RTLocationsOfInterestDidChangeNotification" },
};

static int failures;

static void expect(BOOL right, const char *what)
{
	if (right) return;
	printf("FAIL: %s\n", what);
	failures++;
}

static void *find(const char *framework, const char *name)
{
	void *handle = dlopen([[NSString stringWithFormat:@"/System/Library/PrivateFrameworks/%s.framework/%s", framework, framework] UTF8String], RTLD_NOW);
	return handle ? dlsym(handle, name) : NULL;
}

static void testNames(void)
{
	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		for (NSString *each in [[NSString stringWithUTF8String:classes[i][2]] componentsSeparatedByString:@" "]) {
			if (![each length]) continue;
			Class class = (Class)find(classes[i][0], [[@"OBJC_CLASS_$_" stringByAppendingString:each] UTF8String]);
			expect(class && !strcmp(class_getName(class_getSuperclass(class)), classes[i][1]), [each UTF8String]);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			expect(![class performSelector:@selector(darlingTestMessage)]
				&& ![[[[class alloc] init] autorelease] performSelector:@selector(darlingTestMessage)], [each UTF8String]);
			// Their fields are not known here, so a message with content cannot be read.
			if ([class isSubclassOfClass:NSClassFromString(@"PBCodable")])
				expect(![[class alloc] initWithData:[NSData dataWithBytes:"\x08\x01" length:2]], [each UTF8String]);
#endif
		}
	}
	for (size_t i = 0; i < sizeof(symbols) / sizeof(symbols[0]); i++)
		for (NSString *each in [[NSString stringWithUTF8String:symbols[i][1]] componentsSeparatedByString:@" "])
			expect(![each length] || find(symbols[i][0], [each UTF8String]), [each UTF8String]);
	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *const *value = find(strings[i][0], strings[i][1]);
		expect(value && [*value isEqualToString:[NSString stringWithUTF8String:strings[i][2]]], strings[i][1]);
	}
}

#define CALL(type, framework, name, ...) ((type (*)(__VA_ARGS__))find(framework, name))

static void testMapsSupport(void)
{
	expect([[CALL(NSBundle *, "MapsSupport", "MSPBundle", void)() bundlePath] hasSuffix:@"/MapsSupport.framework"], "MSPBundle");
	BOOL (*detail)(long) = CALL(BOOL, "MapsSupport", "MSPSharedTripReceiverDetailViewSupportedForTransportType", long);
	BOOL (*sharing)(long) = CALL(BOOL, "MapsSupport", "MSPSharedTripSharingSupportedForTransportType", long);
	for (long type = -1; type < 9; type++) {
		BOOL supported = type == 1 || type == 2 || type == 5;
		expect(detail(type) == supported && sharing(type) == supported, "transport type of a shared trip");
	}
#ifdef DARLING // On macOS this depends on the account.
	expect(!CALL(BOOL, "MapsSupport", "MSPSharedTripReceivingAvailable", void)(), "receiving a trip");
	expect(!CALL(BOOL, "MapsSupport", "MSPSharedTripSharingAvailable", void)(), "sharing a trip");
#endif
}

static void testVirtualGarage(void)
{
	NSArray *list = CALL(NSArray *, "VirtualGarage", "VGChargingConnectorTypeOptionsList", void)();
	expect([list isEqualToArray:(@[ @1, @2, @4, @8, @16, @32, @64, @128, @256 ])], "list of connector types");
	long (*packed)(id) = CALL(long, "VirtualGarage", "VGChargingConnectorTypeOptionsPacked", id);
	expect(packed(nil) == 0 && packed(@[]) == 0 && packed(@[ @1, @1 ]) == 1 && packed(@[ @8, @3 ]) == 11 && packed(@[ @1024 ]) == 1024
		&& packed([NSSet setWithObjects:@1, @2, nil]) == 3, "packed connector types");
	NSArray *(*unpacked)(long) = CALL(NSArray *, "VirtualGarage", "VGChargingConnectorTypeOptionsUnpacked", long);
	expect([unpacked(-1) isEqualToArray:list] && [unpacked(3) isEqualToArray:(@[ @1, @2 ])] && [unpacked(0) count] == 0 && [unpacked(512) count] == 0,
		"unpacked connector types");
	static const long types[][2] = { { 1, 2 }, { 2, 4 }, { 4, 5 }, { 8, 1 }, { 16, 6 }, { 32, 7 }, { 64, 10 }, { 128, 8 }, { 256, 9 }, { 0, 0 }, { 3, 0 }, { 512, 0 } };
	for (size_t i = 0; i < sizeof(types) / sizeof(types[0]); i++)
		expect(CALL(int, "VirtualGarage", "GEOEvChargingConnectorTypeFromVGConnectorType", long)(types[i][0]) == types[i][1], "connector type of GeoServices");
	id storage = CALL(id, "VirtualGarage", "VGChargingNetworkStorageFromVGChargingNetwork", id)(nil);
	expect(storage && !strcmp(object_getClassName(storage), "VGChargingNetworkStorage"), "storage of no network");
#ifdef DARLING // YES on macOS
	expect(!CALL(BOOL, "VirtualGarage", "IsEVRoutingSupported", void)(), "routes for electric vehicles");
#endif
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);
	static const char *const frameworks[] = { "CoreRoutine", "GeoAnalytics", "MapsSupport", "PeopleSuggester", "SAObjects", "VirtualGarage" };
	for (int i = 0; i < 6; i++) {
		if (dlopen([[NSString stringWithFormat:@"/System/Library/PrivateFrameworks/%s.framework/%s", frameworks[i], frameworks[i]] UTF8String], RTLD_NOW)) continue;
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}
	testNames();
	testMapsSupport();
	testVirtualGarage();
	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
