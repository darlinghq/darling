// CFLAGS: -DDARLING=1 -framework MapKit -framework AppKit -framework CoreLocation -framework CoreGraphics -framework Foundation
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

// What the mouse does to a map view: a click selects an annotation, a drag moves the map, and a double click and the
// wheel zoom around the mouse. Needs a display. macOS 26.7.3 agrees with every check.

#import <AppKit/AppKit.h>
#import <MapKit/MapKit.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define CHECK_NEAR(value, expected, by) do { double v_ = (value), e_ = (expected); if (!(fabs(v_ - e_) <= (by))) { \
    printf("FAIL line %d: %s is %g, not %g\n", __LINE__, #value, v_, e_); failures++; } } while (0)

@interface Delegate : NSObject <MKMapViewDelegate>
{
@public
    MKMapView *_removesFrom; // an annotation while the map moves
    int _will, _did, _animated, _selected, _deselected, _recognized;
}
- (void)recognized:(id)sender;
@end

@implementation Delegate
- (void)recognized:(id)sender
{
    _recognized++;
}
- (void)mapView:(MKMapView *)mapView regionWillChangeAnimated:(BOOL)animated
{
    _will++;
    _animated += animated;
}
- (void)mapViewDidChangeVisibleRegion:(MKMapView *)mapView
{
    [_removesFrom removeAnnotations:_removesFrom.annotations];
}
- (void)mapView:(MKMapView *)mapView regionDidChangeAnimated:(BOOL)animated
{
    _did++;
}
- (void)mapView:(MKMapView *)mapView didSelectAnnotationView:(MKAnnotationView *)view
{
    _selected++;
}
- (void)mapView:(MKMapView *)mapView didDeselectAnnotationView:(MKAnnotationView *)view
{
    _deselected++;
}
- (MKAnnotationView *)mapView:(MKMapView *)mapView viewForAnnotation:(id<MKAnnotation>)annotation
{
    MKAnnotationView *view = [[[MKMarkerAnnotationView alloc] initWithAnnotation:annotation reuseIdentifier:nil] autorelease];
    view.enabled = ![annotation.title isEqualToString:@"off"];
    return view;
}
@end

static NSWindow *window;
static MKMapView *map;
static Delegate *delegate;

static void run(double seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
    NSEvent *event;
    while ((event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:nil inMode:NSDefaultRunLoopMode dequeue:YES]) != nil)
        [NSApp sendEvent:event];
}

static void mouse(NSEventType type, double x, double y, int clicks)
{
    static int number;
    [NSApp postEvent:[NSEvent mouseEventWithType:type location:[map convertPoint:NSMakePoint(x, y) toView:nil] modifierFlags:0
                                       timestamp:[NSProcessInfo processInfo].systemUptime windowNumber:window.windowNumber
                                         context:nil eventNumber:++number clickCount:clicks pressure:type == NSEventTypeLeftMouseUp ? 0 : 1]
             atStart:NO];
    run(0.04);
}

static void click(double x, double y, int count)
{
    for (int i = 1; i <= count; i++)
    {
        mouse(NSEventTypeLeftMouseDown, x, y, i);
        mouse(NSEventTypeLeftMouseUp, x, y, i);
    }
    run(1.8);
}

static void dragAfterClicks(double x, double y, double byX, double byY, int count)
{
    mouse(NSEventTypeLeftMouseDown, x, y, count);
    for (int i = 1; i <= 10; i++)
        mouse(NSEventTypeLeftMouseDragged, x + byX * i / 10, y + byY * i / 10, count);
    // Without a pause, macOS lets the map glide.
    run(0.5);
    mouse(NSEventTypeLeftMouseUp, x + byX, y + byY, count);
    run(1.8);
}

static void drag(double x, double y, double byX, double byY)
{
    dragAfterClicks(x, y, byX, byY, 1);
}

static NSEvent *wheel(int delta, CGScrollEventUnit unit)
{
    CGEventRef event = CGEventCreateScrollWheelEvent(NULL, unit, 1, delta);
    NSPoint place = [window convertPointToScreen:[map convertPoint:NSMakePoint(350, 250) toView:nil]];
    CGEventSetLocation(event, CGPointMake(place.x, NSMaxY([[NSScreen screens][0] frame]) - place.y));
    NSEvent *result = [NSEvent eventWithCGEvent:event];
    CFRelease(event);
    return result;
}

static void scroll(NSEvent *event)
{
    [map scrollWheel:event];
    run(1);
}

static double scale(void)
{
    return map.visibleMapRect.size.width / map.bounds.size.width;
}

static MKMapPoint placeAt(double x, double y)
{
    return MKMapPointForCoordinate([map convertPoint:CGPointMake(x, y) toCoordinateFromView:map]);
}

static void reset(double latitude)
{
    map.scrollEnabled = map.zoomEnabled = YES;
    [map setSelectedAnnotations:@[]];
    [map setRegion:MKCoordinateRegionMake(CLLocationCoordinate2DMake(latitude, 0), MKCoordinateSpanMake(8, 12)) animated:NO];
    run(1);
    delegate->_will = delegate->_did = delegate->_animated = delegate->_selected = delegate->_deselected = 0;
}

static MKPointAnnotation *add(double longitude, NSString *title)
{
    MKPointAnnotation *annotation = [[[MKPointAnnotation alloc] init] autorelease];
    annotation.coordinate = CLLocationCoordinate2DMake(0, longitude);
    annotation.title = title;
    [map addAnnotation:annotation];
    return annotation;
}

// The place at (x, y) of the map stays there, and the scale changes as told.
#define CHECK_ZOOM(atX, atY, zoom, change) do { MKMapPoint held = placeAt(atX, atY); double before = scale(); zoom; \
    MKMapPoint now = placeAt(atX, atY); CHECK_NEAR(before / scale(), change, 0.003); \
    CHECK_NEAR((now.x - held.x) / scale(), 0, 0.5); CHECK_NEAR((now.y - held.y) / scale(), 0, 0.5); } while (0)

static void checkClicks(void)
{
    MKPointAnnotation *first = add(0, @"a"), *second = add(3, @"b");
    add(-3, @"off");
    run(1);
    reset(0);
    CGPoint a = [map convertCoordinate:first.coordinate toPointToView:map], b = [map convertCoordinate:second.coordinate toPointToView:map];

    mouse(NSEventTypeLeftMouseDown, a.x, a.y - 22, 1);
    CHECK(map.selectedAnnotations.count == 0);
    mouse(NSEventTypeLeftMouseUp, a.x, a.y - 22, 1);
    run(1.8);
    CHECK(map.selectedAnnotations.count == 1 && map.selectedAnnotations[0] == first);
    click(a.x, a.y - 22, 1);
    CHECK(delegate->_selected == 1 && delegate->_deselected == 0);
    click(b.x, b.y - 22, 1);
    CHECK(map.selectedAnnotations.count == 1 && map.selectedAnnotations[0] == second);
    CHECK(delegate->_selected == 2 && delegate->_deselected == 1);
    click(100, 350, 1);
    CHECK(map.selectedAnnotations.count == 0 && delegate->_deselected == 2);
    // A view that is not enabled is like an empty place.
    [map selectAnnotation:first animated:NO];
    click(2 * a.x - b.x, a.y - 22, 1);
    CHECK(map.selectedAnnotations.count == 0);
    CHECK(delegate->_will == 0 && delegate->_did == 0);

    // A double click zooms, also on a marker, and does not select it.
    reset(0);
    click(a.x, a.y - 22, 2);
    CHECK(map.selectedAnnotations.count == 0 && delegate->_selected == 0 && delegate->_will == 1);
    // Without zoom, it selects.
    reset(0);
    map.zoomEnabled = NO;
    click(a.x, a.y - 22, 2);
    CHECK(map.selectedAnnotations.count == 1 && delegate->_selected == 1 && delegate->_will == 0);

    // A second press that becomes a drag moves nothing. The first click counts.
    reset(0);
    mouse(NSEventTypeLeftMouseDown, a.x, a.y - 22, 1);
    mouse(NSEventTypeLeftMouseUp, a.x, a.y - 22, 1);
    dragAfterClicks(a.x, a.y - 22, 60, 40, 2);
    CHECK(map.selectedAnnotations.count == 1 && delegate->_will == 0);

    // What counts is the annotation that is there when no second click can follow any more.
    reset(0);
    mouse(NSEventTypeLeftMouseDown, a.x, a.y - 22, 1);
    mouse(NSEventTypeLeftMouseUp, a.x, a.y - 22, 1);
    first.coordinate = CLLocationCoordinate2DMake(2, 0);
    second.coordinate = CLLocationCoordinate2DMake(0, 0);
    run(1.8);
    CHECK(map.selectedAnnotations.count == 1 && map.selectedAnnotations[0] == second);

    // A gesture recognizer in an annotation view gets its clicks.
    reset(0);
    MKAnnotationView *view = [map viewForAnnotation:second];
    NSClickGestureRecognizer *recognizer = [[[NSClickGestureRecognizer alloc] initWithTarget:delegate action:@selector(recognized:)] autorelease];
    [view addGestureRecognizer:recognizer];
    click(a.x, a.y - 22, 1);
    CHECK(delegate->_recognized == 1);
    [view removeGestureRecognizer:recognizer];

    // A drag can begin on a marker. It selects nothing, and goes on when the marker is removed.
    reset(0);
    delegate->_removesFrom = map;
    double before = scale();
    MKMapPoint held = placeAt(a.x, a.y - 22);
    drag(a.x, a.y - 22, 60, 40);
    delegate->_removesFrom = nil;
    MKMapPoint now = placeAt(a.x + 60, a.y + 18);
    CHECK_NEAR((now.x - held.x) / before, 0, 1);
    CHECK_NEAR((now.y - held.y) / before, 0, 1);
    CHECK(map.annotations.count == 0 && delegate->_selected == 0 && delegate->_will == 1 && delegate->_did == 1);
}

int main(void)
{
    @autoreleasepool
    {
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        [NSApp finishLaunching];
        window = [[NSWindow alloc] initWithContentRect:NSMakeRect(50, 50, 600, 400) styleMask:NSWindowStyleMaskTitled
                                               backing:NSBackingStoreBuffered defer:NO];
        map = [[MKMapView alloc] initWithFrame:NSMakeRect(0, 0, 600, 400)];
        delegate = [[Delegate alloc] init];
        map.delegate = delegate;
        window.contentView = map;
        [window makeKeyAndOrderFront:nil];
        [NSApp activateIgnoringOtherApps:YES];
        run(2);
        CHECK([map acceptsFirstMouse:nil]);

        checkClicks();

        // The place that was grabbed stays under the mouse, and the scale stays, also far from the equator.
        for (int i = 0; i < 2; i++)
        {
            reset(i * 60);
            double before = scale();
            MKMapPoint held = placeAt(150, 300);
            drag(150, 300, 60, 40);
            MKMapPoint now = placeAt(210, 340);
            CHECK_NEAR((now.x - held.x) / before, 0, 1);
            CHECK_NEAR((now.y - held.y) / before, 0, 1);
            CHECK_NEAR(scale() / before, 1, 0.001);
            CHECK(delegate->_will == 1 && delegate->_did == 1 && delegate->_animated == 0);
        }
        reset(0);
        map.scrollEnabled = NO;
        drag(150, 300, 60, 40);
        CHECK(delegate->_will == 0 && delegate->_did == 0);

        // A boundary stops a drag. The scale stays also there.
        reset(56);
        map.cameraBoundary = [[[MKMapCameraBoundary alloc] initWithCoordinateRegion:
            MKCoordinateRegionMake(CLLocationCoordinate2DMake(50, 0), MKCoordinateSpanMake(14, 20))] autorelease];
        run(1);
        double scaleBefore = scale(), latitude = map.centerCoordinate.latitude;
        drag(150, 80, 0, 300);
        CHECK(map.centerCoordinate.latitude > latitude + 0.1);
        CHECK_NEAR(scale() / scaleBefore, 1, 0.001);
        CHECK(delegate->_will >= 1 && delegate->_will == delegate->_did);
        map.cameraBoundary = nil;

        // The end is told also if the map leaves its window in the middle of a drag.
        reset(0);
        mouse(NSEventTypeLeftMouseDown, 150, 300, 1);
        for (int i = 1; i <= 5; i++)
            mouse(NSEventTypeLeftMouseDragged, 150 + 6 * i, 300, 1);
        run(0.5);
        NSView *parent = [[[NSView alloc] initWithFrame:map.frame] autorelease];
        [map retain];
        window.contentView = parent;
        run(1);
        CHECK(delegate->_will == 1 && delegate->_did == 1);
        window.contentView = map;
        [map release];
        mouse(NSEventTypeLeftMouseUp, 180, 300, 1);
        run(1);
        reset(0);

        // A double click zooms in to a power of two. It does so too if the map must not be dragged.
        map.scrollEnabled = NO;
        double wanted = exp2(round(log2(scale()) - 1));
        CHECK_ZOOM(450, 300, click(450, 300, 2), before / wanted);
        CHECK(delegate->_will == 1 && delegate->_did == 1 && delegate->_animated == 1);
        CHECK_ZOOM(450, 300, click(450, 300, 2), 2);
        reset(0);
        map.zoomEnabled = NO;
        click(450, 300, 2);
        CHECK(delegate->_will == 0);

        static const struct { int delta; CGScrollEventUnit unit; double change; } wheels[] = {
            { 40, kCGScrollEventUnitPixel, 1.04 }, { 400, kCGScrollEventUnitPixel, 1.4 }, { -400, kCGScrollEventUnitPixel, 0.6 },
            { 1, kCGScrollEventUnitLine, 1.1 }, { 2, kCGScrollEventUnitLine, 1.1 }, { 3, kCGScrollEventUnitLine, 1.15 },
            { 10, kCGScrollEventUnitLine, 1.25 }, { -1, kCGScrollEventUnitLine, 0.9 }, { -10, kCGScrollEventUnitLine, 0.75 },
        };
        for (size_t i = 0; i < sizeof(wheels) / sizeof(wheels[0]); i++)
        {
            reset(0);
            NSEvent *event = wheel(wheels[i].delta, wheels[i].unit);
            // The event belongs to no window, so its place can be one on the screen.
            NSPoint place = [map convertPoint:event.locationInWindow fromView:nil];
            CHECK_ZOOM(place.x, place.y, scroll(event), wheels[i].change);
            CHECK(delegate->_will == 1 && delegate->_did == 1 && delegate->_animated == 0);
        }
        reset(0);
        map.zoomEnabled = NO;
        scroll(wheel(1, kCGScrollEventUnitLine));
        CHECK(delegate->_will == 0);
    }
    printf(failures == 0 ? "PASS\n" : "%d failures\n", failures);
    return failures != 0;
}
