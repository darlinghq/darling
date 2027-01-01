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

// The projection of the map, rectangles on it, cameras, overlays and their renderers.
// Passes with the MapKit of macOS 26.7.3.
#import <AppKit/AppKit.h>
#import <MapKit/MapKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)
#define NEAR(a, b, tolerance) do { double a_ = (a), b_ = (b); if (!(fabs(a_ - b_) <= (tolerance))) { printf("FAIL line %d: %s is %.9g, not %.9g\n", __LINE__, #a, a_, b_); failures++; } } while (0)

static CLLocationCoordinate2D at(double latitude, double longitude) { return CLLocationCoordinate2DMake(latitude, longitude); }

static void rect(int line, MKMapRect r, double x, double y, double width, double height, double tolerance)
{
    if (fabs(r.origin.x - x) > tolerance || fabs(r.origin.y - y) > tolerance || fabs(r.size.width - width) > tolerance || fabs(r.size.height - height) > tolerance)
    {
        printf("FAIL line %d: %.6f, %.6f, %.6f x %.6f\n", line, r.origin.x, r.origin.y, r.size.width, r.size.height);
        failures++;
    }
}
#define RECT(...) rect(__LINE__, __VA_ARGS__)

static void projection(void)
{
    MKMapPoint p = MKMapPointForCoordinate(at(10, 20));
    NEAR(p.x, 149130808.888889, 1e-3);
    NEAR(p.y, 126723040.150677, 1e-3);
    NEAR(MKMapPointForCoordinate(at(-33.5, 20)).y, 160755552.361306, 1e-3);
    NEAR(MKMapPointForCoordinate(at(60, 20)).y, 77953560.016627, 1e-3);
    // Quirk: the map ends at 85 degrees, and an invalid coordinate gives -1.
    NEAR(MKMapPointForCoordinate(at(89, 20)).y, 439674.402484, 1e-3);
    NEAR(MKMapPointForCoordinate(at(-90, 20)).y, 267995781.597516, 1e-3);
    CHECK(MKMapPointForCoordinate(at(95, 20)).x == -1 && MKMapPointForCoordinate(at(10, 181)).y == -1);
    CHECK(MKMapPointForCoordinate(at(10, -180)).x == 0 && MKMapPointForCoordinate(at(10, 180)).x == 268435456);

    CLLocationCoordinate2D c = MKCoordinateForMapPoint(p);
    NEAR(c.latitude, 10, 1e-9);
    NEAR(c.longitude, 20, 1e-9);
    NEAR(MKCoordinateForMapPoint(MKMapPointMake(-1000, 5e7)).longitude, 179.998658895, 1e-8);
    NEAR(MKCoordinateForMapPoint(MKMapPointMake(3e8, 5e7)).longitude, -137.668647766, 1e-8);
    NEAR(MKCoordinateForMapPoint(MKMapPointMake(1e8, -1000)).latitude, 85.051244471, 1e-8);

    const double meters[][2] = { {0, .148289773338}, {10, .146081030604}, {-33.5, .124034573737}, {45, .105382675513}, {60, .074701090708}, {80, .025981817045} };
    for (int i = 0; i < 6; i++)
    {
        NEAR(MKMetersPerMapPointAtLatitude(meters[i][0]) / meters[i][1], 1, 1e-3);
        NEAR(MKMapPointsPerMeterAtLatitude(meters[i][0]) * meters[i][1], 1, 1e-3);
    }
    NEAR(MKMetersBetweenMapPoints(p, MKMapPointForCoordinate(at(11, 21))), 156027.211, .01);
    NEAR(MKMetersBetweenMapPoints(p, MKMapPointForCoordinate(at(-40, 170))), 15565072.513, .01);
    // Quirk: the way back is not as long.
    NEAR(MKMetersBetweenMapPoints(MKMapPointForCoordinate(at(10, 0)), MKMapPointForCoordinate(at(60, 0))), 5562812.3419, .01);
    NEAR(MKMetersBetweenMapPoints(MKMapPointForCoordinate(at(60, 0)), MKMapPointForCoordinate(at(10, 0))), 5550123.8665, .01);

    MKCoordinateRegion r = MKCoordinateRegionMakeWithDistance(at(10, 20), 1000, 2000);
    NEAR(r.span.latitudeDelta, .009040957, 1e-8);
    NEAR(r.span.longitudeDelta, .018241629, 1e-8);
    r = MKCoordinateRegionMakeWithDistance(at(45, 20), 1e6, 1e6);
    NEAR(r.span.latitudeDelta, 8.998328965, 1e-5);
    NEAR(r.span.longitudeDelta, 12.682821972, 1e-5);
    r = MKCoordinateRegionForMapRect(MKMapRectMake(1e8, 9e7, 3e7, 2e7));
    NEAR(r.center.latitude, 41.648031768, 1e-8);
    NEAR(r.center.longitude, -25.772981644, 1e-8);
    NEAR(r.span.latitudeDelta, 20.019884785, 1e-8);
    NEAR(r.span.longitudeDelta, 40.233135223, 1e-8);
}

static void rectangles(void)
{
    MKMapRect r = MKMapRectMake(10, 20, 30, 40), s = MKMapRectMake(25, 30, 100, 5), far = MKMapRectMake(900, 900, 1, 1), a, b;
    RECT(MKMapRectUnion(r, s), 10, 20, 115, 40, 0);
    RECT(MKMapRectUnion(MKMapRectNull, s), 25, 30, 100, 5, 0);
    CHECK(MKMapRectIsNull(MKMapRectUnion(MKMapRectNull, MKMapRectNull)));
    RECT(MKMapRectIntersection(r, s), 25, 30, 15, 5, 0);
    CHECK(MKMapRectIsNull(MKMapRectIntersection(r, far)));
    CHECK(MKMapRectIntersectsRect(r, s) && !MKMapRectIntersectsRect(r, far));
    MKMapRect ten = MKMapRectMake(0, 0, 10, 10);
    CHECK(!MKMapRectIntersectsRect(ten, MKMapRectMake(10, 0, 10, 10)) && MKMapRectIntersectsRect(ten, MKMapRectMake(5, 5, 0, 0)));
    CHECK(MKMapRectIsEmpty(MKMapRectMake(0, 0, 1, 0)) && MKMapRectIsEmpty(MKMapRectMake(0, 0, 0, 1)));
    RECT(MKMapRectInset(r, 5, 6), 15, 26, 20, 28, 0);
    CHECK(!MKMapRectIsNull(MKMapRectInset(r, 50, 0)));
    RECT(MKMapRectOffset(r, 1, 2), 11, 22, 30, 40, 0);
    CHECK(MKMapRectContainsPoint(r, MKMapPointMake(10, 20)) && MKMapRectContainsPoint(r, MKMapPointMake(40, 60)) && !MKMapRectContainsPoint(r, MKMapPointMake(9, 21)));
    CHECK(MKMapRectContainsRect(r, MKMapRectMake(12, 22, 0, 0)) && !MKMapRectContainsRect(r, s) && MKMapRectContainsRect(r, MKMapRectNull));
    CHECK(MKMapRectIsEmpty(MKMapRectMake(12, 22, 0, 0)) && MKMapRectIsEmpty(MKMapRectNull) && !MKMapRectIsEmpty(r));
    MKMapRectDivide(r, &a, &b, 10, CGRectMinXEdge);
    RECT(a, 10, 20, 10, 40, 0);
    RECT(b, 20, 20, 20, 40, 0);
    MKMapRectDivide(r, &a, &b, 10, CGRectMaxYEdge);
    RECT(a, 10, 50, 30, 10, 0);
    RECT(b, 10, 20, 30, 30, 0);
    MKMapRect over = MKMapRectMake(268435400, 100, 200, 50);
    CHECK(MKMapRectSpans180thMeridian(over) && !MKMapRectSpans180thMeridian(r));
    RECT(MKMapRectRemainder(over), 0, 100, 144, 50, 0);
    CHECK(MKMapRectIsNull(MKMapRectRemainder(r)));
}

static void cameras(void)
{
    MKMapCamera *c = [MKMapCamera cameraLookingAtCenterCoordinate:at(10, 20) fromDistance:1000 pitch:30 heading:400];
    NEAR(c.altitude, 866.025, .001);
    CHECK(c.heading == 400 && c.pitch == 30 && c.centerCoordinateDistance == 1000);
    c = [MKMapCamera cameraLookingAtCenterCoordinate:at(10, 20) fromEyeCoordinate:at(9.99, 20) eyeAltitude:1000];
    NEAR(c.centerCoordinateDistance, 1491.109, 1);
    NEAR(c.pitch, 47.8834, .01);
    NEAR(c.heading, 0, .001);
    c = [MKMapCamera cameraLookingAtCenterCoordinate:at(10, 20) fromEyeCoordinate:at(10, 20.05) eyeAltitude:3000];
    NEAR(c.centerCoordinateDistance, 6249.158, 50);
    NEAR(c.heading, 270, .01);
    c = [MKMapCamera camera];
    CHECK(c.centerCoordinateDistance == 0 && c.altitude == 0);
    c.pitch = 60;
    c.altitude = 500;
    NEAR(c.centerCoordinateDistance, 1000, 1e-6);
    c.centerCoordinateDistance = 500;
    NEAR(c.altitude, 250, 1e-6);
    c.pitch = -5;
    c.heading = -90;
    CHECK(c.pitch == -5 && c.heading == -90);
    CHECK([[[c copy] autorelease] isEqual:c]);
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject:c requiringSecureCoding:YES error:NULL];
    MKMapCamera *read = [NSKeyedUnarchiver unarchivedObjectOfClass:[MKMapCamera class] fromData:data error:NULL];
    CHECK(read.centerCoordinateDistance == 500 && read.heading == -90 && read.pitch == -5);

    CHECK(MKMapCameraZoomDefault == -1);
    MKMapCameraZoomRange *range = [[[MKMapCameraZoomRange alloc] initWithMinCenterCoordinateDistance:5] autorelease];
    CHECK(range.minCenterCoordinateDistance == 5 && range.maxCenterCoordinateDistance == MKMapCameraZoomDefault);
    CHECK([[MKMapCameraZoomRange alloc] initWithMinCenterCoordinateDistance:9 maxCenterCoordinateDistance:7] == nil);

    MKMapCameraBoundary *boundary = [[[MKMapCameraBoundary alloc] initWithCoordinateRegion:MKCoordinateRegionMake(at(10, 20), MKCoordinateSpanMake(2, 2))] autorelease];
    RECT(boundary.mapRect, 148385154.844444, 125965845.941906, 1491308.088889, 1514388.416516, .01);
    NEAR(boundary.region.center.latitude, 10, 1e-9);
    NEAR(boundary.region.span.latitudeDelta, 2, 1e-6);
    CHECK([[MKMapCameraBoundary alloc] initWithMapRect:MKMapRectNull] == nil);
}

static void overlays(void)
{
    MKCircle *circle = [MKCircle circleWithCenterCoordinate:at(10, 20) radius:5000];
    CHECK(circle.radius == 5000 && circle.coordinate.latitude == 10);
    RECT(circle.boundingMapRect, 149096581.309994, 126688812.571782, 68455.157789, 68455.157789, 20);
    circle = [MKCircle circleWithMapRect:MKMapRectMake(1e8, 9e7, 3e6, 2e6)];
    NEAR(circle.coordinate.latitude, 50.033162, 1e-5);
    NEAR(circle.radius, 143464.5837, 500);

    CLLocationCoordinate2D line[] = { {10, 20}, {11, 21}, {10, 23} };
    MKPolyline *polyline = [MKPolyline polylineWithCoordinates:line count:3];
    RECT(polyline.boundingMapRect, 149130808.888889, 125964677.132853, 2236962.133333, 758363.017824, .01);
    NEAR(polyline.coordinate.latitude, 10.500404360, 1e-7);
    NEAR(polyline.points[1].y, 125964677.132853, .01);
    CHECK([polyline intersectsMapRect:polyline.boundingMapRect]);
    MKMapPoint points[] = { {1e8, 9e7}, {1.1e8, 9.5e7} };
    RECT([MKPolyline polylineWithPoints:points count:2].boundingMapRect, 1e8, 9e7, 1e7, 5e6, .01);

    MKPolylineRenderer *renderer = [[[MKPolylineRenderer alloc] initWithPolyline:polyline] autorelease];
    CHECK(renderer.polyline == polyline && renderer.overlay == (id)polyline);
    CHECK(renderer.lineWidth == 0 && renderer.alpha == 1 && renderer.fillColor == nil && renderer.strokeColor == nil);
    CHECK(renderer.lineJoin == kCGLineJoinRound && renderer.lineCap == kCGLineCapRound && renderer.miterLimit == 0 && renderer.lineDashPattern == nil);
    MKMapPoint origin = [renderer mapPointForPoint:CGPointZero];
    NEAR(origin.x, 149130808.888889, .01);
    NEAR([renderer pointForMapPoint:MKMapPointMake(origin.x + 100, origin.y + 50)].y, 50, .01);
    CGRect box = CGPathGetBoundingBox(renderer.path);
    NEAR(box.size.width, 2236962.133333, 1);
    NEAR(box.size.height, 758363.017824, 1);
}

// Points stay as they were given, also beyond the ends of the world.
static void points(void)
{
    MKMapPoint world[] = { { 0, 0 }, { 268435456, 0 }, { 268435456, 268435456 }, { 0, 268435456 } }, beyond[] = { { 268000000, 1e8 }, { 269000000, 1e8 } };
    MKPolygon *all = [MKPolygon polygonWithPoints:world count:4];
    CHECK(all.points[0].y == 0 && all.boundingMapRect.size.height == 268435456);
    MKPolyline *line = [MKPolyline polylineWithPoints:beyond count:2];
    CHECK(line.points[1].x == 269000000 && line.boundingMapRect.size.width == 1000000);
}

// A square of 100 map points, drawn with one pixel for each of them, in the corner of a picture twice as large.
static void drawing(void)
{
    static unsigned char pixels[200][200][4];
    MKMapPoint corners[] = { { 1000, 1000 }, { 1100, 1000 }, { 1100, 1100 }, { 1000, 1100 } };
    MKPolygonRenderer *renderer = [[[MKPolygonRenderer alloc] initWithPolygon:[MKPolygon polygonWithPoints:corners count:4]] autorelease];
    CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, 200, 200, 8, 800, colors, (CGBitmapInfo)kCGImageAlphaPremultipliedLast);
    CGPoint corner = [renderer pointForMapPoint:corners[0]];
    renderer.fillColor = [NSColor blackColor];
    CGContextTranslateCTM(context, -corner.x, -corner.y);
    [renderer drawMapRect:MKMapRectMake(1000, 1000, 200, 200) zoomScale:1.0 inContext:context];
    // The first row in memory is the top one.
    CHECK(pixels[150][50][3] == 255 && pixels[50][50][3] == 0 && pixels[150][150][3] == 0);
    CGContextRelease(context);
    CGColorSpaceRelease(colors);
}

int main(void)
{
    @autoreleasepool {
        projection();
        rectangles();
        cameras();
        overlays();
        points();
        drawing();
    }
    if (failures == 0) {
        printf("PASS\n");
    }
    return failures;
}
