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

#import <CoreImage/CIColorPolynomial.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { float c[4][4]; } Polynomial;

static void polynomial(CIPixel *pixels, long count, const void *context)
{
    const Polynomial *polynomial = context;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float *component[4] = {&p.r, &p.g, &p.b, &p.a};
        for (int k = 0; k < 4; k++) {
            const float *c = polynomial->c[k];
            float x = *component[k];
            *component[k] = c[0] + x * (c[1] + x * (c[2] + x * c[3]));
        }
        pixels[i] = CIPremultiplied(p);
    }
}

@implementation CIColorPolynomial

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0] forKey: @"inputRedCoefficients"];
    [self setValue: [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0] forKey: @"inputGreenCoefficients"];
    [self setValue: [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0] forKey: @"inputBlueCoefficients"];
    [self setValue: [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0] forKey: @"inputAlphaCoefficients"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Polynomial", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.9", kCIAttributeFilterAvailable_Mac,
        @"7", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeDefault, @"Alpha Coefficients", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputAlphaCoefficients",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeDefault, @"Blue Coefficients", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputBlueCoefficients",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeDefault, @"Green Coefficients", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputGreenCoefficients",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeDefault, @"Red Coefficients", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 1 Z: 0 W: 0], kCIAttributeIdentity, nil], @"inputRedCoefficients",
        nil];
}

- (CIImage *) outputImage {
    CIVector *vectors[4] = {inputRedCoefficients, inputGreenCoefficients, inputBlueCoefficients, inputAlphaCoefficients};
    Polynomial p;
    for (int k = 0; k < 4; k++) {
        for (int i = 0; i < 4; i++) {
            p.c[k][i] = i < [vectors[k] count] ? [vectors[k] valueAtIndex: i] : 0;
        }
    }
    // QUIRK: as for CIColorClamp, nothing is drawn outside the input's extent even when the extent reported is
    // infinite. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_color_filters
    return CIFilterMapInside(inputImage, polynomial, &p, sizeof(p));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (CIVector *) redCoefficients {
    return (CIVector *) inputRedCoefficients;
}

- (void) setRedCoefficients: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputRedCoefficients release];
    inputRedCoefficients = new;
}

- (CIVector *) greenCoefficients {
    return (CIVector *) inputGreenCoefficients;
}

- (void) setGreenCoefficients: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputGreenCoefficients release];
    inputGreenCoefficients = new;
}

- (CIVector *) blueCoefficients {
    return (CIVector *) inputBlueCoefficients;
}

- (void) setBlueCoefficients: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputBlueCoefficients release];
    inputBlueCoefficients = new;
}

- (CIVector *) alphaCoefficients {
    return (CIVector *) inputAlphaCoefficients;
}

- (void) setAlphaCoefficients: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputAlphaCoefficients release];
    inputAlphaCoefficients = new;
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
