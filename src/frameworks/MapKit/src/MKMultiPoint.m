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

#import "MKMultiPointInternal.h"
#include <stdlib.h>
#include <string.h>

@implementation MKMultiPoint

- (instancetype)_initWithCoordinates:(const CLLocationCoordinate2D *)coords count:(NSUInteger)count
{
    if ((self = [super init]) && count > 0)
    {
        if (coords == NULL)
        {
            [self release];
            return nil;
        }
        _coordinates = calloc(count, sizeof(*_coordinates));
        if (_coordinates == NULL)
        {
            [self release];
            return nil;
        }
        memcpy(_coordinates, coords, count * sizeof(*_coordinates));
        _pointCount = count;
    }
    return self;
}

- (void)dealloc
{
    free(_coordinates);
    [super dealloc];
}

- (NSUInteger)pointCount
{
    return _pointCount;
}

// GUESS: a range past the end raises, as -[NSArray getObjects:range:] does.
- (void)getCoordinates:(CLLocationCoordinate2D *)coords range:(NSRange)range
{
    if (range.location > _pointCount || range.length > _pointCount - range.location)
    {
        [NSException raise:NSRangeException
                    format:@"%@: range %@ is outside the %lu points", NSStringFromSelector(_cmd),
                           NSStringFromRange(range), (unsigned long)_pointCount];
    }
    if (range.length > 0)
    {
        if (coords == NULL)
            [NSException raise:NSInvalidArgumentException format:@"%@: coords is NULL", NSStringFromSelector(_cmd)];
        memcpy(coords, _coordinates + range.location, range.length * sizeof(*coords));
    }
}

- (void)_extendBounds:(DarlingMKBounds *)bounds
{
    for (NSUInteger i = 0; i < _pointCount; i++)
    {
        bounds->minLatitude = fmin(bounds->minLatitude, _coordinates[i].latitude);
        bounds->maxLatitude = fmax(bounds->maxLatitude, _coordinates[i].latitude);
        bounds->minLongitude = fmin(bounds->minLongitude, _coordinates[i].longitude);
        bounds->maxLongitude = fmax(bounds->maxLongitude, _coordinates[i].longitude);
    }
}

- (CLLocationCoordinate2D)coordinate
{
    DarlingMKBounds bounds = DarlingMKEmptyBounds();
    [self _extendBounds:&bounds];
    return DarlingMKBoundsCenter(bounds);
}

@end
