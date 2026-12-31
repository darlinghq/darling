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

#import <CoreImage/CIGammaAdjust.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

// GUESS: components below zero are left as they are.
static void gammaAdjust(CIPixel *pixels, long count, const void *context)
{
    float power = *(const float *) context;
    for (long i = 0; i < count; i++) {
        if (pixels[i].a == 0) {
            continue;
        }
        CIPixel p = CIStraight(pixels[i]);
        p.r = p.r < 0 ? p.r : powf(p.r, power);
        p.g = p.g < 0 ? p.g : powf(p.g, power);
        p.b = p.b < 0 ? p.b : powf(p.b, power);
        pixels[i] = CIPremultiplied(p);
    }
}

@implementation CIGammaAdjust

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 1] forKey: @"inputPower"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Gamma Adjust", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 1], kCIAttributeDefault, @"Power", kCIAttributeDisplayName, [NSNumber numberWithDouble: 1], kCIAttributeIdentity, [NSNumber numberWithDouble: 4], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0.25], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputPower",
        nil];
}

- (CIImage *) outputImage {
    float power = [inputPower floatValue];
    return CIFilterMap(inputImage, gammaAdjust, &power, sizeof(power));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (float) power {
    return [inputPower floatValue];
}

- (void) setPower: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputPower release];
    inputPower = new;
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
