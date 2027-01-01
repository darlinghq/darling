// CFLAGS: -framework MapKit -framework Foundation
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

// MapKit shapes: titles, point storage, coordinate copies, interior polygons, multi shapes and lifetimes.
// Prints PASS when everything holds; the exit code is the number of failed checks.

#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>
#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

static int polygonDeallocCount;

@interface TestPolygon : MKPolygon
@end

@implementation TestPolygon
- (void)dealloc
{
    polygonDeallocCount++;
    [super dealloc];
}
@end

static const CLLocationCoordinate2D square[] = { { 0.0, 100.0 }, { 0.0, 101.0 }, { 2.0, 101.0 }, { 2.0, 100.0 } };

static void test_point_annotation(void)
{
    CLLocationCoordinate2D where = { 1.0, 100.0 };
    NSMutableString *title = [NSMutableString stringWithString:@"here"];
    NSMutableString *subtitle = [NSMutableString stringWithString:@"below"];
    MKPointAnnotation *annotation = [[MKPointAnnotation alloc] initWithCoordinate:where title:title subtitle:subtitle];

    [title appendString:@" and there"];
    [subtitle appendString:@" deck"];
    CHECK([[annotation title] isEqualToString:@"here"]);
    CHECK([[annotation subtitle] isEqualToString:@"below"]);
    CHECK([annotation coordinate].latitude == 1.0 && [annotation coordinate].longitude == 100.0);
    CHECK([annotation isKindOfClass:[MKShape class]]);

    where.latitude = -5.0;
    [annotation setCoordinate:where];
    CHECK([annotation coordinate].latitude == -5.0);
    [annotation release];

    annotation = [[MKPointAnnotation alloc] init];
    CHECK([annotation title] == nil && [annotation subtitle] == nil);
    CHECK([annotation coordinate].latitude == 0.0 && [annotation coordinate].longitude == 0.0);
    [annotation release];
}

static BOOL rangeRaises(MKMultiPoint *shape, NSRange range)
{
    CLLocationCoordinate2D buffer[8];
    @try {
        [shape getCoordinates:buffer range:range];
    } @catch (NSException *exception) {
        return [[exception name] isEqualToString:NSRangeException];
    }
    return NO;
}

static void test_polyline(void)
{
    CLLocationCoordinate2D source[4];
    CLLocationCoordinate2D out[2] = { { 9.0, 9.0 }, { 9.0, 9.0 } };
    memcpy(source, square, sizeof(source));

    MKPolyline *line = [MKPolyline polylineWithCoordinates:source count:4];
    source[1].longitude = 0.0;

    CHECK([line isKindOfClass:[MKMultiPoint class]]);
    CHECK([line pointCount] == 4);
    [line getCoordinates:out range:NSMakeRange(1, 2)];
    CHECK(out[0].latitude == 0.0 && out[0].longitude == 101.0);
    CHECK(out[1].latitude == 2.0 && out[1].longitude == 101.0);
    // The middle on the map, a little north of the middle of the latitudes.
    CHECK(fabs([line coordinate].latitude - 1.0) < 0.01 && fabs([line coordinate].longitude - 100.5) < 1e-6);

    CHECK(!rangeRaises(line, NSMakeRange(4, 0)));
    CHECK(rangeRaises(line, NSMakeRange(3, 2)));
    CHECK(rangeRaises(line, NSMakeRange(5, 0)));
    CHECK(rangeRaises(line, NSMakeRange(2, NSUIntegerMax)));

    MKPolyline *empty = [MKPolyline polylineWithCoordinates:square count:0];
    CHECK([empty pointCount] == 0);
    CHECK([empty coordinate].latitude == -180.0);

    MKPolyline *emptyNull = [MKPolyline polylineWithCoordinates:NULL count:0];
    CHECK(emptyNull != nil && [emptyNull pointCount] == 0);
    CHECK([MKPolyline polylineWithCoordinates:NULL count:2] == nil);

    BOOL nullRaised = NO;
    @try {
        [line getCoordinates:NULL range:NSMakeRange(0, 1)];
    } @catch (NSException *exception) {
        nullRaised = [[exception name] isEqualToString:NSInvalidArgumentException];
    }
    CHECK(nullRaised);

    CLLocationCoordinate2D huge[] = { { 1e308, 1e308 }, { 1e308, 1e308 } };
    MKPolyline *hugeLine = [MKPolyline polylineWithCoordinates:huge count:2];
    CHECK(isfinite([hugeLine coordinate].latitude) && isfinite([hugeLine coordinate].longitude));
}

static void test_polygon(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    TestPolygon *hole = [TestPolygon polygonWithCoordinates:square count:3];
    NSMutableArray *holes = [NSMutableArray arrayWithObject:hole];
    MKPolygon *polygon = [[TestPolygon polygonWithCoordinates:square count:4 interiorPolygons:holes] retain];

    [holes removeAllObjects];
    CHECK([polygon pointCount] == 4);
    CHECK([[polygon interiorPolygons] count] == 1);
    CHECK([[polygon interiorPolygons] objectAtIndex:0] == hole);
    CHECK([hole interiorPolygons] == nil);
    CHECK([[MKPolygon polygonWithCoordinates:square count:4 interiorPolygons:@[]] interiorPolygons] == nil);
    [pool drain];

    CHECK(polygonDeallocCount == 0);
    [polygon release];
    CHECK(polygonDeallocCount == 2);
}

static void test_multi_shapes(void)
{
    static const CLLocationCoordinate2D far[] = { { 10.0, 110.0 }, { 12.0, 112.0 }, { 10.0, 112.0 } };
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    int before = polygonDeallocCount;
    NSMutableArray *source = [NSMutableArray arrayWithObjects:[TestPolygon polygonWithCoordinates:square count:4],
                                                              [TestPolygon polygonWithCoordinates:far count:3], nil];
    MKMultiPolygon *multiPolygon = [[MKMultiPolygon alloc] initWithPolygons:source];
    [source removeAllObjects];

    MKMultiPolyline *multiPolyline = [[MKMultiPolyline alloc] initWithPolylines:
        @[ [MKPolyline polylineWithCoordinates:square count:2], [MKPolyline polylineWithCoordinates:far count:2] ]];
    [pool drain];

    CHECK([multiPolygon isKindOfClass:[MKShape class]]);
    CHECK([[multiPolygon polygons] count] == 2);
    CHECK([[[multiPolygon polygons] objectAtIndex:1] pointCount] == 3);
    CHECK(fabs([multiPolygon coordinate].latitude - 6.0) < 0.05 && fabs([multiPolygon coordinate].longitude - 106.0) < 1e-6);
    CHECK([[multiPolyline polylines] count] == 2);
    CHECK(fabs([multiPolyline coordinate].latitude - 6.0) < 0.05 && fabs([multiPolyline coordinate].longitude - 106.0) < 1e-6);

    CHECK(polygonDeallocCount == before);
    [multiPolygon release];
    CHECK(polygonDeallocCount == before + 2);
    [multiPolyline release];

    MKMultiPolygon *emptyMultiPolygon = [[MKMultiPolygon alloc] initWithPolygons:nil];
    CHECK([emptyMultiPolygon polygons] != nil && [[emptyMultiPolygon polygons] count] == 0);
    CHECK([emptyMultiPolygon coordinate].latitude == -180.0);
    [emptyMultiPolygon release];

    MKMultiPolyline *emptyMultiPolyline = [[MKMultiPolyline alloc] initWithPolylines:nil];
    CHECK([emptyMultiPolyline polylines] != nil && [[emptyMultiPolyline polylines] count] == 0);
    CHECK([emptyMultiPolyline coordinate].latitude == -180.0);
    [emptyMultiPolyline release];
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    test_point_annotation();
    test_polyline();
    test_polygon();
    test_multi_shapes();
    [pool drain];
    if (failures == 0)
        printf("PASS\n");
    return failures;
}
