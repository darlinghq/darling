// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The names of GeoServices that applications import, with the superclasses and strings of macOS 26.7.3.
// Build on a Mac: clang geoservices_names.m -framework Foundation

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

// A superclass and the classes that derive from it
static const char *const classes[][2] = {
	{ "GEOBaseMapItem",
		"GEODotPlaceMapItem GEOMapItemAssistant GEOURLBackedMapItem " },
	{ "GEOComposedRouteSegment",
		"GEOComposedWalkingRouteSegment " },
	{ "GEOComposedRouteStep",
		"GEOComposedTransitRouteStep GEOComposedWalkingRouteStep " },
	{ "GEOComposedTransitBaseRouteSegment",
		"GEOComposedTransitTripRouteSegment " },
	{ "GEOComposedTransitRouteStep",
		"GEOComposedTransitTripRouteStep " },
	{ "GEOComposedWaypoint",
		"GEOComposedRouteAnchorPoint GEOComposedWaypointEVStop GEOComposedWaypointToRoute " },
	{ "GEOEnvironmentInfo",
		"GEOCustomEnvironmentInfo " },
	{ "GEORouteBuilderBase",
		"GEORouteBuilder_PersistentData GEORouteBuilder_PlaceDataCuratedHike " },
	{ "NSObject",
		"GEOAddressObject GEOAlmanac GEOAltitudeManifest GEOAutocompleteSessionData GEOCollectionPublisherAttributionManager "
		"GEOCommuteNotificationDetails GEOComposedGeometryRoutePersistentData GEOComposedRoute GEOComposedRouteAnchorPointList "
		"GEOComposedRouteEVChargingStationInfo GEOComposedRouteLaneDirectionInfo GEOComposedRouteLaneInfo GEOComposedRouteLeg "
		"GEOComposedRouteSegment GEOComposedRouteStep GEOComposedString GEOComposedWaypointDisplayInfo GEOCountryConfiguration "
		"GEODirectionsError GEODirectionsFeedbackCollector GEODirectionsService GEOETATrafficUpdateErrorInfo "
		"GEOEnvironmentsController GEOEventRecorderInstrumentation GEOExperimentConfiguration GEOExploreGuides "
		"GEOFeatureStyleAttributes GEOFeaturesController GEOFilePaths GEOGuideLocation GEOIdealTransportTypeFinder GEOJunction "
		"GEOKeyBagNotification GEOLocationShifter GEOMIFAutocompleteBaseEntry GEOMIFAutocompleteEntry "
		"GEOMIFAutocompleteEntryClient GEOMIFAutocompleteEntryServer GEOMIFAutocompleteResponse GEOMIFAutocompleteResultSection "
		"GEOMapDataSubscriptionManager GEOMapFeatureAccess GEOMapItemChildItem GEOMapItemChildPlace GEOMapItemIdentifier "
		"GEOMapItemPhotoOptions GEOMapService GEOMapURLBuilder GEOMapsAuthServiceHelper GEONavRoutePreloadStrategy "
		"GEONetworkDefaults GEONetworkObserver GEONotificationPreferenceManager GEOObserverHashTable GEOPlaceCardRequester "
		"GEOPlaceCollection GEOPlatform GEOPublisher GEORPLegacyProblemRequester GEORecentLocations GEORelatedSearchSuggestion "
		"GEORequestCounter GEORequestResponsePersister GEOResourceManager GEOResourceManifestConfiguration "
		"GEOResourceManifestManager GEOResourceRequester GEOResultRefinement GEOResultRefinementMultiSelect "
		"GEOResultRefinementMultiSelectElement GEOResultRefinementOpenOptions GEOResultRefinementSection "
		"GEOResultRefinementSort GEOResultRefinementSortElement GEOResultRefinementTime GEOResultRefinementToggle "
		"GEOResumeRouteHandle GEORoadMatcher GEORouteInitializerData GEORouteMatch GEORouteMatcher GEORoutePreloader "
		"GEOSQLiteDB GEOSearchCategory GEOSessionUserActionMetadata GEOSortPriorityMapping GEOSpotlightSearchPunchIn "
		"GEOTileKeyList GEOTileLoader GEOTransitRoutePreloadStrategy GEOTransitRouteUpdater GEOTransitVehicleUpdater "
		"GEOUserAccountInfo GEOUserSession GEOUserSessionEntity GEOUtilityService GEOVenueFilterItem GEOVenueIdentifier " },
	{ "PBCodable",
		"GEOActiveTileGroup GEOAddStopRouteInfo GEOAddress GEOAdvisoryNotice GEOAnnouncement GEOAutoCompleteResultInfo "
		"GEOAutomobileOptions GEOBusiness GEOCameraFrame GEOChargeLocationDetails GEOClientACSuggestionEntry GEOCollectionPlace "
		"GEOCompanionRouteContext GEOCompanionStep GEOComposedWaypoint GEOCyclingOptions GEOCyclingUserPreferences "
		"GEOCyclingVehicleSpecifications GEODirectionsRequestFeedback GEODirectionsResponse GEODodgeballDetails "
		"GEOEVChargingInfo GEOEVStepFeedbackInfo GEOElevationProfile GEOFareOptions GEOGuidanceEvent GEOGuidanceEventFeedback "
		"GEOHyperlinkMetaData GEOJunctionViewGuidanceFeedback GEOLPRRoot GEOLaneArrowhead GEOLatLng GEOListResultItem "
		"GEOLocalizedString GEOLocation GEOLocationInfo GEOMapItemAddressBookAttributes GEOMapItemClientAttributes "
		"GEOMapItemCorrectedLocationAttributes GEOMapItemRoutineAttributes GEOMapItemStorage GEOMapItemStorageUserValues "
		"GEOMapRegion GEOMapServiceTraits GEOModality GEOMuninViewState GEOPDCameraFrame GEOPDEvChargingPort GEOPDLocationInfo "
		"GEOPDMuninViewState GEOPDPlace GEOPDPlaceResponse GEOPDPlaceSummaryDynamicContextServerOverride "
		"GEOPDPlaceSummaryFormat GEOPDPlaceSummaryLayoutLine GEOPDPlaceSummaryLayoutTemplateEntry GEOPDPlaceSummaryLayoutUnit "
		"GEOPDPlaceSummaryLayoutUnitString GEOPDPlaceSummaryResultLayoutTemplatePair GEOPDResultRefinementQuery "
		"GEOPDViewportInfo GEOPlace GEOPlaceActionDetails GEOPlaceSearchResponse GEOPoint GEOProactiveItem "
		"GEORPAddToMapFeedback GEORPAddressCorrections GEORPAddressFeedback GEORPAuxiliaryControl GEORPCategoryRating "
		"GEORPClientCapabilities GEORPCorrectedCoordinate GEORPCorrectedLabel GEORPCorrectedSearch "
		"GEORPCuratedCollectionContext GEORPCuratedCollectionCorrections GEORPCuratedCollectionFeedback GEORPDetails "
		"GEORPDirectionsCorrections GEORPDirectionsFeedback GEORPDirectionsFeedbackContext GEORPDisplayDetails "
		"GEORPEditedAccessPoint GEORPFeatureHandle GEORPFeedbackAddressFields GEORPFeedbackBusinessHours "
		"GEORPFeedbackClientImageInfo GEORPFeedbackCommonContext GEORPFeedbackCommonCorrections "
		"GEORPFeedbackComponentQueryParameters GEORPFeedbackDetails GEORPFeedbackDynamicForm GEORPFeedbackImageUploadParameters "
		"GEORPFeedbackImageUploadResult GEORPFeedbackInfo GEORPFeedbackLayoutConfigParameters GEORPFeedbackLayoutFormConfig "
		"GEORPFeedbackLogEventDetails GEORPFeedbackLogEventParameters GEORPFeedbackQueryParameters "
		"GEORPFeedbackRequestParameters GEORPFeedbackResponse GEORPFeedbackSubmissionParameters GEORPFeedbackUserInfo "
		"GEORPFilter GEORPGroundViewCorrections GEORPGroundViewFeedback GEORPGroundViewFeedbackContext GEORPImageUpdate "
		"GEORPIncidentAnnotationDetails GEORPIncidentFeedback GEORPIncidentLocation GEORPIncidentUserPath "
		"GEORPInstructionCorrection GEORPLocalityFeedback GEORPMapLocation GEORPNavigationSettings GEORPNewIncidentDetails "
		"GEORPNotification GEORPPersonalizedMapsContext GEORPPhotoAttributionPreferences GEORPPhotoAttributionPreferencesUpdate "
		"GEORPPhotoMetadata GEORPPlaceInfo GEORPPlaceRequestResponse GEORPPoiCorrections GEORPPoiEnrichmentPlaceContext "
		"GEORPPoiEnrichmentUpdate GEORPPoiFeedback GEORPPoiImageFeedback GEORPPoiImageFeedbackContext "
		"GEORPPoiImageFeedbackCorrections GEORPProblemStatus GEORPProblemStatusResponse GEORPRapInfo GEORPRapNotification "
		"GEORPRapNotificationLogEvent GEORPRapQueryParameters GEORPRapResponse GEORPRapUserResponseFeedback GEORPRatingValue "
		"GEORPScorecard GEORPScorecardUpdate GEORPSearchCommonContext GEORPSearchFeedback GEORPSearchFeedbackContext "
		"GEORPSearchFeedbackCorrections GEORPSiriContext GEORPSourceInfo GEORPStreetFeedback GEORPSuggestedRouteIndex "
		"GEORPSuggestionEntry GEORPTdmFraudNotificationParameters GEORPTdmInfo GEORPThirdPartyPhotoSharingPreference "
		"GEORPThirdPartyPhotoSharingPreferenceUpdate GEORPTileFeedback GEORPTimestamp GEORPTransitPoiCorrections "
		"GEORPTransitPoiFeedback GEORPUserCredentials GEORPUserLocationDetails GEORPUserPath GEORPUserSearchInput "
		"GEORPVisibleTileSet GEORideBookingIntentResponseFailure GEORoadAccessPoint GEORoadDescription GEORouteAttributes "
		"GEORouteDetails GEOSearchCategoryStorage GEOSearchImplicitFilterInfo GEOSharedNavState GEOSignGuidanceFeedback "
		"GEOSpokenGuidanceFeedback GEOStepFeedback GEOStopAddedDetails GEOStorageCompletion GEOStorageResumeRouteHandle "
		"GEOStorageRouteRequestStorage GEOStructuredAddress GEOStyleAttribute GEOStyleAttributes GEOSubPremise "
		"GEOSubactionMetaData GEOSuggestionItem GEOTrafficCameraInformation GEOTrafficRerouteFeedback "
		"GEOTraitsTransitScheduleFilter GEOTraitsTransitScheduleModeFilter GEOTraitsTransitScheduleTimeRange "
		"GEOTransitBoardingInfo GEOTransitBoardingInfoEntry GEOTransitOptions GEOTransitStepBadge GEOURLCamera "
		"GEOURLCollectionStorage GEOURLOptions GEOURLRouteHandle GEOURLTimePoint GEOUserIncidentReport GEOUserPreferences "
		"GEOUserReportLocationDetails GEOWalkingOptions GEOWalkingUserPreferences GEOWaypointInfo GEOWaypointLocation "
		"GEOWaypointRoute GEOWaypointTyped " },
	{ "PBRequest",
		"GEODirectionsRequest GEOPDPlaceRequest GEOPlaceSearchRequest GEORPFeedbackRequest GEORPProblemStatusRequest " },
};

// Functions and data
static const char symbols[] =
	"DefaultLoggingSubsystem FeatureStyleAttributesFind GEOActiveTileGroupChangedNotification "
	"GEOAllRequestCounterInterfaceTypes GEOAllRequestCounterInterfaceTypesCount GEOAlmanacAltitudeMiddleOfCivilTwilight "
	"GEOAlmanacAltitudeSunset GEOAlwaysUseV2PreambleForRequestKind GEOAngleDifferenceDegrees "
	"GEOAppleMediaServicesMediaTypeForGeoSubtype GEOBZ2Compress GEOBZ2Uncompress GEOBearingFromCoordinateToCoordinate "
	"GEOCalculateDistance GEOCanUserMakeLagunaBeachContributions GEOClosestCoordinateOnLineSegmentFromCoordinate "
	"GEOConfigGetArray GEOConfigGetBOOL GEOConfigGetDate GEOConfigGetDictionary GEOConfigGetDouble GEOConfigGetInteger "
	"GEOConfigGetPropertiesForKey GEOConfigGetSet GEOConfigGetString GEOConfigGetUInteger GEOConfigGetUint64 "
	"GEOConfigGetValueWithSourceString GEOConfigKey_Invalid GEOConfigRemoveBlockListener "
	"GEOConfigRemoveDelegateListenerForAllKeys GEOConfigRemoveDelegateListenerForKey GEOConfigSetArray GEOConfigSetBOOL "
	"GEOConfigSetDate GEOConfigSetDictionary GEOConfigSetDouble GEOConfigSetInteger GEOConfigSetSet GEOConfigSetString "
	"GEOConfigSetSyncBOOL GEOConfigSetSyncDate GEOConfigSetSyncInteger GEOConfigSetUInteger GEOConfigSetUint64 "
	"GEOCoordinateRegionMakeWithDistance GEOCreateBodyDataForProtocolBufferRequest GEODataRequestKindAsString "
	"GEODoesUserHaveValidAccountForMakingContributions GEOErrorDomain GEOFindOrCreateLog GEOGetMapsProxyAuthLog "
	"GEOGetProxyAuthFromResourceManifest GEOGetURL GEOGetUserPreferredTransportType GEOGetUserTransportTypePreference "
	"GEOLocationCoordinate2DFromOrientedPosition GEOLocationFloorOrdinalFromNSInteger "
	"GEOMapItemEquivalenceDistanceThresholdForPOIDeduplication GEOMapItemHashForPurpose "
	"GEOMapItemIsEqualToMapItemForPurpose GEOMapItemIsEqualToMapItemForPurposeWithinDistance GEOMapPoint3DForCoordinate "
	"GEOMapPointForCoordinate GEOMapRectContainsPoint GEOMapRectForCoordinateRegion GEOMapRectForGEOTileKey "
	"GEOMapRectForMapRegion GEOMapRectIsNull GEOMapRegionUnion GEOMapsAuthACToken GEOMapsAuthEnvironmentSwitch "
	"GEOMapsAuthFeatureFlags GEOMapsAuthMRT GEOMapsAuthUseProxyAlways GEOMapsAuthUseProxyNever GEONetworkObserverReachable "
	"GEOPOICategoryEVCharger GEOPolylineCoordinateAsFullString GEOPolylineCoordinateEqual GEOPolylineCoordinateInRange "
	"GEOPolylineCoordinateInvalid GEOPolylineCoordinateIsABeforeB GEOPolylineCoordinateIsInvalid "
	"GEOPolylineCoordinateIsValid GEOProtocolBufferRequestPreamble GEORegisterNetworkDefaults "
	"GEORequestCounterInterfaceType_AllMask GEORequestCounterInterfaceTypesToStrings GEOResetAllDefaults "
	"GEOResourceFilterScaleForScale GEORoundedMeasurementForDistance GEOServerFormatTokenEqual GEOSessionIDEquals "
	"GEOSetUserTransportTypePreference GEOShouldWatermark GEOStringForDistance GEOStringForDuration GEOStringForError "
	"GEOStringForRequestCounterInfoResult GEOTransitDepartureIsImminentDepartureTimeInterval "
	"GEOTransitDepartureIsNearFutureDepartureTimeInterval GEOTransitDepartureNearFuturePeriod "
	"GEOTransitPaymentMethodTypeAsString GEOURLConfigKey GEOURLNeedsAuthForURLType GEOURLString "
	"GEOURLStringIgnoringManifest GEOURLStringWithSource GEOURLWorldDefaultURLString GEOVoltaireTileProvider "
	"GEOWrapAngleDegrees GeoCodecsFeatureStyleAttributesCompare GeoServicesConfig_ActiveTileGroupOverrides "
	"GeoServicesConfig_AdditionalTransitMarkets GeoServicesConfig_AllowNonEVCerts GeoServicesConfig_ClientAuthFeatureFlags "
	"GeoServicesConfig_ClientAuthFeatureFlagsStateInfo GeoServicesConfig_CustomEnvironmentConfiguration "
	"GeoServicesConfig_CustomEnvironmentURLFormat GeoServicesConfig_DirectionsMPTCPServiceType "
	"GeoServicesConfig_DirectionsRequestURLQueryItems GeoServicesConfig_DirectionsTrafficBannerRequestQueuing "
	"GeoServicesConfig_DisableUpdatingActiveTileGroup GeoServicesConfig_ETATrafficBannerRequestQueuing "
	"GeoServicesConfig_EVRoutingFeedbackOptIn GeoServicesConfig_EnableFullNavTraceLogMessages "
	"GeoServicesConfig_ExperimentalDirectionsService GeoServicesConfig_HideInvalidRouteElevation "
	"GeoServicesConfig_HybridUnavailableSimulationType GeoServicesConfig_ITTEnableDistanceThresholds "
	"GeoServicesConfig_ManeuverSizeInMeters GeoServicesConfig_MapAppearanceMode GeoServicesConfig_MapsAuthToken "
	"GeoServicesConfig_MapsAuthUseProxy GeoServicesConfig_MapsRefreshToken "
	"GeoServicesConfig_MapsRequestResponseLoggingPersisted "
	"GeoServicesConfig_MapsRequestResponseLoggingPersistedLimitBundleIds "
	"GeoServicesConfig_MapsRequestResponseLoggingPersistedStopAt GeoServicesConfig_NavdAutomaticTrafficIncidentRerouteDelay "
	"GeoServicesConfig_NavdDebugTrafficOnRouteColor GeoServicesConfig_NavdDebugTrafficOnRouteEnd "
	"GeoServicesConfig_NavdDebugTrafficOnRouteSection GeoServicesConfig_NavdDebugTrafficOnRouteStart "
	"GeoServicesConfig_NavdShouldAutomaticallyRerouteTrafficIncidents GeoServicesConfig_NavdShouldRequestJunctionView "
	"GeoServicesConfig_NavdTransitMinimumLocationAccuracyForStationEdgeIntersection "
	"GeoServicesConfig_NavdUseDaemonToRunNavigation GeoServicesConfig_NavigationAllowProjectingLocationPastManeuver "
	"GeoServicesConfig_OverriddedResultProviderID GeoServicesConfig_OverrideCountryCode "
	"GeoServicesConfig_OverrideNavigationEnabled GeoServicesConfig_PlaceCardUseDynamicLayout "
	"GeoServicesConfig_PlaceDataDebugAPI GeoServicesConfig_ProbeCrumbDuration GeoServicesConfig_ProbeCrumbFrequency "
	"GeoServicesConfig_ProbeCrumbsEnabled GeoServicesConfig_RAPDebugSubmissionKeywords "
	"GeoServicesConfig_RealtimeTransitInitialUpdateDelay GeoServicesConfig_RealtimeTransitUpdateIntervalOverride "
	"GeoServicesConfig_RecommendedDishesForceTextDisplayStyle GeoServicesConfig_RequestRoutingPathPoints "
	"GeoServicesConfig_ResourceManifestEnvironment GeoServicesConfig_ResourceManifestURL "
	"GeoServicesConfig_SearchACMPTCPServiceType GeoServicesConfig_ShouldOverrideCountryCode "
	"GeoServicesConfig_ShouldUseServerArrivalParameters GeoServicesConfig_StepSizeInMeters "
	"GeoServicesConfig_SuppressTransitRealtimeUpdates GeoServicesConfig_TTLETADebugAlert "
	"GeoServicesConfig_TransportTypePreference GeoServicesConfig_UseProductionURLs "
	"GeoServicesConfig_VenuesInjectVenueGoInsideStyleAttribute GeoServicesConfig_VenuesMinimumResultsNumberForIndexList "
	"GeoServicesConfig_VenuesMinimumSectionsNumberForDisplayIndexList GeoServicesConfig_VenuesPreflightEnabled "
	"MapsAppBundleId MapsFeature_AddBlockListener MapsFeature_AddDelegateListener MapsFeature_IsAvailable "
	"MapsFeature_IsAvailable_SSAO MapsFeature_IsAvailable_ShelbyvilleAdvancedLighting "
	"MapsFeature_IsAvailable_ShelbyvilleAdvancedWater MapsFeature_IsAvailable_ShelbyvilleBuildingHeights "
	"MapsFeature_IsAvailable_ShelbyvilleColorizedBuildings MapsFeature_IsAvailable_ShelbyvilleGlobe "
	"MapsFeature_IsAvailable_ShelbyvilleRoundedBuildings MapsFeature_IsEnabled MapsFeature_IsEnabled_ARPCommunityID "
	"MapsFeature_IsEnabled_Alberta MapsFeature_IsEnabled_AutocompletePersonalizedRanker MapsFeature_IsEnabled_Bakersfield "
	"MapsFeature_IsEnabled_DrivingMultiWaypointRoutes MapsFeature_IsEnabled_EVRouting "
	"MapsFeature_IsEnabled_EVRoutingEnhancements MapsFeature_IsEnabled_GuidesMediaIntegration "
	"MapsFeature_IsEnabled_GuidesMediaIntegrationThirdPartyLinks MapsFeature_IsEnabled_HikingWatch "
	"MapsFeature_IsEnabled_HikingiOS MapsFeature_IsEnabled_LagunaBeach MapsFeature_IsEnabled_LocationIntelligenceMaps "
	"MapsFeature_IsEnabled_Maps102 MapsFeature_IsEnabled_Maps182 MapsFeature_IsEnabled_Maps269 "
	"MapsFeature_IsEnabled_Maps357RoutePlanning MapsFeature_IsEnabled_Maps420 MapsFeature_IsEnabled_Maps66 "
	"MapsFeature_IsEnabled_Maps68 MapsFeature_IsEnabled_MapsWally MapsFeature_IsEnabled_MoreReportTypes "
	"MapsFeature_IsEnabled_MyPlacesFeatures MapsFeature_IsEnabled_NaturalSearchMaps "
	"MapsFeature_IsEnabled_OptimizeSearchResultComponents MapsFeature_IsEnabled_PlaceCardShowcase "
	"MapsFeature_IsEnabled_RAPCommunityID MapsFeature_IsEnabled_RAPSydney MapsFeature_IsEnabled_RealTimeEVCharger "
	"MapsFeature_IsEnabled_RiverNorth MapsFeature_IsEnabled_SearchAndDiscovery "
	"MapsFeature_IsEnabled_SearchResultsImpressions MapsFeature_IsEnabled_ShelbyvilleAdvancedLighting "
	"MapsFeature_IsEnabled_ShelbyvilleSearch MapsFeature_IsEnabled_ShelbyvilleTerrain MapsFeature_IsEnabled_SydneyARP "
	"MapsFeature_IsEnabled_URLUnification MapsFeature_IsEnabled_VisitedPlaces MapsFeature_RemoveBlockListener "
	"MapsFeature_RemoveDelegateListenerForAllKeys MapsFeature_SetEnabled MapsFeaturesConfig_EVRoutingEnableAllowListing "
	"MapsFeaturesConfig_EVRoutingEnhancements MapsFeaturesConfig_EnableAlberta MapsFeaturesConfig_EnableBakersfield "
	"MapsFeaturesConfig_EnableEVRouting MapsFeaturesConfig_Maps102 MapsFeaturesConfig_RealTimeEVCharger "
	"MapsFeaturesConfig_SSAOEnabled MapsFeaturesConfig_ShelbyvilleAdvancedLighting "
	"MapsFeaturesConfig_ShelbyvilleAdvancedWater MapsFeaturesConfig_ShelbyvilleBuildingHeights "
	"MapsFeaturesConfig_ShelbyvilleColorizedBuildings MapsFeaturesConfig_ShelbyvilleGlobe "
	"MapsFeaturesConfig_ShelbyvilleRoundedBuildings MapsFeaturesConfig_ShelbyvilleTerrain "
	"MapsFeaturesConfig_ShouldEnableLagunaBeach MapsFeaturesConfig_Watermarking MapsSuggestionsLoggingSubsystem "
	"NSIntegerIsValidFloorOrdinal OBJC_IVAR_$_GEOComposedRouteLaneInfo._good "
	"OBJC_IVAR_$_GEOComposedRouteLaneInfo._preferred OBJC_METACLASS_$_GEOObserverHashTable _GEOConfigAddBlockListenerForKey "
	"_GEOConfigAddDelegateListenerForKey _GEOConfigGetDecodedValueWithSource _GEOConfigHasValue "
	"_GEOConfigRegisterStateCaptureFunctions _GEOConfigRemoveValue _GEOConfigRemoveValueSync _GEOConfigSetEncodedValue "
	"_PDRAPFlowTypeForMapItemRAPFlowType _geo_NSErrorDictionaryRepresentationCopy "
	"_geo_NSErrorFromDictionaryRepresentationCopy featureStyleAttributesHash geoLPRRegionsContainingPoint ";

static const char *const strings[][2] = {
	{ "GEOActiveTileGroupOverrideBaseURLKey", "baseURL" },
	{ "GEOActiveTileGroupOverrideLocalizationURLKey", "localizationURL" },
	{ "GEOActiveTileGroupOverrideScaleKey", "scale" },
	{ "GEOActiveTileGroupOverrideSizeKey", "size" },
	{ "GEOActiveTileGroupOverrideStyleKey", "style" },
	{ "GEOActiveTileGroupOverrideVersionKey", "version" },
	{ "GEOCountryConfigurationCountryCodeDidChangeNotification", "GEOCountryConfigurationCountryCodeDidChangeNotification" },
	{ "GEOCountryConfigurationProvidersDidChangeNotification", "GEOCountryConfigurationProvidersDidChangeNotification" },
	{ "GEODaemonCommunicationInterruptedNotification", "GEODaemonCommunicationInterruptedNotification" },
	{ "GEODeviceCountryCodeKey", "DeviceCountryCode" },
	{ "GEOErrorShouldEnableRAPForNoResultsKey", "ShouldEnableRAPForNoResults" },
	{ "GEOMapsAuthEnvironmentKey", "environment" },
	{ "GEOMapsAuthFailReasonKey", "failReason" },
	{ "GEOMapsAuthRequestTypeKey", "requestType" },
	{ "GEOMapsAuthSuccessKey", "success" },
	{ "GEOResourceManifestEnvironmentKey", "GEOResourceManifestEnvironment" },
	{ "GEOURLCurrentLocationKey", "my-location" },
	{ "GEOUserAccountInfoDidChangeNotification", "GEOUserAccountInfoDidChangeNotification" },
	{ "GEOWidgetCategoryURLOptionsKey", "GEOWidgetCategoryURLOptionsKey" },
	{ "GEOWidgetCategoryURLStringKey", "GEOWidgetCategoryURLStringKey" },
	{ "MapsAuthDidFinishNotification", "MapsAuthDidFinishNotification" },
};

static int failures;

static void fail(const char *what, const char *name)
{
	printf("FAIL: %s: %s\n", name, what);
	failures++;
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	void *framework = dlopen("/System/Library/PrivateFrameworks/GeoServices.framework/GeoServices", RTLD_NOW);
	if (!framework) {
		printf("FAIL: %s\nFAILED\n", dlerror());
		return 1;
	}

	for (size_t i = 0; i < sizeof(classes) / sizeof(classes[0]); i++) {
		for (NSString *each in [[NSString stringWithUTF8String:classes[i][1]] componentsSeparatedByString:@" "]) {
			if (![each length]) continue;
			const char *name = [each UTF8String];
			Class class = (Class)dlsym(framework, [[@"OBJC_CLASS_$_" stringByAppendingString:each] UTF8String]);
			if (!class)
				fail("missing", name);
			else if (strcmp(class_getName(class_getSuperclass(class)), classes[i][0]))
				fail(class_getName(class_getSuperclass(class)), name);
#ifdef DARLING
			// The classes are stubs here: a message that nobody implements gives nil.
			else if ([class performSelector:@selector(darlingTestMessage)]
					|| [[[[class alloc] init] autorelease] performSelector:@selector(darlingTestMessage)])
				fail("answers an unknown message", name);
			// Their fields are not known here, so a message with content cannot be read.
			else if (!strcmp(classes[i][0], "PBCodable") && [[class alloc] initWithData:[NSData dataWithBytes:"\x08\x01" length:2]])
				fail("reads a message", name);
#endif
		}
	}

	for (NSString *each in [[NSString stringWithUTF8String:symbols] componentsSeparatedByString:@" "])
		if ([each length] && !dlsym(framework, [each UTF8String])) fail("missing", [each UTF8String]);

	for (size_t i = 0; i < sizeof(strings) / sizeof(strings[0]); i++) {
		NSString *const *value = dlsym(framework, strings[i][0]);
		if (!value || ![*value isEqualToString:[NSString stringWithUTF8String:strings[i][1]]]) fail("wrong text", strings[i][0]);
	}

	puts(failures ? "FAILED" : "PASS");
	[pool drain];
	return failures != 0;
}
