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

#import <CoreImage/CIColorClamp.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { float low[4], high[4]; } Limits;

static void clampColor(CIPixel *pixels, long count, const void *context)
{
    const Limits *limits = context;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float *component[4] = {&p.r, &p.g, &p.b, &p.a};
        for (int k = 0; k < 4; k++) {
            *component[k] = fminf(fmaxf(*component[k], limits->low[k]), limits->high[k]);
        }
        pixels[i] = CIPremultiplied(p);
    }
}

@implementation CIColorClamp

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0] forKey: @"inputMinComponents"];
    [self setValue: [CIVector vectorWithX: 1 Y: 1 Z: 1 W: 1] forKey: @"inputMaxComponents"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Clamp", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.9", kCIAttributeFilterAvailable_Mac,
        @"7", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 1 Y: 1 Z: 1 W: 1], kCIAttributeDefault, @"Max Components", kCIAttributeDisplayName, nil], @"inputMaxComponents",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0], kCIAttributeDefault, @"Min Components", kCIAttributeDisplayName, nil], @"inputMinComponents",
        nil];
}

- (CIImage *) outputImage {
    Limits limits;
    for (int k = 0; k < 4; k++) {
        limits.low[k] = k < [inputMinComponents count] ? [inputMinComponents valueAtIndex: k] : 0;
        limits.high[k] = k < [inputMaxComponents count] ? [inputMaxComponents valueAtIndex: k] : 0;
    }
    // QUIRK: a result that would not be clear outside the input has an infinite extent, but nothing is drawn there.
    // Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_color_filters
    return CIFilterMapInside(inputImage, clampColor, &limits, sizeof(limits));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (CIVector *) minComponents {
    return (CIVector *) inputMinComponents;
}

- (void) setMinComponents: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputMinComponents release];
    inputMinComponents = new;
}

- (CIVector *) maxComponents {
    return (CIVector *) inputMaxComponents;
}

- (void) setMaxComponents: (CIVector *) value {
    id new = [(id) value retain];
    [(id) inputMaxComponents release];
    inputMaxComponents = new;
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
