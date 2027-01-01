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

#import <CoreImage/CIColorControls.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { float saturation, brightness, contrast; } Controls;

// Saturation, then contrast about one half, then brightness, on the straight linear colour (black-box observation on
// macOS 26.7.3). Test: coreimage_color_filters
static void controls(CIPixel *pixels, long count, const void *context)
{
    const Controls *c = context;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float l = CILuminance(p.r, p.g, p.b);
        p.r = (l + (p.r - l) * c->saturation - 0.5f) * c->contrast + 0.5f + c->brightness;
        p.g = (l + (p.g - l) * c->saturation - 0.5f) * c->contrast + 0.5f + c->brightness;
        p.b = (l + (p.b - l) * c->saturation - 0.5f) * c->contrast + 0.5f + c->brightness;
        pixels[i] = CIPremultiplied(p);
    }
}

@implementation CIColorControls

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 1] forKey: @"inputSaturation"];
    [self setValue: [NSNumber numberWithDouble: 0] forKey: @"inputBrightness"];
    [self setValue: [NSNumber numberWithDouble: 1] forKey: @"inputContrast"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Controls", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 0], kCIAttributeDefault, @"Brightness", kCIAttributeDisplayName, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, [NSNumber numberWithDouble: -1], kCIAttributeMin, [NSNumber numberWithDouble: 1], kCIAttributeSliderMax, [NSNumber numberWithDouble: -1], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputBrightness",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 1], kCIAttributeDefault, @"Contrast", kCIAttributeDisplayName, [NSNumber numberWithDouble: 1], kCIAttributeIdentity, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 4], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0.25], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputContrast",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 1], kCIAttributeDefault, @"Saturation", kCIAttributeDisplayName, [NSNumber numberWithDouble: 1], kCIAttributeIdentity, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 2], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputSaturation",
        nil];
}

- (CIImage *) outputImage {
    Controls c = {[inputSaturation floatValue], [inputBrightness floatValue], [inputContrast floatValue]};
    return CIFilterMap(inputImage, controls, &c, sizeof(c));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (float) saturation {
    return [inputSaturation floatValue];
}

- (void) setSaturation: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputSaturation release];
    inputSaturation = new;
}

- (float) brightness {
    return [inputBrightness floatValue];
}

- (void) setBrightness: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputBrightness release];
    inputBrightness = new;
}

- (float) contrast {
    return [inputContrast floatValue];
}

- (void) setContrast: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputContrast release];
    inputContrast = new;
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
