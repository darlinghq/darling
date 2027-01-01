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

#import <CoreImage/CIColorMonochrome.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { float r, g, b, intensity; } Monochrome;

// The colour laid over the luminance, mixed with the input by the intensity.
static void monochrome(CIPixel *pixels, long count, const void *context)
{
    const Monochrome *m = context;
    const float color[3] = {m->r, m->g, m->b};
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float l = CILuminance(p.r, p.g, p.b);
        float *component[3] = {&p.r, &p.g, &p.b};
        for (int k = 0; k < 3; k++) {
            float one = l < 0.5f ? 2 * l * color[k] : 1 - 2 * (1 - l) * (1 - color[k]);
            *component[k] += (one - *component[k]) * m->intensity;
        }
        pixels[i] = CIPremultiplied(p);
    }
}

@implementation CIColorMonochrome

- (void) setDefaults {
    [self setValue: [CIColor colorWithRed: 0.6 green: 0.45 blue: 0.3 alpha: 1] forKey: @"inputColor"];
    [self setValue: [NSNumber numberWithDouble: 1] forKey: @"inputIntensity"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Monochrome", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorEffect, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, [CIColor colorWithRed: 0.6 green: 0.45 blue: 0.3 alpha: 1], kCIAttributeDefault, @"Color", kCIAttributeDisplayName, kCIAttributeTypeOpaqueColor, kCIAttributeType, nil], @"inputColor",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 1], kCIAttributeDefault, @"Intensity", kCIAttributeDisplayName, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 1], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputIntensity",
        nil];
}

- (CIImage *) outputImage {
    CIPixel color = CIPixelFromColor(inputColor);
    Monochrome m = {color.r, color.g, color.b, [inputIntensity floatValue]};
    return CIFilterMap(inputImage, monochrome, &m, sizeof(m));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (CIColor *) color {
    return (CIColor *) inputColor;
}

- (void) setColor: (CIColor *) value {
    id new = [(id) value retain];
    [(id) inputColor release];
    inputColor = new;
}

- (float) intensity {
    return [inputIntensity floatValue];
}

- (void) setIntensity: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputIntensity release];
    inputIntensity = new;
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
