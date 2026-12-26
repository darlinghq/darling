/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <VectorKit/VectorKit.h>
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
