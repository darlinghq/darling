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

// MKGeoJSONDecoder with the geometry examples of RFC 7946 appendix A, and malformed input.
// Prints PASS when everything holds; the exit code is the number of failed checks.

#import <Foundation/Foundation.h>
#import <MapKit/MapKit.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

// JSON is written with single quotes to keep it readable.
static NSData *json(NSString *text)
{
    return [[text stringByReplacingOccurrencesOfString:@"'" withString:@"\""] dataUsingEncoding:NSUTF8StringEncoding];
}

static NSArray *decode(NSString *text)
{
    MKGeoJSONDecoder *decoder = [[MKGeoJSONDecoder alloc] init];
    NSError *error = nil;
    NSArray *objects = [decoder geoJSONObjectsWithData:json(text) error:&error];
    [decoder release];
    return objects;
}

// The single object of the given class, or nil.
static id only(NSString *text, Class class)
{
    NSArray *objects = decode(text);
    if ([objects count] != 1 || ![[objects objectAtIndex:0] isKindOfClass:class])
        return nil;
    return [objects objectAtIndex:0];
}

static BOOL pointIs(MKMultiPoint *shape, NSUInteger index, double longitude, double latitude)
{
    if (index >= [shape pointCount])
        return NO;
    CLLocationCoordinate2D coordinate;
    [shape getCoordinates:&coordinate range:NSMakeRange(index, 1)];
    return coordinate.longitude == longitude && coordinate.latitude == latitude;
}

static BOOL annotationIs(id object, double longitude, double latitude)
{
    return [object isKindOfClass:[MKPointAnnotation class]]
        && [object coordinate].longitude == longitude && [object coordinate].latitude == latitude;
}

static BOOL fails(NSData *data)
{
    MKGeoJSONDecoder *decoder = [[[MKGeoJSONDecoder alloc] init] autorelease];
    NSError *error = nil;
    NSArray *objects = [decoder geoJSONObjectsWithData:data error:&error];
    return objects == nil && [[error domain] isEqualToString:NSCocoaErrorDomain] && [error code] == NSPropertyListReadCorruptError
        && [decoder geoJSONObjectsWithData:data error:NULL] == nil;
}

static void test_points_and_lines(void)
{
    CHECK(annotationIs(only(@"{'type': 'Point', 'coordinates': [100.0, 0.0]}", [MKPointAnnotation class]), 100.0, 0.0));
    CHECK(annotationIs(only(@"{'type': 'Point', 'coordinates': [100.0, 1.0, 25.0], 'name': 'x', 'bbox': [0, 0, 1, 1]}",
                            [MKPointAnnotation class]), 100.0, 1.0));

    MKPolyline *line = only(@"{'type': 'LineString', 'coordinates': [[100.0, 0.0], [101.0, 1.0]]}", [MKPolyline class]);
    CHECK([line pointCount] == 2);
    CHECK(pointIs(line, 0, 100.0, 0.0));
    CHECK(pointIs(line, 1, 101.0, 1.0));

    NSArray *points = decode(@"{'type': 'MultiPoint', 'coordinates': [[100.0, 0.0], [101.0, 1.0]]}");
    CHECK([points count] == 2);
    CHECK(annotationIs([points firstObject], 100.0, 0.0));
    CHECK(annotationIs([points lastObject], 101.0, 1.0));

    MKMultiPolyline *lines = only(@"{'type': 'MultiLineString', 'coordinates':"
                                  "[[[100.0, 0.0], [101.0, 1.0]], [[102.0, 2.0], [103.0, 3.0]]]}", [MKMultiPolyline class]);
    CHECK([[lines polylines] count] == 2);
    CHECK(pointIs([[lines polylines] lastObject], 1, 103.0, 3.0));
}

static void test_collections(void)
{
    NSArray *shapes = decode(@"{'type': 'GeometryCollection', 'geometries': ["
                             "{'type': 'Point', 'coordinates': [100.0, 0.0]},"
                             "{'type': 'LineString', 'coordinates': [[101.0, 0.0], [102.0, 1.0]]}]}");
    CHECK([shapes count] == 2);
    CHECK(annotationIs([shapes firstObject], 100.0, 0.0));
    CHECK([[shapes lastObject] isKindOfClass:[MKPolyline class]]);
    CHECK(pointIs([shapes lastObject], 1, 102.0, 1.0));

    NSArray *empty = decode(@"{'type': 'GeometryCollection', 'geometries': []}");
    CHECK(empty != nil && [empty count] == 0);
    empty = decode(@"{'type': 'LineString', 'coordinates': []}");
    CHECK(empty != nil && [empty count] == 0);
}

static void test_bad_input(void)
{
    CHECK(fails([NSData data]));
    CHECK(fails(json(@"nonsense")));
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': [1, 2]")));
    CHECK(fails(json(@"[]")));
    CHECK(fails(json(@"{}")));
    CHECK(fails(json(@"{'type': 'Circle', 'coordinates': [1, 2]}")));
    CHECK(fails(json(@"{'type': 5, 'coordinates': [1, 2]}")));
    CHECK(fails(json(@"{'type': 'Point'}")));
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': 'here'}")));
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': [1]}")));
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': [1, '2']}")));
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': [true, 2]}")));
    CHECK(fails(json(@"{'type': 'LineString', 'coordinates': [[1, 2]]}")));
    CHECK(fails(json(@"{'type': 'MultiLineString', 'coordinates': [[[0, 0], [1, 1]], 3]}")));
    CHECK(fails(json(@"{'type': 'GeometryCollection', 'geometries': {}}")));
    CHECK(fails(json(@"{'type': 'GeometryCollection', 'geometries': [null]}")));
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    test_points_and_lines();
    test_collections();
    test_bad_input();
    [pool drain];
    if (failures == 0)
        printf("PASS\n");
    return failures;
}
