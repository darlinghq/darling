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

#import <CoreImage/CIColorBurnBlendMode.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

// The blend function of the mode of the same name in the W3C Compositing and Blending specification.
static float colorBurnBlendComponent(float cb, float cs)
{
    // QUIRK: a black source gives black over a white backdrop too, where the W3C formula gives white.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_compositing_filters
    return cs <= 0 ? 0 : cb >= 1 ? 1 : 1 - fminf(1, (1 - cb) / cs);
}

static void colorBurnBlend(CIPixel *top, const CIPixel *bottom, const CIPixel *unused, long count)
{
    CIFilterBlendSeparable(top, bottom, count, colorBurnBlendComponent);
}

@implementation CIColorBurnBlendMode

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Burn Blend Mode", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryCompositeOperation, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Background Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputBackgroundImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        nil];
}

- (CIImage *) outputImage {
    return CIFilterBlend(inputImage, inputBackgroundImage, colorBurnBlend);
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (CIImage *) backgroundImage {
    return (CIImage *) inputBackgroundImage;
}

- (void) setBackgroundImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputBackgroundImage release];
    inputBackgroundImage = new;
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
