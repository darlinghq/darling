/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VectorKit/VectorKit.h>
#include <math.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "VectorKit.m must be compiled with MRC (-fno-objc-arc)"
#endif

VECTORKIT_EXPORT NSString * const VKDisablePerformanceHUD = @"VKDisablePeformanceHUD";
VECTORKIT_EXPORT NSString * const VKEnablePerformanceHUD = @"VKEnablePeformanceHUD";
VECTORKIT_EXPORT NSString * const VKExpandedPerformanceHUD = @"VKExtendedPeformanceHUD";
VECTORKIT_EXPORT NSString * const VKFaultNotification = @"VKFaultNotification";
VECTORKIT_EXPORT NSString * const VKMapViewDidBecomeFullyDrawnNotification = @"VKMapViewDidBecomeFullyDrawnNotification";
VECTORKIT_EXPORT NSString * const VKMinimalPerformanceHUD = @"VKDMinimalPeformanceHUD";
VECTORKIT_EXPORT NSString * const VKPounceDidEndNotification = @"VKPounceDidEndNotification";
VECTORKIT_EXPORT NSString * const VKPounceWillStartNotification = @"VKPounceWillStartNotification";
VECTORKIT_EXPORT NSString * const VKShouldFlushTileCachesNotification = @"VKShouldFlushTileCachesNotification";
VECTORKIT_EXPORT NSString * const kVKOuterStrokeWidthAttributeName = @"kVKOuterStrokeWidthAttributeName";

/* GUESS: functions. Rung 4 shows only that they are on executable pages; signatures and results are unknown. */
#define VECTORKIT_STUB_FN(fn) VECTORKIT_EXPORT void *fn(void) { return NULL; }
VECTORKIT_STUB_FN(GEOMapRectEnclosingCameraProperties)
VECTORKIT_STUB_FN(GEOPDCameraPathFrameFromVKCameraFrame)
VECTORKIT_STUB_FN(VKAnimationCurveForCAMediaTimingFunction)
VECTORKIT_STUB_FN(VKAnimationCurveSpring)
VECTORKIT_STUB_FN(VKCameraFrameFromGEOPDCameraPathFrame)
VECTORKIT_STUB_FN(VKCameraPropertiesForRect)
VECTORKIT_STUB_FN(VKCameraPropertiesForStoreFrontView)
VECTORKIT_STUB_FN(VKLineDrawWithOuterStroke)
VECTORKIT_STUB_FN(VKLocationCoordinate2DForVKPoint)
VECTORKIT_STUB_FN(VKPointForVKLocationCoordinate2D)
VECTORKIT_STUB_FN(VKRasterTileOverlayTileLoader)
VECTORKIT_STUB_FN(VKRectContainsPoint)
VECTORKIT_STUB_FN(VKShieldColorsFromHexString)
VECTORKIT_STUB_FN(VKSizeGroupToString)
VECTORKIT_STUB_FN(VKStringForAnnotationTrackingBehavior)
VECTORKIT_STUB_FN(VKTrafficIncidentSetSubtitleBlock)
VECTORKIT_STUB_FN(VKTrafficIncidentSetTitleBlock)
VECTORKIT_STUB_FN(VKWorldBoundsFromGEOTileKey)

// Results as seen in a guest probe.
// Cubic Bezier timing curve from (0,0) to (1,1), as CAMediaTimingFunction describes it.
static double BezierAxis(double p1, double p2, double s) { return 3 * (1 - s) * (1 - s) * s * p1 + 3 * (1 - s) * s * s * p2 + s * s * s; }
static float Bezier(double x1, double x2, double y1, double y2, double x)
{
	double lo = 0, hi = 1;
	for (int i = 0; i < 40; i++) {
		double mid = (lo + hi) / 2;
		if (BezierAxis(x1, x2, mid) < x) lo = mid;
		else hi = mid;
	}
	return x <= 0 ? 0 : x >= 1 ? 1 : BezierAxis(y1, y2, hi); // GUESS: outside 0..1
}

VECTORKIT_EXPORT VKLocationCoordinate2D VKLocationCoordinate2DMake(double latitude, double longitude) { return (VKLocationCoordinate2D){latitude, longitude}; }
VECTORKIT_EXPORT VKLocationCoordinate3D VKLocationCoordinate3DMake(double latitude, double longitude, double altitude) { return (VKLocationCoordinate3D){latitude, longitude, altitude}; }
VECTORKIT_EXPORT BOOL VKLocationCoordinate2DIsValid(VKLocationCoordinate2D c)
{
	return !(fabs(c.latitude) > 90) && fabs(c.longitude) <= 180; // a NaN latitude counts as valid, as on macOS
}

VECTORKIT_EXPORT float (^const VKAnimationCurveLinear)(float) = ^float(float t) { return t; };
VECTORKIT_EXPORT float (^const VKAnimationCurveEaseIn)(float) = ^float(float t) { return Bezier(0.42, 1, 0, 1, t); };
VECTORKIT_EXPORT float (^const VKAnimationCurveEaseOut)(float) = ^float(float t) { return Bezier(0, 0.58, 0, 1, t); };
VECTORKIT_EXPORT float (^const VKAnimationCurveEaseInOut)(float) = ^float(float t) { return Bezier(0.42, 0.58, 0, 1, t); };
VECTORKIT_EXPORT float (^const VKAnimationCurveCubicEaseOut)(float) = ^float(float t) { return 1 - (1 - t) * (1 - t) * (1 - t); };
#undef VECTORKIT_STUB_FN

/* GUESS: data by the page the probe saw or by the name (see PROVENANCE.md); type and value. */
VECTORKIT_EXPORT float (^const VKAnimationCurveDefaultCameraSpring)(float) = ^float(float t) { return t; }; // GUESS
VECTORKIT_EXPORT float (^const VKAnimationCurveDefaultSpring)(float) = ^float(float t) { return t; }; // GUESS
VECTORKIT_EXPORT float (^const VKAnimationCurveElasticEaseOut)(float) = ^float(float t) { return t; }; // GUESS
VECTORKIT_EXPORT float (^const VKAnimationCurveExponentialEaseIn)(float) = ^float(float t) { return t; }; // GUESS
VECTORKIT_EXPORT float (^const VKAnimationCurveExponentialEaseInOut)(float) = ^float(float t) { return t; }; // GUESS
VECTORKIT_EXPORT float (^const VKAnimationCurveExponentialEaseOut)(float) = ^float(float t) { return t; }; // GUESS
VECTORKIT_EXPORT const void *VKAnnotationTrackingBehaviorDefault = NULL;
VECTORKIT_EXPORT const void *VKMapDisplayStyleDay = NULL;
VECTORKIT_EXPORT const void *VKMapDisplayStyleNight = NULL;
VECTORKIT_EXPORT const void *VKMapDisplayStyleRoute = NULL;
VECTORKIT_EXPORT const void *VKMapDisplayStyleTransit = NULL;
VECTORKIT_EXPORT const void *VKMapDisplayStyleTransitRoute = NULL;
VECTORKIT_EXPORT const unsigned char VectorKitConfig_AREnableBuildingOcclusion[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_AREnableGroundOcclusion[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARHighPrecisionSpatialKeyArea[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelEnable3DArrival[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelEnableLayoutCrossfades[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelEnablePerpendicularLabelLayout[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeDistanceThreshold[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeEnabled[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeMaximumDelayWithFeatures[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelHighPrecisionAltitudeMaximumDelayWithoutFeatures[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelIsDirectlyBehindAngleThreshold[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelMaxClipDistance[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelMinClipDistance[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelPlacementReevaluteDistance[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARLabelViewAngleChangeCallbackThreshold[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARTileSelectionHighPrecisionRadius[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARTileSelectionHighPrecisionZLevel[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARTileSelectionRadius[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ARTileSelectionZLevel[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_AllowNormalMnMetadata[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_AllowOldMnMetadata[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_AllowPedestrianMnMetadata[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_BaseSSLPMEnabled[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_CameraFlyoverConsolidation[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_CameraLandmarkBuildings[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_CommandQueueResetMaxAttempts[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_DisplayOptions[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_DistanceToCurrentManeuverSimilarityThresholdInMeters[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_EnableClientDrapedVectorPolygons[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_EnableCommandQueueResetOnErrors[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_EnableDrapingContinuity[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_EnableExploreModeRoadClosures[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_EnableSelectiveOverviewFraming[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_EnableServerDrapedElevatedPolygons[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_FlyoverPolarClipLatitude[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_FlyoverRoadDTMDraping[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MRLMaxEntityUpdatesPerFrame[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_ManeuverComplexityJunctionCountMin[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MaxEntitiesToFlexPerFrame[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MaxNavCameraHeight[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MaxZoomScaleDefault[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MetalBufferCacheCountMaximum[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MetalBufferCacheCountThreshold[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MetalBufferCacheForceConstantLog[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MetalBufferForceCacheRatioValue[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MetalBufferPruneThreshold[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnAnimationAcceleration[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnBumpBackwardDuration[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnBumpBackwardFriction[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnBumpForwardDuration[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnBumpForwardFriction[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnIntermediateLod[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnMaxSnapshotMetadataTileSearchRadius[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnMaxTargetPointDistance[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnNearbyLodOffset[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnNearbyLodOffsetCount[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnResourceAgePenalty[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnResourcePenalty[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnStepSizeMaxDistance[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnStepSizeMaxValue[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnStepSizeMinDistance[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnStepSizeMinValue[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnStepSizePenalty[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnStepSizePenaltyDeadZone[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnTargetLodMaxSizes[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnTargetPointHiddenLod[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_MnTargetPointOmniLod[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_NavCameraAnalyticFramingEnabled[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_NavCameraBaseDisplayRate[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_NavCameraDefaultFarClipPlaneFactor[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_NavCameraDefaultMaxDisplayRate[64] = {0};
VECTORKIT_EXPORT const unsigned char VectorKitConfig_NavCameraDynamicFramerateDistanceFromTargetWeight[64] = {0};

static inline void VectorKitForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define VECTORKIT_FWD_CLASS(Cls) \
	VECTORKIT_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { VectorKitForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { VectorKitForwardInvocation(self, inv); } \
	@end

VECTORKIT_FWD_CLASS(MIController)
VECTORKIT_FWD_CLASS(VKARWalkingElevationRequestFailureInfo)
VECTORKIT_FWD_CLASS(VKARWalkingFeature)
VECTORKIT_FWD_CLASS(VKARWalkingFeatureDidUpdateInfo)
VECTORKIT_FWD_CLASS(VKARWalkingFeatureSet)
VECTORKIT_FWD_CLASS(VKAnchorWrapper)
VECTORKIT_FWD_CLASS(VKAnimation)
VECTORKIT_FWD_CLASS(VKBalloonIcon)
VECTORKIT_FWD_CLASS(VKCameraRegionRestriction)
VECTORKIT_FWD_CLASS(VKClientLocalizedStrings)
VECTORKIT_FWD_CLASS(VKCustomFeature)
VECTORKIT_FWD_CLASS(VKCustomTileOverlayProviderData)
VECTORKIT_FWD_CLASS(VKDebugSettings)
VECTORKIT_FWD_CLASS(VKDebugSettingsExt)
VECTORKIT_FWD_CLASS(VKDebugTree)
VECTORKIT_FWD_CLASS(VKDebugTreeNode)
VECTORKIT_FWD_CLASS(VKIconImage)
VECTORKIT_FWD_CLASS(VKIconManager)
VECTORKIT_FWD_CLASS(VKIconModifiers)
VECTORKIT_FWD_CLASS(VKImage)
VECTORKIT_FWD_CLASS(VKImageSourceKey)
VECTORKIT_FWD_CLASS(VKLabelExclusionRegion)
VECTORKIT_FWD_CLASS(VKLabelMarkerShield)
VECTORKIT_FWD_CLASS(VKLabelSelectionQuery)
VECTORKIT_FWD_CLASS(VKLogicDebugInfo)
VECTORKIT_FWD_CLASS(VKMapSnapshot)
VECTORKIT_FWD_CLASS(VKMapSnapshotCreator)
VECTORKIT_FWD_CLASS(VKMapViewDescriptor)
VECTORKIT_FWD_CLASS(VKMarker)
VECTORKIT_FWD_CLASS(VKMarkerFeatureHandle)
VECTORKIT_FWD_CLASS(VKMetrics)
VECTORKIT_FWD_CLASS(VKMetricsDescriptor)
VECTORKIT_FWD_CLASS(VKMuninJunction)
VECTORKIT_FWD_CLASS(VKMuninMarker)
VECTORKIT_FWD_CLASS(VKMuninRoad)
VECTORKIT_FWD_CLASS(VKNavContext)
VECTORKIT_FWD_CLASS(VKNavigationPuck)
VECTORKIT_FWD_CLASS(VKNavigationPuckLocationTracingEvent)
VECTORKIT_FWD_CLASS(VKObjectBoundsContext)
VECTORKIT_FWD_CLASS(VKOverlay)
VECTORKIT_FWD_CLASS(VKPlatform)
VECTORKIT_FWD_CLASS(VKPolylineGroupOverlay)
VECTORKIT_FWD_CLASS(VKPolylineOverlay)
VECTORKIT_FWD_CLASS(VKPuckAnimator)
VECTORKIT_FWD_CLASS(VKRasterTileOverlayProviderData)
VECTORKIT_FWD_CLASS(VKResourceManager)
VECTORKIT_FWD_CLASS(VKRouteContext)
VECTORKIT_FWD_CLASS(VKRouteEtaDescription)
VECTORKIT_FWD_CLASS(VKRouteInfo)
VECTORKIT_FWD_CLASS(VKRouteRangeAnnotationInfo)
VECTORKIT_FWD_CLASS(VKRouteWaypointInfo)
VECTORKIT_FWD_CLASS(VKSceneConfiguration)
VECTORKIT_FWD_CLASS(VKScreenLabelFeature)
VECTORKIT_FWD_CLASS(VKTimer)
VECTORKIT_FWD_CLASS(VKTrafficFeature)
VECTORKIT_FWD_CLASS(VKTransitLineMarker)
VECTORKIT_FWD_CLASS(VKVectorOverlayData)
VECTORKIT_FWD_CLASS(VKVectorOverlayPolygon)
VECTORKIT_FWD_CLASS(VKVectorOverlayPolyline)
VECTORKIT_FWD_CLASS(VKARWalkingArrivalFeature)
VECTORKIT_FWD_CLASS(VKARWalkingContinueFeature)
VECTORKIT_FWD_CLASS(VKARWalkingManeuverFeature)
VECTORKIT_FWD_CLASS(VKAlternateRouteInfo)
VECTORKIT_FWD_CLASS(VKCompoundAnimation)
VECTORKIT_FWD_CLASS(VKDebugTreeDataNode)
VECTORKIT_FWD_CLASS(VKDebugTreePropertyNode)
VECTORKIT_FWD_CLASS(VKDynamicAnimation)
VECTORKIT_FWD_CLASS(VKEVChargeStationRouteWaypoint)
VECTORKIT_FWD_CLASS(VKLabelMarker)
VECTORKIT_FWD_CLASS(VKMapView)
VECTORKIT_FWD_CLASS(VKRouteAnnotation)
VECTORKIT_FWD_CLASS(VKSharedLocationRouteWaypoint)
VECTORKIT_FWD_CLASS(VKSpringAnimation)
VECTORKIT_FWD_CLASS(VKTimedAnimation)
VECTORKIT_FWD_CLASS(VKTrafficCameraFeature)
VECTORKIT_FWD_CLASS(VKTrafficIncidentFeature)
VECTORKIT_FWD_CLASS(VKUserReportedTrafficIncident)
VECTORKIT_FWD_CLASS(VKVectorOverlayCircle)
VECTORKIT_FWD_CLASS(VKVectorOverlayMaskingPolygonGroup)
VECTORKIT_FWD_CLASS(VKVectorOverlayPolygonGroup)
VECTORKIT_FWD_CLASS(VKVectorOverlayPolylineGroup)
VECTORKIT_FWD_CLASS(VKVenueBuildingFeatureMarker)
VECTORKIT_FWD_CLASS(VKVenueFeatureMarker)

#undef VECTORKIT_FWD_CLASS
