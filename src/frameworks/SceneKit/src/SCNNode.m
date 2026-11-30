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

#import <SceneKit/SCNNode.h>
#import <darling-stub-forwarding.h>

@implementation SCNNode

@synthesize name = _name;
@synthesize light = _light;
@synthesize geometry = _geometry;
@synthesize camera = _camera;

static void SCNEnumerateDescendants(SCNNode *node, void (^block)(SCNNode *, BOOL *), BOOL *stop)
{
    for (SCNNode *child in [[[node childNodes] copy] autorelease]) {
        block(child, stop);
        if (*stop)
            return;
        SCNEnumerateDescendants(child, block, stop);
        if (*stop)
            return;
    }
}

- (instancetype)init
{
    if ((self = [super init]))
        _childNodes = [[NSMutableArray alloc] init];
    return self;
}

- (void)dealloc
{
    [_name release];
    [_childNodes release];
    [_light release];
    [_geometry release];
    [_camera release];
    [super dealloc];
}

- (NSArray *)childNodes
{
    return _childNodes;
}

- (void)addChildNode:(SCNNode *)child
{
    if (child)
        [_childNodes addObject:child];
}

- (SCNNode *)childNodeWithName:(NSString *)name recursively:(BOOL)recursively
{
    for (SCNNode *child in _childNodes) {
        if ([[child name] isEqualToString:name])
            return child;
        if (recursively) {
            SCNNode *match = [child childNodeWithName:name recursively:YES];
            if (match)
                return match;
        }
    }
    return nil;
}

- (void)enumerateChildNodesUsingBlock:(void (^)(SCNNode *, BOOL *))block
{
    if (!block)
        return;
    BOOL stop = NO;
    SCNEnumerateDescendants(self, block, &stop);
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
