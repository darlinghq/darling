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
#import <SceneKit/SCNGeometry.h>
#import <darling-stub-forwarding.h>
#include <math.h>

// Matrices are the Core Animation ones: points are row vectors, the translation is in the fourth row.
static SCNMatrix4 SCNTransformFromComponents(SCNVector3 t, SCNVector4 q, SCNVector3 s)
{
    CGFloat x = q.x, y = q.y, z = q.z, w = q.w;
    CGFloat norm = sqrt(x * x + y * y + z * z + w * w);
    if (norm > 0) {
        x /= norm; y /= norm; z /= norm; w /= norm;
    } else {
        x = y = z = 0; w = 1;
    }
    SCNMatrix4 m = SCNMatrix4Identity;
    m.m11 = s.x * (1 - 2 * (y * y + z * z)); m.m12 = s.x * 2 * (x * y + z * w); m.m13 = s.x * 2 * (x * z - y * w);
    m.m21 = s.y * 2 * (x * y - z * w); m.m22 = s.y * (1 - 2 * (x * x + z * z)); m.m23 = s.y * 2 * (y * z + x * w);
    m.m31 = s.z * 2 * (x * z + y * w); m.m32 = s.z * 2 * (y * z - x * w); m.m33 = s.z * (1 - 2 * (x * x + y * y));
    m.m41 = t.x; m.m42 = t.y; m.m43 = t.z;
    return m;
}

// The inverse of SCNTransformFromComponents for matrices made of a translation, a rotation and a scale. A
// mirroring matrix is reported as a negative x scale. An axis scaled to zero has no direction left and keeps
// the matching axis of the identity rotation.
static void SCNComponentsFromTransform(SCNMatrix4 m, SCNVector3 *t, SCNVector4 *q, SCNVector3 *s)
{
    CGFloat sx = sqrt(m.m11 * m.m11 + m.m12 * m.m12 + m.m13 * m.m13);
    CGFloat sy = sqrt(m.m21 * m.m21 + m.m22 * m.m22 + m.m23 * m.m23);
    CGFloat sz = sqrt(m.m31 * m.m31 + m.m32 * m.m32 + m.m33 * m.m33);
    CGFloat det = m.m11 * (m.m22 * m.m33 - m.m23 * m.m32) - m.m12 * (m.m21 * m.m33 - m.m23 * m.m31)
                + m.m13 * (m.m21 * m.m32 - m.m22 * m.m31);
    CGFloat r11 = sx > 0 ? m.m11 / sx : 1, r12 = sx > 0 ? m.m12 / sx : 0, r13 = sx > 0 ? m.m13 / sx : 0;
    CGFloat r21 = sy > 0 ? m.m21 / sy : 0, r22 = sy > 0 ? m.m22 / sy : 1, r23 = sy > 0 ? m.m23 / sy : 0;
    CGFloat r31 = sz > 0 ? m.m31 / sz : 0, r32 = sz > 0 ? m.m32 / sz : 0, r33 = sz > 0 ? m.m33 / sz : 1;
    if (det < 0) {
        sx = -sx;
        r11 = -r11; r12 = -r12; r13 = -r13;
    }

    CGFloat trace = r11 + r22 + r33, qx, qy, qz, qw, k;
    if (trace > 0) {
        k = sqrt(trace + 1) * 2;
        qw = k / 4; qx = (r23 - r32) / k; qy = (r31 - r13) / k; qz = (r12 - r21) / k;
    } else if (r11 > r22 && r11 > r33) {
        k = sqrt(1 + r11 - r22 - r33) * 2;
        qw = (r23 - r32) / k; qx = k / 4; qy = (r21 + r12) / k; qz = (r31 + r13) / k;
    } else if (r22 > r33) {
        k = sqrt(1 + r22 - r11 - r33) * 2;
        qw = (r31 - r13) / k; qx = (r21 + r12) / k; qy = k / 4; qz = (r32 + r23) / k;
    } else {
        k = sqrt(1 + r33 - r11 - r22) * 2;
        qw = (r12 - r21) / k; qx = (r31 + r13) / k; qy = (r32 + r23) / k; qz = k / 4;
    }
    *t = (SCNVector3){ m.m41, m.m42, m.m43 };
    *q = (SCNVector4){ qx, qy, qz, qw };
    *s = (SCNVector3){ sx, sy, sz };
}

static SCNVector3 SCNTransformPoint(SCNMatrix4 m, SCNVector3 p)
{
    return (SCNVector3){
        p.x * m.m11 + p.y * m.m21 + p.z * m.m31 + m.m41,
        p.x * m.m12 + p.y * m.m22 + p.z * m.m32 + m.m42,
        p.x * m.m13 + p.y * m.m23 + p.z * m.m33 + m.m43,
    };
}

@implementation SCNNode

@synthesize name = _name;
@synthesize parentNode = _parentNode;
@synthesize light = _light;
@synthesize geometry = _geometry;
@synthesize camera = _camera;
@synthesize hidden = _hidden;
@synthesize opacity = _opacity;
@synthesize castsShadow = _castsShadow;
@synthesize categoryBitMask = _categoryBitMask;
@synthesize renderingOrder = _renderingOrder;
@synthesize position = _position;
@synthesize scale = _scale;
@synthesize orientation = _orientation;

static void SCNEnumerateDescendants(SCNNode *node, void (^block)(SCNNode *, BOOL *), BOOL *stop)
{
    for (SCNNode *child in [node childNodes]) {
        block(child, stop);
        if (*stop)
            return;
        SCNEnumerateDescendants(child, block, stop);
        if (*stop)
            return;
    }
}

+ (instancetype)node
{
    return [[[self alloc] init] autorelease];
}

- (instancetype)init
{
    if ((self = [super init])) {
        _childNodes = [[NSMutableArray alloc] init];
        _orientation = (SCNVector4){ 0, 0, 0, 1 };
        _scale = (SCNVector3){ 1, 1, 1 };
        _opacity = 1;
        _categoryBitMask = 1;
        _castsShadow = YES;
    }
    return self;
}

- (void)dealloc
{
    for (SCNNode *child in _childNodes)
        child->_parentNode = nil;
    [_name release];
    [_childNodes release];
    [_light release];
    [_geometry release];
    [_camera release];
    [super dealloc];
}

- (NSArray *)childNodes
{
    return [[_childNodes copy] autorelease];
}

- (void)addChildNode:(SCNNode *)child
{
    if (!child)
        return;
    for (SCNNode *ancestor = self; ancestor; ancestor = ancestor->_parentNode) {
        if (ancestor == child)
            [NSException raise:NSInvalidArgumentException format:@"SCNNode: a node cannot be added below itself"];
    }
    [child removeFromParentNode];
    [_childNodes addObject:child];
    child->_parentNode = self;
}

- (void)removeFromParentNode
{
    SCNNode *parent = _parentNode;
    if (!parent)
        return;
    _parentNode = nil;
    // The parent's array may hold the last reference.
    [[self retain] autorelease];
    [parent->_childNodes removeObjectIdenticalTo:self];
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

- (SCNMatrix4)transform
{
    return SCNTransformFromComponents(_position, _orientation, _scale);
}

- (void)setTransform:(SCNMatrix4)transform
{
    SCNComponentsFromTransform(transform, &_position, &_orientation, &_scale);
}

- (SCNVector4)rotation
{
    CGFloat length = sqrt(_orientation.x * _orientation.x + _orientation.y * _orientation.y + _orientation.z * _orientation.z);
    if (length == 0)
        return SCNVector4Zero;
    return (SCNVector4){ _orientation.x / length, _orientation.y / length, _orientation.z / length,
                         2 * atan2(length, _orientation.w) };
}

- (void)setRotation:(SCNVector4)rotation
{
    CGFloat length = sqrt(rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z);
    if (length == 0 || rotation.w == 0) {
        _orientation = (SCNVector4){ 0, 0, 0, 1 };
        return;
    }
    CGFloat s = sin(rotation.w / 2) / length;
    _orientation = (SCNVector4){ rotation.x * s, rotation.y * s, rotation.z * s, cos(rotation.w / 2) };
}

- (SCNMatrix4)worldTransform
{
    SCNMatrix4 world = [self transform];
    return _parentNode ? SCNMatrix4Mult(world, [_parentNode worldTransform]) : world;
}

- (void)setWorldTransform:(SCNMatrix4)worldTransform
{
    [self setTransform:_parentNode ? SCNMatrix4Mult(worldTransform, SCNMatrix4Invert([_parentNode worldTransform]))
                                   : worldTransform];
}

- (SCNVector3)worldPosition
{
    SCNMatrix4 world = [self worldTransform];
    return (SCNVector3){ world.m41, world.m42, world.m43 };
}

- (void)setWorldPosition:(SCNVector3)worldPosition
{
    _position = _parentNode ? SCNTransformPoint(SCNMatrix4Invert([_parentNode worldTransform]), worldPosition)
                            : worldPosition;
}

- (SCNVector4)worldOrientation
{
    SCNVector3 t, s;
    SCNVector4 q;
    SCNComponentsFromTransform([self worldTransform], &t, &q, &s);
    return q;
}

- (void)setWorldOrientation:(SCNVector4)worldOrientation
{
    SCNVector3 t, s;
    SCNVector4 q;
    SCNComponentsFromTransform([self worldTransform], &t, &q, &s);
    [self setWorldTransform:SCNTransformFromComponents(t, worldOrientation, s)];
}

- (SCNVector3)convertPosition:(SCNVector3)position toNode:(SCNNode *)node
{
    SCNVector3 world = SCNTransformPoint([self worldTransform], position);
    return node ? SCNTransformPoint(SCNMatrix4Invert([node worldTransform]), world) : world;
}

- (SCNVector3)convertPosition:(SCNVector3)position fromNode:(SCNNode *)node
{
    SCNVector3 world = node ? SCNTransformPoint([node worldTransform], position) : position;
    return SCNTransformPoint(SCNMatrix4Invert([self worldTransform]), world);
}

// The geometry's box and the boxes of the child nodes, in this node's space. A rotated child contributes the
// axis-aligned box around its transformed corners.
// https://developer.apple.com/documentation/scenekit/scnboundingvolume
- (BOOL)getBoundingBoxMin:(SCNVector3 *)min max:(SCNVector3 *)max
{
    SCNVector3 low = _boundingBoxMin, high = _boundingBoxMax;
    BOOL found = _hasBoundingBoxOverride;
    if (!found) {
        low = high = SCNVector3Zero;
        // SCNBox, SCNSphere and the other class stubs are not SCNGeometry subclasses here and have no volume;
        // SCNPlane and SCNCapsule are, and are measured from their dimensions.
        if ([_geometry respondsToSelector:@selector(getBoundingBoxMin:max:)])
            found = [_geometry getBoundingBoxMin:&low max:&high];
        for (SCNNode *child in _childNodes) {
            SCNVector3 childLow, childHigh;
            if (![child getBoundingBoxMin:&childLow max:&childHigh])
                continue;
            SCNMatrix4 transform = [child transform];
            for (int corner = 0; corner < 8; corner++) {
                SCNVector3 p = SCNTransformPoint(transform, (SCNVector3){
                    corner & 1 ? childHigh.x : childLow.x,
                    corner & 2 ? childHigh.y : childLow.y,
                    corner & 4 ? childHigh.z : childLow.z });
                if (!found) {
                    low = high = p;
                    found = YES;
                }
                low = (SCNVector3){ fmin(low.x, p.x), fmin(low.y, p.y), fmin(low.z, p.z) };
                high = (SCNVector3){ fmax(high.x, p.x), fmax(high.y, p.y), fmax(high.z, p.z) };
            }
        }
    }
    if (min)
        *min = found ? low : SCNVector3Zero;
    if (max)
        *max = found ? high : SCNVector3Zero;
    return found;
}

// A node with nothing but a geometry has the geometry's sphere. GUESS: otherwise the sphere around the box.
- (BOOL)getBoundingSphereCenter:(SCNVector3 *)center radius:(CGFloat *)radius
{
    if (!_hasBoundingBoxOverride && [_childNodes count] == 0
        && [_geometry respondsToSelector:@selector(getBoundingSphereCenter:radius:)])
        return [_geometry getBoundingSphereCenter:center radius:radius];

    SCNVector3 low, high;
    BOOL found = [self getBoundingBoxMin:&low max:&high];
    if (center)
        *center = (SCNVector3){ (low.x + high.x) / 2, (low.y + high.y) / 2, (low.z + high.z) / 2 };
    if (radius) {
        CGFloat x = high.x - low.x, y = high.y - low.y, z = high.z - low.z;
        *radius = sqrt(x * x + y * y + z * z) / 2;
    }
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
