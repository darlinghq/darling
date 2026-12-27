/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <MapKit/MKHybridMapConfiguration.h>
#import <MapKit/MKImageryMapConfiguration.h>
#import <MapKit/MKMapView.h>
#import <MapKit/MKMarkerAnnotationView.h>
#import <MapKit/MKPointOfInterestFilter.h>
#import <MapKit/MKStandardMapConfiguration.h>
#import <MapKit/MKUserLocation.h>
#import "MKGeometryInternal.h"
#import "MKOverlayInternal.h"
#if !MAPKIT_UIKIT
#import <AppKit/NSGraphicsContext.h>
#endif
#include <objc/runtime.h>
#import <darling-stub-forwarding.h>

// Imported by Mac apps. The values were read by calling dlsym on each constant of
// macOS.
// Test: tests/src/mapkit_constants.m
NSString *const MKMapViewDefaultAnnotationViewReuseIdentifier = @"MKMapViewDefaultAnnotationViewReuseIdentifier";
NSString *const MKMapViewDefaultClusterAnnotationViewReuseIdentifier = @"MKMapViewDefaultClusterAnnotationViewReuseIdentifier";

// What is visible is kept as the center, the number of map points per point of the view, and the direction that is up.
// Behaviour without a comment: Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_map_view_state.m.
static const double DarlingMinimumScale = 0.5, DarlingMaximumRectScale = 262144.0;
// The camera sees 30 degrees from the top of the view to its bottom.
static const double DarlingDistancePerHeight = 1.8660254037844386;
// GUESS: a delegate that never asks for used views must not make the map keep all of them.
static const NSUInteger DarlingMaximumUnusedViews = 100;

@interface DarlingMKMapState : NSObject
{
@public
    id _delegate; // weak
    MKMapConfiguration *_configuration;
    BOOL _zoomEnabled, _scrollEnabled, _pitchEnabled, _rotateEnabled;
    BOOL _showsBuildings, _showsCompass, _showsScale, _showsZoomControls, _showsPitchControl, _showsUserTrackingButton, _showsUserLocation;
    MKFeatureVisibility _pitchButtonVisibility;
    MKUserTrackingMode _userTrackingMode;
    MKUserLocation *_userLocation;

    CGSize _size; // that the map was fitted to
    MKMapPoint _center;
    double _scale;
    double _wantedScale; // of the last move, for the next size
    double _heading;
    double _pitch;
    // What to show once the view has a size.
    BOOL _hasPending;
    MKMapRect _pendingRect;
    MKPlatformEdgeInsets _pendingInsets;
    MKMapCamera *_pendingCamera;
    MKMapCameraZoomRange *_zoomRange;
    MKMapCameraBoundary *_boundary;

    NSMutableArray *_annotations;
    NSMapTable *_views; // of the annotations
    NSMutableArray *_unusedViews;
    NSMutableDictionary *_viewClasses;
    id<MKAnnotation> _selected; // retained
    BOOL _updateScheduled;

    NSMutableArray *_roadOverlays;
    NSMutableArray *_labelOverlays;
    NSMapTable *_renderers; // of the overlays
}
@end

@implementation DarlingMKMapState

- (instancetype)init
{
    if ((self = [super init]))
    {
        _configuration = [[MKStandardMapConfiguration alloc] init];
        _zoomEnabled = _scrollEnabled = _pitchEnabled = _rotateEnabled = _showsBuildings = YES;
        _userLocation = [[MKUserLocation alloc] init];
        // GUESS: the first region is the world. On macOS it depends on the user's country.
        _center = MKMapPointMake(MKMapSizeWorld.width / 2.0, MKMapSizeWorld.height / 2.0);
        _pendingRect = MKMapRectWorld;
        _hasPending = YES;
        _zoomRange = [[MKMapCameraZoomRange alloc] initWithMinCenterCoordinateDistance:MKMapCameraZoomDefault maxCenterCoordinateDistance:MKMapCameraZoomDefault];
        _annotations = [[NSMutableArray alloc] init];
        _views = [[NSMapTable alloc] initWithKeyOptions:NSPointerFunctionsStrongMemory | NSPointerFunctionsObjectPointerPersonality valueOptions:NSPointerFunctionsStrongMemory capacity:0];
        _unusedViews = [[NSMutableArray alloc] init];
        _viewClasses = [[NSMutableDictionary alloc] init];
        _roadOverlays = [[NSMutableArray alloc] init];
        _labelOverlays = [[NSMutableArray alloc] init];
        _renderers = [[NSMapTable alloc] initWithKeyOptions:NSPointerFunctionsStrongMemory | NSPointerFunctionsObjectPointerPersonality valueOptions:NSPointerFunctionsStrongMemory capacity:0];
    }
    return self;
}

- (void)dealloc
{
    objc_storeWeak(&_delegate, nil);
    [_configuration release];
    [_userLocation release];
    [_pendingCamera release];
    [_zoomRange release];
    [_boundary release];
    [_annotations release];
    [_views release];
    [_unusedViews release];
    [_selected release];
    [_viewClasses release];
    [_roadOverlays release];
    [_labelOverlays release];
    [_renderers release];
    [super dealloc];
}

@end

static char DarlingCoordinateContext;

// The world repeats to the east and the west. This is the copy of a place that is nearest to another place.
static double DarlingNearestX(double x, double reference)
{
    double world = MKMapSizeWorld.width;
    return x - round((x - reference) / world) * world;
}

static MKMapRect DarlingNearestRect(MKMapRect rect, double reference)
{
    double middle = MKMapRectGetMidX(rect);
    return MKMapRectOffset(rect, DarlingNearestX(middle, reference) - middle, 0.0);
}

static BOOL DarlingRectContains(MKMapRect rect, CLLocationCoordinate2D coordinate)
{
    MKMapPoint point = MKMapPointForCoordinate(coordinate);
    point.x = DarlingNearestX(point.x, MKMapRectGetMidX(rect));
    return CLLocationCoordinate2DIsValid(coordinate) && MKMapRectContainsPoint(rect, point);
}

@implementation MKMapView

- (instancetype)initWithFrame:(CGRect)frame
{
    if ((self = [super initWithFrame:frame]))
        [self _darlingSetUp];
    return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    if ((self = [super initWithCoder:coder]))
        [self _darlingSetUp];
    return self;
}

- (void)_darlingSetUp
{
    _state = [[DarlingMKMapState alloc] init];
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(_darlingRendererNeedsDisplay:) name:DarlingMKRendererNeedsDisplay object:nil];
#if MAPKIT_UIKIT
    self.clipsToBounds = YES;
#endif
    [self _darlingUseSize];
}

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    for (id<MKAnnotation> annotation in _state->_annotations)
        [self _darlingObserve:annotation add:NO];
    [_state release];
    _state = nil;
    [super dealloc];
}

// MARK: The view

#if MAPKIT_UIKIT
- (void)layoutSubviews
{
    [super layoutSubviews];
    [self _darlingUseSize];
}

- (void)_darlingRedraw
{
    [self setNeedsDisplay];
}
#else
- (BOOL)isFlipped
{
    return YES;
}

- (void)setFrameSize:(NSSize)size
{
    [super setFrameSize:size];
    [self _darlingUseSize];
}

- (void)_darlingRedraw
{
    [self setNeedsDisplay:YES];
}
#endif

- (void)_darlingRendererNeedsDisplay:(NSNotification *)notification
{
    MKOverlayRenderer *renderer = [notification object];
    if ([_state->_renderers objectForKey:renderer.overlay] == renderer)
        [self _darlingRedraw];
}

- (void)drawRect:(CGRect)dirtyRect
{
    [super drawRect:dirtyRect];
    if (![self _darlingIsReady])
        return;
#if MAPKIT_UIKIT
    CGContextRef context = UIGraphicsGetCurrentContext();
#else
    CGContextRef context = [[NSGraphicsContext currentContext] CGContext];
#endif
    MKMapRect visible = self.visibleMapRect;
    for (id<MKOverlay> overlay in self.overlays)
    {
        MKOverlayRenderer *renderer = [_state->_renderers objectForKey:overlay];
        if (renderer == nil)
            continue;
        // The copies of the world to the west and the east can be visible too.
        double nearest = DarlingNearestX(MKMapRectGetMidX(overlay.boundingMapRect), _state->_center.x) - MKMapRectGetMidX(overlay.boundingMapRect);
        for (int copy = -1; copy <= 1; copy++)
            [self _darlingDraw:renderer shift:nearest + copy * MKMapSizeWorld.width visible:visible inContext:context];
    }
}

- (void)_darlingDraw:(MKOverlayRenderer *)renderer shift:(double)shift visible:(MKMapRect)visible inContext:(CGContextRef)context
{
    CGSize size = self.bounds.size;
    double zoom = 1.0 / _state->_scale;
    MKMapRect rect = MKMapRectOffset(visible, -shift, 0.0);
    if (MKMapRectIntersectsRect(renderer.overlay.boundingMapRect, rect) && [renderer canDrawMapRect:rect zoomScale:zoom])
    {
        MKMapPoint origin = [renderer mapPointForPoint:CGPointZero];
        CGContextSaveGState(context);
        CGContextTranslateCTM(context, size.width / 2.0, size.height / 2.0);
        CGContextRotateCTM(context, -_state->_heading * M_PI / 180.0);
        CGContextScaleCTM(context, zoom, zoom);
        CGContextTranslateCTM(context, origin.x + shift - _state->_center.x, origin.y - _state->_center.y);
        CGContextSetAlpha(context, renderer.alpha);
        [renderer drawMapRect:rect zoomScale:zoom inContext:context];
        CGContextRestoreGState(context);
    }
}

- (id<MKMapViewDelegate>)delegate
{
    return objc_loadWeak(&_state->_delegate);
}

- (void)setDelegate:(id<MKMapViewDelegate>)delegate
{
    objc_storeWeak(&_state->_delegate, delegate);
}

// MARK: Configuration

- (MKMapConfiguration *)preferredConfiguration
{
    return _state->_configuration;
}

- (void)setPreferredConfiguration:(MKMapConfiguration *)configuration
{
    MKMapConfiguration *copy = configuration != nil ? [configuration copy] : [[MKStandardMapConfiguration alloc] init];
    [_state->_configuration release];
    _state->_configuration = copy;
}

- (MKMapType)mapType
{
    MKMapConfiguration *configuration = _state->_configuration;
    BOOL realistic = configuration.elevationStyle == MKMapElevationStyleRealistic;
    if ([configuration isKindOfClass:[MKImageryMapConfiguration class]])
        return realistic ? MKMapTypeSatelliteFlyover : MKMapTypeSatellite;
    if ([configuration isKindOfClass:[MKHybridMapConfiguration class]])
        return realistic ? MKMapTypeHybridFlyover : MKMapTypeHybrid;
    return ((MKStandardMapConfiguration *)configuration).emphasisStyle == MKStandardMapEmphasisStyleMuted ? MKMapTypeMutedStandard : MKMapTypeStandard;
}

// GUESS: traffic and the points of interest stay as they are.
- (void)setMapType:(MKMapType)mapType
{
    BOOL traffic = self.showsTraffic;
    MKPointOfInterestFilter *filter = [[self.pointOfInterestFilter retain] autorelease];
    MKMapElevationStyle elevation = mapType == MKMapTypeSatelliteFlyover || mapType == MKMapTypeHybridFlyover ? MKMapElevationStyleRealistic : MKMapElevationStyleFlat;
    MKMapConfiguration *configuration;
    if (mapType == MKMapTypeSatellite || mapType == MKMapTypeSatelliteFlyover)
        configuration = [[MKImageryMapConfiguration alloc] initWithElevationStyle:elevation];
    else if (mapType == MKMapTypeHybrid || mapType == MKMapTypeHybridFlyover)
        configuration = [[MKHybridMapConfiguration alloc] initWithElevationStyle:elevation];
    else
        configuration = [[MKStandardMapConfiguration alloc] initWithEmphasisStyle:mapType == MKMapTypeMutedStandard ? MKStandardMapEmphasisStyleMuted : MKStandardMapEmphasisStyleDefault];
    [_state->_configuration release];
    _state->_configuration = configuration;
    self.showsTraffic = traffic;
    self.pointOfInterestFilter = filter;
}

// Imagery has neither traffic nor points of interest.
- (BOOL)_darlingHasDetails
{
    return [_state->_configuration respondsToSelector:@selector(setShowsTraffic:)];
}

- (BOOL)showsTraffic
{
    return [self _darlingHasDetails] && ((MKStandardMapConfiguration *)_state->_configuration).showsTraffic;
}

- (void)setShowsTraffic:(BOOL)showsTraffic
{
    if ([self _darlingHasDetails])
        ((MKStandardMapConfiguration *)_state->_configuration).showsTraffic = showsTraffic;
}

- (MKPointOfInterestFilter *)pointOfInterestFilter
{
    return [self _darlingHasDetails] ? ((MKStandardMapConfiguration *)_state->_configuration).pointOfInterestFilter : nil;
}

- (void)setPointOfInterestFilter:(MKPointOfInterestFilter *)filter
{
    if ([self _darlingHasDetails])
        ((MKStandardMapConfiguration *)_state->_configuration).pointOfInterestFilter = filter;
}

- (BOOL)showsPointsOfInterest
{
    return ![self.pointOfInterestFilter isEqual:[MKPointOfInterestFilter filterExcludingAllCategories]];
}

- (void)setShowsPointsOfInterest:(BOOL)shows
{
    self.pointOfInterestFilter = shows ? nil : [MKPointOfInterestFilter filterExcludingAllCategories];
}

#define STORED(type, getter, setter, field) \
- (type)getter { return _state->field; } \
- (void)setter:(type)value { _state->field = value; }

STORED(BOOL, isZoomEnabled, setZoomEnabled, _zoomEnabled)
STORED(BOOL, isScrollEnabled, setScrollEnabled, _scrollEnabled)
STORED(BOOL, isPitchEnabled, setPitchEnabled, _pitchEnabled)
STORED(BOOL, isRotateEnabled, setRotateEnabled, _rotateEnabled)
STORED(BOOL, showsBuildings, setShowsBuildings, _showsBuildings)
STORED(BOOL, showsCompass, setShowsCompass, _showsCompass)
STORED(BOOL, showsScale, setShowsScale, _showsScale)
STORED(BOOL, showsZoomControls, setShowsZoomControls, _showsZoomControls)
STORED(BOOL, showsPitchControl, setShowsPitchControl, _showsPitchControl)
STORED(BOOL, showsUserTrackingButton, setShowsUserTrackingButton, _showsUserTrackingButton)
STORED(MKFeatureVisibility, pitchButtonVisibility, setPitchButtonVisibility, _pitchButtonVisibility)
STORED(BOOL, showsUserLocation, setShowsUserLocation, _showsUserLocation)
STORED(MKUserTrackingMode, userTrackingMode, setUserTrackingMode, _userTrackingMode)

- (void)setUserTrackingMode:(MKUserTrackingMode)mode animated:(BOOL)animated
{
    self.userTrackingMode = mode;
}

- (MKUserLocation *)userLocation
{
    return _state->_userLocation;
}

- (BOOL)isUserLocationVisible
{
    return NO;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
