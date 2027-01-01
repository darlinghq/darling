/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel
 Copyright (C) 2026 Lubos Dolezel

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

#import <CoreImage/CIColorCubeWithColorSpace.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

@implementation CIColorCubeWithColorSpace

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 2] forKey: @"inputCubeDimension"];
    [self setValue: CIFilterIdentityCube() forKey: @"inputCubeData"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Cube with ColorSpace", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorEffect, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.9", kCIAttributeFilterAvailable_Mac,
        @"7", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSObject", kCIAttributeClass, @"Color Space", kCIAttributeDisplayName, nil], @"inputColorSpace",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSData", kCIAttributeClass, CIFilterIdentityCube(), kCIAttributeDefault, @"Cube Data", kCIAttributeDisplayName, CIFilterIdentityCube(), kCIAttributeIdentity, nil], @"inputCubeData",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 2], kCIAttributeDefault, @"Cube Dimension", kCIAttributeDisplayName, [NSNumber numberWithDouble: 2], kCIAttributeIdentity, [NSNumber numberWithDouble: 128], kCIAttributeMax, [NSNumber numberWithDouble: 2], kCIAttributeMin, kCIAttributeTypeCount, kCIAttributeType, nil], @"inputCubeDimension",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, @"Extrapolate", kCIAttributeDisplayName, nil], @"inputExtrapolate",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        nil];
}

- (CIImage *) outputImage {
    return CIFilterColorCube(inputImage, inputCubeDimension, inputCubeData, (CGColorSpaceRef) inputColorSpace);
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (float) cubeDimension {
    return [inputCubeDimension floatValue];
}

- (void) setCubeDimension: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputCubeDimension release];
    inputCubeDimension = new;
}

- (NSData *) cubeData {
    return (NSData *) inputCubeData;
}

- (void) setCubeData: (NSData *) value {
    id new = [(id) value retain];
    [(id) inputCubeData release];
    inputCubeData = new;
}

- (bool) extrapolate {
    return [inputExtrapolate boolValue];
}

- (void) setExtrapolate: (bool) value {
    id new = [[NSNumber numberWithBool: value] retain];
    [inputExtrapolate release];
    inputExtrapolate = new;
}

- (CGColorSpaceRef) colorSpace {
    return (CGColorSpaceRef) inputColorSpace;
}

- (void) setColorSpace: (CGColorSpaceRef) value {
    id new = [(id) value retain];
    [(id) inputColorSpace release];
    inputColorSpace = new;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
