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

#import <GameplayKit/GKObstacle.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static NSString *const kGKPolygonVertexCountKey = @"_vertexCount";
static NSString *const kGKPolygonVertexDataKey = @"_vertexData";

@implementation GKObstacle
@end

@implementation GKPolygonObstacle

+ (instancetype)obstacleWithPoints:(vector_float2 *)points count:(size_t)numPoints
{
    return [[[self alloc] initWithPoints:points count:numPoints] autorelease];
}

- (instancetype)init
{
    vector_float2 empty = {0.0f, 0.0f};
    return [self initWithPoints:&empty count:0];
}

- (instancetype)initWithPoints:(vector_float2 *)points count:(size_t)numPoints
{
    self = [super init];
    if (self != nil) {
        _vertices = NULL;
        _vertexCount = 0;
        if (points != NULL && numPoints > 0) {
            if (numPoints > SIZE_MAX / sizeof(vector_float2)) {
                [self release];
                return nil;
            }
            _vertices = (vector_float2 *)calloc(numPoints, sizeof(vector_float2));
            if (_vertices == NULL) {
                [self release];
                return nil;
            }
            memcpy(_vertices, points, numPoints * sizeof(vector_float2));
            _vertexCount = (NSUInteger)numPoints;
        }
    }
    return self;
}

- (void)dealloc
{
    free(_vertices);
    _vertices = NULL;
    _vertexCount = 0;
    [super dealloc];
}

- (NSUInteger)vertexCount
{
    return _vertexCount;
}

- (vector_float2)vertexAtIndex:(NSUInteger)index
{
    if (index >= _vertexCount || _vertices == NULL) {
        [NSException raise:NSRangeException
                    format:@"Index %lu out of bounds for GKPolygonObstacle with %lu vertices",
                           (unsigned long)index,
                           (unsigned long)_vertexCount];
    }
    return _vertices[index];
}

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    NSMutableData *data = [NSMutableData dataWithLength:_vertexCount * 2 * sizeof(float)];
    float *buf = (float *)[data mutableBytes];
    for (NSUInteger i = 0; i < _vertexCount; i++) {
        buf[2 * i] = _vertices[i].x;
        buf[2 * i + 1] = _vertices[i].y;
    }

    if ([coder allowsKeyedCoding]) {
        [coder encodeInteger:(NSInteger)_vertexCount forKey:kGKPolygonVertexCountKey];
        [coder encodeObject:data forKey:kGKPolygonVertexDataKey];
    } else {
        NSInteger count = (NSInteger)_vertexCount;
        [coder encodeValueOfObjCType:@encode(NSInteger) at:&count];
        [coder encodeObject:data];
    }
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    NSInteger rawCount = 0;
    id rawData = nil;

    if ([coder allowsKeyedCoding]) {
        rawCount = [coder decodeIntegerForKey:kGKPolygonVertexCountKey];
        rawData = [coder decodeObjectOfClass:[NSData class] forKey:kGKPolygonVertexDataKey];
    } else {
        [coder decodeValueOfObjCType:@encode(NSInteger) at:&rawCount];
        rawData = [coder decodeObject];
    }

    if ([coder error] != nil || rawCount < 0) {
        [self release];
        return nil;
    }

    NSUInteger count = (NSUInteger)rawCount;
    if (count == 0) {
        vector_float2 empty = {0.0f, 0.0f};
        return [self initWithPoints:&empty count:0];
    }

    if (![rawData isKindOfClass:[NSData class]] ||
        count > SIZE_MAX / (2 * sizeof(float)) ||
        [(NSData *)rawData length] != count * 2 * sizeof(float)) {
        [self release];
        return nil;
    }

    const float *buf = (const float *)[(NSData *)rawData bytes];
    vector_float2 *pts = (vector_float2 *)calloc(count, sizeof(vector_float2));
    if (pts == NULL) {
        [self release];
        return nil;
    }
    for (NSUInteger i = 0; i < count; i++) {
        pts[i] = (vector_float2){buf[2 * i], buf[2 * i + 1]};
    }

    self = [self initWithPoints:pts count:count];
    free(pts);
    return self;
}

@end
