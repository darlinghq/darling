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

#import <SceneKit/SCNMaterial.h>
#import <SceneKit/SceneKit.h>
#import <darling-stub-forwarding.h>
#import <SceneKit/SCNMaterialProperty.h>
#import <AppKit/NSColor.h>

#define SCN_MATERIAL_PROPERTIES(X) \
    X(diffuse) \
    X(ambient) \
    X(specular) \
    X(emission) \
    X(transparent) \
    X(reflective) \
    X(multiply) \
    X(normal) \
    X(displacement) \
    X(ambientOcclusion) \
    X(selfIllumination) \
    X(metalness) \
    X(roughness)

// The contents a new material has: white for the diffuse, transparent, multiply, normal and ambient occlusion
// properties, black for specular, emission, reflective, displacement, self illumination and metalness, and a dark
// gray for the ambient and roughness properties, all sRGB colors (macOS 26.7.3 and 10.14.4 agree).
static NSColor *SCNMaterialDefaultColor(CGFloat gray)
{
    return [NSColor colorWithSRGBRed:gray green:gray blue:gray alpha:1];
}

@implementation SCNMaterial

@synthesize name = _name;
@synthesize lightingModelName = _lightingModelName;
@synthesize shaderModifiers = _shaderModifiers;
@synthesize transparency = _transparency;
@synthesize doubleSided = _doubleSided;
@synthesize writesToDepthBuffer = _writesToDepthBuffer;
@synthesize readsFromDepthBuffer = _readsFromDepthBuffer;

- (instancetype)init
{
    if ((self = [super init])) {
        _lightingModelName = [SCNLightingModelBlinn copy];
        _transparency = 1;
        _writesToDepthBuffer = YES;
        _readsFromDepthBuffer = YES;
#define SCN_ALLOC(p) _##p = [[SCNMaterialProperty alloc] init];
        SCN_MATERIAL_PROPERTIES(SCN_ALLOC)
#undef SCN_ALLOC
        [_diffuse setContents:SCNMaterialDefaultColor(1)];
        [_ambient setContents:SCNMaterialDefaultColor(0.2)];
        [_specular setContents:SCNMaterialDefaultColor(0)];
        [_emission setContents:SCNMaterialDefaultColor(0)];
        [_transparent setContents:SCNMaterialDefaultColor(1)];
        [_reflective setContents:SCNMaterialDefaultColor(0)];
        [_multiply setContents:SCNMaterialDefaultColor(1)];
        [_normal setContents:SCNMaterialDefaultColor(1)];
        [_displacement setContents:SCNMaterialDefaultColor(0)];
        [_ambientOcclusion setContents:SCNMaterialDefaultColor(1)];
        [_selfIllumination setContents:SCNMaterialDefaultColor(0)];
        [_metalness setContents:SCNMaterialDefaultColor(0)];
        [_roughness setContents:SCNMaterialDefaultColor(0.2)];
    }
    return self;
}

- (void)dealloc
{
    [_name release];
    [_lightingModelName release];
#define SCN_FREE(p) [_##p release];
    SCN_MATERIAL_PROPERTIES(SCN_FREE)
#undef SCN_FREE
    [_shaderModifiers release];
    [super dealloc];
}

#define SCN_GETTER(p) - (SCNMaterialProperty *)p { return _##p; }
SCN_MATERIAL_PROPERTIES(SCN_GETTER)
#undef SCN_GETTER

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
