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

// Sections refer to RFC 7946.

static BOOL DarlingMKIsNumber(id value)
{
    return [value isKindOfClass:[NSNumber class]] && value != (id)@YES && value != (id)@NO;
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
    *coordinate = CLLocationCoordinate2DMake([[value objectAtIndex:1] doubleValue], [[value objectAtIndex:0] doubleValue]);
    return YES;
}

// An array of positions as packed CLLocationCoordinate2D, or nil when any element is not a position.
static NSData *DarlingMKPositions(id value)
{
    if (![value isKindOfClass:[NSArray class]])
        return nil;
    NSMutableData *data = [NSMutableData dataWithLength:[value count] * sizeof(CLLocationCoordinate2D)];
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

// The parts of a MultiLineString, or nil when any of them is malformed.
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
static BOOL DarlingMKDecodeGeometry(id geometry, NSMutableArray *shapes)
{
    if (![geometry isKindOfClass:[NSDictionary class]])
        return NO;
    id type = [geometry objectForKey:@"type"];

    if ([@"GeometryCollection" isEqual:type])
    {
        id geometries = [geometry objectForKey:@"geometries"];
        if (![geometries isKindOfClass:[NSArray class]])
            return NO;
        for (id member in geometries)
        {
            if (!DarlingMKDecodeGeometry(member, shapes))
                return NO;
        }
        return YES;
    }

    BOOL point = [@"Point" isEqual:type];
    BOOL multiPoint = [@"MultiPoint" isEqual:type];
    BOOL lineString = [@"LineString" isEqual:type];
    BOOL multiLineString = [@"MultiLineString" isEqual:type];
    id coordinates = [geometry objectForKey:@"coordinates"];
    if (!(point || multiPoint || lineString || multiLineString)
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
    else
    {
        NSArray *lines = DarlingMKParts(coordinates, DarlingMKPolylineFromArray);
        if (lines != nil)
            shape = [[[MKMultiPolyline alloc] initWithPolylines:lines] autorelease];
    }
    if (shape == nil)
        return NO;
    [shapes addObject:shape];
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
    if (json != nil && DarlingMKDecodeGeometry(json, objects))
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
