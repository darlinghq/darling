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

// MKGeoJSONDecoder with the geometry examples of RFC 7946 appendix A, features, malformed input and lifetimes.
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

static void test_polygons(void)
{
    MKPolygon *polygon = only(@"{'type': 'Polygon', 'coordinates':"
                              "[[[100.0, 0.0], [101.0, 0.0], [101.0, 1.0], [100.0, 1.0], [100.0, 0.0]]]}", [MKPolygon class]);
    CHECK([polygon pointCount] == 5);
    CHECK(pointIs(polygon, 1, 101.0, 0.0));
    CHECK([polygon interiorPolygons] == nil);

    polygon = only(@"{'type': 'Polygon', 'coordinates':"
                   "[[[100.0, 0.0], [101.0, 0.0], [101.0, 1.0], [100.0, 1.0], [100.0, 0.0]],"
                   " [[100.8, 0.8], [100.8, 0.2], [100.2, 0.2], [100.2, 0.8], [100.8, 0.8]]]}", [MKPolygon class]);
    CHECK([polygon pointCount] == 5);
    CHECK([[polygon interiorPolygons] count] == 1);
    CHECK(pointIs([[polygon interiorPolygons] firstObject], 1, 100.8, 0.2));

    MKMultiPolygon *multi = only(@"{'type': 'MultiPolygon', 'coordinates': ["
                                 "[[[102.0, 2.0], [103.0, 2.0], [103.0, 3.0], [102.0, 3.0], [102.0, 2.0]]],"
                                 "[[[100.0, 0.0], [101.0, 0.0], [101.0, 1.0], [100.0, 1.0], [100.0, 0.0]],"
                                 " [[100.2, 0.2], [100.2, 0.8], [100.8, 0.8], [100.8, 0.2], [100.2, 0.2]]]]}",
                                 [MKMultiPolygon class]);
    CHECK([[multi polygons] count] == 2);
    CHECK(pointIs([[multi polygons] firstObject], 0, 102.0, 2.0));
    CHECK([[[[multi polygons] lastObject] interiorPolygons] count] == 1);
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
    empty = decode(@"{'type': 'Polygon', 'coordinates': []}");
    CHECK(empty != nil && [empty count] == 0);
}

static void test_features(void)
{
    MKGeoJSONFeature *feature = only(@"{'type': 'Feature', 'id': 'f1', 'title': 'foreign',"
                                     " 'geometry': {'type': 'Point', 'coordinates': [102.0, 0.5]},"
                                     " 'properties': {'prop0': 'value0', 'prop1': {'this': 'that'}}}",
                                     [MKGeoJSONFeature class]);
    CHECK([[feature identifier] isEqualToString:@"f1"]);
    CHECK([[feature geometry] count] == 1);
    CHECK(annotationIs([[feature geometry] firstObject], 102.0, 0.5));
    NSDictionary *expected = @{ @"prop0" : @"value0", @"prop1" : @{ @"this" : @"that" } };
    CHECK([feature properties] != nil
          && [[NSJSONSerialization JSONObjectWithData:[feature properties] options:0 error:NULL] isEqual:expected]);

    NSArray *features = decode(@"{'type': 'FeatureCollection', 'features': ["
                               "{'type': 'Feature', 'id': 42, 'properties': null,"
                               " 'geometry': {'type': 'LineString', 'coordinates': [[102.0, 0.0], [103.0, 1.0]]}},"
                               "{'type': 'Feature', 'geometry': null, 'properties': {}},"
                               "{'type': 'Feature', 'geometry': {'type': 'MultiPoint', 'coordinates': [[1, 2], [3, 4]]}}]}");
    CHECK([features count] == 3);
    CHECK([[[features firstObject] identifier] isEqualToString:@"42"]);
    CHECK([[features firstObject] properties] == nil);
    CHECK([[[[features firstObject] geometry] firstObject] isKindOfClass:[MKPolyline class]]);
    if ([features count] == 3)
    {
        feature = [features objectAtIndex:1];
        CHECK([feature identifier] == nil);
        CHECK([feature geometry] != nil && [[feature geometry] count] == 0);
        CHECK([[[features lastObject] geometry] count] == 2);
    }

    NSArray *empty = decode(@"{'type': 'FeatureCollection', 'features': []}");
    CHECK(empty != nil && [empty count] == 0);

    feature = only(@"{'type': 'Feature', 'id': 0, 'geometry': {'type': 'GeometryCollection',"
                   " 'geometries': [{'type': 'Point', 'coordinates': [1, 2]}]}}", [MKGeoJSONFeature class]);
    CHECK([[feature identifier] isEqualToString:@"0"]);
    CHECK([feature properties] == nil);
    CHECK([[feature geometry] count] == 1 && annotationIs([[feature geometry] firstObject], 1.0, 2.0));

    CHECK(fails(json(@"{'type': 'Feature', 'properties': {}}")));
    CHECK(fails(json(@"{'type': 'Feature', 'geometry': {'type': 'Feature', 'geometry': null}}")));
    CHECK(fails(json(@"{'type': 'Feature', 'geometry': null, 'properties': [1]}")));
    CHECK(fails(json(@"{'type': 'Feature', 'geometry': null, 'id': true}")));
    CHECK(fails(json(@"{'type': 'Feature', 'geometry': null, 'id': false}")));
    CHECK(fails(json(@"{'type': 'Feature', 'geometry': null, 'id': {}}")));
    CHECK(fails(json(@"{'type': 'FeatureCollection'}")));
    CHECK(fails(json(@"{'type': 'FeatureCollection', 'features': [{'type': 'Point', 'coordinates': [1, 2]}]}")));
}

static void test_bad_input(void)
{
    CHECK(fails(nil));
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
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': [1, false]}")));
    CHECK(fails(json(@"{'type': 'MultiPoint', 'coordinates': [[0, 0], 'bad']}")));
    CHECK(fails(json(@"{'type': 'LineString', 'coordinates': [[1, 2]]}")));
    CHECK(fails(json(@"{'type': 'Polygon', 'coordinates': [[[0, 0], [1, 0], [0, 0]]]}")));
    CHECK(fails(json(@"{'type': 'Polygon', 'coordinates': [[[0, 0], [1, 0], [1, 1], [0, 1]]]}")));
    CHECK(fails(json(@"{'type': 'Polygon', 'coordinates': [[[0, 0], [1, 0], [1, 1], [0, 0]], [[0, 0], [1, 0], [0, 0]]]}")));
    CHECK(fails(json(@"{'type': 'MultiPolygon', 'coordinates': [[]]}")));
    CHECK(fails(json(@"{'type': 'MultiLineString', 'coordinates': [[[0, 0], [1, 1]], 3]}")));
    CHECK(fails(json(@"{'type': 'GeometryCollection', 'geometries': {}}")));
    CHECK(fails(json(@"{'type': 'GeometryCollection', 'geometries': [null]}")));
    CHECK(fails(json(@"{'type': 'Point', 'coordinates': [1e309, 0]}")));

    NSMutableString *deep = [NSMutableString stringWithString:@"{'type': 'Point', 'coordinates': [0, 0]}"];
    for (int i = 0; i < 66; i++)
        deep = [NSMutableString stringWithFormat:@"{'type': 'GeometryCollection', 'geometries': [%@]}", deep];
    CHECK(fails(json(deep)));
}

static void test_lifetime(void)
{
    NSArray *objects;
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    objects = [decode(@"{'type': 'Polygon', 'coordinates': [[[0, 0], [9, 0], [9, 9], [0, 0]],"
                      "[[1, 1], [2, 1], [2, 2], [1, 1]]]}") retain];
    [pool drain];

    CHECK([objects count] == 1);
    CHECK(pointIs([objects firstObject], 1, 9.0, 0.0));
    CHECK(pointIs([[[objects firstObject] interiorPolygons] firstObject], 2, 2.0, 2.0));
    CHECK([[objects firstObject] conformsToProtocol:@protocol(MKGeoJSONObject)]);
    [objects release];

    pool = [[NSAutoreleasePool alloc] init];
    objects = [decode(@"{'type': 'Feature', 'id': 7, 'properties': {'a': 'b'},"
                      " 'geometry': {'type': 'Point', 'coordinates': [3, 4]}}") retain];
    [pool drain];

    MKGeoJSONFeature *feature = [objects firstObject];
    CHECK([[feature identifier] isEqualToString:@"7"]);
    CHECK([[feature properties] length] > 0);
    CHECK(annotationIs([[feature geometry] firstObject], 3.0, 4.0));
    [objects release];
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    test_points_and_lines();
    test_polygons();
    test_collections();
    test_features();
    test_bad_input();
    test_lifetime();
    [pool drain];
    if (failures == 0)
        printf("PASS\n");
    return failures;
}
