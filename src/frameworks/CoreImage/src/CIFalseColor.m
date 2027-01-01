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

#import <CoreImage/CIFalseColor.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { CIPixel dark, light; } TwoColors;

// The luminance of the straight colour picks between the two colours; the input's alpha stays as a factor.
static void falseColor(CIPixel *pixels, long count, const void *context)
{
    const TwoColors *colors = context;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float l = CILuminance(p.r, p.g, p.b), a = p.a;
        pixels[i].r = (colors->dark.r + (colors->light.r - colors->dark.r) * l) * a;
        pixels[i].g = (colors->dark.g + (colors->light.g - colors->dark.g) * l) * a;
        pixels[i].b = (colors->dark.b + (colors->light.b - colors->dark.b) * l) * a;
        pixels[i].a = (colors->dark.a + (colors->light.a - colors->dark.a) * l) * a;
    }
}

@implementation CIFalseColor

- (void) setDefaults {
    [self setValue: [CIColor colorWithRed: 0.3 green: 0 blue: 0 alpha: 1] forKey: @"inputColor0"];
    [self setValue: [CIColor colorWithRed: 1 green: 0.9 blue: 0.8 alpha: 1] forKey: @"inputColor1"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"False Color", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorEffect, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, [CIColor colorWithRed: 0.3 green: 0 blue: 0 alpha: 1], kCIAttributeDefault, @"Color 0", kCIAttributeDisplayName, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor0",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, [CIColor colorWithRed: 1 green: 0.9 blue: 0.8 alpha: 1], kCIAttributeDefault, @"Color 1", kCIAttributeDisplayName, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor1",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        nil];
}

- (CIImage *) outputImage {
    TwoColors colors = {CIPixelFromColor(inputColor0), CIPixelFromColor(inputColor1)};
    return CIFilterMap(inputImage, falseColor, &colors, sizeof(colors));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (CIColor *) color0 {
    return (CIColor *) inputColor0;
}

- (void) setColor0: (CIColor *) value {
    id new = [(id) value retain];
    [(id) inputColor0 release];
    inputColor0 = new;
}

- (CIColor *) color1 {
    return (CIColor *) inputColor1;
}

- (void) setColor1: (CIColor *) value {
    id new = [(id) value retain];
    [(id) inputColor1 release];
    inputColor1 = new;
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
