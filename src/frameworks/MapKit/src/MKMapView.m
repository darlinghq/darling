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
#import "MKAnnotationDrawing.h"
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

#if !MAPKIT_UIKIT
// Darling's AppKit: which view gets the drags and the release after a press.
@interface NSWindow (DarlingMapKit)
- (void)_latchView:(NSView *)view forEvent:(NSEvent *)event;
@end
#endif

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
    // The mouse: the place that a drag holds on to, whether the button is down, whether the map has moved since,
    // whether nothing but a click has happened so far, and whether it follows another click.
    MKMapPoint _held;
    BOOL _isDragging, _hasMoved, _isClick, _isSecond;
    BOOL _clickWaits; // for a second one
    CGPoint _click;
    id _press; // the event, retained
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
    [_press release];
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
    [self _darlingDrawTitles];
}

// GUESS: the look of a title, and that an adaptive one always shows; macOS hides some of them if there is little room.
- (void)_darlingDrawTitles
{
    for (id<MKAnnotation> annotation in _state->_annotations)
    {
        MKMarkerAnnotationView *view = (MKMarkerAnnotationView *)[_state->_views objectForKey:annotation];
        if (![view isKindOfClass:[MKMarkerAnnotationView class]] || view.hidden || view.titleVisibility == MKFeatureVisibilityHidden)
            continue;
        NSString *title = [annotation respondsToSelector:@selector(title)] ? annotation.title : nil;
        if (title.length == 0)
            continue;
        NSDictionary *attributes = DarlingMKTextAttributes(11, [MKPlatformColor darkGrayColor]);
        CGSize size = [title sizeWithAttributes:attributes];
        CGRect frame = view.frame;
        [title drawInRect:CGRectMake(CGRectGetMidX(frame) - size.width / 2, CGRectGetMaxY(frame), size.width, size.height) withAttributes:attributes];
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

// MARK: What is visible

- (BOOL)_darlingHasSize
{
    CGSize size = self.bounds.size;
    return size.width > 0.0 && size.height > 0.0;
}

// Without a size, the map cannot be fitted to anything.
- (BOOL)_darlingIsReady
{
    return !_state->_hasPending && [self _darlingHasSize];
}

// Keeps what is to be shown until the view has a size. The region is the new one at once; on macOS 26.7.3 it stays the old
// one until then.
- (void)_darlingWaitWithRect:(MKMapRect)rect insets:(MKPlatformEdgeInsets)insets camera:(MKMapCamera *)camera
{
    camera = [camera copy];
    [_state->_pendingCamera release];
    _state->_pendingCamera = camera;
    _state->_pendingRect = rect;
    _state->_pendingInsets = insets;
    _state->_hasPending = YES;
}

- (void)_darlingUseSize
{
    CGSize size = self.bounds.size;
    if (_state == nil || ![self _darlingHasSize] || (!_state->_hasPending && CGSizeEqualToSize(size, _state->_size)))
        return;
    _state->_size = size;
    if (_state->_hasPending)
    {
        _state->_hasPending = NO;
        if (_state->_pendingCamera != nil)
            [self _darlingUseCamera:_state->_pendingCamera];
        else
            [self _darlingUseRect:_state->_pendingRect insets:_state->_pendingInsets];
        [_state->_pendingCamera release];
        _state->_pendingCamera = nil;
        _state->_wantedScale = _state->_scale;
    }
    else
    {
        _state->_scale = _state->_wantedScale;
        [self _darlingLimit];
    }
    [self _darlingPlaceViews];
    [self _darlingRedraw];
    [self _darlingScheduleUpdate];
}

- (double)_darlingMetersPerPointAt:(MKMapPoint)center
{
    return MKMetersPerMapPointAtLatitude(MKCoordinateForMapPoint(center).latitude);
}

// Moving the center keeps the distance of the camera, so the scale changes with the latitude.
- (void)_darlingUseCenter:(MKMapPoint)center
{
    _state->_scale *= [self _darlingMetersPerPointAt:_state->_center] / [self _darlingMetersPerPointAt:center];
    _state->_center = center;
}

// Puts the center and the scale within their limits.
// GUESS: a boundary across the antimeridian works like any other one; macOS 26.7.3 lets the center leave it.
- (void)_darlingLimit
{
    [self _darlingLimitKeepingScale:NO];
}

// While the mouse moves the map, a boundary stops the center and leaves the scale as it is.
- (void)_darlingLimitKeepingScale:(BOOL)keepsScale
{
    CGSize size = self.bounds.size;
    double world = MKMapSizeWorld.width;
    if (_state->_boundary != nil)
    {
        MKMapRect rect = DarlingNearestRect(_state->_boundary.mapRect, _state->_center.x);
        MKMapPoint center = MKMapPointMake(fmax(MKMapRectGetMinX(rect), fmin(MKMapRectGetMaxX(rect), _state->_center.x)),
                                           fmax(MKMapRectGetMinY(rect), fmin(MKMapRectGetMaxY(rect), _state->_center.y)));
        if (keepsScale)
            _state->_center = center;
        else
            [self _darlingUseCenter:center];
    }
    double perScale = size.height * [self _darlingMetersPerPointAt:_state->_center] * DarlingDistancePerHeight;
    double minimum = _state->_zoomRange.minCenterCoordinateDistance, maximum = _state->_zoomRange.maxCenterCoordinateDistance;
    if (minimum != MKMapCameraZoomDefault)
        _state->_scale = fmax(_state->_scale, minimum / perScale);
    if (maximum != MKMapCameraZoomDefault)
        _state->_scale = fmin(_state->_scale, maximum / perScale);
    // GUESS: a map that is turned can show more, because the rectangle around it is larger.
    // At most half of the world from side to side, and a camera that is no farther away than the world is wide.
    double largest = fmin(world / 2.0 / size.width, world / (size.height * DarlingDistancePerHeight));
    _state->_scale = fmax(DarlingMinimumScale, fmin(largest, _state->_scale));
    // GUESS: nothing beyond the northern and southern end of the world is shown.
    double half = fmin(size.height * _state->_scale, world) / 2.0;
    _state->_center.y = fmax(half, fmin(world - half, _state->_center.y));
    if (_state->_center.x < 0.0 || _state->_center.x > world)
        _state->_center.x -= floor(_state->_center.x / world) * world;
}

- (void)_darlingUseRect:(MKMapRect)rect insets:(MKPlatformEdgeInsets)insets
{
    CGSize size = self.bounds.size;
    double width = fmax(1.0, size.width - insets.left - insets.right), height = fmax(1.0, size.height - insets.top - insets.bottom);
    double scale = fmax(DarlingMinimumScale, fmin(DarlingMaximumRectScale, fmax(rect.size.width / width, rect.size.height / height)));
    _state->_scale = scale;
    _state->_center = MKMapPointMake(MKMapRectGetMidX(rect) + (insets.right - insets.left) / 2.0 * scale,
                                     MKMapRectGetMidY(rect) + (insets.bottom - insets.top) / 2.0 * scale);
    _state->_heading = _state->_pitch = 0.0;
    [self _darlingLimit];
}

// The region does not get larger with the pitch, as it does on macOS 26.7.3.
- (void)_darlingUseCamera:(MKMapCamera *)camera
{
    _state->_center = MKMapPointForCoordinate(camera.centerCoordinate);
    _state->_scale = camera.centerCoordinateDistance / (self.bounds.size.height * [self _darlingMetersPerPointAt:_state->_center] * DarlingDistancePerHeight);
    _state->_heading = camera.heading;
    _state->_pitch = camera.pitch;
    [self _darlingLimit];
}

// Everything that moves the map goes through here. The delegate hears nothing if the map stays where it is.
- (void)_darlingMoveAnimated:(BOOL)animated change:(void (^)(void))change
{
    [self _darlingMoveAnimated:animated begins:YES ends:YES change:change];
}

// Something that goes on for a while, such as a drag, begins with the first move and ends with the last one.
// Returns whether the map has moved.
- (BOOL)_darlingMoveAnimated:(BOOL)animated begins:(BOOL)begins ends:(BOOL)ends change:(void (^)(void))change
{
    MKMapPoint center = _state->_center;
    double scale = _state->_scale, heading = _state->_heading, pitch = _state->_pitch;
    change();
    _state->_wantedScale = _state->_scale;
    MKMapPoint newCenter = _state->_center;
    double newScale = _state->_scale, newHeading = _state->_heading, newPitch = _state->_pitch;
    double small = newScale * 1e-3;
    if (fabs(center.x - newCenter.x) < small && fabs(center.y - newCenter.y) < small && fabs(scale / newScale - 1.0) < 1e-6 && heading == newHeading && pitch == newPitch)
        return NO;

    id<MKMapViewDelegate> delegate = self.delegate;
    if (begins && [delegate respondsToSelector:@selector(mapView:regionWillChangeAnimated:)])
    {
        _state->_center = center;
        _state->_scale = scale;
        _state->_heading = heading;
        _state->_pitch = pitch;
        [delegate mapView:self regionWillChangeAnimated:animated];
        _state->_center = newCenter;
        _state->_scale = newScale;
        _state->_heading = newHeading;
        _state->_pitch = newPitch;
    }
    [self _darlingPlaceViews];
    [self _darlingRedraw];
    if ([delegate respondsToSelector:@selector(mapViewDidChangeVisibleRegion:)])
        [delegate mapViewDidChangeVisibleRegion:self];
    [self _darlingAddViewsAndFor:nil];
    if (ends && [delegate respondsToSelector:@selector(mapView:regionDidChangeAnimated:)])
        [delegate mapView:self regionDidChangeAnimated:animated];
    return YES;
}

- (MKMapRect)visibleMapRect
{
    CGSize size = self.bounds.size;
    double scale = _state->_scale, angle = _state->_heading * M_PI / 180.0;
    if (_state->_hasPending)
        return _state->_pendingRect;
    double width = (fabs(cos(angle)) * size.width + fabs(sin(angle)) * size.height) * scale;
    double height = (fabs(sin(angle)) * size.width + fabs(cos(angle)) * size.height) * scale;
    return MKMapRectMake(_state->_center.x - width / 2.0, _state->_center.y - height / 2.0, width, height);
}

// GUESS: a rectangle that is not made of numbers is ignored.
static BOOL DarlingIsFinite(MKMapRect rect)
{
    return isfinite(rect.origin.x) && isfinite(rect.origin.y) && isfinite(rect.size.width) && isfinite(rect.size.height);
}

- (void)setVisibleMapRect:(MKMapRect)mapRect
{
    [self setVisibleMapRect:mapRect animated:NO];
}

- (void)setVisibleMapRect:(MKMapRect)mapRect animated:(BOOL)animated
{
    [self setVisibleMapRect:mapRect edgePadding:(MKPlatformEdgeInsets){ 0 } animated:animated];
}

// Darling moves the map at once, also when it is asked to animate.
- (void)setVisibleMapRect:(MKMapRect)mapRect edgePadding:(MKPlatformEdgeInsets)insets animated:(BOOL)animated
{
    if (!DarlingIsFinite(mapRect))
        return;
    if (![self _darlingIsReady])
    {
        [self _darlingWaitWithRect:mapRect insets:insets camera:nil];
        return;
    }
    [self _darlingMoveAnimated:animated change:^{ [self _darlingUseRect:mapRect insets:insets]; }];
}

- (MKMapRect)mapRectThatFits:(MKMapRect)mapRect
{
    return [self mapRectThatFits:mapRect edgePadding:(MKPlatformEdgeInsets){ 0 }];
}

- (MKMapRect)mapRectThatFits:(MKMapRect)mapRect edgePadding:(MKPlatformEdgeInsets)insets
{
    if (![self _darlingIsReady] || !DarlingIsFinite(mapRect))
        return mapRect;
    MKMapPoint center = _state->_center;
    double scale = _state->_scale, heading = _state->_heading, pitch = _state->_pitch;
    [self _darlingUseRect:mapRect insets:insets];
    MKMapRect fitting = self.visibleMapRect;
    _state->_center = center;
    _state->_scale = scale;
    _state->_heading = heading;
    _state->_pitch = pitch;
    return fitting;
}

static void DarlingCheckRegion(MKCoordinateRegion region)
{
    MKCoordinateSpan span = region.span;
    if (!CLLocationCoordinate2DIsValid(region.center) || !(span.latitudeDelta >= 0.0 && span.latitudeDelta <= 180.0) || !(span.longitudeDelta >= 0.0 && span.longitudeDelta <= 360.0))
        [NSException raise:NSInvalidArgumentException format:@"MKMapView: no such region: center %g, %g, span %g, %g",
                           region.center.latitude, region.center.longitude, span.latitudeDelta, span.longitudeDelta];
}

- (MKCoordinateRegion)region
{
    return MKCoordinateRegionForMapRect(self.visibleMapRect);
}

- (void)setRegion:(MKCoordinateRegion)region
{
    [self setRegion:region animated:NO];
}

- (void)setRegion:(MKCoordinateRegion)region animated:(BOOL)animated
{
    DarlingCheckRegion(region);
    [self setVisibleMapRect:DarlingMKMapRectForRegion(region) animated:animated];
}

- (MKCoordinateRegion)regionThatFits:(MKCoordinateRegion)region
{
    return MKCoordinateRegionForMapRect([self mapRectThatFits:DarlingMKMapRectForRegion(region)]);
}

- (CLLocationCoordinate2D)centerCoordinate
{
    return _state->_pendingCamera != nil ? _state->_pendingCamera.centerCoordinate : self.region.center;
}

- (void)setCenterCoordinate:(CLLocationCoordinate2D)coordinate
{
    [self setCenterCoordinate:coordinate animated:NO];
}

- (void)setCenterCoordinate:(CLLocationCoordinate2D)coordinate animated:(BOOL)animated
{
    DarlingCheckRegion(MKCoordinateRegionMake(coordinate, MKCoordinateSpanMake(0.0, 0.0)));
    MKMapPoint center = MKMapPointForCoordinate(coordinate);
    if (![self _darlingIsReady])
    {
        MKMapCamera *camera = nil;
        if (_state->_pendingCamera != nil || !_state->_hasPending)
        {
            camera = self.camera;
            camera.centerCoordinate = coordinate;
        }
        MKMapRect rect = self.visibleMapRect;
        rect = MKMapRectMake(center.x - rect.size.width / 2.0, center.y - rect.size.height / 2.0, rect.size.width, rect.size.height);
        [self _darlingWaitWithRect:rect insets:(MKPlatformEdgeInsets){ 0 } camera:camera];
        return;
    }
    [self _darlingMoveAnimated:animated change:^{
        [self _darlingUseCenter:center];
        [self _darlingLimit];
    }];
}

- (MKMapCamera *)camera
{
    if (_state->_hasPending)
        return _state->_pendingCamera != nil ? [[_state->_pendingCamera copy] autorelease] : [MKMapCamera camera];
    // A view that has no size any more had one.
    double distance = _state->_scale * _state->_size.height * [self _darlingMetersPerPointAt:_state->_center] * DarlingDistancePerHeight;
    return [MKMapCamera cameraLookingAtCenterCoordinate:self.centerCoordinate fromDistance:distance pitch:_state->_pitch heading:_state->_heading];
}

- (void)setCamera:(MKMapCamera *)camera
{
    [self setCamera:camera animated:NO];
}

- (void)setCamera:(MKMapCamera *)camera animated:(BOOL)animated
{
    // GUESS: a camera that is not made of numbers is ignored.
    if (camera == nil || !CLLocationCoordinate2DIsValid(camera.centerCoordinate) || !isfinite(camera.centerCoordinateDistance) ||
        !isfinite(camera.heading) || !isfinite(camera.pitch))
        return;
    if (![self _darlingIsReady])
    {
        MKMapPoint center = MKMapPointForCoordinate(camera.centerCoordinate);
        MKMapRect rect = self.visibleMapRect;
        rect = MKMapRectMake(center.x - rect.size.width / 2.0, center.y - rect.size.height / 2.0, rect.size.width, rect.size.height);
        [self _darlingWaitWithRect:rect insets:(MKPlatformEdgeInsets){ 0 } camera:camera];
        return;
    }
    [self _darlingMoveAnimated:animated change:^{ [self _darlingUseCamera:camera]; }];
}

- (MKMapCameraZoomRange *)cameraZoomRange
{
    return _state->_zoomRange;
}

- (void)setCameraZoomRange:(MKMapCameraZoomRange *)range
{
    [self setCameraZoomRange:range animated:NO];
}

- (void)setCameraZoomRange:(MKMapCameraZoomRange *)range animated:(BOOL)animated
{
    MKMapCameraZoomRange *copy = range != nil ? [range copy] : [[MKMapCameraZoomRange alloc] initWithMinCenterCoordinateDistance:MKMapCameraZoomDefault maxCenterCoordinateDistance:MKMapCameraZoomDefault];
    [_state->_zoomRange release];
    _state->_zoomRange = copy;
    if ([self _darlingIsReady])
        [self _darlingMoveAnimated:animated change:^{ [self _darlingLimit]; }];
}

- (MKMapCameraBoundary *)cameraBoundary
{
    return _state->_boundary;
}

- (void)setCameraBoundary:(MKMapCameraBoundary *)boundary
{
    [self setCameraBoundary:boundary animated:NO];
}

- (void)setCameraBoundary:(MKMapCameraBoundary *)boundary animated:(BOOL)animated
{
    MKMapCameraBoundary *copy = [boundary copy];
    [_state->_boundary release];
    _state->_boundary = copy;
    if ([self _darlingIsReady])
        [self _darlingMoveAnimated:animated change:^{ [self _darlingLimit]; }];
}

// MARK: Points of the view

- (CGPoint)_darlingPointForMapPoint:(MKMapPoint)point
{
    CGRect bounds = self.bounds;
    double dx = point.x - _state->_center.x, dy = point.y - _state->_center.y, angle = -_state->_heading * M_PI / 180.0;
    return CGPointMake(CGRectGetMidX(bounds) + (dx * cos(angle) - dy * sin(angle)) / _state->_scale, CGRectGetMidY(bounds) + (dx * sin(angle) + dy * cos(angle)) / _state->_scale);
}

// The shorter way around the world.
- (CGPoint)_darlingPointForCoordinate:(CLLocationCoordinate2D)coordinate
{
    MKMapPoint point = MKMapPointForCoordinate(coordinate);
    point.x = DarlingNearestX(point.x, _state->_center.x);
    return [self _darlingPointForMapPoint:point];
}

- (MKMapPoint)_darlingMapPointForPoint:(CGPoint)point
{
    CGRect bounds = self.bounds;
    double x = (point.x - CGRectGetMidX(bounds)) * _state->_scale, y = (point.y - CGRectGetMidY(bounds)) * _state->_scale, angle = _state->_heading * M_PI / 180.0;
    return MKMapPointMake(_state->_center.x + x * cos(angle) - y * sin(angle), _state->_center.y + x * sin(angle) + y * cos(angle));
}

- (CGPoint)convertCoordinate:(CLLocationCoordinate2D)coordinate toPointToView:(MKPlatformView *)view
{
    if (![self _darlingIsReady])
        return CGPointZero;
    return [self convertPoint:[self _darlingPointForCoordinate:coordinate] toView:view];
}

- (CLLocationCoordinate2D)convertPoint:(CGPoint)point toCoordinateFromView:(MKPlatformView *)view
{
    if (![self _darlingIsReady])
        return kCLLocationCoordinate2DInvalid;
    return MKCoordinateForMapPoint([self _darlingMapPointForPoint:[self convertPoint:point fromView:view]]);
}

- (CGRect)convertRegion:(MKCoordinateRegion)region toRectToView:(MKPlatformView *)view
{
    if (![self _darlingIsReady])
        return CGRectZero;
    MKMapRect rect = DarlingNearestRect(DarlingMKMapRectForRegion(region), _state->_center.x);
    CGRect result = CGRectNull;
    for (int i = 0; i < 4; i++)
    {
        MKMapPoint corner = MKMapPointMake(i & 1 ? MKMapRectGetMaxX(rect) : MKMapRectGetMinX(rect), i & 2 ? MKMapRectGetMaxY(rect) : MKMapRectGetMinY(rect));
        CGPoint point = [self _darlingPointForMapPoint:corner];
        result = CGRectUnion(result, CGRectMake(point.x, point.y, 0.0, 0.0));
    }
    return [self convertRect:result toView:view];
}

- (MKCoordinateRegion)convertRect:(CGRect)rect toRegionFromView:(MKPlatformView *)view
{
    if (![self _darlingIsReady])
        return self.region;
    CGRect own = [self convertRect:rect fromView:view];
    MKMapRect result = MKMapRectNull;
    for (int i = 0; i < 4; i++)
    {
        MKMapPoint point = [self _darlingMapPointForPoint:CGPointMake(i & 1 ? CGRectGetMaxX(own) : CGRectGetMinX(own), i & 2 ? CGRectGetMaxY(own) : CGRectGetMinY(own))];
        result = MKMapRectUnion(result, MKMapRectMake(point.x, point.y, 0.0, 0.0));
    }
    return MKCoordinateRegionForMapRect(result);
}

// MARK: Annotations

- (NSArray *)annotations
{
    return [[_state->_annotations copy] autorelease];
}

- (CGRect)annotationVisibleRect
{
    return self.bounds;
}

- (void)_darlingObserve:(id<MKAnnotation>)annotation add:(BOOL)add
{
    if (![(id)annotation isKindOfClass:[NSObject class]])
        return;
    if (add)
    {
        [(NSObject *)annotation addObserver:self forKeyPath:@"coordinate" options:0 context:&DarlingCoordinateContext];
        if ([annotation respondsToSelector:@selector(title)])
            [(NSObject *)annotation addObserver:self forKeyPath:@"title" options:0 context:&DarlingCoordinateContext];
    }
    else
    {
        [(NSObject *)annotation removeObserver:self forKeyPath:@"coordinate" context:&DarlingCoordinateContext];
        if ([annotation respondsToSelector:@selector(title)])
            [(NSObject *)annotation removeObserver:self forKeyPath:@"title" context:&DarlingCoordinateContext];
    }
}

- (void)observeValueForKeyPath:(NSString *)path ofObject:(id)object change:(NSDictionary *)change context:(void *)context
{
    if (context != &DarlingCoordinateContext)
    {
        [super observeValueForKeyPath:path ofObject:object change:change context:context];
        return;
    }
    if ([path isEqualToString:@"title"])
    {
        [self performSelectorOnMainThread:@selector(_darlingRedraw) withObject:nil waitUntilDone:[NSThread isMainThread]];
        return;
    }
    if ([NSThread isMainThread])
        [self _darlingPlaceViews];
    else
        [self performSelectorOnMainThread:@selector(_darlingPlaceViews) withObject:nil waitUntilDone:NO];
    [self _darlingScheduleUpdate];
}

- (void)addAnnotation:(id<MKAnnotation>)annotation
{
    if (annotation == nil || [_state->_annotations indexOfObjectIdenticalTo:annotation] != NSNotFound)
        return;
    [_state->_annotations addObject:annotation];
    [self _darlingObserve:annotation add:YES];
    [self _darlingScheduleUpdate];
}

- (void)addAnnotations:(NSArray *)annotations
{
    for (id<MKAnnotation> annotation in [[annotations copy] autorelease])
        [self addAnnotation:annotation];
}

- (void)removeAnnotation:(id<MKAnnotation>)annotation
{
    NSUInteger index = annotation != nil ? [_state->_annotations indexOfObjectIdenticalTo:annotation] : NSNotFound;
    if (index == NSNotFound)
        return;
    [[(id)annotation retain] autorelease];
    [self _darlingObserve:annotation add:NO];
    [_state->_annotations removeObjectAtIndex:index];
    // The delegate can change the annotations here.
    [self deselectAnnotation:annotation animated:NO];
    MKAnnotationView *view = [_state->_views objectForKey:annotation];
    if (view != nil)
    {
#if !MAPKIT_UIKIT
        // The view may have got the press. The drag goes on without it, as on macOS 26.7.3.
        // Not earlier, because that would cut off the gesture recognizers in the view.
        if (_state->_isDragging && [self.window respondsToSelector:@selector(_latchView:forEvent:)])
            [self.window _latchView:self forEvent:_state->_press];
#endif
        [view removeFromSuperview];
        [self _darlingRedraw]; // Its title is outside of the view.
        if (view.reuseIdentifier != nil)
            [_state->_unusedViews addObject:view];
        if ([_state->_unusedViews count] > DarlingMaximumUnusedViews)
            [_state->_unusedViews removeObjectAtIndex:0];
        [_state->_views removeObjectForKey:annotation];
    }
}

- (void)removeAnnotations:(NSArray *)annotations
{
    for (id<MKAnnotation> annotation in [[annotations copy] autorelease])
        [self removeAnnotation:annotation];
}

- (NSSet *)annotationsInMapRect:(MKMapRect)mapRect
{
    NSMutableSet *result = [NSMutableSet set];
    for (id<MKAnnotation> annotation in _state->_annotations)
    {
        if (DarlingRectContains(mapRect, annotation.coordinate))
            [result addObject:annotation];
    }
    return result;
}

// GUESS: the space around the annotations, which is about that of macOS 26.7.3 for markers. An invalid coordinate is left
// out here; macOS shows a place that has nothing to do with it. GUESS: all places are taken from the copy of the world that is
// nearest to the first one.
- (void)showAnnotations:(NSArray *)annotations animated:(BOOL)animated
{
    MKMapRect rect = MKMapRectNull;
    double first = NAN;
    [self addAnnotations:annotations];
    for (id<MKAnnotation> annotation in annotations)
    {
        if (!CLLocationCoordinate2DIsValid(annotation.coordinate))
            continue;
        MKMapPoint point = MKMapPointForCoordinate(annotation.coordinate);
        if (isnan(first))
            first = point.x;
        point.x = DarlingNearestX(point.x, first);
        rect = MKMapRectUnion(rect, MKMapRectMake(point.x, point.y, 0.0, 0.0));
    }
    [self setVisibleMapRect:rect edgePadding:(MKPlatformEdgeInsets){ 70.0, 35.0, 35.0, 35.0 } animated:animated];
}

- (MKAnnotationView *)viewForAnnotation:(id<MKAnnotation>)annotation
{
    return annotation != nil ? [_state->_views objectForKey:annotation] : nil;
}

- (void)registerClass:(Class)viewClass forAnnotationViewWithReuseIdentifier:(NSString *)identifier
{
    if (viewClass != nil)
        [_state->_viewClasses setObject:viewClass forKey:identifier];
    else
        [_state->_viewClasses removeObjectForKey:identifier];
}

- (MKAnnotationView *)dequeueReusableAnnotationViewWithIdentifier:(NSString *)identifier
{
    for (MKAnnotationView *view in _state->_unusedViews)
    {
        if ([view.reuseIdentifier isEqual:identifier])
        {
            [[view retain] autorelease];
            [_state->_unusedViews removeObjectIdenticalTo:view];
            [view prepareForReuse];
            return view;
        }
    }
    return nil;
}

// GUESS: an identifier without a class raises.
- (MKAnnotationView *)dequeueReusableAnnotationViewWithIdentifier:(NSString *)identifier forAnnotation:(id<MKAnnotation>)annotation
{
    MKAnnotationView *view = [self dequeueReusableAnnotationViewWithIdentifier:identifier];
    if (view != nil)
    {
        view.annotation = annotation;
        return view;
    }
    Class viewClass = [_state->_viewClasses objectForKey:identifier];
    if (viewClass == nil && ([identifier isEqual:MKMapViewDefaultAnnotationViewReuseIdentifier] || [identifier isEqual:MKMapViewDefaultClusterAnnotationViewReuseIdentifier]))
        viewClass = [MKMarkerAnnotationView class];
    if (viewClass == nil)
        [NSException raise:NSInvalidArgumentException format:@"MKMapView: no class is registered for the identifier %@", identifier];
    return [[[viewClass alloc] initWithAnnotation:annotation reuseIdentifier:identifier] autorelease];
}

// Views are asked for when the program gets back to its run loop.
- (void)_darlingScheduleUpdate
{
    if (![NSThread isMainThread])
    {
        [self performSelectorOnMainThread:_cmd withObject:nil waitUntilDone:NO];
        return;
    }
    if (_state->_updateScheduled)
        return;
    _state->_updateScheduled = YES;
    [self performSelector:@selector(_darlingUpdate) withObject:nil afterDelay:0.0 inModes:@[NSRunLoopCommonModes]];
}

- (void)_darlingUpdate
{
    _state->_updateScheduled = NO;
    [self _darlingAddViewsAndFor:nil];
}

- (MKAnnotationView *)_darlingMakeViewForAnnotation:(id<MKAnnotation>)annotation
{
    id<MKMapViewDelegate> delegate = self.delegate;
    MKAnnotationView *view = nil;
    if ([delegate respondsToSelector:@selector(mapView:viewForAnnotation:)])
        view = [delegate mapView:self viewForAnnotation:annotation];
    if (view == nil)
        view = [self dequeueReusableAnnotationViewWithIdentifier:MKMapViewDefaultAnnotationViewReuseIdentifier forAnnotation:annotation];
    // The delegate may have removed the annotation, or this may have been called again meanwhile.
    if ([_state->_annotations indexOfObjectIdenticalTo:annotation] == NSNotFound || [_state->_views objectForKey:annotation] != nil)
        return nil;
    [_state->_views setObject:view forKey:annotation];
    [self _darlingPlaceView:view forAnnotation:annotation];
    [self addSubview:view];
    [self _darlingRedraw];
    // It was selected before the map had a size. GUESS: the delegate does not hear about that.
    if (annotation == _state->_selected)
        [view setSelected:YES animated:NO];
    return view;
}

// Only annotations in the visible part of the map get a view, and one that is selected. It stays when the map moves on.
- (void)_darlingAddViewsAndFor:(id<MKAnnotation>)selected
{
    if (![self _darlingIsReady])
        return;
    NSMutableArray *added = [NSMutableArray array];
    MKMapRect visible = self.visibleMapRect;
    for (id<MKAnnotation> annotation in self.annotations)
    {
        if ([_state->_views objectForKey:annotation] != nil || !(annotation == selected ? CLLocationCoordinate2DIsValid(annotation.coordinate) : DarlingRectContains(visible, annotation.coordinate)))
            continue;
        MKAnnotationView *view = [self _darlingMakeViewForAnnotation:annotation];
        if (view != nil)
            [added addObject:view];
    }
    id<MKMapViewDelegate> delegate = self.delegate;
    if ([added count] > 0 && [delegate respondsToSelector:@selector(mapView:didAddAnnotationViews:)])
        [delegate mapView:self didAddAnnotationViews:added];
}

// The middle of the view is at the coordinate, moved by its offset. The corner is on a whole point.
- (void)_darlingPlaceView:(MKAnnotationView *)view forAnnotation:(id<MKAnnotation>)annotation
{
    CGPoint point = [self _darlingPointForCoordinate:annotation.coordinate], offset = view.centerOffset;
    CGRect frame = view.frame;
    frame.origin = CGPointMake(floor(point.x + offset.x - frame.size.width / 2.0), floor(point.y + offset.y - frame.size.height / 2.0));
    // A subclass may set its offset whenever it gets a frame.
    if (!CGRectEqualToRect(frame, view.frame))
    {
        view.frame = frame;
        [self _darlingRedraw];
    }
}

- (void)_darlingPlaceAnnotationView:(MKAnnotationView *)view
{
    id<MKAnnotation> annotation = view.annotation;
    if (annotation != nil && [self _darlingIsReady] && [_state->_views objectForKey:annotation] == view && CLLocationCoordinate2DIsValid(annotation.coordinate))
        [self _darlingPlaceView:view forAnnotation:annotation];
}

- (void)_darlingPlaceViews
{
    if (_state == nil || ![self _darlingIsReady])
        return;
    for (id<MKAnnotation> annotation in _state->_annotations)
    {
        MKAnnotationView *view = [_state->_views objectForKey:annotation];
        if (view != nil && CLLocationCoordinate2DIsValid(annotation.coordinate))
            [self _darlingPlaceView:view forAnnotation:annotation];
    }
}

// MARK: Selection

- (NSArray *)selectedAnnotations
{
    return _state->_selected != nil ? @[_state->_selected] : @[];
}

// QUIRK: only the first of several annotations is selected.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_map_view_state.m.
- (void)setSelectedAnnotations:(NSArray *)annotations
{
    if ([annotations count] > 0)
        [self selectAnnotation:[annotations objectAtIndex:0] animated:NO];
    else
        [self deselectAnnotation:_state->_selected animated:NO];
}

// QUIRK: selecting an annotation that the map does not have deselects the current one.
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_map_view_state.m.
- (void)selectAnnotation:(id<MKAnnotation>)annotation animated:(BOOL)animated
{
    if (annotation == nil || annotation == _state->_selected)
        return;
    [[(id)annotation retain] autorelease];
    [self deselectAnnotation:_state->_selected animated:animated];
    [self _darlingAddViewsAndFor:annotation];
    // The delegate may have removed the annotation or selected one meanwhile. This call counts, as on macOS 26.7.3.
    // GUESS: the delegate does not hear that the other one is not selected any more. On macOS, its view stays selected.
    if (_state->_selected == annotation || [_state->_annotations indexOfObjectIdenticalTo:annotation] == NSNotFound)
        return;
    if (_state->_selected != nil)
    {
        [[_state->_views objectForKey:_state->_selected] setSelected:NO animated:animated];
        [(id)_state->_selected release];
        _state->_selected = nil;
    }
    _state->_selected = [(id)annotation retain];
    MKAnnotationView *view = [[[_state->_views objectForKey:annotation] retain] autorelease];
    [view setSelected:YES animated:animated];
    id<MKMapViewDelegate> delegate = self.delegate;
    if (view != nil && [delegate respondsToSelector:@selector(mapView:didSelectAnnotationView:)])
        [delegate mapView:self didSelectAnnotationView:view];
}

- (void)deselectAnnotation:(id<MKAnnotation>)annotation animated:(BOOL)animated
{
    if (annotation == nil || annotation != _state->_selected)
        return;
    [(id)annotation autorelease];
    _state->_selected = nil;
    MKAnnotationView *view = [[[_state->_views objectForKey:annotation] retain] autorelease];
    [view setSelected:NO animated:animated];
    id<MKMapViewDelegate> delegate = self.delegate;
    if (view != nil && [delegate respondsToSelector:@selector(mapView:didDeselectAnnotationView:)])
        [delegate mapView:self didDeselectAnnotationView:view];
}

// MARK: Mouse

#if !MAPKIT_UIKIT
// Tier 2 (black-box), macOS 26.7.3, tests/src/mapkit_map_view_mouse.m, for all of this part:
// QUIRK: a drag and a zoom keep the map points per point, not the distance of the camera.
// QUIRK: a click selects what is under its place when no second click can follow any more, not what was there before.
// QUIRK: a second press that becomes a drag moves nothing, and the first click counts.
// QUIRK: a wheel event that has no effect does not go on to the view around the map.
- (BOOL)acceptsFirstMouse:(NSEvent *)event
{
    return YES;
}

- (void)_darlingMovePlace:(MKMapPoint)place to:(CGPoint)point
{
    MKMapPoint there = [self _darlingMapPointForPoint:point];
    _state->_center.x += place.x - there.x;
    _state->_center.y += place.y - there.y;
    [self _darlingLimitKeepingScale:YES];
}

- (void)_darlingZoomToScale:(double)scale at:(CGPoint)point animated:(BOOL)animated
{
    [self _darlingMoveAnimated:animated change:^{
        MKMapPoint held = [self _darlingMapPointForPoint:point];
        _state->_scale = scale;
        [self _darlingLimitKeepingScale:YES];
        [self _darlingMovePlace:held to:point];
    }];
}

- (id<MKAnnotation>)_darlingAnnotationAt:(CGPoint)point
{
    NSView *view = [self hitTest:[self convertPoint:point toView:self.superview]];
    while (view != nil && view != self && ![view isKindOfClass:[MKAnnotationView class]])
        view = view.superview;
    if (![view isKindOfClass:[MKAnnotationView class]] || !((MKAnnotationView *)view).enabled)
        return nil;
    for (id<MKAnnotation> annotation in _state->_annotations)
        if ([_state->_views objectForKey:annotation] == view)
            return annotation;
    return nil;
}

- (void)_darlingFinishClick
{
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:_cmd object:nil];
    if (!_state->_clickWaits)
        return;
    _state->_clickWaits = NO;
    id<MKAnnotation> annotation = [self _darlingAnnotationAt:_state->_click];
    if (annotation != nil)
        [self selectAnnotation:annotation animated:YES];
    else
        [self deselectAnnotation:_state->_selected animated:YES];
}

- (void)_darlingEndDrag
{
    if (!_state->_hasMoved)
        return;
    _state->_hasMoved = NO;
    id<MKMapViewDelegate> delegate = self.delegate;
    if ([delegate respondsToSelector:@selector(mapView:regionDidChangeAnimated:)])
        [delegate mapView:self regionDidChangeAnimated:NO];
}

- (void)viewWillMoveToWindow:(NSWindow *)window
{
    if (_state != nil && window != self.window)
    {
        _state->_isDragging = NO;
        [self _darlingEndDrag];
    }
    [super viewWillMoveToWindow:window];
}

- (void)mouseDown:(NSEvent *)event
{
    // The button was let go somewhere else.
    [self _darlingEndDrag];
    // Every second click belongs to the one before.
    _state->_isSecond = event.clickCount > 0 && event.clickCount % 2 == 0;
    if (_state->_isSecond)
        [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(_darlingFinishClick) object:nil];
    else
        [self _darlingFinishClick]; // GUESS: a click somewhere else does not wait any longer.
    _state->_isDragging = [self _darlingIsReady];
    _state->_isClick = _state->_isDragging;
    if (!_state->_isDragging)
        return;
    _state->_held = [self _darlingMapPointForPoint:[self convertPoint:event.locationInWindow fromView:nil]];
    [_state->_press release];
    _state->_press = [event retain];
}

- (void)mouseDragged:(NSEvent *)event
{
    _state->_isClick = NO;
    if (_state->_isSecond)
        [self _darlingFinishClick];
    if (!_state->_isDragging || _state->_isSecond || !_state->_scrollEnabled || ![self _darlingIsReady])
        return;
    CGPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    if ([self _darlingMoveAnimated:NO begins:!_state->_hasMoved ends:NO change:^{ [self _darlingMovePlace:_state->_held to:point]; }])
        _state->_hasMoved = YES;
}

- (void)mouseUp:(NSEvent *)event
{
    BOOL isClick = _state->_isClick;
    _state->_isClick = _state->_isDragging = NO;
    [_state->_press release];
    _state->_press = nil;
    [self _darlingEndDrag];
    if (!isClick || ![self _darlingIsReady])
        return;
    CGPoint point = [self convertPoint:event.locationInWindow fromView:nil];
    if (!_state->_isSecond)
    {
        _state->_click = point;
        _state->_clickWaits = YES;
        [self performSelector:@selector(_darlingFinishClick) withObject:nil afterDelay:[NSEvent doubleClickInterval] inModes:@[NSRunLoopCommonModes]];
    }
    else if (_state->_zoomEnabled)
    {
        // Zooms in to the next scale that is a power of two.
        _state->_clickWaits = NO;
        [self _darlingZoomToScale:exp2(round(log2(_state->_scale) - 1.0)) at:point animated:YES];
    }
    else
        [self _darlingFinishClick];
}

// One line counts as two and more than five count as five.
// GUESS: what would turn the map inside out, a precise wheel by 1000 or more, does nothing.
- (void)scrollWheel:(NSEvent *)event
{
    double delta = event.scrollingDeltaY, change;
    if (event.hasPreciseScrollingDeltas)
        change = delta / 1000.0;
    else
        change = delta == 0.0 ? 0.0 : copysign(0.05 * fmax(2.0, fmin(5.0, fabs(delta))), delta);
    if (![self _darlingIsReady] || !_state->_zoomEnabled || change == 0.0 || change <= -1.0)
        return;
    [self _darlingZoomToScale:_state->_scale / (1.0 + change) at:[self convertPoint:event.locationInWindow fromView:nil] animated:NO];
}
#endif

// MARK: Overlays

- (NSMutableArray *)_darlingOverlaysInLevel:(MKOverlayLevel)level
{
    return level == MKOverlayLevelAboveLabels ? _state->_labelOverlays : _state->_roadOverlays;
}

- (NSArray *)overlays
{
    return [_state->_roadOverlays arrayByAddingObjectsFromArray:_state->_labelOverlays];
}

- (NSArray *)overlaysInLevel:(MKOverlayLevel)level
{
    return [[[self _darlingOverlaysInLevel:level] copy] autorelease];
}

- (MKOverlayRenderer *)rendererForOverlay:(id<MKOverlay>)overlay
{
    return overlay != nil ? [_state->_renderers objectForKey:overlay] : nil;
}

- (NSMutableArray *)_darlingLevelOfOverlay:(id<MKOverlay>)overlay
{
    if ([_state->_roadOverlays indexOfObjectIdenticalTo:overlay] != NSNotFound)
        return _state->_roadOverlays;
    return [_state->_labelOverlays indexOfObjectIdenticalTo:overlay] != NSNotFound ? _state->_labelOverlays : nil;
}

// An overlay that the map has already moves to the new place. GUESS: an index past the end is the end.
- (void)_darlingInsertOverlay:(id<MKOverlay>)overlay inLevel:(NSMutableArray *)level atIndex:(NSUInteger)index
{
    if (overlay == nil)
        return;
    NSMutableArray *old = [self _darlingLevelOfOverlay:overlay];
    [(id)overlay retain];
    if (old != nil)
    {
        NSUInteger oldIndex = [old indexOfObjectIdenticalTo:overlay];
        [old removeObjectAtIndex:oldIndex];
        if (old == level && oldIndex < index && index != NSNotFound)
            index--;
    }
    [level insertObject:overlay atIndex:MIN(index, [level count])];
    [(id)overlay release];
    [self _darlingRedraw];
    if (old != nil)
        return;
    id<MKMapViewDelegate> delegate = self.delegate;
    MKOverlayRenderer *renderer = [delegate respondsToSelector:@selector(mapView:rendererForOverlay:)] ? [delegate mapView:self rendererForOverlay:overlay] : nil;
    if (renderer == nil || [self _darlingLevelOfOverlay:overlay] == nil)
        return;
    [_state->_renderers setObject:renderer forKey:overlay];
    if ([delegate respondsToSelector:@selector(mapView:didAddOverlayRenderers:)])
        [delegate mapView:self didAddOverlayRenderers:@[renderer]];
}

- (void)addOverlay:(id<MKOverlay>)overlay
{
    [self addOverlay:overlay level:MKOverlayLevelAboveRoads];
}

- (void)addOverlay:(id<MKOverlay>)overlay level:(MKOverlayLevel)level
{
    [self _darlingInsertOverlay:overlay inLevel:[self _darlingOverlaysInLevel:level] atIndex:NSNotFound];
}

- (void)addOverlays:(NSArray *)overlays
{
    [self addOverlays:overlays level:MKOverlayLevelAboveRoads];
}

- (void)addOverlays:(NSArray *)overlays level:(MKOverlayLevel)level
{
    for (id<MKOverlay> overlay in [[overlays copy] autorelease])
        [self addOverlay:overlay level:level];
}

// The index counts the overlays of both levels.
- (void)insertOverlay:(id<MKOverlay>)overlay atIndex:(NSUInteger)index
{
    NSUInteger roads = [_state->_roadOverlays count];
    if (index <= roads)
        [self _darlingInsertOverlay:overlay inLevel:_state->_roadOverlays atIndex:index];
    else
        [self _darlingInsertOverlay:overlay inLevel:_state->_labelOverlays atIndex:index - roads];
}

- (void)insertOverlay:(id<MKOverlay>)overlay atIndex:(NSUInteger)index level:(MKOverlayLevel)level
{
    [self _darlingInsertOverlay:overlay inLevel:[self _darlingOverlaysInLevel:level] atIndex:index];
}

// GUESS: without the other overlay, the new one is added at the end of the lower level.
- (void)insertOverlay:(id<MKOverlay>)overlay aboveOverlay:(id<MKOverlay>)sibling
{
    NSMutableArray *level = [self _darlingLevelOfOverlay:sibling];
    [self _darlingInsertOverlay:overlay inLevel:level ?: _state->_roadOverlays atIndex:level != nil ? [level indexOfObjectIdenticalTo:sibling] + 1 : NSNotFound];
}

- (void)insertOverlay:(id<MKOverlay>)overlay belowOverlay:(id<MKOverlay>)sibling
{
    NSMutableArray *level = [self _darlingLevelOfOverlay:sibling];
    [self _darlingInsertOverlay:overlay inLevel:level ?: _state->_roadOverlays atIndex:level != nil ? [level indexOfObjectIdenticalTo:sibling] : NSNotFound];
}

// Each overlay takes the other one's level too.
- (void)exchangeOverlay:(id<MKOverlay>)overlay1 withOverlay:(id<MKOverlay>)overlay2
{
    NSMutableArray *level1 = [self _darlingLevelOfOverlay:overlay1], *level2 = [self _darlingLevelOfOverlay:overlay2];
    if (level1 == nil || level2 == nil)
        return;
    NSUInteger index1 = [level1 indexOfObjectIdenticalTo:overlay1], index2 = [level2 indexOfObjectIdenticalTo:overlay2];
    [[(id)overlay1 retain] autorelease];
    [level1 replaceObjectAtIndex:index1 withObject:overlay2];
    [level2 replaceObjectAtIndex:index2 withObject:overlay1];
    [self _darlingRedraw];
}

- (void)exchangeOverlayAtIndex:(NSUInteger)index1 withOverlayAtIndex:(NSUInteger)index2
{
    NSArray *overlays = self.overlays;
    [self exchangeOverlay:[overlays objectAtIndex:index1] withOverlay:[overlays objectAtIndex:index2]];
}

- (void)removeOverlay:(id<MKOverlay>)overlay
{
    NSMutableArray *level = [self _darlingLevelOfOverlay:overlay];
    if (level == nil)
        return;
    [_state->_renderers removeObjectForKey:overlay];
    [level removeObjectIdenticalTo:overlay];
    [self _darlingRedraw];
}

- (void)removeOverlays:(NSArray *)overlays
{
    for (id<MKOverlay> overlay in [[overlays copy] autorelease])
        [self removeOverlay:overlay];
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
