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
