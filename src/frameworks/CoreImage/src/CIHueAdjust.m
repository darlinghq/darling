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

#import <CoreImage/CIHueAdjust.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

typedef struct { float m[3][3]; } Rotation;

static void rotate(CIPixel *pixels, long count, const void *context)
{
    const Rotation *r = context;
    for (long i = 0; i < count; i++) {
        CIPixel p = pixels[i];
        pixels[i].r = r->m[0][0] * p.r + r->m[0][1] * p.g + r->m[0][2] * p.b;
        pixels[i].g = r->m[1][0] * p.r + r->m[1][1] * p.g + r->m[1][2] * p.b;
        pixels[i].b = r->m[2][0] * p.r + r->m[2][1] * p.g + r->m[2][2] * p.b;
    }
}

@implementation CIHueAdjust

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 0] forKey: @"inputAngle"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Hue Adjust", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 0], kCIAttributeDefault, @"Angle", kCIAttributeDisplayName, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, [NSNumber numberWithDouble: 3.14159], kCIAttributeSliderMax, [NSNumber numberWithDouble: -3.14159], kCIAttributeSliderMin, kCIAttributeTypeAngle, kCIAttributeType, nil], @"inputAngle",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        nil];
}

- (CIImage *) outputImage {
    // A turn of the colour about the grey of the same luminance. The coefficients of the sine were measured on
    // macOS 26.7.3 by rendering the three primaries.
    static const float luminance[3] = {0.2125f, 0.7154f, 0.0721f};
    static const float sine[3][3] = {{-0.2125f, -0.7154f, 0.9279f}, {0.1404f, 0.1404f, -0.2846f}, {-0.7875f, 0.7154f, 0.0721f}};
    float angle = [inputAngle floatValue], c = cosf(angle), s = sinf(angle);
    Rotation r;
    for (int row = 0; row < 3; row++) {
        for (int column = 0; column < 3; column++) {
            r.m[row][column] = luminance[column] + c * ((row == column) - luminance[column]) + s * sine[row][column];
        }
    }
    return CIFilterMap(inputImage, rotate, &r, sizeof(r));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (float) angle {
    return [inputAngle floatValue];
}

- (void) setAngle: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputAngle release];
    inputAngle = new;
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
