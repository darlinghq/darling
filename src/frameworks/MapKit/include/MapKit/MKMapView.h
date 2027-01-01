/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _MKMapView_H_
#define _MKMapView_H_

#import <MapKit/MKAnnotation.h>
#import <MapKit/MKFeatureVisibility.h>
#import <MapKit/MKGeometry.h>
#import <MapKit/MKMapCamera.h>
#import <MapKit/MKMapCameraBoundary.h>
#import <MapKit/MKMapCameraZoomRange.h>
#import <MapKit/MKMapConfiguration.h>
#import <MapKit/MKOverlay.h>
#import <MapKit/MKPlatformTypes.h>
#import <MapKit/MKTypes.h>

NS_ASSUME_NONNULL_BEGIN

#if TARGET_OS_IPHONE || MAPKIT_UIKIT
#define MKPlatformEdgeInsets UIEdgeInsets
#else
#define MKPlatformEdgeInsets NSEdgeInsets
#endif

typedef NS_ENUM(NSInteger, MKUserTrackingMode) {
    MKUserTrackingModeNone = 0,
    MKUserTrackingModeFollow,
    MKUserTrackingModeFollowWithHeading,
};

typedef NS_ENUM(NSInteger, MKOverlayLevel) {
    MKOverlayLevelAboveRoads = 0,
    MKOverlayLevelAboveLabels,
};

@class MKAnnotationView, MKMapView, MKOverlayRenderer, MKPointOfInterestFilter, MKUserLocation, DarlingMKMapState;

FOUNDATION_EXPORT NSString * const MKMapViewDefaultAnnotationViewReuseIdentifier;
FOUNDATION_EXPORT NSString * const MKMapViewDefaultClusterAnnotationViewReuseIdentifier;

// Darling's map view calls the methods on regions, annotation views, selection and overlays.
@protocol MKMapViewDelegate <NSObject>
@optional
- (void)mapView:(MKMapView *)mapView regionWillChangeAnimated:(BOOL)animated;
- (void)mapViewDidChangeVisibleRegion:(MKMapView *)mapView;
- (void)mapView:(MKMapView *)mapView regionDidChangeAnimated:(BOOL)animated;

- (nullable MKAnnotationView *)mapView:(MKMapView *)mapView viewForAnnotation:(id<MKAnnotation>)annotation;
- (void)mapView:(MKMapView *)mapView didAddAnnotationViews:(NSArray<MKAnnotationView *> *)views;
- (void)mapView:(MKMapView *)mapView didSelectAnnotationView:(MKAnnotationView *)view;
- (void)mapView:(MKMapView *)mapView didDeselectAnnotationView:(MKAnnotationView *)view;

- (MKOverlayRenderer *)mapView:(MKMapView *)mapView rendererForOverlay:(id<MKOverlay>)overlay;
- (void)mapView:(MKMapView *)mapView didAddOverlayRenderers:(NSArray<MKOverlayRenderer *> *)renderers;
@end

// Keeps the state of a map, places the annotation views and draws the overlays. There is no map behind them: Darling has no
// map service. On macOS, the mouse moves the map and selects; other gestures and the
// keyboard do nothing. Annotations are never put into clusters, and nothing locates the user. These
// properties are only kept: rotateEnabled, pitchEnabled, on Mac Catalyst also zoomEnabled and scrollEnabled, those that start with "shows",
// pitchButtonVisibility, userTrackingMode and the configuration. Messages the class does not implement are still forwarded to
// the stub: they return 0, or garbage for floating-point and struct results.
@interface MKMapView : MKPlatformView
{
@private
    DarlingMKMapState *_state;
}

@property (nonatomic, weak, nullable) id<MKMapViewDelegate> delegate;

@property (nonatomic, copy) MKMapConfiguration *preferredConfiguration;
@property (nonatomic) MKMapType mapType;
@property (nonatomic) BOOL showsTraffic;
@property (nonatomic, copy, nullable) MKPointOfInterestFilter *pointOfInterestFilter;
@property (nonatomic) BOOL showsPointsOfInterest;

@property (nonatomic, getter=isZoomEnabled) BOOL zoomEnabled;
@property (nonatomic, getter=isScrollEnabled) BOOL scrollEnabled;
@property (nonatomic, getter=isPitchEnabled) BOOL pitchEnabled;
@property (nonatomic, getter=isRotateEnabled) BOOL rotateEnabled;
@property (nonatomic) BOOL showsBuildings;
@property (nonatomic) BOOL showsCompass;
@property (nonatomic) BOOL showsScale;
@property (nonatomic) BOOL showsZoomControls;
@property (nonatomic) BOOL showsPitchControl;
@property (nonatomic) BOOL showsUserTrackingButton;
@property (nonatomic) MKFeatureVisibility pitchButtonVisibility;

@property (nonatomic) MKCoordinateRegion region;
@property (nonatomic) CLLocationCoordinate2D centerCoordinate;
@property (nonatomic) MKMapRect visibleMapRect;
@property (nonatomic, copy) MKMapCamera *camera;
@property (nonatomic, copy, null_resettable) MKMapCameraZoomRange *cameraZoomRange;
@property (nonatomic, copy, nullable) MKMapCameraBoundary *cameraBoundary;

- (void)setRegion:(MKCoordinateRegion)region animated:(BOOL)animated;
- (void)setCenterCoordinate:(CLLocationCoordinate2D)coordinate animated:(BOOL)animated;
- (void)setVisibleMapRect:(MKMapRect)mapRect animated:(BOOL)animate;
- (void)setVisibleMapRect:(MKMapRect)mapRect edgePadding:(MKPlatformEdgeInsets)insets animated:(BOOL)animate;
- (void)setCamera:(MKMapCamera *)camera animated:(BOOL)animated;
- (void)setCameraZoomRange:(nullable MKMapCameraZoomRange *)cameraZoomRange animated:(BOOL)animated;
- (void)setCameraBoundary:(nullable MKMapCameraBoundary *)cameraBoundary animated:(BOOL)animated;
- (MKCoordinateRegion)regionThatFits:(MKCoordinateRegion)region;
- (MKMapRect)mapRectThatFits:(MKMapRect)mapRect;
- (MKMapRect)mapRectThatFits:(MKMapRect)mapRect edgePadding:(MKPlatformEdgeInsets)insets;

- (CGPoint)convertCoordinate:(CLLocationCoordinate2D)coordinate toPointToView:(nullable MKPlatformView *)view;
- (CLLocationCoordinate2D)convertPoint:(CGPoint)point toCoordinateFromView:(nullable MKPlatformView *)view;
- (CGRect)convertRegion:(MKCoordinateRegion)region toRectToView:(nullable MKPlatformView *)view;
- (MKCoordinateRegion)convertRect:(CGRect)rect toRegionFromView:(nullable MKPlatformView *)view;

@property (nonatomic) BOOL showsUserLocation;
@property (nonatomic, readonly) MKUserLocation *userLocation;
@property (nonatomic, readonly, getter=isUserLocationVisible) BOOL userLocationVisible;
@property (nonatomic) MKUserTrackingMode userTrackingMode;
- (void)setUserTrackingMode:(MKUserTrackingMode)mode animated:(BOOL)animated;

@property (nonatomic, readonly) NSArray<id<MKAnnotation>> *annotations;
@property (nonatomic, copy) NSArray<id<MKAnnotation>> *selectedAnnotations;
@property (nonatomic, readonly) CGRect annotationVisibleRect;
- (void)addAnnotation:(id<MKAnnotation>)annotation NS_SWIFT_NAME(addAnnotation(_:));
- (void)addAnnotations:(NSArray<id<MKAnnotation>> *)annotations NS_SWIFT_NAME(addAnnotations(_:));
- (void)removeAnnotation:(id<MKAnnotation>)annotation NS_SWIFT_NAME(removeAnnotation(_:));
- (void)removeAnnotations:(NSArray<id<MKAnnotation>> *)annotations NS_SWIFT_NAME(removeAnnotations(_:));
- (NSSet<id<MKAnnotation>> *)annotationsInMapRect:(MKMapRect)mapRect NS_SWIFT_NAME(annotations(in:));
- (void)showAnnotations:(NSArray<id<MKAnnotation>> *)annotations animated:(BOOL)animated NS_SWIFT_NAME(showAnnotations(_:animated:));
- (nullable MKAnnotationView *)viewForAnnotation:(id<MKAnnotation>)annotation;
- (void)registerClass:(nullable Class)viewClass forAnnotationViewWithReuseIdentifier:(NSString *)identifier;
- (nullable MKAnnotationView *)dequeueReusableAnnotationViewWithIdentifier:(NSString *)identifier;
- (MKAnnotationView *)dequeueReusableAnnotationViewWithIdentifier:(NSString *)identifier forAnnotation:(id<MKAnnotation>)annotation;
- (void)selectAnnotation:(id<MKAnnotation>)annotation animated:(BOOL)animated NS_SWIFT_NAME(selectAnnotation(_:animated:));
- (void)deselectAnnotation:(nullable id<MKAnnotation>)annotation animated:(BOOL)animated NS_SWIFT_NAME(deselectAnnotation(_:animated:));

@property (nonatomic, readonly) NSArray<id<MKOverlay>> *overlays;
- (NSArray<id<MKOverlay>> *)overlaysInLevel:(MKOverlayLevel)level;
- (nullable MKOverlayRenderer *)rendererForOverlay:(id<MKOverlay>)overlay;
- (void)addOverlay:(id<MKOverlay>)overlay NS_SWIFT_NAME(addOverlay(_:));
- (void)addOverlay:(id<MKOverlay>)overlay level:(MKOverlayLevel)level NS_SWIFT_NAME(addOverlay(_:level:));
- (void)addOverlays:(NSArray<id<MKOverlay>> *)overlays NS_SWIFT_NAME(addOverlays(_:));
- (void)addOverlays:(NSArray<id<MKOverlay>> *)overlays level:(MKOverlayLevel)level NS_SWIFT_NAME(addOverlays(_:level:));
- (void)insertOverlay:(id<MKOverlay>)overlay atIndex:(NSUInteger)index NS_SWIFT_NAME(insertOverlay(_:at:));
- (void)insertOverlay:(id<MKOverlay>)overlay atIndex:(NSUInteger)index level:(MKOverlayLevel)level NS_SWIFT_NAME(insertOverlay(_:at:level:));
- (void)insertOverlay:(id<MKOverlay>)overlay aboveOverlay:(id<MKOverlay>)sibling NS_SWIFT_NAME(insertOverlay(_:above:));
- (void)insertOverlay:(id<MKOverlay>)overlay belowOverlay:(id<MKOverlay>)sibling NS_SWIFT_NAME(insertOverlay(_:below:));
- (void)exchangeOverlay:(id<MKOverlay>)overlay1 withOverlay:(id<MKOverlay>)overlay2 NS_SWIFT_NAME(exchangeOverlay(_:with:));
- (void)exchangeOverlayAtIndex:(NSUInteger)index1 withOverlayAtIndex:(NSUInteger)index2 NS_SWIFT_NAME(exchangeOverlay(at:withOverlayAt:));
- (void)removeOverlay:(id<MKOverlay>)overlay NS_SWIFT_NAME(removeOverlay(_:));
- (void)removeOverlays:(NSArray<id<MKOverlay>> *)overlays NS_SWIFT_NAME(removeOverlays(_:));

@end

NS_ASSUME_NONNULL_END

#endif
