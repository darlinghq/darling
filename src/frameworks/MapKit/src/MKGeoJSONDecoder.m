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

#import <MapKit/MapKit.h>
#import "MKMultiPointInternal.h"
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>

// Sections refer to RFC 7946.

enum { kDarlingMKMaxGeoJSONDepth = 64 };

static BOOL DarlingMKIsNumber(id value)
{
    return [value isKindOfClass:[NSNumber class]] && CFGetTypeID((CFTypeRef)value) != CFBooleanGetTypeID();
}

// Section 3.1.1: longitude, then latitude. GUESS: an altitude and anything after it are dropped, and the
// ranges of the two numbers are not checked.
static BOOL DarlingMKGetPosition(id value, CLLocationCoordinate2D *coordinate)
{
    if (![value isKindOfClass:[NSArray class]] || [value count] < 2)
        return NO;
    for (id number in value)
    {
        if (!DarlingMKIsNumber(number))
            return NO;
    }
    double longitude = [[value objectAtIndex:0] doubleValue];
    double latitude = [[value objectAtIndex:1] doubleValue];
    if (!isfinite(latitude) || !isfinite(longitude))
        return NO;
    *coordinate = CLLocationCoordinate2DMake(latitude, longitude);
    return YES;
}

// An array of positions as packed CLLocationCoordinate2D, or nil when any element is not a position.
static NSData *DarlingMKPositions(id value)
{
    if (![value isKindOfClass:[NSArray class]])
        return nil;
    NSUInteger count = [value count];
    if (count > NSUIntegerMax / sizeof(CLLocationCoordinate2D))
        return nil;
    NSMutableData *data = [NSMutableData dataWithLength:count * sizeof(CLLocationCoordinate2D)];
    if (data == nil)
        return nil;
    CLLocationCoordinate2D *coordinates = [data mutableBytes];
    NSUInteger i = 0;
    for (id position in value)
    {
        if (!DarlingMKGetPosition(position, &coordinates[i++]))
            return nil;
    }
    return data;
}

// Section 3.1.4: two or more positions.
static id DarlingMKPolylineFromArray(id value)
{
    NSData *data = DarlingMKPositions(value);
    NSUInteger count = [data length] / sizeof(CLLocationCoordinate2D);
    if (count < 2)
        return nil;
    return [MKPolyline polylineWithCoordinates:[data bytes] count:count];
}

// Section 3.1.6: the exterior ring, then the holes. A ring is closed and has four or more positions.
// GUESS: a ring that is not fails the decoding; the closing position is kept; winding order is not checked.
static id DarlingMKPolygonFromRings(id value)
{
    if (![value isKindOfClass:[NSArray class]] || [value count] == 0)
        return nil;
    NSMutableArray *interiors = [NSMutableArray array];
    NSData *exterior = nil;
    for (id ring in value)
    {
        NSData *data = DarlingMKPositions(ring);
        NSUInteger count = [data length] / sizeof(CLLocationCoordinate2D);
        if (count < 4)
            return nil;
        const CLLocationCoordinate2D *coordinates = [data bytes];
        if (coordinates[0].latitude != coordinates[count - 1].latitude
            || coordinates[0].longitude != coordinates[count - 1].longitude)
            return nil;
        if (exterior == nil)
            exterior = data;
        else
        {
            MKPolygon *interior = [MKPolygon polygonWithCoordinates:coordinates count:count];
            if (interior == nil)
                return nil;
            [interiors addObject:interior];
        }
    }
    return [MKPolygon polygonWithCoordinates:[exterior bytes]
                                       count:[exterior length] / sizeof(CLLocationCoordinate2D)
                            interiorPolygons:interiors];
}

// The parts of a MultiLineString or MultiPolygon, or nil when any of them is malformed.
static NSArray *DarlingMKParts(NSArray *values, id (*part)(id))
{
    NSMutableArray *parts = [NSMutableArray array];
    for (id value in values)
    {
        id shape = part(value);
        if (shape == nil)
            return nil;
        [parts addObject:shape];
    }
    return parts;
}

// Appends the shapes of a geometry object. GUESS throughout: a Point is an MKPointAnnotation; a MultiPoint,
// which has no class of its own, is one annotation per position; a GeometryCollection is flattened.
static BOOL DarlingMKDecodeGeometry(id geometry, NSMutableArray *shapes, NSUInteger depth)
{
    if (depth > kDarlingMKMaxGeoJSONDepth || ![geometry isKindOfClass:[NSDictionary class]])
        return NO;
    id type = [geometry objectForKey:@"type"];

    if ([@"GeometryCollection" isEqual:type])
    {
        id geometries = [geometry objectForKey:@"geometries"];
        if (![geometries isKindOfClass:[NSArray class]])
            return NO;
        for (id member in geometries)
        {
            if (!DarlingMKDecodeGeometry(member, shapes, depth + 1))
                return NO;
        }
        return YES;
    }

    BOOL point = [@"Point" isEqual:type];
    BOOL multiPoint = [@"MultiPoint" isEqual:type];
    BOOL lineString = [@"LineString" isEqual:type];
    BOOL multiLineString = [@"MultiLineString" isEqual:type];
    BOOL polygon = [@"Polygon" isEqual:type];
    BOOL multiPolygon = [@"MultiPolygon" isEqual:type];
    id coordinates = [geometry objectForKey:@"coordinates"];
    if (!(point || multiPoint || lineString || multiLineString || polygon || multiPolygon)
        || ![coordinates isKindOfClass:[NSArray class]])
        return NO;

    // Section 3.1 allows an empty array to stand for a null object.
    if ([coordinates count] == 0)
        return YES;

    if (point || multiPoint)
    {
        for (id position in point ? @[ coordinates ] : coordinates)
        {
            CLLocationCoordinate2D coordinate;
            if (!DarlingMKGetPosition(position, &coordinate))
                return NO;
            [shapes addObject:[[[MKPointAnnotation alloc] initWithCoordinate:coordinate] autorelease]];
        }
        return YES;
    }

    id shape = nil;
    if (lineString)
        shape = DarlingMKPolylineFromArray(coordinates);
    else if (polygon)
        shape = DarlingMKPolygonFromRings(coordinates);
    else if (multiLineString)
    {
        NSArray *lines = DarlingMKParts(coordinates, DarlingMKPolylineFromArray);
        if (lines != nil)
            shape = [[[MKMultiPolyline alloc] initWithPolylines:lines] autorelease];
    }
    else
    {
        NSArray *polygons = DarlingMKParts(coordinates, DarlingMKPolygonFromRings);
        if (polygons != nil)
            shape = [[[MKMultiPolygon alloc] initWithPolygons:polygons] autorelease];
    }
    if (shape == nil)
        return NO;
    [shapes addObject:shape];
    return YES;
}

@interface MKGeoJSONFeature ()
- (instancetype)_initWithIdentifier:(NSString *)identifier properties:(NSData *)properties geometry:(NSArray *)geometry;
@end

@implementation MKGeoJSONFeature

- (instancetype)_initWithIdentifier:(NSString *)identifier properties:(NSData *)properties geometry:(NSArray *)geometry
{
    if ((self = [super init]))
    {
        _identifier = [identifier copy];
        _properties = [properties copy];
        _geometry = geometry != nil ? [geometry copy] : [[NSArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_identifier release];
    [_properties release];
    [_geometry release];
    [super dealloc];
}

- (NSString *)identifier
{
    return _identifier;
}

- (NSData *)properties
{
    return _properties;
}

- (NSArray<__kindof MKShape<MKGeoJSONObject> *> *)geometry
{
    return _geometry;
}

@end

// Section 3.2. "geometry" must be present and is null for an unlocated feature.
// GUESS: "properties" and "id" may be absent, and an "id" given as a number is returned as its string value.
static BOOL DarlingMKDecodeFeature(id object, NSMutableArray *features)
{
    if (![object isKindOfClass:[NSDictionary class]] || ![@"Feature" isEqual:[object objectForKey:@"type"]])
        return NO;

    NSMutableArray *shapes = [NSMutableArray array];
    id geometry = [object objectForKey:@"geometry"];
    if (geometry != [NSNull null] && !DarlingMKDecodeGeometry(geometry, shapes, 0))
        return NO;

    NSData *propertyData = nil;
    id properties = [object objectForKey:@"properties"];
    if (properties != nil && properties != [NSNull null])
    {
        if (![properties isKindOfClass:[NSDictionary class]])
            return NO;
        propertyData = [NSJSONSerialization dataWithJSONObject:properties options:0 error:NULL];
        if (propertyData == nil)
            return NO;
    }

    id identifier = [object objectForKey:@"id"];
    if (DarlingMKIsNumber(identifier))
        identifier = [identifier stringValue];
    else if (identifier != nil && ![identifier isKindOfClass:[NSString class]])
        return NO;

    [features addObject:[[[MKGeoJSONFeature alloc] _initWithIdentifier:identifier
                                                            properties:propertyData
                                                              geometry:shapes] autorelease]];
    return YES;
}

static BOOL DarlingMKDecodeObject(id object, NSMutableArray *objects)
{
    if (![object isKindOfClass:[NSDictionary class]])
        return NO;
    id type = [object objectForKey:@"type"];
    if ([@"Feature" isEqual:type])
        return DarlingMKDecodeFeature(object, objects);
    if (![@"FeatureCollection" isEqual:type])
        return DarlingMKDecodeGeometry(object, objects, 0);

    id features = [object objectForKey:@"features"];
    if (![features isKindOfClass:[NSArray class]])
        return NO;
    for (id feature in features)
    {
        if (!DarlingMKDecodeFeature(feature, objects))
            return NO;
    }
    return YES;
}

@implementation MKGeoJSONDecoder

- (NSArray<id<MKGeoJSONObject>> *)geoJSONObjectsWithData:(NSData *)data error:(NSError **)errorPtr
{
    NSError *parseError = nil;
    id json = nil;
    if ([data length] > 0)
        json = [NSJSONSerialization JSONObjectWithData:data options:0 error:&parseError];

    NSMutableArray *objects = [NSMutableArray array];
    if (json != nil && DarlingMKDecodeObject(json, objects))
        return [NSArray arrayWithArray:objects];

    // GUESS: Apple documents MKErrorDecodingFailed for this, but not its number, so the Foundation code for
    // unreadable data is returned instead.
    if (errorPtr != NULL)
    {
        NSDictionary *userInfo = parseError != nil ? @{ NSUnderlyingErrorKey : parseError } : nil;
        *errorPtr = [NSError errorWithDomain:NSCocoaErrorDomain code:NSPropertyListReadCorruptError userInfo:userInfo];
    }
    return nil;
}

@end
