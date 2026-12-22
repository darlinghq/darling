/*
 This file is part of Darling.

 Copyright (C) 2023 Darling Team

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

#import <SceneKit/SCNGeometry.h>
#import <SceneKit/SCNGeometrySource.h>
#import <SceneKit/SCNGeometryElement.h>
#import <SceneKit/SceneKit.h>
#import <darling-stub-forwarding.h>
#include <math.h>
#include <string.h>

// Calls block with each vertex of the first vertex source. Returns NO, without calling it, if there is none or
// its layout is not one of 32 or 64-bit floats that lies inside its data.
static BOOL SCNEnumerateVertices(SCNGeometry *geometry, void (^block)(SCNVector3 vertex))
{
    SCNGeometrySource *source =
        [[geometry geometrySourcesForSemantic:SCNGeometrySourceSemanticVertex] firstObject];
    NSInteger count = [source vectorCount], components = [source componentsPerVector];
    NSInteger size = [source bytesPerComponent], offset = [source dataOffset], stride = [source dataStride];
    NSInteger length = [[source data] length];
    if (!source || ![source floatComponents] || (size != sizeof(float) && size != sizeof(double)))
        return NO;
    if (count <= 0 || components < 2 || offset < 0 || (count > 1 && stride <= 0))
        return NO;
    NSInteger used = (components < 3 ? components : 3) * size;
    if (offset > length - used || (count > 1 && count - 1 > (length - used - offset) / stride))
        return NO;

    const char *bytes = [[source data] bytes];
    for (NSInteger i = 0; i < count; i++) {
        CGFloat v[3] = { 0, 0, 0 };
        for (NSInteger c = 0; c < used / size; c++) {
            const char *component = bytes + offset + i * stride + c * size;
            if (size == sizeof(float)) {
                float value;
                memcpy(&value, component, sizeof(value));
                v[c] = value;
            } else {
                double value;
                memcpy(&value, component, sizeof(value));
                v[c] = value;
            }
        }
        block((SCNVector3){ v[0], v[1], v[2] });
    }
    return YES;
}

@implementation SCNGeometry

@synthesize name = _name;
@synthesize materials = _materials;
@synthesize geometrySources = _geometrySources;
@synthesize elements = _elements;

+ (instancetype)geometryWithSources:(NSArray *)sources elements:(NSArray *)elements
{
    SCNGeometry *geometry = [[[self alloc] init] autorelease];
    geometry->_geometrySources = [sources copy];
    geometry->_elements = [elements copy];
    return geometry;
}

- (void)dealloc
{
    [_name release];
    [_materials release];
    [_geometrySources release];
    [_elements release];
    [super dealloc];
}

- (SCNMaterial *)firstMaterial
{
    return [_materials firstObject];
}

- (void)setFirstMaterial:(SCNMaterial *)firstMaterial
{
    NSMutableArray *materials = [NSMutableArray arrayWithArray:_materials];
    if (!firstMaterial) {
        if ([materials count])
            [materials removeObjectAtIndex:0];
    } else if ([materials count]) {
        [materials replaceObjectAtIndex:0 withObject:firstMaterial];
    } else {
        [materials addObject:firstMaterial];
    }
    [self setMaterials:materials];
}

- (NSInteger)geometryElementCount
{
    return [_elements count];
}

- (SCNGeometryElement *)geometryElementAtIndex:(NSInteger)elementIndex
{
    return elementIndex >= 0 && (NSUInteger)elementIndex < [_elements count] ? [_elements objectAtIndex:elementIndex] : nil;
}

- (NSArray *)geometrySourcesForSemantic:(NSString *)semantic
{
    NSMutableArray *matches = [NSMutableArray array];
    for (SCNGeometrySource *source in _geometrySources) {
        if ([[source semantic] isEqualToString:semantic])
            [matches addObject:source];
    }
    return matches;
}

- (BOOL)getBoundingBoxMin:(SCNVector3 *)min max:(SCNVector3 *)max
{
    __block SCNVector3 low = _boundingBoxMin, high = _boundingBoxMax;
    BOOL found = _hasBoundingBoxOverride;
    if (!found) {
        __block BOOL first = YES;
        found = SCNEnumerateVertices(self, ^(SCNVector3 v) {
            if (first) {
                low = high = v;
                first = NO;
                return;
            }
            low = (SCNVector3){ fmin(low.x, v.x), fmin(low.y, v.y), fmin(low.z, v.z) };
            high = (SCNVector3){ fmax(high.x, v.x), fmax(high.y, v.y), fmax(high.z, v.z) };
        });
    }
    if (min)
        *min = found ? low : SCNVector3Zero;
    if (max)
        *max = found ? high : SCNVector3Zero;
    return found;
}

// The documentation asks for the smallest enclosing sphere and does not say how SceneKit finds it.
// GUESS: centred on the bounding box, reaching the farthest vertex (a box corner when the box is overridden).
- (BOOL)getBoundingSphereCenter:(SCNVector3 *)center radius:(CGFloat *)radius
{
    SCNVector3 low, high;
    BOOL found = [self getBoundingBoxMin:&low max:&high];
    SCNVector3 middle = { (low.x + high.x) / 2, (low.y + high.y) / 2, (low.z + high.z) / 2 };
    __block CGFloat farthest = 0;
    void (^measure)(SCNVector3) = ^(SCNVector3 v) {
        CGFloat x = v.x - middle.x, y = v.y - middle.y, z = v.z - middle.z;
        farthest = fmax(farthest, sqrt(x * x + y * y + z * z));
    };
    if (found) {
        if (_hasBoundingBoxOverride)
            measure(high);
        else
            SCNEnumerateVertices(self, measure);
    }
    if (center)
        *center = middle;
    if (radius)
        *radius = farthest;
    return found;
}

- (void)setBoundingBoxMin:(SCNVector3 *)min max:(SCNVector3 *)max
{
    _hasBoundingBoxOverride = min && max;
    if (_hasBoundingBoxOverride) {
        _boundingBoxMin = *min;
        _boundingBoxMax = *max;
    }
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
