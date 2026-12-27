/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef VECTORKIT_H
#define VECTORKIT_H

#import <Foundation/Foundation.h>
#import <QuartzCore/CALayer.h>

#ifndef VECTORKIT_EXPORT
#define VECTORKIT_EXPORT __attribute__((visibility("default")))
#endif

VECTORKIT_EXPORT extern NSString * const VKDisablePerformanceHUD;
VECTORKIT_EXPORT extern NSString * const VKEnablePerformanceHUD;
VECTORKIT_EXPORT extern NSString * const VKExpandedPerformanceHUD;
VECTORKIT_EXPORT extern NSString * const VKFaultNotification;
VECTORKIT_EXPORT extern NSString * const VKMapViewDidBecomeFullyDrawnNotification;
VECTORKIT_EXPORT extern NSString * const VKMinimalPerformanceHUD;
VECTORKIT_EXPORT extern NSString * const VKPounceDidEndNotification;
VECTORKIT_EXPORT extern NSString * const VKPounceWillStartNotification;
VECTORKIT_EXPORT extern NSString * const VKShouldFlushTileCachesNotification;
VECTORKIT_EXPORT extern NSString * const kVKOuterStrokeWidthAttributeName;

/* GUESS: signatures unknown. */
VECTORKIT_EXPORT void *GEOMapRectEnclosingCameraProperties(void);
VECTORKIT_EXPORT void *GEOPDCameraPathFrameFromVKCameraFrame(void);
VECTORKIT_EXPORT void *VKAnimationCurveForCAMediaTimingFunction(void);
VECTORKIT_EXPORT void *VKAnimationCurveSpring(void);
VECTORKIT_EXPORT void *VKCameraFrameFromGEOPDCameraPathFrame(void);
VECTORKIT_EXPORT void *VKCameraPropertiesForRect(void);
VECTORKIT_EXPORT void *VKCameraPropertiesForStoreFrontView(void);
VECTORKIT_EXPORT void *VKLineDrawWithOuterStroke(void);
VECTORKIT_EXPORT void *VKLocationCoordinate2DForVKPoint(void);
/* GUESS: names of the fields. */
typedef struct { double latitude, longitude; } VKLocationCoordinate2D;
typedef struct { double latitude, longitude, altitude; } VKLocationCoordinate3D;
VECTORKIT_EXPORT BOOL VKLocationCoordinate2DIsValid(VKLocationCoordinate2D c);
VECTORKIT_EXPORT VKLocationCoordinate2D VKLocationCoordinate2DMake(double latitude, double longitude);
VECTORKIT_EXPORT VKLocationCoordinate3D VKLocationCoordinate3DMake(double latitude, double longitude, double altitude);
VECTORKIT_EXPORT void *VKPointForVKLocationCoordinate2D(void);
VECTORKIT_EXPORT void *VKRasterTileOverlayTileLoader(void);
VECTORKIT_EXPORT void *VKRectContainsPoint(void);
VECTORKIT_EXPORT void *VKShieldColorsFromHexString(void);
VECTORKIT_EXPORT void *VKSizeGroupToString(void);
VECTORKIT_EXPORT void *VKStringForAnnotationTrackingBehavior(void);
VECTORKIT_EXPORT void *VKTrafficIncidentSetSubtitleBlock(void);
VECTORKIT_EXPORT void *VKTrafficIncidentSetTitleBlock(void);
VECTORKIT_EXPORT void *VKWorldBoundsFromGEOTileKey(void);
VECTORKIT_EXPORT void *dynamicValueAnimation(void);
VECTORKIT_EXPORT void *dynamicValueAnimationDuration(void);
VECTORKIT_EXPORT void *dynamicValueAnimationTimingFunction(void);
VECTORKIT_EXPORT void *dynamicValueAnimationVelocity(void);

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
VECTORKIT_EXPORT extern float (^const VKAnimationCurveCubicEaseOut)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveDefaultCameraSpring)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveDefaultSpring)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveEaseIn)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveEaseInOut)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveEaseOut)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveElasticEaseOut)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveExponentialEaseIn)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveExponentialEaseInOut)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveExponentialEaseOut)(float);
VECTORKIT_EXPORT extern float (^const VKAnimationCurveLinear)(float);
VECTORKIT_EXPORT extern const void *VKAnnotationTrackingBehaviorDefault;
VECTORKIT_EXPORT extern const void *VKMapDisplayStyleDay;
VECTORKIT_EXPORT extern const void *VKMapDisplayStyleNight;
VECTORKIT_EXPORT extern const void *VKMapDisplayStyleRoute;
VECTORKIT_EXPORT extern const void *VKMapDisplayStyleTransit;
VECTORKIT_EXPORT extern const void *VKMapDisplayStyleTransitRoute;
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_AREnableBuildingOcclusion[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_AREnableGroundOcclusion[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARHighPrecisionSpatialKeyArea[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelEnable3DArrival[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelEnableLayoutCrossfades[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelEnablePerpendicularLabelLayout[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeDistanceThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeMaximumDelayWithFeatures[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeMaximumDelayWithoutFeatures[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelIsDirectlyBehindAngleThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelMaxClipDistance[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelMinClipDistance[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelPlacementReevaluteDistance[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARLabelViewAngleChangeCallbackThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARTileSelectionHighPrecisionRadius[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARTileSelectionHighPrecisionZLevel[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARTileSelectionRadius[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ARTileSelectionZLevel[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_AllowNormalMnMetadata[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_AllowOldMnMetadata[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_AllowPedestrianMnMetadata[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_BaseSSLPMEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_CameraFlyoverConsolidation[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_CameraLandmarkBuildings[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_CommandQueueResetMaxAttempts[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_DisplayOptions[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_DistanceToCurrentManeuverSimilarityThresholdInMeters[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_EnableClientDrapedVectorPolygons[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_EnableCommandQueueResetOnErrors[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_EnableDrapingContinuity[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_EnableExploreModeRoadClosures[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_EnableSelectiveOverviewFraming[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_EnableServerDrapedElevatedPolygons[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_FlyoverPolarClipLatitude[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_FlyoverRoadDTMDraping[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MRLMaxEntityUpdatesPerFrame[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_ManeuverComplexityJunctionCountMin[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MaxEntitiesToFlexPerFrame[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MaxNavCameraHeight[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MaxZoomScaleDefault[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MetalBufferCacheCountMaximum[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MetalBufferCacheCountThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MetalBufferCacheForceConstantLog[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MetalBufferForceCacheRatioValue[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MetalBufferPruneThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnAnimationAcceleration[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnBumpBackwardDuration[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnBumpBackwardFriction[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnBumpForwardDuration[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnBumpForwardFriction[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnIntermediateLod[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnMaxSnapshotMetadataTileSearchRadius[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnMaxTargetPointDistance[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnNearbyLodOffset[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnNearbyLodOffsetCount[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnResourceAgePenalty[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnResourcePenalty[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnStepSizeMaxDistance[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnStepSizeMaxValue[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnStepSizeMinDistance[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnStepSizeMinValue[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnStepSizePenalty[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnStepSizePenaltyDeadZone[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnTargetLodMaxSizes[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnTargetPointHiddenLod[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_MnTargetPointOmniLod[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraAnalyticFramingEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraBaseDisplayRate[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDefaultFarClipPlaneFactor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDefaultMaxDisplayRate[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFramerateDistanceFromTargetWeight[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFramerateHeadingWeight[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFramerateMetric[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFrameratePitchWeight[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFramerateSamplingStrategy[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFramerateTargetWeight[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraDynamicFramerateThresholds[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraEnableDynamicFramerate[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraHeadingMetricArcLength[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraMaxFarClipPlaneFactor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraShouldUseStartLocationForPounce[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavCameraUseRollingAverageOfMetric[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_NavigationOffRouteTrafficDisplayEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_PolygonStrokeMaxMiterOffset[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_PrefetchAssetMaterials[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_PrefetchTileMaterials[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_PuckUpdateDistanceDeltaThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_PuckUpdatePointDeltaForAnimation[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_RouteLineMaskingAllowed[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_SetNeedsRenderOptimization[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_SmallCacheSizeFactor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_SpatialFlexingAllowed[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitConfig_VectorKit328[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ARDebugContinueBehindThresholdFactor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ARDebugMinimapShowBuildingTileSelection[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ARDebugMinimapShowBuildings[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ARDebugMinimapShowTileSelection[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ActivateMapInspector[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_AllowAsyncRender[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_AllowNonSupportedDeviceAdvancedMap[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ContinousRenderLayoutEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ContourLineDepthBias[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ContourLineDepthSlopeScale[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ContourLineDoDepthBias[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ContourLinePitchFade[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ContourLinePitchFadeAlpha[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DaVinciTransitionAnimationPitch[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugAlbedoOnly[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugAmbientLightColorBlue[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugAmbientLightColorGreen[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugAmbientLightColorRed[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugChromaPreservedShadowThreshold[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugLightingOnly[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugOverrideAmbientLightColor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugOverrideNormalsSharpness[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugOverridePrimaryLightColor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugOverridePrimaryLightDirection[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugOverrideSSAO[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugPrimaryLightAltitude[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugPrimaryLightAzimuth[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugPrimaryLightColorBlue[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugPrimaryLightColorGreen[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugPrimaryLightColorRed[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSSAOIntensity[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSSAOMaxIntensity[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSSAOTopDownIntensityScale[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSharpnessNormalsBias[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSteepnessDarkeningFactor[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSteepnessDarkeningThresholdMax[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DebugSteepnessDarkeningThresholdMin[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DecodeStyleNames[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DisableAllAssets[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DisableMSAA[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DisableMetros[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DisableShadows[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DisabledAssetList[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_DisplayAllLabelsInARDebugString[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableEnhancedCommandBufferErrors[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableFlyoverUnification[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableRTEVChargerInfo[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableRenderableCollectorLogic[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableShadowMapCache[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableVerboseEntityLogging[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_EnableVerboseLayoutReasonLogging[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_FixedLightingHour[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_HideLabels[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_HikingDisplayEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_HikingOverrideEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_HillshadeDisplayEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_LabelHighlighting[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_LabelLayoutSettings[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_LabelLogMissingStyles[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_LabelLogStyleQueries[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_LockWatchFpsTo30hz[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_LogStreamingPoiFeatureID[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraDebugPage[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraDisableFrameBlending[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraDynamicFramerateShowMotionVectors[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraEnableLegend[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraEnableOverlay[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraEnableValidations[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_NavCameraInsetCurrentRoadLabel[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_OverrideMSAASampleCount[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_OverrideStylizedShading[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_OverrideVariableLogicRate[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_PolygonStrokeMaskingEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_SSAODemoButtonEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ShowLabelCounts[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_TopographicDisplayEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicNavigationHeadingRate[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicNavigationPitchRateMax[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicNavigationPitchRateMin[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicRateForNav[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicRateMask[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicRateMaskForNav[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VariableLogicUpdateFrequencyEnabled[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_VerboseTrackingFrameCounter[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ZoomBounceSpringFriction[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ZoomBounceSpringTension[64];
VECTORKIT_EXPORT extern const unsigned char VectorKitDebugConfig_ZoomRubberBandMaxAmount[64];

VECTORKIT_EXPORT @interface MIController : NSObject @end
VECTORKIT_EXPORT @interface VKARWalkingElevationRequestFailureInfo : NSObject @end
VECTORKIT_EXPORT @interface VKARWalkingFeature : NSObject @end
VECTORKIT_EXPORT @interface VKARWalkingFeatureDidUpdateInfo : NSObject @end
VECTORKIT_EXPORT @interface VKARWalkingFeatureSet : NSObject @end
VECTORKIT_EXPORT @interface VKAnchorWrapper : NSObject @end
VECTORKIT_EXPORT @interface VKAnimation : NSObject @end
VECTORKIT_EXPORT @interface VKBalloonIcon : NSObject @end
VECTORKIT_EXPORT @interface VKCameraRegionRestriction : NSObject @end
VECTORKIT_EXPORT @interface VKClientLocalizedStrings : NSObject @end
VECTORKIT_EXPORT @interface VKCustomFeature : NSObject @end
VECTORKIT_EXPORT @interface VKCustomTileOverlayProviderData : NSObject @end
VECTORKIT_EXPORT @interface VKDebugSettings : NSObject @end
VECTORKIT_EXPORT @interface VKDebugSettingsExt : NSObject @end
VECTORKIT_EXPORT @interface VKDebugTree : NSObject @end
VECTORKIT_EXPORT @interface VKDebugTreeNode : NSObject @end
VECTORKIT_EXPORT @interface VKIconImage : NSObject @end
VECTORKIT_EXPORT @interface VKIconManager : NSObject @end
VECTORKIT_EXPORT @interface VKIconModifiers : NSObject @end
VECTORKIT_EXPORT @interface VKImage : NSObject @end
VECTORKIT_EXPORT @interface VKImageSourceKey : NSObject @end
VECTORKIT_EXPORT @interface VKLabelExclusionRegion : NSObject @end
VECTORKIT_EXPORT @interface VKLabelMarkerShield : NSObject @end
VECTORKIT_EXPORT @interface VKLabelSelectionQuery : NSObject @end
VECTORKIT_EXPORT @interface VKLogicDebugInfo : NSObject @end
VECTORKIT_EXPORT @interface VKMapSnapshot : NSObject @end
VECTORKIT_EXPORT @interface VKMapSnapshotCreator : NSObject @end
VECTORKIT_EXPORT @interface VKMapViewDescriptor : NSObject @end
VECTORKIT_EXPORT @interface VKMarker : NSObject @end
VECTORKIT_EXPORT @interface VKMarkerFeatureHandle : NSObject @end
VECTORKIT_EXPORT @interface VKMetrics : NSObject @end
VECTORKIT_EXPORT @interface VKMetricsDescriptor : NSObject @end
VECTORKIT_EXPORT @interface VKMuninJunction : NSObject @end
VECTORKIT_EXPORT @interface VKMuninMarker : NSObject @end
VECTORKIT_EXPORT @interface VKMuninRoad : NSObject @end
VECTORKIT_EXPORT @interface VKNavContext : NSObject @end
VECTORKIT_EXPORT @interface VKNavigationPuck : NSObject @end
VECTORKIT_EXPORT @interface VKNavigationPuckLocationTracingEvent : NSObject @end
VECTORKIT_EXPORT @interface VKObjectBoundsContext : NSObject @end
VECTORKIT_EXPORT @interface VKOverlay : NSObject @end
VECTORKIT_EXPORT @interface VKPlatform : NSObject @end
VECTORKIT_EXPORT @interface VKPolylineGroupOverlay : NSObject @end
VECTORKIT_EXPORT @interface VKPolylineOverlay : NSObject @end
VECTORKIT_EXPORT @interface VKPuckAnimator : NSObject @end
VECTORKIT_EXPORT @interface VKRasterTileOverlayProviderData : NSObject @end
VECTORKIT_EXPORT @interface VKResourceManager : NSObject @end
VECTORKIT_EXPORT @interface VKRouteContext : NSObject @end
VECTORKIT_EXPORT @interface VKRouteEtaDescription : NSObject @end
VECTORKIT_EXPORT @interface VKRouteInfo : NSObject @end
VECTORKIT_EXPORT @interface VKRouteRangeAnnotationInfo : NSObject @end
VECTORKIT_EXPORT @interface VKRouteWaypointInfo : NSObject @end
VECTORKIT_EXPORT @interface VKSceneConfiguration : NSObject @end
VECTORKIT_EXPORT @interface VKScreenLabelFeature : NSObject @end
VECTORKIT_EXPORT @interface VKTimer : NSObject @end
VECTORKIT_EXPORT @interface VKTrafficFeature : NSObject @end
VECTORKIT_EXPORT @interface VKTransitLineMarker : NSObject @end
VECTORKIT_EXPORT @interface VKVectorOverlayData : NSObject @end
VECTORKIT_EXPORT @interface VKVectorOverlayPolygon : NSObject @end
VECTORKIT_EXPORT @interface VKVectorOverlayPolyline : NSObject @end
VECTORKIT_EXPORT @interface VKARWalkingArrivalFeature : VKARWalkingFeature @end
VECTORKIT_EXPORT @interface VKARWalkingContinueFeature : VKARWalkingFeature @end
VECTORKIT_EXPORT @interface VKARWalkingManeuverFeature : VKARWalkingFeature @end
VECTORKIT_EXPORT @interface VKAlternateRouteInfo : VKRouteInfo @end
VECTORKIT_EXPORT @interface VKCompoundAnimation : VKAnimation @end
VECTORKIT_EXPORT @interface VKDebugTreeDataNode : VKDebugTreeNode @end
VECTORKIT_EXPORT @interface VKDebugTreePropertyNode : VKDebugTreeNode @end
VECTORKIT_EXPORT @interface VKDynamicAnimation : VKAnimation @end
VECTORKIT_EXPORT @interface VKEVChargeStationRouteWaypoint : VKRouteWaypointInfo @end
VECTORKIT_EXPORT @interface VKLabelMarker : VKMarker @end
VECTORKIT_EXPORT @interface VKMapView : CALayer @end
VECTORKIT_EXPORT @interface VKRouteAnnotation : VKTrafficFeature @end
VECTORKIT_EXPORT @interface VKSharedLocationRouteWaypoint : VKRouteWaypointInfo @end
VECTORKIT_EXPORT @interface VKSpringAnimation : VKAnimation @end
VECTORKIT_EXPORT @interface VKTimedAnimation : VKAnimation @end
VECTORKIT_EXPORT @interface VKTrafficCameraFeature : VKTrafficFeature @end
VECTORKIT_EXPORT @interface VKTrafficIncidentFeature : VKTrafficFeature @end
VECTORKIT_EXPORT @interface VKUserReportedTrafficIncident : VKTrafficFeature @end
VECTORKIT_EXPORT @interface VKVectorOverlayCircle : VKVectorOverlayData @end
VECTORKIT_EXPORT @interface VKVectorOverlayMaskingPolygonGroup : VKVectorOverlayData @end
VECTORKIT_EXPORT @interface VKVectorOverlayPolygonGroup : VKVectorOverlayData @end
VECTORKIT_EXPORT @interface VKVectorOverlayPolylineGroup : VKVectorOverlayData @end
VECTORKIT_EXPORT @interface VKVenueBuildingFeatureMarker : VKMarker @end
VECTORKIT_EXPORT @interface VKVenueFeatureMarker : VKMarker @end

#endif
