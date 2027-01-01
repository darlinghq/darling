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

#import <CoreImage/CIColorMatrix.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { float m[5][4]; } Matrix;

// Each output component is the product of its vector and the straight colour and alpha, plus the bias.
static void matrix(CIPixel *pixels, long count, const void *context)
{
    const Matrix *m = context;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float out[4];
        for (int k = 0; k < 4; k++) {
            out[k] = m->m[k][0] * p.r + m->m[k][1] * p.g + m->m[k][2] * p.b + m->m[k][3] * p.a + m->m[4][k];
        }
        CIPixel result = {out[0], out[1], out[2], out[3]};
        pixels[i] = CIPremultiplied(result);
    }
}

@implementation CIColorMatrix

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 1 Y: 0 Z: 0 W: 0] forKey: @"inputRVector"];
    [self setValue: [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0] forKey: @"inputGVector"];
    [self setValue: [CIVector vectorWithX: 0 Y: 0 Z: 1 W: 0] forKey: @"inputBVector"];
    [self setValue: [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 1] forKey: @"inputAVector"];
    [self setValue: [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0] forKey: @"inputBiasVector"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Matrix", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 1], kCIAttributeDefault, @"Alpha Vector", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 1], kCIAttributeIdentity, nil], @"inputAVector",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 0 Z: 1 W: 0], kCIAttributeDefault, @"Blue Vector", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 0 Z: 1 W: 0], kCIAttributeIdentity, nil], @"inputBVector",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0], kCIAttributeDefault, @"Bias Vector", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputBiasVector",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeDefault, @"Green Vector", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputGVector",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 1 Y: 0 Z: 0 W: 0], kCIAttributeDefault, @"Red Vector", kCIAttributeDisplayName, [CIVector vectorWithX: 1 Y: 0 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputRVector",
        nil];
}

- (CIImage *) outputImage {
    CIVector *vectors[5] = {inputRVector, inputGVector, inputBVector, inputAVector, inputBiasVector};
    Matrix m;
    for (int k = 0; k < 5; k++) {
        for (int i = 0; i < 4; i++) {
            m.m[k][i] = i < [vectors[k] count] ? [vectors[k] valueAtIndex: i] : 0;
        }
    }
    return CIFilterMap(inputImage, matrix, &m, sizeof(m));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (CIVector *) RVector {
    return (CIVector *) inputRVector;
}

- (void) setRVector: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputRVector release];
    inputRVector = new;
}

- (CIVector *) GVector {
    return (CIVector *) inputGVector;
}

- (void) setGVector: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputGVector release];
    inputGVector = new;
}

- (CIVector *) BVector {
    return (CIVector *) inputBVector;
}

- (void) setBVector: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputBVector release];
    inputBVector = new;
}

- (CIVector *) AVector {
    return (CIVector *) inputAVector;
}

- (void) setAVector: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputAVector release];
    inputAVector = new;
}

- (CIVector *) biasVector {
    return (CIVector *) inputBiasVector;
}

- (void) setBiasVector: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputBiasVector release];
    inputBiasVector = new;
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
