// CFLAGS: -Isrc/private-frameworks/VectorKit/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework VectorKit -framework QuartzCore -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* LP64 Darling stub contract test for VectorKit.framework (MRC). */

#if !defined(__LP64__)
#error "vectorkit.m is LP64-only"
#endif

#import <Foundation/Foundation.h>
#include <math.h>
#import <VectorKit/VectorKit.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <libkern/OSByteOrder.h>
#include <mach-o/dyld.h>
#include <mach-o/fat.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <objc/runtime.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#if __has_feature(objc_arc)
#error "vectorkit.m must be compiled with MRC (-fno-objc-arc)"
#endif

static const char *const kTail = "/VectorKit.framework/Versions/A/VectorKit";
static const uint32_t kCompatVer = 0x00010000U, kCurVer = 0x00010000U; /* 1.0.0 / 1.0.0 */

static const char *const kExpectedSyms[] = {
	"_GEOMapRectEnclosingCameraProperties", "_GEOPDCameraPathFrameFromVKCameraFrame", "_OBJC_CLASS_$_MIController",
	"_OBJC_CLASS_$_VKARWalkingArrivalFeature", "_OBJC_CLASS_$_VKARWalkingContinueFeature", "_OBJC_CLASS_$_VKARWalkingElevationRequestFailureInfo",
	"_OBJC_CLASS_$_VKARWalkingFeature", "_OBJC_CLASS_$_VKARWalkingFeatureDidUpdateInfo", "_OBJC_CLASS_$_VKARWalkingFeatureSet",
	"_OBJC_CLASS_$_VKARWalkingManeuverFeature", "_OBJC_CLASS_$_VKAlternateRouteInfo", "_OBJC_CLASS_$_VKAnchorWrapper", "_OBJC_CLASS_$_VKAnimation",
	"_OBJC_CLASS_$_VKBalloonIcon", "_OBJC_CLASS_$_VKCameraRegionRestriction", "_OBJC_CLASS_$_VKClientLocalizedStrings",
	"_OBJC_CLASS_$_VKCompoundAnimation", "_OBJC_CLASS_$_VKCustomFeature", "_OBJC_CLASS_$_VKCustomTileOverlayProviderData", "_OBJC_CLASS_$_VKDebugSettings",
	"_OBJC_CLASS_$_VKDebugSettingsExt", "_OBJC_CLASS_$_VKDebugTree", "_OBJC_CLASS_$_VKDebugTreeDataNode", "_OBJC_CLASS_$_VKDebugTreeNode",
	"_OBJC_CLASS_$_VKDebugTreePropertyNode", "_OBJC_CLASS_$_VKDynamicAnimation", "_OBJC_CLASS_$_VKEVChargeStationRouteWaypoint",
	"_OBJC_CLASS_$_VKIconImage", "_OBJC_CLASS_$_VKIconManager", "_OBJC_CLASS_$_VKIconModifiers", "_OBJC_CLASS_$_VKImage", "_OBJC_CLASS_$_VKImageSourceKey",
	"_OBJC_CLASS_$_VKLabelExclusionRegion", "_OBJC_CLASS_$_VKLabelMarker", "_OBJC_CLASS_$_VKLabelMarkerShield", "_OBJC_CLASS_$_VKLabelSelectionQuery",
	"_OBJC_CLASS_$_VKLogicDebugInfo", "_OBJC_CLASS_$_VKMapSnapshot", "_OBJC_CLASS_$_VKMapSnapshotCreator", "_OBJC_CLASS_$_VKMapView",
	"_OBJC_CLASS_$_VKMapViewDescriptor", "_OBJC_CLASS_$_VKMarker", "_OBJC_CLASS_$_VKMarkerFeatureHandle", "_OBJC_CLASS_$_VKMetrics",
	"_OBJC_CLASS_$_VKMetricsDescriptor", "_OBJC_CLASS_$_VKMuninJunction", "_OBJC_CLASS_$_VKMuninMarker", "_OBJC_CLASS_$_VKMuninRoad",
	"_OBJC_CLASS_$_VKNavContext", "_OBJC_CLASS_$_VKNavigationPuck", "_OBJC_CLASS_$_VKNavigationPuckLocationTracingEvent",
	"_OBJC_CLASS_$_VKObjectBoundsContext", "_OBJC_CLASS_$_VKOverlay", "_OBJC_CLASS_$_VKPlatform", "_OBJC_CLASS_$_VKPolylineGroupOverlay",
	"_OBJC_CLASS_$_VKPolylineOverlay", "_OBJC_CLASS_$_VKPuckAnimator", "_OBJC_CLASS_$_VKRasterTileOverlayProviderData", "_OBJC_CLASS_$_VKResourceManager",
	"_OBJC_CLASS_$_VKRouteAnnotation", "_OBJC_CLASS_$_VKRouteContext", "_OBJC_CLASS_$_VKRouteEtaDescription", "_OBJC_CLASS_$_VKRouteInfo",
	"_OBJC_CLASS_$_VKRouteRangeAnnotationInfo", "_OBJC_CLASS_$_VKRouteWaypointInfo", "_OBJC_CLASS_$_VKSceneConfiguration",
	"_OBJC_CLASS_$_VKScreenLabelFeature", "_OBJC_CLASS_$_VKSharedLocationRouteWaypoint", "_OBJC_CLASS_$_VKSpringAnimation",
	"_OBJC_CLASS_$_VKTimedAnimation", "_OBJC_CLASS_$_VKTimer", "_OBJC_CLASS_$_VKTrafficCameraFeature", "_OBJC_CLASS_$_VKTrafficFeature",
	"_OBJC_CLASS_$_VKTrafficIncidentFeature", "_OBJC_CLASS_$_VKTransitLineMarker", "_OBJC_CLASS_$_VKUserReportedTrafficIncident",
	"_OBJC_CLASS_$_VKVectorOverlayCircle", "_OBJC_CLASS_$_VKVectorOverlayData", "_OBJC_CLASS_$_VKVectorOverlayMaskingPolygonGroup",
	"_OBJC_CLASS_$_VKVectorOverlayPolygon", "_OBJC_CLASS_$_VKVectorOverlayPolygonGroup", "_OBJC_CLASS_$_VKVectorOverlayPolyline",
	"_OBJC_CLASS_$_VKVectorOverlayPolylineGroup", "_OBJC_CLASS_$_VKVenueBuildingFeatureMarker", "_OBJC_CLASS_$_VKVenueFeatureMarker",
	"_OBJC_METACLASS_$_MIController", "_OBJC_METACLASS_$_VKARWalkingArrivalFeature", "_OBJC_METACLASS_$_VKARWalkingContinueFeature",
	"_OBJC_METACLASS_$_VKARWalkingElevationRequestFailureInfo", "_OBJC_METACLASS_$_VKARWalkingFeature",
	"_OBJC_METACLASS_$_VKARWalkingFeatureDidUpdateInfo", "_OBJC_METACLASS_$_VKARWalkingFeatureSet", "_OBJC_METACLASS_$_VKARWalkingManeuverFeature",
	"_OBJC_METACLASS_$_VKAlternateRouteInfo", "_OBJC_METACLASS_$_VKAnchorWrapper", "_OBJC_METACLASS_$_VKAnimation", "_OBJC_METACLASS_$_VKBalloonIcon",
	"_OBJC_METACLASS_$_VKCameraRegionRestriction", "_OBJC_METACLASS_$_VKClientLocalizedStrings", "_OBJC_METACLASS_$_VKCompoundAnimation",
	"_OBJC_METACLASS_$_VKCustomFeature", "_OBJC_METACLASS_$_VKCustomTileOverlayProviderData", "_OBJC_METACLASS_$_VKDebugSettings",
	"_OBJC_METACLASS_$_VKDebugSettingsExt", "_OBJC_METACLASS_$_VKDebugTree", "_OBJC_METACLASS_$_VKDebugTreeDataNode", "_OBJC_METACLASS_$_VKDebugTreeNode",
	"_OBJC_METACLASS_$_VKDebugTreePropertyNode", "_OBJC_METACLASS_$_VKDynamicAnimation", "_OBJC_METACLASS_$_VKEVChargeStationRouteWaypoint",
	"_OBJC_METACLASS_$_VKIconImage", "_OBJC_METACLASS_$_VKIconManager", "_OBJC_METACLASS_$_VKIconModifiers", "_OBJC_METACLASS_$_VKImage",
	"_OBJC_METACLASS_$_VKImageSourceKey", "_OBJC_METACLASS_$_VKLabelExclusionRegion", "_OBJC_METACLASS_$_VKLabelMarker",
	"_OBJC_METACLASS_$_VKLabelMarkerShield", "_OBJC_METACLASS_$_VKLabelSelectionQuery", "_OBJC_METACLASS_$_VKLogicDebugInfo",
	"_OBJC_METACLASS_$_VKMapSnapshot", "_OBJC_METACLASS_$_VKMapSnapshotCreator", "_OBJC_METACLASS_$_VKMapView", "_OBJC_METACLASS_$_VKMapViewDescriptor",
	"_OBJC_METACLASS_$_VKMarker", "_OBJC_METACLASS_$_VKMarkerFeatureHandle", "_OBJC_METACLASS_$_VKMetrics", "_OBJC_METACLASS_$_VKMetricsDescriptor",
	"_OBJC_METACLASS_$_VKMuninJunction", "_OBJC_METACLASS_$_VKMuninMarker", "_OBJC_METACLASS_$_VKMuninRoad", "_OBJC_METACLASS_$_VKNavContext",
	"_OBJC_METACLASS_$_VKNavigationPuck", "_OBJC_METACLASS_$_VKNavigationPuckLocationTracingEvent", "_OBJC_METACLASS_$_VKObjectBoundsContext",
	"_OBJC_METACLASS_$_VKOverlay", "_OBJC_METACLASS_$_VKPlatform", "_OBJC_METACLASS_$_VKPolylineGroupOverlay", "_OBJC_METACLASS_$_VKPolylineOverlay",
	"_OBJC_METACLASS_$_VKPuckAnimator", "_OBJC_METACLASS_$_VKRasterTileOverlayProviderData", "_OBJC_METACLASS_$_VKResourceManager",
	"_OBJC_METACLASS_$_VKRouteAnnotation", "_OBJC_METACLASS_$_VKRouteContext", "_OBJC_METACLASS_$_VKRouteEtaDescription", "_OBJC_METACLASS_$_VKRouteInfo",
	"_OBJC_METACLASS_$_VKRouteRangeAnnotationInfo", "_OBJC_METACLASS_$_VKRouteWaypointInfo", "_OBJC_METACLASS_$_VKSceneConfiguration",
	"_OBJC_METACLASS_$_VKScreenLabelFeature", "_OBJC_METACLASS_$_VKSharedLocationRouteWaypoint", "_OBJC_METACLASS_$_VKSpringAnimation",
	"_OBJC_METACLASS_$_VKTimedAnimation", "_OBJC_METACLASS_$_VKTimer", "_OBJC_METACLASS_$_VKTrafficCameraFeature", "_OBJC_METACLASS_$_VKTrafficFeature",
	"_OBJC_METACLASS_$_VKTrafficIncidentFeature", "_OBJC_METACLASS_$_VKTransitLineMarker", "_OBJC_METACLASS_$_VKUserReportedTrafficIncident",
	"_OBJC_METACLASS_$_VKVectorOverlayCircle", "_OBJC_METACLASS_$_VKVectorOverlayData", "_OBJC_METACLASS_$_VKVectorOverlayMaskingPolygonGroup",
	"_OBJC_METACLASS_$_VKVectorOverlayPolygon", "_OBJC_METACLASS_$_VKVectorOverlayPolygonGroup", "_OBJC_METACLASS_$_VKVectorOverlayPolyline",
	"_OBJC_METACLASS_$_VKVectorOverlayPolylineGroup", "_OBJC_METACLASS_$_VKVenueBuildingFeatureMarker", "_OBJC_METACLASS_$_VKVenueFeatureMarker",
	"_VKAnimationCurveCubicEaseOut", "_VKAnimationCurveDefaultCameraSpring", "_VKAnimationCurveDefaultSpring", "_VKAnimationCurveEaseIn",
	"_VKAnimationCurveEaseInOut", "_VKAnimationCurveEaseOut", "_VKAnimationCurveElasticEaseOut", "_VKAnimationCurveExponentialEaseIn",
	"_VKAnimationCurveExponentialEaseInOut", "_VKAnimationCurveExponentialEaseOut", "_VKAnimationCurveForCAMediaTimingFunction", "_VKAnimationCurveLinear",
	"_VKAnimationCurveSpring", "_VKAnnotationTrackingBehaviorDefault", "_VKCameraFrameFromGEOPDCameraPathFrame", "_VKCameraPropertiesForRect",
	"_VKCameraPropertiesForStoreFrontView", "_VKDisablePerformanceHUD", "_VKEnablePerformanceHUD", "_VKExpandedPerformanceHUD", "_VKFaultNotification",
	"_VKLineDrawWithOuterStroke", "_VKLocationCoordinate2DForVKPoint", "_VKLocationCoordinate2DIsValid", "_VKLocationCoordinate2DMake",
	"_VKLocationCoordinate3DMake", "_VKMapDisplayStyleDay", "_VKMapDisplayStyleNight", "_VKMapDisplayStyleRoute", "_VKMapDisplayStyleTransit",
	"_VKMapDisplayStyleTransitRoute", "_VKMapViewDidBecomeFullyDrawnNotification", "_VKMinimalPerformanceHUD", "_VKPointForVKLocationCoordinate2D",
	"_VKPounceDidEndNotification", "_VKPounceWillStartNotification", "_VKRasterTileOverlayTileLoader", "_VKRectContainsPoint",
	"_VKShieldColorsFromHexString", "_VKShouldFlushTileCachesNotification", "_VKSizeGroupToString", "_VKStringForAnnotationTrackingBehavior",
	"_VKTrafficIncidentSetSubtitleBlock", "_VKTrafficIncidentSetTitleBlock", "_VKWorldBoundsFromGEOTileKey", "_VectorKitConfig_AREnableBuildingOcclusion",
	"_VectorKitConfig_AREnableGroundOcclusion", "_VectorKitConfig_ARHighPrecisionSpatialKeyArea", "_VectorKitConfig_ARLabelEnable3DArrival",
	"_VectorKitConfig_ARLabelEnableLayoutCrossfades", "_VectorKitConfig_ARLabelEnablePerpendicularLabelLayout",
	"_VectorKitConfig_ARLabelHighPrecisionAltitudeDistanceThreshold", "_VectorKitConfig_ARLabelHighPrecisionAltitudeEnabled",
	"_VectorKitConfig_ARLabelHighPrecisionAltitudeMaximumDelayWithFeatures", "_VectorKitConfig_ARLabelHighPrecisionAltitudeMaximumDelayWithoutFeatures",
	"_VectorKitConfig_ARLabelIsDirectlyBehindAngleThreshold", "_VectorKitConfig_ARLabelMaxClipDistance", "_VectorKitConfig_ARLabelMinClipDistance",
	"_VectorKitConfig_ARLabelPlacementReevaluteDistance", "_VectorKitConfig_ARLabelViewAngleChangeCallbackThreshold",
	"_VectorKitConfig_ARTileSelectionHighPrecisionRadius", "_VectorKitConfig_ARTileSelectionHighPrecisionZLevel", "_VectorKitConfig_ARTileSelectionRadius",
	"_VectorKitConfig_ARTileSelectionZLevel", "_VectorKitConfig_AllowNormalMnMetadata", "_VectorKitConfig_AllowOldMnMetadata",
	"_VectorKitConfig_AllowPedestrianMnMetadata", "_VectorKitConfig_BaseSSLPMEnabled", "_VectorKitConfig_CameraFlyoverConsolidation",
	"_VectorKitConfig_CameraLandmarkBuildings", "_VectorKitConfig_CommandQueueResetMaxAttempts", "_VectorKitConfig_DisplayOptions",
	"_VectorKitConfig_DistanceToCurrentManeuverSimilarityThresholdInMeters", "_VectorKitConfig_EnableClientDrapedVectorPolygons",
	"_VectorKitConfig_EnableCommandQueueResetOnErrors", "_VectorKitConfig_EnableDrapingContinuity", "_VectorKitConfig_EnableExploreModeRoadClosures",
	"_VectorKitConfig_EnableSelectiveOverviewFraming", "_VectorKitConfig_EnableServerDrapedElevatedPolygons", "_VectorKitConfig_FlyoverPolarClipLatitude",
	"_VectorKitConfig_FlyoverRoadDTMDraping", "_VectorKitConfig_MRLMaxEntityUpdatesPerFrame", "_VectorKitConfig_ManeuverComplexityJunctionCountMin",
	"_VectorKitConfig_MaxEntitiesToFlexPerFrame", "_VectorKitConfig_MaxNavCameraHeight", "_VectorKitConfig_MaxZoomScaleDefault",
	"_VectorKitConfig_MetalBufferCacheCountMaximum", "_VectorKitConfig_MetalBufferCacheCountThreshold",
	"_VectorKitConfig_MetalBufferCacheForceConstantLog", "_VectorKitConfig_MetalBufferForceCacheRatioValue", "_VectorKitConfig_MetalBufferPruneThreshold",
	"_VectorKitConfig_MnAnimationAcceleration", "_VectorKitConfig_MnBumpBackwardDuration", "_VectorKitConfig_MnBumpBackwardFriction",
	"_VectorKitConfig_MnBumpForwardDuration", "_VectorKitConfig_MnBumpForwardFriction", "_VectorKitConfig_MnIntermediateLod",
	"_VectorKitConfig_MnMaxSnapshotMetadataTileSearchRadius", "_VectorKitConfig_MnMaxTargetPointDistance", "_VectorKitConfig_MnNearbyLodOffset",
	"_VectorKitConfig_MnNearbyLodOffsetCount", "_VectorKitConfig_MnResourceAgePenalty", "_VectorKitConfig_MnResourcePenalty",
	"_VectorKitConfig_MnStepSizeMaxDistance", "_VectorKitConfig_MnStepSizeMaxValue", "_VectorKitConfig_MnStepSizeMinDistance",
	"_VectorKitConfig_MnStepSizeMinValue", "_VectorKitConfig_MnStepSizePenalty", "_VectorKitConfig_MnStepSizePenaltyDeadZone",
	"_VectorKitConfig_MnTargetLodMaxSizes", "_VectorKitConfig_MnTargetPointHiddenLod", "_VectorKitConfig_MnTargetPointOmniLod",
	"_VectorKitConfig_NavCameraAnalyticFramingEnabled", "_VectorKitConfig_NavCameraBaseDisplayRate", "_VectorKitConfig_NavCameraDefaultFarClipPlaneFactor",
	"_VectorKitConfig_NavCameraDefaultMaxDisplayRate", "_VectorKitConfig_NavCameraDynamicFramerateDistanceFromTargetWeight",
	"_VectorKitConfig_NavCameraDynamicFramerateHeadingWeight", "_VectorKitConfig_NavCameraDynamicFramerateMetric",
	"_VectorKitConfig_NavCameraDynamicFrameratePitchWeight", "_VectorKitConfig_NavCameraDynamicFramerateSamplingStrategy",
	"_VectorKitConfig_NavCameraDynamicFramerateTargetWeight", "_VectorKitConfig_NavCameraDynamicFramerateThresholds",
	"_VectorKitConfig_NavCameraEnableDynamicFramerate", "_VectorKitConfig_NavCameraHeadingMetricArcLength",
	"_VectorKitConfig_NavCameraMaxFarClipPlaneFactor", "_VectorKitConfig_NavCameraShouldUseStartLocationForPounce",
	"_VectorKitConfig_NavCameraUseRollingAverageOfMetric", "_VectorKitConfig_NavigationOffRouteTrafficDisplayEnabled",
	"_VectorKitConfig_PolygonStrokeMaxMiterOffset", "_VectorKitConfig_PrefetchAssetMaterials", "_VectorKitConfig_PrefetchTileMaterials",
	"_VectorKitConfig_PuckUpdateDistanceDeltaThreshold", "_VectorKitConfig_PuckUpdatePointDeltaForAnimation", "_VectorKitConfig_RouteLineMaskingAllowed",
	"_VectorKitConfig_SetNeedsRenderOptimization", "_VectorKitConfig_SmallCacheSizeFactor", "_VectorKitConfig_SpatialFlexingAllowed",
	"_VectorKitConfig_VectorKit328", "_VectorKitDebugConfig_ARDebugContinueBehindThresholdFactor",
	"_VectorKitDebugConfig_ARDebugMinimapShowBuildingTileSelection", "_VectorKitDebugConfig_ARDebugMinimapShowBuildings",
	"_VectorKitDebugConfig_ARDebugMinimapShowTileSelection", "_VectorKitDebugConfig_ActivateMapInspector", "_VectorKitDebugConfig_AllowAsyncRender",
	"_VectorKitDebugConfig_AllowNonSupportedDeviceAdvancedMap", "_VectorKitDebugConfig_ContinousRenderLayoutEnabled",
	"_VectorKitDebugConfig_ContourLineDepthBias", "_VectorKitDebugConfig_ContourLineDepthSlopeScale", "_VectorKitDebugConfig_ContourLineDoDepthBias",
	"_VectorKitDebugConfig_ContourLinePitchFade", "_VectorKitDebugConfig_ContourLinePitchFadeAlpha",
	"_VectorKitDebugConfig_DaVinciTransitionAnimationPitch", "_VectorKitDebugConfig_DebugAlbedoOnly", "_VectorKitDebugConfig_DebugAmbientLightColorBlue",
	"_VectorKitDebugConfig_DebugAmbientLightColorGreen", "_VectorKitDebugConfig_DebugAmbientLightColorRed",
	"_VectorKitDebugConfig_DebugChromaPreservedShadowThreshold", "_VectorKitDebugConfig_DebugLightingOnly",
	"_VectorKitDebugConfig_DebugOverrideAmbientLightColor", "_VectorKitDebugConfig_DebugOverrideNormalsSharpness",
	"_VectorKitDebugConfig_DebugOverridePrimaryLightColor", "_VectorKitDebugConfig_DebugOverridePrimaryLightDirection",
	"_VectorKitDebugConfig_DebugOverrideSSAO", "_VectorKitDebugConfig_DebugPrimaryLightAltitude", "_VectorKitDebugConfig_DebugPrimaryLightAzimuth",
	"_VectorKitDebugConfig_DebugPrimaryLightColorBlue", "_VectorKitDebugConfig_DebugPrimaryLightColorGreen",
	"_VectorKitDebugConfig_DebugPrimaryLightColorRed", "_VectorKitDebugConfig_DebugSSAOIntensity", "_VectorKitDebugConfig_DebugSSAOMaxIntensity",
	"_VectorKitDebugConfig_DebugSSAOTopDownIntensityScale", "_VectorKitDebugConfig_DebugSharpnessNormalsBias",
	"_VectorKitDebugConfig_DebugSteepnessDarkeningFactor", "_VectorKitDebugConfig_DebugSteepnessDarkeningThresholdMax",
	"_VectorKitDebugConfig_DebugSteepnessDarkeningThresholdMin", "_VectorKitDebugConfig_DecodeStyleNames", "_VectorKitDebugConfig_DisableAllAssets",
	"_VectorKitDebugConfig_DisableMSAA", "_VectorKitDebugConfig_DisableMetros", "_VectorKitDebugConfig_DisableShadows",
	"_VectorKitDebugConfig_DisabledAssetList", "_VectorKitDebugConfig_DisplayAllLabelsInARDebugString",
	"_VectorKitDebugConfig_EnableEnhancedCommandBufferErrors", "_VectorKitDebugConfig_EnableFlyoverUnification",
	"_VectorKitDebugConfig_EnableRTEVChargerInfo", "_VectorKitDebugConfig_EnableRenderableCollectorLogic", "_VectorKitDebugConfig_EnableShadowMapCache",
	"_VectorKitDebugConfig_EnableVerboseEntityLogging", "_VectorKitDebugConfig_EnableVerboseLayoutReasonLogging",
	"_VectorKitDebugConfig_FixedLightingHour", "_VectorKitDebugConfig_HideLabels", "_VectorKitDebugConfig_HikingDisplayEnabled",
	"_VectorKitDebugConfig_HikingOverrideEnabled", "_VectorKitDebugConfig_HillshadeDisplayEnabled", "_VectorKitDebugConfig_LabelHighlighting",
	"_VectorKitDebugConfig_LabelLayoutSettings", "_VectorKitDebugConfig_LabelLogMissingStyles", "_VectorKitDebugConfig_LabelLogStyleQueries",
	"_VectorKitDebugConfig_LockWatchFpsTo30hz", "_VectorKitDebugConfig_LogStreamingPoiFeatureID", "_VectorKitDebugConfig_NavCameraDebugPage",
	"_VectorKitDebugConfig_NavCameraDisableFrameBlending", "_VectorKitDebugConfig_NavCameraDynamicFramerateShowMotionVectors",
	"_VectorKitDebugConfig_NavCameraEnableLegend", "_VectorKitDebugConfig_NavCameraEnableOverlay", "_VectorKitDebugConfig_NavCameraEnableValidations",
	"_VectorKitDebugConfig_NavCameraInsetCurrentRoadLabel", "_VectorKitDebugConfig_OverrideMSAASampleCount",
	"_VectorKitDebugConfig_OverrideStylizedShading", "_VectorKitDebugConfig_OverrideVariableLogicRate",
	"_VectorKitDebugConfig_PolygonStrokeMaskingEnabled", "_VectorKitDebugConfig_SSAODemoButtonEnabled", "_VectorKitDebugConfig_ShowLabelCounts",
	"_VectorKitDebugConfig_TopographicDisplayEnabled", "_VectorKitDebugConfig_VariableLogicNavigationHeadingRate",
	"_VectorKitDebugConfig_VariableLogicNavigationPitchRateMax", "_VectorKitDebugConfig_VariableLogicNavigationPitchRateMin",
	"_VectorKitDebugConfig_VariableLogicRateForNav", "_VectorKitDebugConfig_VariableLogicRateMask", "_VectorKitDebugConfig_VariableLogicRateMaskForNav",
	"_VectorKitDebugConfig_VariableLogicUpdateFrequencyEnabled", "_VectorKitDebugConfig_VerboseTrackingFrameCounter",
	"_VectorKitDebugConfig_ZoomBounceSpringFriction", "_VectorKitDebugConfig_ZoomBounceSpringTension", "_VectorKitDebugConfig_ZoomRubberBandMaxAmount",
	"_dynamicValueAnimation", "_dynamicValueAnimationDuration", "_dynamicValueAnimationTimingFunction", "_dynamicValueAnimationVelocity",
	"_kVKOuterStrokeWidthAttributeName",
};

static const struct { const char *sym; const char *val; } kExpectedStrings[] = {
	{"VKDisablePerformanceHUD", "VKDisablePeformanceHUD"}, {"VKEnablePerformanceHUD", "VKEnablePeformanceHUD"},
	{"VKExpandedPerformanceHUD", "VKExtendedPeformanceHUD"}, {"VKFaultNotification", "VKFaultNotification"},
	{"VKMapViewDidBecomeFullyDrawnNotification", "VKMapViewDidBecomeFullyDrawnNotification"}, {"VKMinimalPerformanceHUD", "VKDMinimalPeformanceHUD"},
	{"VKPounceDidEndNotification", "VKPounceDidEndNotification"}, {"VKPounceWillStartNotification", "VKPounceWillStartNotification"},
	{"VKShouldFlushTileCachesNotification", "VKShouldFlushTileCachesNotification"},
	{"kVKOuterStrokeWidthAttributeName", "kVKOuterStrokeWidthAttributeName"},
};

static const char *const kFunctions[] = {
	"GEOMapRectEnclosingCameraProperties", "GEOPDCameraPathFrameFromVKCameraFrame", "VKAnimationCurveForCAMediaTimingFunction",
	"VKAnimationCurveSpring", "VKCameraFrameFromGEOPDCameraPathFrame", "VKCameraPropertiesForRect", "VKCameraPropertiesForStoreFrontView",
	"VKLineDrawWithOuterStroke", "VKLocationCoordinate2DForVKPoint", "VKPointForVKLocationCoordinate2D", "VKRasterTileOverlayTileLoader",
	"VKRectContainsPoint", "VKShieldColorsFromHexString", "VKSizeGroupToString", "VKStringForAnnotationTrackingBehavior",
	"VKTrafficIncidentSetSubtitleBlock", "VKTrafficIncidentSetTitleBlock", "VKWorldBoundsFromGEOTileKey", "dynamicValueAnimation",
	"dynamicValueAnimationDuration", "dynamicValueAnimationTimingFunction", "dynamicValueAnimationVelocity",
};

enum {
	kExpectedCount = (int)(sizeof(kExpectedSyms) / sizeof(kExpectedSyms[0])),
	kStringCount = (int)(sizeof(kExpectedStrings) / sizeof(kExpectedStrings[0])),
	kFunctionCount = (int)(sizeof(kFunctions) / sizeof(kFunctions[0])),
	kClassCount = 83,
};

static int ends_with(const char *s, const char *suf) {
	size_t n = s ? strlen(s) : 0, m = suf ? strlen(suf) : 0;
	return s && suf && n >= m && strcmp(s + (n - m), suf) == 0;
}
static int dup2_eintr(int a, int b) { int rc; do { rc = dup2(a, b); } while (rc < 0 && errno == EINTR); return rc; }
static int cmp_strp(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

static int dylib_name(const struct load_command *lc, const char **out)
{
	if (lc->cmdsize < sizeof(struct dylib_command)) return -1;
	uint32_t noff = ((const struct dylib_command *)lc)->dylib.name.offset;
	if (noff < sizeof(struct dylib_command) || noff >= lc->cmdsize) return -1;
	const char *name = (const char *)lc + noff;
	if (!memchr(name, '\0', (size_t)(lc->cmdsize - noff))) return -1;
	*out = name;
	return 0;
}

static int select_slice(const uint8_t *buf, size_t sz, const struct mach_header_64 *loaded,
                        const uint8_t **out_base, size_t *out_sz)
{
	if (sz < sizeof(struct mach_header_64)) return -1;
	uint32_t magic; memcpy(&magic, buf, sizeof(magic));
	if (magic == MH_MAGIC_64) {
		if ((((const struct mach_header_64 *)buf)->cputype & CPU_ARCH_ABI64) == 0) return -1;
		*out_base = buf; *out_sz = sz; return 0;
	}
	if (magic != FAT_CIGAM || sz < sizeof(struct fat_header)) return -1;
	uint32_t nfat = OSSwapBigToHostInt32(((const struct fat_header *)buf)->nfat_arch);
	if (nfat > (sz - sizeof(struct fat_header)) / sizeof(struct fat_arch)) return -1;
	const struct fat_arch *fa = (const struct fat_arch *)(buf + sizeof(struct fat_header));
	int found = 0;
	for (uint32_t i = 0; i < nfat; ++i) {
		cpu_type_t ct = (cpu_type_t)OSSwapBigToHostInt32(fa[i].cputype);
		cpu_subtype_t cs = (cpu_subtype_t)OSSwapBigToHostInt32(fa[i].cpusubtype);
		if ((ct & CPU_ARCH_ABI64) == 0) { fprintf(stderr, "FAIL fat: non-64-bit slice\n"); return -1; }
		if (ct == loaded->cputype && (cs & ~CPU_SUBTYPE_MASK) == (loaded->cpusubtype & ~CPU_SUBTYPE_MASK)) {
			uint32_t off = OSSwapBigToHostInt32(fa[i].offset), ssz = OSSwapBigToHostInt32(fa[i].size);
			if (off > sz || ssz > sz - off || ssz < sizeof(struct mach_header_64)) return -1;
			*out_base = buf + off; *out_sz = ssz; found = 1;
		}
	}
	return found ? 0 : -1;
}

static int is_adhoc_sig(const uint8_t *base, size_t sz, uint32_t off, uint32_t dsz)
{
	if (off > sz || dsz > sz - off || dsz < 12) return 0;
	const uint8_t *sb = base + off;
	uint32_t magic, len, cnt;
	memcpy(&magic, sb, 4); memcpy(&len, sb + 4, 4); memcpy(&cnt, sb + 8, 4);
	magic = OSSwapBigToHostInt32(magic); len = OSSwapBigToHostInt32(len); cnt = OSSwapBigToHostInt32(cnt);
	if (magic != 0xfade0cc0U || len < 12 || len > dsz || cnt > (len - 12) / 8) return 0;
	for (uint32_t i = 0; i < cnt; ++i) {
		uint32_t btype, boff;
		memcpy(&btype, sb + 12 + i * 8, 4); memcpy(&boff, sb + 16 + i * 8, 4);
		btype = OSSwapBigToHostInt32(btype); boff = OSSwapBigToHostInt32(boff);
		if (btype != 0 || boff > len || len - boff < 16) continue;
		uint32_t cm, cl, cf;
		memcpy(&cm, sb + boff, 4); memcpy(&cl, sb + boff + 4, 4); memcpy(&cf, sb + boff + 12, 4);
		cm = OSSwapBigToHostInt32(cm); cl = OSSwapBigToHostInt32(cl); cf = OSSwapBigToHostInt32(cf);
		return cm == 0xfade0c02U && cl >= 16 && cl <= len - boff && (cf & 0x2U) != 0;
	}
	return 0;
}

static int check_macho(const uint8_t *base, size_t sz)
{
	const struct mach_header_64 *mh = (const struct mach_header_64 *)base;
	if (sz < sizeof(*mh) || mh->magic != MH_MAGIC_64 || mh->sizeofcmds > sz - sizeof(*mh)) { fprintf(stderr, "FAIL macho: header\n"); return 1; }
	uint32_t off = 0, id_n = 0, load_n = 0, extra_n = 0, sym_n = 0, dysym_n = 0, csig_n = 0, csig_ok = 0;
	uint32_t has_sys = 0, has_objc = 0, has_fnd = 0, has_ext = 0, nextdef = 0;
	struct symtab_command st = {0};
	const uint8_t *cmds = base + sizeof(*mh);
	int f = 0;
	for (uint32_t i = 0; i < mh->ncmds; ++i) {
		if (mh->sizeofcmds - off < sizeof(struct load_command)) { fprintf(stderr, "FAIL macho: trunc lc\n"); return f + 1; }
		const struct load_command *lc = (const struct load_command *)(cmds + off);
		if (lc->cmdsize < sizeof(struct load_command) || lc->cmdsize > mh->sizeofcmds - off) { fprintf(stderr, "FAIL macho: bad cmdsize\n"); return f + 1; }
		if (lc->cmd == LC_ID_DYLIB) {
			++id_n; const char *nm = NULL;
			const struct dylib_command *dc = (const struct dylib_command *)lc;
			if (dylib_name(lc, &nm) != 0 || !ends_with(nm, kTail) ||
			    dc->dylib.compatibility_version != kCompatVer || dc->dylib.current_version != kCurVer) { fprintf(stderr, "FAIL macho: bad LC_ID_DYLIB\n"); ++f; }
		} else if (lc->cmd == LC_LOAD_DYLIB || lc->cmd == LC_LOAD_WEAK_DYLIB || lc->cmd == LC_REEXPORT_DYLIB ||
		           lc->cmd == LC_LOAD_UPWARD_DYLIB || lc->cmd == LC_LAZY_LOAD_DYLIB) {
			const char *nm = NULL;
			if (dylib_name(lc, &nm) != 0) { fprintf(stderr, "FAIL macho: bad dylib name\n"); ++f; }
			else if (lc->cmd != LC_LOAD_DYLIB) { fprintf(stderr, "FAIL macho: non-LOAD dep %s\n", nm); ++extra_n; }
			else {
				++load_n;
				if (ends_with(nm, "/libSystem.B.dylib") || strcmp(nm, "libSystem.B.dylib") == 0) ++has_sys;
				else if (ends_with(nm, "/libobjc.A.dylib") || strcmp(nm, "libobjc.A.dylib") == 0) ++has_objc;
				else if (strstr(nm, "/Foundation.framework/") && ends_with(nm, "/Foundation")) ++has_fnd;
				else if (strstr(nm, "/QuartzCore.framework/") && ends_with(nm, "/QuartzCore")) ++has_ext;
				else { fprintf(stderr, "FAIL macho: unexpected dep %s\n", nm); ++f; }
			}
		} else if (lc->cmd == LC_SYMTAB && lc->cmdsize >= sizeof(st)) { ++sym_n; memcpy(&st, lc, sizeof(st)); }
		else if (lc->cmd == LC_DYSYMTAB && lc->cmdsize >= sizeof(struct dysymtab_command)) { ++dysym_n; nextdef = ((const struct dysymtab_command *)lc)->nextdefsym; }
		else if (lc->cmd == LC_CODE_SIGNATURE) {
			++csig_n;
			if (lc->cmdsize >= sizeof(struct linkedit_data_command)) {
				const struct linkedit_data_command *cs = (const struct linkedit_data_command *)lc;
				if (is_adhoc_sig(base, sz, cs->dataoff, cs->datasize)) ++csig_ok;
			}
		}
		off += lc->cmdsize;
	}
	if (off != mh->sizeofcmds || id_n != 1 || extra_n != 0 || load_n != 4 || has_sys != 1 || has_objc != 1 ||
	    has_fnd != 1 || has_ext != 1 || sym_n != 1 || dysym_n != 1 || nextdef != kExpectedCount || csig_n != 1 || csig_ok != 1) {
		fprintf(stderr, "FAIL macho: id=%u load=%u(%u,%u,%u,%u) extra=%u nextdef=%u csig=%u/%u\n",
		        id_n, load_n, has_sys, has_objc, has_fnd, has_ext, extra_n, nextdef, csig_ok, csig_n);
		return f + 1;
	}
	if (st.symoff > sz || st.nsyms > (sz - st.symoff) / sizeof(struct nlist_64) ||
	    st.stroff > sz || st.strsize > sz - st.stroff) { fprintf(stderr, "FAIL symtab bounds\n"); return f + 1; }
	const struct nlist_64 *syms = (const struct nlist_64 *)(base + st.symoff);
	const char *strtab = (const char *)(base + st.stroff);
	const char *found[kExpectedCount + 1]; int count = 0;
	for (uint32_t i = 0; i < st.nsyms; ++i) {
		if ((syms[i].n_type & (N_STAB | N_PEXT | N_TYPE | N_EXT)) != (N_SECT | N_EXT)) continue;
		uint32_t sx = syms[i].n_un.n_strx;
		if (sx >= st.strsize || !memchr(strtab + sx, '\0', st.strsize - sx)) { fprintf(stderr, "FAIL strx\n"); return f + 1; }
		const char *nm = strtab + sx;
		if (strstr(nm, "_OBJC_IVAR_")) { fprintf(stderr, "FAIL ivar leak %s\n", nm); ++f; }
		if (count < kExpectedCount + 1) found[count] = nm;
		++count;
	}
	if (count != kExpectedCount) { fprintf(stderr, "FAIL export count=%d\n", count); return f + 1; }
	qsort(found, (size_t)count, sizeof(found[0]), cmp_strp);
	for (int i = 0; i < kExpectedCount; ++i)
		if (strcmp(found[i], kExpectedSyms[i]) != 0) { fprintf(stderr, "FAIL exp[%d]=%s\n", i, found[i]); ++f; }
	return f;
}

static int check_sym_owner(const void *addr, const void *fbase, const char *sym)
{
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!addr || dladdr(addr, &di) == 0 || di.dli_fbase != fbase || di.dli_saddr != addr ||
	    !di.dli_sname || strcmp(di.dli_sname, sym) != 0) { fprintf(stderr, "FAIL dladdr %s\n", sym); return 1; }
	return 0;
}

static int check_nsstring(void *h, const void *fbase, const char *sym, const char *expected_utf8)
{
	void *p = dlsym(h, sym);
	if (check_sym_owner(p, fbase, sym) != 0) return 1;
	NSString *val = *(NSString * const *)p, *exp = [NSString stringWithUTF8String:expected_utf8];
	Dl_info di; memset(&di, 0, sizeof(di));
	if (!val || ![val isKindOfClass:[NSString class]] || ![val isEqualToString:exp] ||
	    dladdr((const void *)val, &di) == 0 || di.dli_fbase != fbase) { fprintf(stderr, "FAIL nsstring %s\n", sym); return 1; }
	return 0;
}

static int count_substr(const char *hay, const char *needle) {
	int n = 0; size_t nl = strlen(needle);
	for (const char *p = hay; nl > 0 && (p = strstr(p, needle)) != NULL; p += nl) ++n;
	return n;
}

static int check_fwd_pipe(id target, SEL sel, int is_direct, const char *cname)
{
	int sfd = -1, pfd[2] = {-1, -1}, threw = 0, after1 = 0, after2 = 0, rfail = 0;
	void *ret1 = (void *)(uintptr_t)0x1, *ret2 = (void *)(uintptr_t)0x1;
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { fprintf(stderr, "FAIL sig %s\n", cname); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { fprintf(stderr, "FAIL inv %s\n", cname); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0 || pipe(pfd) != 0 || dup2_eintr(pfd[1], STDERR_FILENO) < 0) {
		if (sfd >= 0) close(sfd); if (pfd[0] >= 0) close(pfd[0]); if (pfd[1] >= 0) close(pfd[1]);
		fprintf(stderr, "FAIL pipe setup %s\n", cname); return 1;
	}
	close(pfd[1]);
	@try {
		[inv setReturnValue:&ret1]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after1 = errno; [inv getReturnValue:&ret1]; }
		else { ret1 = (void *)[target performSelector:sel]; after1 = errno; }
		[inv setReturnValue:&ret2]; errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after2 = errno; [inv getReturnValue:&ret2]; }
		else { ret2 = (void *)[target performSelector:sel]; after2 = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	fflush(stderr); clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO); close(sfd);
	char cap[4096] = {0}, chunk[4096]; size_t total = 0;
	if (rrc >= 0) {
		for (;;) {
			ssize_t n = read(pfd[0], chunk, sizeof(chunk));
			if (n < 0) { if (errno == EINTR) continue; rfail = 1; break; }
			if (n == 0) break;
			if (total < sizeof(cap) - 1) {
				size_t take = (size_t)n < (sizeof(cap) - 1) - total ? (size_t)n : (sizeof(cap) - 1) - total;
				memcpy(cap + total, chunk, take); total += take; cap[total] = '\0';
			}
		}
	}
	close(pfd[0]);
	char tag[256]; snprintf(tag, sizeof(tag), "Stub called: %s in %s\n", sel_getName(sel), cname);
	int hits = count_substr(cap, tag);
	if (rrc < 0 || rfail || threw || ret1 != NULL || ret2 != NULL ||
	    (is_direct && (after1 != EACCES || after2 != EACCES)) || hits != 2) {
		fprintf(stderr, "FAIL pipe %s dir=%d hits=%d threw=%d ret=%p/%p errno=%d/%d\n", tag, is_direct, hits, threw, ret1, ret2, after1, after2);
		return 1;
	}
	return 0;
}

static int check_fwd_closed(id target, SEL sel, int is_direct, const char *label)
{
	int sfd = -1, threw = 0, after = 0;
	if (fflush(stderr) != 0 || (sfd = dup(STDERR_FILENO)) < 0) { fprintf(stderr, "FAIL dup %s\n", label); return 1; }
	NSMethodSignature *sig = [target methodSignatureForSelector:sel];
	if (!sig || [sig methodReturnLength] != sizeof(void *)) { close(sfd); fprintf(stderr, "FAIL sig %s\n", label); return 1; }
	NSInvocation *inv = [NSInvocation invocationWithMethodSignature:sig];
	if (!inv) { close(sfd); fprintf(stderr, "FAIL inv %s\n", label); return 1; }
	[inv setSelector:sel]; [inv setTarget:target];
	void *ret = (void *)(uintptr_t)0x1; [inv setReturnValue:&ret];
	close(STDERR_FILENO);
	@try {
		errno = EACCES;
		if (is_direct) { [target forwardInvocation:inv]; after = errno; [inv getReturnValue:&ret]; }
		else { ret = (void *)[target performSelector:sel]; after = errno; }
	} @catch (NSException *e) { (void)e; threw = 1; }
	clearerr(stderr);
	int rrc = dup2_eintr(sfd, STDERR_FILENO), rerr = errno;
	close(sfd);
	if (rrc < 0) { printf("FAIL closed %s restore errno=%d\n", label, rerr); fflush(stdout); return 1; }
	if (threw || ret != NULL || (is_direct && after != EACCES)) {
		fprintf(stderr, "FAIL closed %s threw=%d ret=%p errno=%d\n", label, threw, ret, after); return 1;
	}
	return 0;
}

// The classes that do not derive from NSObject directly.
static const struct { const char *name; const char *super; } kSupers[] = {
	{"VKARWalkingArrivalFeature", "VKARWalkingFeature"},
	{"VKARWalkingContinueFeature", "VKARWalkingFeature"},
	{"VKARWalkingManeuverFeature", "VKARWalkingFeature"},
	{"VKAlternateRouteInfo", "VKRouteInfo"},
	{"VKCompoundAnimation", "VKAnimation"},
	{"VKDebugTreeDataNode", "VKDebugTreeNode"},
	{"VKDebugTreePropertyNode", "VKDebugTreeNode"},
	{"VKDynamicAnimation", "VKAnimation"},
	{"VKEVChargeStationRouteWaypoint", "VKRouteWaypointInfo"},
	{"VKLabelMarker", "VKMarker"},
	{"VKMapView", "CALayer"},
	{"VKRouteAnnotation", "VKTrafficFeature"},
	{"VKSharedLocationRouteWaypoint", "VKRouteWaypointInfo"},
	{"VKSpringAnimation", "VKAnimation"},
	{"VKTimedAnimation", "VKAnimation"},
	{"VKTrafficCameraFeature", "VKTrafficFeature"},
	{"VKTrafficIncidentFeature", "VKTrafficFeature"},
	{"VKUserReportedTrafficIncident", "VKTrafficFeature"},
	{"VKVectorOverlayCircle", "VKVectorOverlayData"},
	{"VKVectorOverlayMaskingPolygonGroup", "VKVectorOverlayData"},
	{"VKVectorOverlayPolygonGroup", "VKVectorOverlayData"},
	{"VKVectorOverlayPolylineGroup", "VKVectorOverlayData"},
	{"VKVenueBuildingFeatureMarker", "VKMarker"},
	{"VKVenueFeatureMarker", "VKMarker"},
};

static int check_implemented(void)
{
	int f = 0;
	const struct { const char *name; float (^curve)(float); float want[9]; } curves[] = {
		{"Linear", VKAnimationCurveLinear, {0.000000, 0.125000, 0.250000, 0.375000, 0.500000, 0.625000, 0.750000, 0.875000, 1.000000}},
		{"EaseIn", VKAnimationCurveEaseIn, {0.000000, 0.025985, 0.093465, 0.192022, 0.315357, 0.459465, 0.621862, 0.801420, 1.000000}},
		{"EaseOut", VKAnimationCurveEaseOut, {0.000000, 0.198580, 0.378138, 0.540535, 0.684643, 0.807978, 0.906535, 0.974015, 1.000000}},
		{"EaseInOut", VKAnimationCurveEaseInOut, {0.000000, 0.031114, 0.129162, 0.292771, 0.500000, 0.707229, 0.870838, 0.968886, 1.000000}},
		{"CubicEaseOut", VKAnimationCurveCubicEaseOut, {0.000000, 0.330078, 0.578125, 0.755859, 0.875000, 0.947266, 0.984375, 0.998047, 1.000000}},
	};
	for (size_t c = 0; c < sizeof(curves) / sizeof(curves[0]); ++c)
		for (int i = 0; i < 9; ++i)
			if (fabsf(curves[c].curve(i / 8.0f) - curves[c].want[i]) > 2e-6f) { fprintf(stderr, "FAIL curve %s at %d/8\n", curves[c].name, i); ++f; }
	VKLocationCoordinate2D c2 = VKLocationCoordinate2DMake(1.5, 2.5);
	VKLocationCoordinate3D c3 = VKLocationCoordinate3DMake(1.5, 2.5, 3.5);
	if (c2.latitude != 1.5 || c2.longitude != 2.5 || c3.latitude != 1.5 || c3.longitude != 2.5 || c3.altitude != 3.5) { fprintf(stderr, "FAIL coordinates\n"); ++f; }
	const struct { double lat, lon; BOOL valid; } pts[] = {
		{0, 0, YES}, {90, 180, YES}, {-90, -180, YES}, {90.1, 0, NO}, {0, 180.1, NO}, {-90.1, 0, NO}, {0, -180.1, NO},
		{NAN, 0, YES}, {0, NAN, NO}, {INFINITY, 0, NO},
	};
	for (size_t i = 0; i < sizeof(pts) / sizeof(pts[0]); ++i)
		if (VKLocationCoordinate2DIsValid(VKLocationCoordinate2DMake(pts[i].lat, pts[i].lon)) != pts[i].valid) { fprintf(stderr, "FAIL valid coordinate %zu\n", i); ++f; }
	float (^const *defaults[])(float) = { // blocks without known behaviour
		&VKAnimationCurveDefaultCameraSpring, &VKAnimationCurveDefaultSpring, &VKAnimationCurveElasticEaseOut, &VKAnimationCurveExponentialEaseIn,
		&VKAnimationCurveExponentialEaseInOut, &VKAnimationCurveExponentialEaseOut,
	};
	for (size_t i = 0; i < sizeof(defaults) / sizeof(defaults[0]); ++i)
		if (!*defaults[i] || (*defaults[i])(0.25f) != 0.25f) { fprintf(stderr, "FAIL default block %zu\n", i); ++f; }
	return f;
}

static int check_class(void *h, const void *fbase, const char *name)
{
	Class cls = objc_getClass(name);
	const char *super = "NSObject";
	for (size_t i = 0; i < sizeof(kSupers) / sizeof(kSupers[0]); ++i)
		if (strcmp(kSupers[i].name, name) == 0) super = kSupers[i].super;
	if (!cls || NSClassFromString([NSString stringWithUTF8String:name]) != cls ||
	    !class_getSuperclass(cls) || strcmp(class_getName(class_getSuperclass(cls)), super) != 0) { fprintf(stderr, "FAIL class %s\n", name); return 1; }
	char csym[128], msym[128];
	snprintf(csym, sizeof(csym), "OBJC_CLASS_$_%s", name); snprintf(msym, sizeof(msym), "OBJC_METACLASS_$_%s", name);
	void *cp = dlsym(h, csym), *mp = dlsym(h, msym);
	int f = check_sym_owner(cp, fbase, csym) + check_sym_owner(mp, fbase, msym);
	if ((Class)cp != cls || (Class)mp != object_getClass(cls)) { fprintf(stderr, "FAIL class sym mismatch %s\n", name); ++f; }
	unsigned int ivc = 0; Ivar *iv = class_copyIvarList(cls, &ivc); free(iv);
	if (ivc != 0) { fprintf(stderr, "FAIL ivars %s=%u\n", name, ivc); ++f; }
	id inst = [[cls alloc] init];
	if (!inst || object_getClass(inst) != cls) { if (inst) [inst release]; fprintf(stderr, "FAIL alloc %s\n", name); return f + 1; }
	f += check_fwd_pipe((id)cls, NSSelectorFromString(@"vkitPipeClsDirSel"), 1, name) + check_fwd_pipe((id)cls, NSSelectorFromString(@"vkitPipeClsIndSel"), 0, name);
	f += check_fwd_pipe(inst, NSSelectorFromString(@"vkitPipeInstDirSel"), 1, name) + check_fwd_pipe(inst, NSSelectorFromString(@"vkitPipeInstIndSel"), 0, name);
	f += check_fwd_closed((id)cls, NSSelectorFromString(@"vkitClosedClsDirSel"), 1, name) + check_fwd_closed((id)cls, NSSelectorFromString(@"vkitClosedClsIndSel"), 0, name);
	f += check_fwd_closed(inst, NSSelectorFromString(@"vkitClosedInstDirSel"), 1, name) + check_fwd_closed(inst, NSSelectorFromString(@"vkitClosedInstIndSel"), 0, name);
	[inst release];
	return f;
}

int main(void)
{
	@autoreleasepool {
		const char *path = NULL; const struct mach_header_64 *hdr = NULL;
		for (uint32_t i = 0; i < _dyld_image_count(); ++i) {
			const char *nm = _dyld_get_image_name(i);
			if (ends_with(nm, kTail)) { path = nm; hdr = (const struct mach_header_64 *)_dyld_get_image_header(i); break; }
		}
		if (!path || !hdr) { fprintf(stderr, "FAIL image not loaded\n"); return 1; }
		int fd = open(path, O_RDONLY); struct stat st;
		if (fd < 0 || fstat(fd, &st) != 0 || st.st_size <= 0) { if (fd >= 0) close(fd); fprintf(stderr, "FAIL open\n"); return 1; }
		size_t fsz = (size_t)st.st_size; uint8_t *buf = malloc(fsz);
		if (!buf || pread(fd, buf, fsz, 0) != (ssize_t)fsz) { free(buf); close(fd); fprintf(stderr, "FAIL read\n"); return 1; }
		close(fd);
		const uint8_t *sb = NULL; size_t ss = 0;
		int f = select_slice(buf, fsz, hdr, &sb, &ss) == 0 ? check_macho(sb, ss) : 1;
		free(buf);
		(void)dlerror();
		void *h = dlopen(path, RTLD_LAZY | RTLD_NOLOAD);
		if (!h || dlerror()) { fprintf(stderr, "FAIL dlopen\n"); return 1; }
		for (int i = 0; i < kExpectedCount; ++i) f += check_sym_owner(dlsym(h, kExpectedSyms[i] + 1), hdr, kExpectedSyms[i] + 1);
		for (int i = 0; i < kStringCount; ++i) f += check_nsstring(h, hdr, kExpectedStrings[i].sym, kExpectedStrings[i].val);
		for (int i = 0; i < kFunctionCount; ++i) {
			void *(*fn)(void) = (void *(*)(void))dlsym(h, kFunctions[i]);
			f += check_sym_owner((void *)fn, hdr, kFunctions[i]);
			if (fn && fn()) { fprintf(stderr, "FAIL %s returned a value\n", kFunctions[i]); ++f; }
		}
		f += check_implemented();
		int classes = 0;
		for (int i = 0; i < kExpectedCount; ++i) {
			if (strncmp(kExpectedSyms[i], "_OBJC_CLASS_$_", 14) != 0) continue;
			f += check_class(h, hdr, kExpectedSyms[i] + 14); ++classes;
		}
		if (classes != kClassCount) { fprintf(stderr, "FAIL class table\n"); ++f; }
		dlclose(h);
		if (f != 0) { fprintf(stderr, "FAIL vectorkit_test: %d\n", f); return 1; }
		printf("PASS: vectorkit_test\n");
		return 0;
	}
}
