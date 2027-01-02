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

#import <CoreImage/CIExposureAdjust.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

static void expose(CIPixel *pixels, long count, const void *context)
{
    float factor = *(const float *) context;
    for (long i = 0; i < count; i++) {
        pixels[i].r *= factor;
        pixels[i].g *= factor;
        pixels[i].b *= factor;
    }
}

@implementation CIExposureAdjust

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 0] forKey: @"inputEV"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Exposure Adjust", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorAdjustment, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, @"CICategoryXMPSerializable", nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 0], kCIAttributeDefault, @"EV", kCIAttributeDisplayName, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, [NSNumber numberWithDouble: 10], kCIAttributeSliderMax, [NSNumber numberWithDouble: -10], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputEV",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        nil];
}

- (CIImage *) outputImage {
    float factor = powf(2, [inputEV floatValue]);
    return CIFilterMap(inputImage, expose, &factor, sizeof(factor));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (float) EV {
    return [inputEV floatValue];
}

- (void) setEV: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputEV release];
    inputEV = new;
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
