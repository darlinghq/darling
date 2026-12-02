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
#import <darling-stub-forwarding.h>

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
