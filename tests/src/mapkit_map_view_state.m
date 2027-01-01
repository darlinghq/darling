// CFLAGS: -framework MapKit -framework CoreLocation -framework CoreGraphics -framework Foundation
/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

// A map view keeps its region, annotations, selection and overlays, and tells its delegate. No window is needed.
// Passes with the MapKit of macOS 26.7.3.
#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#if TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>
#define INSETS UIEdgeInsetsMake
// Without a window, UIKit's map view neither places nor selects the views.
#define PLACES_VIEWS 0
#else
#import <AppKit/AppKit.h>
#define INSETS NSEdgeInsetsMake
#define PLACES_VIEWS 1
#endif
#import <MapKit/MapKit.h>
#include <math.h>
#include <stdio.h>
#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int failures;
static NSMutableArray *calls;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define NEAR(a, b, tolerance) do { double a_ = (a), b_ = (b); if (!(fabs(a_ - b_) <= (tolerance))) { printf("FAIL line %d: %s is %.9g, not %.9g\n", __LINE__, #a, a_, b_); failures++; } } while (0)
#define CALLS(expected) called(__LINE__, expected)

static void called(int line, NSString *expected)
{
    NSString *all = [calls componentsJoinedByString:@" "];
    if (![all isEqual:expected])
    {
        printf("FAIL line %d: calls: %s\n", line, [all UTF8String]);
        failures++;
    }
    [calls removeAllObjects];
}

static void runFor(double seconds) { [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]]; }

@interface Delegate : NSObject <MKMapViewDelegate>
{
    BOOL _makesViews;
    void (^_onDeselect)(MKMapView *);
}
@property (nonatomic) BOOL makesViews;
// What to do once, when an annotation is deselected.
@property (nonatomic, copy) void (^onDeselect)(MKMapView *map);
@end

@implementation Delegate
@synthesize makesViews = _makesViews, onDeselect = _onDeselect;
- (void)mapView:(MKMapView *)map regionWillChangeAnimated:(BOOL)animated { [calls addObject:@"will"]; }
- (void)mapViewDidChangeVisibleRegion:(MKMapView *)map { if (![[calls lastObject] isEqual:@"visible"]) [calls addObject:@"visible"]; }
- (void)mapView:(MKMapView *)map regionDidChangeAnimated:(BOOL)animated { [calls addObject:@"did"]; }
- (MKAnnotationView *)mapView:(MKMapView *)map viewForAnnotation:(id<MKAnnotation>)annotation
{
    [calls addObject:@"view"];
    if (!self.makesViews)
        return nil;
    MKAnnotationView *view = [[[MKAnnotationView alloc] initWithAnnotation:annotation reuseIdentifier:@"own"] autorelease];
    view.frame = CGRectMake(0, 0, 20, 10);
    return view;
}
- (void)mapView:(MKMapView *)map didAddAnnotationViews:(NSArray *)views { [calls addObject:[NSString stringWithFormat:@"added %d", (int)[views count]]]; }
- (void)mapView:(MKMapView *)map didSelectAnnotationView:(MKAnnotationView *)view { [calls addObject:@"select"]; }
- (void)mapView:(MKMapView *)map didDeselectAnnotationView:(MKAnnotationView *)view 
{
    [calls addObject:@"deselect"];
    void (^action)(MKMapView *) = [[self.onDeselect retain] autorelease];
    self.onDeselect = nil;
    if (action != nil)
        action(map);
}
- (MKOverlayRenderer *)mapView:(MKMapView *)map rendererForOverlay:(id<MKOverlay>)overlay
{
    [calls addObject:@"renderer"];
    return [[[MKPolylineRenderer alloc] initWithPolyline:(MKPolyline *)overlay] autorelease];
}
- (void)mapView:(MKMapView *)map didAddOverlayRenderers:(NSArray *)renderers { [calls addObject:[NSString stringWithFormat:@"renderers %d", (int)[renderers count]]]; }
@end

static CLLocationCoordinate2D at(double latitude, double longitude) { return CLLocationCoordinate2DMake(latitude, longitude); }
static MKCoordinateRegion region(double latitude, double longitude, double high, double wide) { return MKCoordinateRegionMake(at(latitude, longitude), MKCoordinateSpanMake(high, wide)); }
static MKPointAnnotation *point(double latitude, double longitude)
{
    MKPointAnnotation *annotation = [[[MKPointAnnotation alloc] init] autorelease];
    annotation.coordinate = at(latitude, longitude);
    return annotation;
}

static void isRegion(int line, MKCoordinateRegion r, double latitude, double longitude, double high, double wide)
{
    if (fabs(r.center.latitude - latitude) > 1e-3 || fabs(r.center.longitude - longitude) > 1e-3 || fabs(r.span.latitudeDelta / high - 1) > 2e-3 || fabs(r.span.longitudeDelta / wide - 1) > 2e-3)
    {
        printf("FAIL line %d: %.5f, %.5f, %.5f x %.5f\n", line, r.center.latitude, r.center.longitude, r.span.latitudeDelta, r.span.longitudeDelta);
        failures++;
    }
}
#define REGION(...) isRegion(__LINE__, __VA_ARGS__)

static void defaults(MKMapView *map)
{
    CHECK(map.zoomEnabled && map.scrollEnabled && map.pitchEnabled && map.rotateEnabled);
    CHECK(!map.showsCompass && !map.showsScale && !map.showsZoomControls && !map.showsPitchControl && !map.showsUserLocation);
    CHECK(map.showsBuildings && map.showsPointsOfInterest && !map.showsTraffic && map.pointOfInterestFilter == nil && map.mapType == MKMapTypeStandard);
    CHECK([map.preferredConfiguration isKindOfClass:[MKStandardMapConfiguration class]]);
    CHECK(map.cameraZoomRange.minCenterCoordinateDistance == MKMapCameraZoomDefault && map.userLocation != nil);
    CHECK([map.annotations count] == 0 && [map.overlays count] == 0 && [map.selectedAnnotations count] == 0);
}

static void regions(MKMapView *map)
{
    MKCoordinateRegion a = region(10, 20, 2, 2);
    [calls removeAllObjects];
    map.region = a;
    CALLS(@"will visible did");
    REGION(map.region, 10, 20, 2, 2.70794);
    REGION([map regionThatFits:a], 10, 20, 2, 2.70794);
    NEAR(map.camera.centerCoordinateDistance, 412808.5, 200);
    map.region = map.region;
    CALLS(@"");
    map.region = region(60, -30, 1, 8);
    REGION(map.region, 60, -30, 3.00068, 8);
    NEAR(map.camera.centerCoordinateDistance, 623638.8, 700);
    map.region = region(0, 0, 180, 360);
    REGION(map.region, 0, 0, 93.11772, 140.625);
    map.region = region(10, 20, 1e-7, 1e-7);
    NEAR(map.visibleMapRect.size.height, 150, .5);

    int raised = 0;
    @try { map.region = region(100, 20, 1, 1); } @catch (NSException *e) { raised += [e.name isEqual:NSInvalidArgumentException]; }
    @try { map.region = region(10, 20, -1, 1); } @catch (NSException *e) { raised += [e.name isEqual:NSInvalidArgumentException]; }
    CHECK(raised == 2);

    map.region = a;
    [calls removeAllObjects];
    map.centerCoordinate = at(11, 21);
    CALLS(@"will visible did");
    REGION(map.region, 11, 21, 1.99988, 2.71654);

    map.camera = [MKMapCamera cameraLookingAtCenterCoordinate:at(10, 20) fromDistance:50000 pitch:0 heading:0];
    REGION(map.region, 10, 20, .24225, .32799);
    NEAR(map.camera.centerCoordinateDistance, 50000, .1);
    map.camera = [MKMapCamera cameraLookingAtCenterCoordinate:at(10, 20) fromDistance:5000 pitch:30 heading:90];
    CHECK(fabs(map.camera.pitch - 30) < .01 && fabs(map.camera.heading - 90) < .01);

    map.visibleMapRect = MKMapRectMake(1e8, 1e8, 1e6, 1e6);
    NEAR(map.visibleMapRect.origin.x, 99833333, 10);
    NEAR(map.visibleMapRect.size.width, 1333333, 10);
    CHECK(map.camera.pitch == 0);
    [map setVisibleMapRect:MKMapRectMake(1e8, 1e8, 1e6, 1e6) edgePadding:INSETS(10, 20, 30, 40) animated:NO];
    NEAR(map.visibleMapRect.origin.x, 99769231, 10);
    NEAR(map.visibleMapRect.origin.y, 99961538, 10);
    NEAR(map.visibleMapRect.size.height, 1153846, 10);

    map.region = a;
    CGPoint p = [map convertCoordinate:at(10.5, 20.5) toPointToView:map];
    NEAR(p.x, 273.86, .05);
    NEAR(p.y, 74.94, .05);
    NEAR([map convertPoint:CGPointZero toCoordinateFromView:map].longitude, 18.6460, 1e-3);
    CGRect r = [map convertRegion:a toRectToView:map];
    NEAR(r.origin.x, 52.3, .1);
    NEAR(r.size.width, 295.4, .1);
    NEAR(r.size.height, 300, .1);

    map.cameraZoomRange = [[[MKMapCameraZoomRange alloc] initWithMinCenterCoordinateDistance:10000 maxCenterCoordinateDistance:20000] autorelease];
    NEAR(map.camera.centerCoordinateDistance, 20000, 1);
    map.cameraZoomRange = nil;
    CHECK(map.cameraZoomRange != nil);
    map.region = a;
    map.cameraBoundary = [[[MKMapCameraBoundary alloc] initWithCoordinateRegion:region(30, 40, 1, 1)] autorelease];
    NEAR(map.centerCoordinate.latitude, 29.4987, 2e-3);
    NEAR(map.centerCoordinate.longitude, 39.5, 1e-3);
    map.cameraBoundary = nil;
    map.region = a;
}

static void annotations(MKMapView *map, Delegate *delegate)
{
    MKPointAnnotation *one = point(10, 20), *two = point(10.5, 20.5), *far = point(-40, 100);
    runFor(.3);
    [calls removeAllObjects];
    [map addAnnotation:one];
    CHECK([map.annotations count] == 1 && [map viewForAnnotation:one] == nil);
    CALLS(@"");
    runFor(.5);
    CALLS(@"view added 1");
    CHECK([[map viewForAnnotation:one] isKindOfClass:[MKMarkerAnnotationView class]]);
    CHECK([[map viewForAnnotation:one].reuseIdentifier isEqual:MKMapViewDefaultAnnotationViewReuseIdentifier]);
    [map addAnnotation:one];
    CHECK([map.annotations count] == 1);

    delegate.makesViews = YES;
    [map addAnnotations:@[two, far]];
    runFor(.5);
    CALLS(@"view added 1");
    MKAnnotationView *view = [map viewForAnnotation:two];
    CHECK(view != nil && [map viewForAnnotation:far] == nil && [[map annotationsInMapRect:map.visibleMapRect] count] == 2);
    CGPoint center = [view.superview convertPoint:CGPointMake(CGRectGetMidX(view.frame), CGRectGetMidY(view.frame)) toView:map];
    if (PLACES_VIEWS)
    {
        NEAR(center.x, 273.4, 1);
        NEAR(center.y, 74.4, 1);
    }

    [map selectAnnotation:two animated:NO];
    CHECK(map.selectedAnnotations.firstObject == two && (view.selected || !PLACES_VIEWS));
    CALLS(@"select");
    [map selectAnnotation:one animated:NO];
    CHECK([map.selectedAnnotations isEqual:@[one]] && !view.selected);
    CALLS(@"deselect select");
    [map selectAnnotation:one animated:NO];
    CALLS(@"");
    // Quirks: a stranger deselects, and only one of two is selected.
    [map selectAnnotation:point(1, 1) animated:NO];
    CHECK([map.selectedAnnotations count] == 0);
    CALLS(@"deselect");
    map.selectedAnnotations = @[one, two];
    CHECK([map.selectedAnnotations count] == 1);
    map.selectedAnnotations = @[];
    CHECK([map.selectedAnnotations count] == 0);
    CALLS(@"select deselect");

    [map selectAnnotation:one animated:NO];
    [calls removeAllObjects];
    [map removeAnnotation:one];
    CHECK([map.annotations count] == 2 && [map.selectedAnnotations count] == 0 && [map viewForAnnotation:one] == nil);
    CALLS(@"deselect");
    CHECK([map dequeueReusableAnnotationViewWithIdentifier:@"own"] == nil);
    [map removeAnnotation:two];
    CHECK([map dequeueReusableAnnotationViewWithIdentifier:@"own"] == view && [map dequeueReusableAnnotationViewWithIdentifier:@"own"] == nil);
    [map registerClass:[MKPinAnnotationView class] forAnnotationViewWithReuseIdentifier:@"pin"];
    MKAnnotationView *pin = [map dequeueReusableAnnotationViewWithIdentifier:@"pin" forAnnotation:far];
    CHECK([pin isKindOfClass:[MKPinAnnotationView class]] && pin.annotation == far);

    // Moving an annotation moves its view.
    [map addAnnotation:two];
    runFor(.5);
    two.coordinate = at(10, 20);
    runFor(.5);
    view = [map viewForAnnotation:two];
    center = [view.superview convertPoint:CGPointMake(CGRectGetMidX(view.frame), CGRectGetMidY(view.frame)) toView:map];
    if (PLACES_VIEWS)
    {
        NEAR(center.x, 200, 1.5);
        NEAR(center.y, 150, 1.5);
    }
    [map removeAnnotations:map.annotations];
    CHECK([map.annotations count] == 0);

    [calls removeAllObjects];
    [map showAnnotations:@[point(0, 0), point(5, 5)] animated:NO];
    CALLS(@"will visible view view added 2 did");
    MKCoordinateRegion shown = map.region;
    CHECK(shown.span.latitudeDelta > 5.5 && shown.span.latitudeDelta < 10 && fabs(shown.center.longitude - 2.5) < .01);
    [map removeAnnotations:map.annotations];
}

static NSString *titles(MKMapView *map) { return [[map.overlays valueForKey:@"title"] componentsJoinedByString:@""]; }

static void overlays(MKMapView *map)
{
    CLLocationCoordinate2D ends[] = { {10, 20}, {10.5, 20.5} };
    MKPolyline *line[4];
    for (int i = 0; i < 4; i++)
    {
        line[i] = [MKPolyline polylineWithCoordinates:ends count:2];
        line[i].title = [NSString stringWithFormat:@"%d", i];
    }
    [calls removeAllObjects];
    [map addOverlay:line[0]];
    CALLS(@"renderer renderers 1");
    CHECK([[map overlaysInLevel:MKOverlayLevelAboveRoads] count] == 1 && [map rendererForOverlay:line[0]] != nil);
    [map addOverlay:line[1] level:MKOverlayLevelAboveLabels];
    [map addOverlay:line[2] level:MKOverlayLevelAboveRoads];
    CHECK([titles(map) isEqual:@"021"]);
    [map insertOverlay:line[3] atIndex:0];
    CHECK([titles(map) isEqual:@"3021"] && [[map overlaysInLevel:MKOverlayLevelAboveLabels] count] == 1);
    [map removeOverlay:line[3]];
    [map insertOverlay:line[3] belowOverlay:line[2]];
    CHECK([titles(map) isEqual:@"0321"]);
    [map insertOverlay:line[3] aboveOverlay:line[1]];
    CHECK([titles(map) isEqual:@"0213"]);
    [map exchangeOverlay:line[0] withOverlay:line[1]];
    CHECK([titles(map) isEqual:@"1203"] && [[map overlaysInLevel:MKOverlayLevelAboveRoads] count] == 2);
    [map removeOverlays:map.overlays];
    CHECK([map.overlays count] == 0);
}

static void configurations(MKMapView *map)
{
    map.mapType = MKMapTypeHybrid;
    CHECK([map.preferredConfiguration isKindOfClass:[MKHybridMapConfiguration class]]);
    map.preferredConfiguration = [[[MKImageryMapConfiguration alloc] initWithElevationStyle:MKMapElevationStyleFlat] autorelease];
    CHECK(map.mapType == MKMapTypeSatellite);
    map.preferredConfiguration = [[[MKStandardMapConfiguration alloc] initWithElevationStyle:MKMapElevationStyleFlat] autorelease];
    CHECK(map.mapType == MKMapTypeStandard && !map.showsTraffic);
    map.showsTraffic = YES;
    CHECK(((MKStandardMapConfiguration *)map.preferredConfiguration).showsTraffic);
}

#if PLACES_VIEWS
static MKMapView *mapWithSize(CGFloat width, CGFloat height) { return [[[MKMapView alloc] initWithFrame:CGRectMake(0, 0, width, height)] autorelease]; }

static BOOL raises(MKMapView *map, MKCoordinateRegion r)
{
    @try { map.region = r; } @catch (NSException *exception) { return [[exception name] isEqual:NSInvalidArgumentException]; }
    return NO;
}

static void sizes(void)
{
    // At most half of the world from side to side, and a camera no farther away than the world is wide.
    MKMapView *wide = mapWithSize(1400, 300), *high = mapWithSize(300, 1200);
    wide.visibleMapRect = high.visibleMapRect = MKMapRectWorld;
    NEAR(wide.visibleMapRect.size.width, 134217728, 1000);
    NEAR(high.visibleMapRect.size.height, 143854127, 1000);
    CHECK(!raises(wide, wide.region));
    MKMapView *map = mapWithSize(400, 300);
    CHECK(!raises(map, region(0, 0, 179, 10)) && raises(map, region(0, 0, 181, 10)) && !raises(map, region(0, 0, 10, 359)) && raises(map, region(0, 0, 10, 361)));

    // Another height keeps the scale, but not beyond the limits.
    map.region = region(10, 20, 2, 2);
    [map setFrameSize:NSMakeSize(400, 600)];
    [map layoutSubtreeIfNeeded];
    REGION(map.region, 10, 20, 3.9994, 2.70794);
    [map setFrameSize:NSMakeSize(400, 300)];
    [map layoutSubtreeIfNeeded];
    map.cameraZoomRange = [[[MKMapCameraZoomRange alloc] initWithMinCenterCoordinateDistance:MKMapCameraZoomDefault maxCenterCoordinateDistance:20000] autorelease];
    [map setFrameSize:NSMakeSize(400, 600)];
    [map layoutSubtreeIfNeeded];
    NEAR(map.camera.centerCoordinateDistance, 20000, 20);
    map.cameraZoomRange = nil;

    // Without a height, the map waits.
    [map setFrameSize:NSMakeSize(400, 0)];
    [map layoutSubtreeIfNeeded];
    map.region = region(30, 40, 2, 2);
    [map setFrameSize:NSMakeSize(400, 300)];
    [map layoutSubtreeIfNeeded];
    REGION(map.region, 30, 40, 2, 3.0793);

    // Annotations get their views when the map gets a size.
    MKMapView *later = mapWithSize(0, 0);
    MKPointAnnotation *place = point(10, 20);
    later.region = region(10, 20, 2, 2);
    [later addAnnotation:place];
    runFor(0.2);
    CHECK([later viewForAnnotation:place] == nil);
    [later setFrameSize:NSMakeSize(400, 300)];
    [later layoutSubtreeIfNeeded];
    runFor(0.5);
    CHECK([later viewForAnnotation:place] != nil);
}

static void antimeridian(void)
{
    MKMapView *map = mapWithSize(400, 300);
    MKPointAnnotation *across = point(0, -179);
    map.region = region(0, 179, 4, 4);
    [map addAnnotation:across];
    runFor(0.5);
    CHECK([map viewForAnnotation:across] != nil && [[map annotationsInMapRect:map.visibleMapRect] containsObject:across]);
    NEAR([map convertCoordinate:across.coordinate toPointToView:map].x, 350, 1);
    CGRect rect = [map convertRegion:region(0, 180, 2, 2) toRectToView:map];
    CHECK(fabs(CGRectGetMinX(rect) - 200) < 1 && fabs(CGRectGetMinY(rect) - 75) < 1 && fabs(CGRectGetWidth(rect) - 150) < 1);
}

// The delegate changes the map while it is told about a change.
static void changesInDelegate(void)
{
    MKMapView *map = mapWithSize(400, 300);
    Delegate *delegate = [[[Delegate alloc] init] autorelease];
    MKPointAnnotation *a = point(10, 20), *b = point(10.2, 20), *c = point(9.8, 20), *far = point(50, 100);
    map.delegate = delegate;
    map.region = region(10, 20, 2, 2);
    [map addAnnotations:@[a, b, c, far]];
    runFor(0.4);
    CHECK([map viewForAnnotation:far] == nil);

    [map selectAnnotation:a animated:NO];
    delegate.onDeselect = ^(MKMapView *m) { [m removeAnnotation:a]; };
    [map removeAnnotation:a];
    CHECK([map.annotations count] == 3 && [map.selectedAnnotations count] == 0);

    [map selectAnnotation:b animated:NO];
    delegate.onDeselect = ^(MKMapView *m) { [m selectAnnotation:c animated:NO]; };
    [map selectAnnotation:far animated:NO];
    CHECK([map.selectedAnnotations isEqual:@[far]]);
    // An annotation that is selected gets a view, wherever it is.
    runFor(0.5);
    CHECK([map viewForAnnotation:far] != nil && [map viewForAnnotation:far].selected);
    map.delegate = nil;
}

static int freedMaps;
@interface CountedMap : MKMapView
@end
@implementation CountedMap
- (void)dealloc
{
    freedMaps++;
    [super dealloc];
}
@end

// A view that anchors its bottom, whenever it gets a frame.
@interface BottomView : MKAnnotationView
@end
@implementation BottomView
- (void)setFrame:(CGRect)frame
{
    [super setFrame:frame];
    self.centerOffset = CGPointMake(0, -frame.size.height / 2);
}
@end

static void turned(void)
{
    MKMapView *map = mapWithSize(400, 300);
    map.camera = [MKMapCamera cameraLookingAtCenterCoordinate:at(10, 20) fromDistance:400000 pitch:0 heading:90];
    // East is up.
    CGPoint east = [map convertCoordinate:at(10, 20.5) toPointToView:map];
    CHECK(fabs(east.x - 200) < 1 && east.y < 100);
    NEAR([map convertPoint:east toCoordinateFromView:map].longitude, 20.5, 1e-3);

    [map registerClass:[BottomView class] forAnnotationViewWithReuseIdentifier:MKMapViewDefaultAnnotationViewReuseIdentifier];
    MKPointAnnotation *place = point(10, 20);
    [map addAnnotation:place];
    runFor(0.3);
    MKAnnotationView *view = [map viewForAnnotation:place];
    CHECK([view isKindOfClass:[BottomView class]]);
    view.frame = CGRectMake(0, 0, 20, 10);
    map.centerCoordinate = at(10.01, 20);
    map.centerCoordinate = at(10, 20);
    NEAR(CGRectGetMaxY(view.frame), 150, 1.5);
}

static void releasedMap(void)
{
    MKPointAnnotation *place = [point(10, 20) retain];
    @autoreleasepool {
        MKMapView *map = [[CountedMap alloc] initWithFrame:CGRectMake(0, 0, 400, 300)];
        [map addAnnotation:place];
        [map selectAnnotation:place animated:NO];
        runFor(0.3);
        [map release];
    }
    runFor(0.3);
    CHECK(freedMaps == 1);
    place.coordinate = at(11, 21);
    [place release];
}
#endif

int main(void)
{
    @autoreleasepool {
        calls = [[NSMutableArray alloc] init];
        MKMapView *map = [[[MKMapView alloc] initWithFrame:CGRectMake(0, 0, 400, 300)] autorelease];
        Delegate *delegate = [[[Delegate alloc] init] autorelease];
        map.delegate = delegate;
        CHECK(map.delegate == delegate);
        defaults(map);
        regions(map);
        annotations(map, delegate);
        overlays(map);
        configurations(map);
#if PLACES_VIEWS
        sizes();
        antimeridian();
        changesInDelegate();
        turned();
        releasedMap();
#endif

        // A region that is set before the view has a size is used once it has one.
        MKMapView *later = [[[MKMapView alloc] initWithFrame:CGRectZero] autorelease];
        later.region = region(10, 20, 2, 2);
        later.frame = CGRectMake(0, 0, 400, 300);
#if TARGET_OS_MACCATALYST
        [later layoutIfNeeded];
#else
        [later layoutSubtreeIfNeeded];
#endif
        REGION(later.region, 10, 20, 2, 2.70794);
        map.delegate = nil;
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
