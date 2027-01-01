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

#import <CoreImage/CISepiaTone.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

// The tone depends on the luminance alone. These are its sRGB values for the luminances of the sRGB greys 0, 1/32,
// ... 1, as macOS 26.7.3 renders them (black-box observation). Test: coreimage_color_filters
static const float tone[33][3] = {
    {0.0000f, 0.0000f, 0.0000f}, {0.0872f, 0.0105f, -0.0062f}, {0.1319f, 0.0382f, -0.0049f},
    {0.1737f, 0.0708f, -0.0027f}, {0.2123f, 0.1015f, 0.0008f}, {0.2475f, 0.1316f, 0.0062f},
    {0.2800f, 0.1614f, 0.0145f}, {0.3115f, 0.1911f, 0.0266f}, {0.3438f, 0.2208f, 0.0437f},
    {0.3773f, 0.2507f, 0.0633f}, {0.4086f, 0.2808f, 0.0843f}, {0.4386f, 0.3111f, 0.1068f},
    {0.4677f, 0.3416f, 0.1309f}, {0.4969f, 0.3724f, 0.1567f}, {0.5259f, 0.4036f, 0.1842f},
    {0.5548f, 0.4350f, 0.2133f}, {0.5834f, 0.4666f, 0.2441f}, {0.6117f, 0.4986f, 0.2767f},
    {0.6396f, 0.5309f, 0.3109f}, {0.6671f, 0.5633f, 0.3469f}, {0.6942f, 0.5960f, 0.3845f},
    {0.7209f, 0.6289f, 0.4239f}, {0.7473f, 0.6619f, 0.4649f}, {0.7734f, 0.6951f, 0.5076f},
    {0.7992f, 0.7283f, 0.5519f}, {0.8248f, 0.7616f, 0.5979f}, {0.8502f, 0.7949f, 0.6455f},
    {0.8754f, 0.8282f, 0.6947f}, {0.9006f, 0.8615f, 0.7455f}, {0.9257f, 0.8948f, 0.7979f},
    {0.9507f, 0.9282f, 0.8518f}, {0.9756f, 0.9616f, 0.9072f}, {1.0003f, 0.9952f, 0.9641f},
};

static void sepia(CIPixel *pixels, long count, const void *context)
{
    float intensity = *(const float *) context;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        double l = CILuminance(p.r, p.g, p.b);
        double at = l > 0 ? CIFromLinear(l < 1 ? l : 1) * 32 : 0;
        int step = at < 31 ? (int) at : 31;
        double part = at - step;
        float *component[3] = {&p.r, &p.g, &p.b};
        for (int k = 0; k < 3; k++) {
            float one = CIToLinear(tone[step][k] + (tone[step + 1][k] - tone[step][k]) * part);
            *component[k] += (one - *component[k]) * intensity;
        }
        pixels[i] = CIPremultiplied(p);
    }
}

@implementation CISepiaTone

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 1] forKey: @"inputIntensity"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Sepia Tone", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryColorEffect, kCICategoryHighDynamicRange, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, @"CICategoryXMPSerializable", nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 1], kCIAttributeDefault, @"Intensity", kCIAttributeDisplayName, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 1], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputIntensity",
        nil];
}

- (CIImage *) outputImage {
    float intensity = [inputIntensity floatValue];
    return CIFilterMap(inputImage, sepia, &intensity, sizeof(intensity));
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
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
