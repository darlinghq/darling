// Copyright (C) 2026 Darling Developers
//
// The leaves of a scene archive: lights, cameras, geometry with its sources and elements, materials and
// their properties. The scene graph itself is read in SCNSceneArchive.m.

#import "SCNSceneArchive.h"
#import <SceneKit/SceneKit.h>
#import <AppKit/NSColor.h>
#import <AppKit/NSColorSpace.h>
#include <math.h>

@implementation SCNSceneArchive (Objects)

#pragma mark - Light and camera

// The color of a light is archived as four floats in linear sRGB, and SceneKit hands it back as a color in
// that space. If the system has no such color space the color is converted to sRGB's transfer curve.
- (NSColor *)colorFromLinearSRGBFloats:(const float *)rgba
{
    CGFloat components[4] = { rgba[0], rgba[1], rgba[2], rgba[3] };
    CGColorSpaceRef cgSpace = CGColorSpaceCreateWithName(kCGColorSpaceLinearSRGB);
    NSColorSpace *space = cgSpace ? [[[NSColorSpace alloc] initWithCGColorSpace:cgSpace] autorelease] : nil;
    if (cgSpace)
        CGColorSpaceRelease(cgSpace);
    if (space)
        return [NSColor colorWithColorSpace:space components:components count:4];
    for (int i = 0; i < 3; i++) {
        CGFloat v = components[i];
        components[i] = v <= 0.0031308 ? v * 12.92 : 1.055 * pow(v, 1 / 2.4) - 0.055;
    }
    return [NSColor colorWithSRGBRed:components[0] green:components[1] blue:components[2] alpha:components[3]];
}

- (SCNLight *)lightForReference:(id)reference
{
    return [self decodeReference:reference classes:[NSArray arrayWithObject:@"SCNLight"] using:^id(NSDictionary *record) {
        SCNLight *light = [[[SCNLight alloc] init] autorelease];
        NSString *type = [self stringForKey:@"type" inRecord:record];
        if (type)
            [light setType:type];
        [light setName:[self stringForKey:@"name" inRecord:record]];
        [light setIntensity:[self doubleForKey:@"intensity" inRecord:record default:[light intensity]]];
        [light setTemperature:[self doubleForKey:@"temperature" inRecord:record default:[light temperature]]];
        [light setCastsShadow:[self doubleForKey:@"castsShadow" inRecord:record default:0] != 0];
        float rgba[4];
        if ([self getFloats:rgba count:4 forKey:@"scncolor" inRecord:record])
            [light setColor:[self colorFromLinearSRGBFloats:rgba]];
        return light;
    }];
}

- (SCNCamera *)cameraForReference:(id)reference
{
    return [self decodeReference:reference classes:[NSArray arrayWithObject:@"SCNCamera"] using:^id(NSDictionary *record) {
        SCNCamera *camera = [[[SCNCamera alloc] init] autorelease];
        // The archive keeps a vertical and a horizontal field of view; fieldOfView is the vertical one, and zero means unset.
        double fov = [self doubleForKey:@"yFov" inRecord:record default:0];
        if (fov != 0)
            [camera setFieldOfView:fov];
        [camera setZNear:[self doubleForKey:@"zNear" inRecord:record default:[camera zNear]]];
        [camera setZFar:[self doubleForKey:@"zFar" inRecord:record default:[camera zFar]]];
        [camera setUsesOrthographicProjection:[self doubleForKey:@"usesOrthographicProjection" inRecord:record default:0] != 0];
        [camera setOrthographicScale:[self doubleForKey:@"orthographicScale" inRecord:record default:[camera orthographicScale]]];
        return camera;
    }];
}

#pragma mark - Geometry

- (SCNGeometrySource *)sourceForReference:(id)reference
{
    return [self decodeReference:reference classes:[NSArray arrayWithObject:@"SCNGeometrySource"] using:^id(NSDictionary *record) {
        NSData *data = [self dataForKey:@"data" inRecord:record];
        NSString *semantic = [self stringForKey:@"semantic" inRecord:record];
        if (!data || !semantic)
            return nil;
        return [SCNGeometrySource geometrySourceWithData:data
                                                semantic:semantic
                                             vectorCount:[self integerForKey:@"vectorCount" inRecord:record default:0]
                                         floatComponents:[self integerForKey:@"floatComponents" inRecord:record default:0] != 0
                                     componentsPerVector:[self integerForKey:@"componentsPerVector" inRecord:record default:0]
                                       bytesPerComponent:[self integerForKey:@"bytesPerComponent" inRecord:record default:0]
                                              dataOffset:[self integerForKey:@"dataOffset" inRecord:record default:0]
                                              dataStride:[self integerForKey:@"dataStride" inRecord:record default:0]];
    }];
}

- (SCNGeometryElement *)elementForReference:(id)reference
{
    return [self decodeReference:reference classes:[NSArray arrayWithObject:@"SCNGeometryElement"] using:^id(NSDictionary *record) {
        NSData *data = [self dataForKey:@"elementData" inRecord:record];
        if (!data)
            return nil;
        return [SCNGeometryElement geometryElementWithData:data
                                             primitiveType:(SCNGeometryPrimitiveType)[self integerForKey:@"primitiveType" inRecord:record default:0]
                                            primitiveCount:[self integerForKey:@"primitiveCount" inRecord:record default:0]
                                             bytesPerIndex:[self integerForKey:@"bytesPerIndex" inRecord:record default:0]];
    }];
}

- (SCNGeometry *)geometryForReference:(id)reference
{
    NSArray *classNames = [NSArray arrayWithObjects:@"SCNGeometry", @"SCNPlane", @"SCNCapsule", nil];
    return [self decodeReference:reference classes:classNames using:^id(NSDictionary *record) {
        // Sources are stored per semantic, under keys that start with kGeometrySourceSemantic.
        NSMutableArray *sources = [NSMutableArray array];
        for (NSString *key in [[record allKeys] sortedArrayUsingSelector:@selector(compare:)]) {
            if (![key hasPrefix:@"kGeometrySourceSemantic"])
                continue;
            for (id sourceReference in [self itemsForReference:[record objectForKey:key]]) {
                SCNGeometrySource *source = [self sourceForReference:sourceReference];
                if (source && ![sources containsObject:source])
                    [sources addObject:source];
            }
        }
        NSMutableArray *elements = [NSMutableArray array];
        for (id elementReference in [self itemsForReference:[record objectForKey:@"elements"]]) {
            SCNGeometryElement *element = [self elementForReference:elementReference];
            if (element)
                [elements addObject:element];
        }

        NSString *className = [self classNameOfRecord:record];
        SCNGeometry *geometry;
        if ([className isEqualToString:@"SCNPlane"]) {
            geometry = [SCNPlane planeWithWidth:[self doubleForKey:@"width" inRecord:record default:1]
                                         height:[self doubleForKey:@"height" inRecord:record default:1]];
        } else if ([className isEqualToString:@"SCNCapsule"]) {
            geometry = [SCNCapsule capsuleWithCapRadius:[self doubleForKey:@"capsulecapRadius" inRecord:record default:0.5]
                                                 height:[self doubleForKey:@"capsuleheight" inRecord:record default:2]];
        } else {
            geometry = [SCNGeometry geometryWithSources:sources elements:elements];
        }
        [geometry setName:[self stringForKey:@"name" inRecord:record]];

        NSMutableArray *materials = [NSMutableArray array];
        for (id materialReference in [self itemsForReference:[record objectForKey:@"materials"]]) {
            SCNMaterial *material = [self materialForReference:materialReference];
            if (material)
                [materials addObject:material];
        }
        [geometry setMaterials:materials];
        return geometry;
    }];
}

#pragma mark - Materials

- (id)contentsOfPropertyRecord:(NSDictionary *)record
{
    NSNumber *number = [self numberForKey:@"float" inRecord:record];
    if (number)
        return number;
    return [self colorForReference:[record objectForKey:@"color"]];
}

- (SCNMaterial *)materialForReference:(id)reference
{
    return [self decodeReference:reference classes:[NSArray arrayWithObject:@"SCNMaterial"] using:^id(NSDictionary *record) {
        SCNMaterial *material = [[[SCNMaterial alloc] init] autorelease];
        [material setName:[self stringForKey:@"name" inRecord:record]];
        NSString *lightingModel = [self stringForKey:@"lightingModelName" inRecord:record];
        if (lightingModel)
            [material setLightingModelName:lightingModel];
        [material setTransparency:[self doubleForKey:@"transparency" inRecord:record default:1]];
        [material setDoubleSided:[self doubleForKey:@"doubleSided" inRecord:record default:0] != 0];
        [material setWritesToDepthBuffer:[self doubleForKey:@"writesToDepthBuffer" inRecord:record default:1] != 0];
        [material setReadsFromDepthBuffer:[self doubleForKey:@"readsFromDepthBuffer" inRecord:record default:1] != 0];

        NSArray *propertyNames = [NSArray arrayWithObjects:@"diffuse", @"ambient", @"specular", @"emission", @"transparent",
            @"reflective", @"multiply", @"normal", @"displacement", @"ambientOcclusion", @"selfIllumination", @"metalness",
            @"roughness", nil];
        for (NSString *propertyName in propertyNames) {
            id propertyReference = [record objectForKey:propertyName];
            NSDictionary *propertyRecord = [self recordForReference:propertyReference
                                                            classes:[NSArray arrayWithObject:@"SCNMaterialProperty"]];
            if (!propertyRecord)
                continue;
            SCNMaterialProperty *property = [material valueForKey:propertyName];
            [property setContents:[self contentsOfPropertyRecord:propertyRecord]];
            [property setIntensity:[self doubleForKey:@"intensity" inRecord:propertyRecord default:1]];
        }
        return material;
    }];
}

@end
