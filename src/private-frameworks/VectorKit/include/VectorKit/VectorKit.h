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
