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

#import <CoreImage/CIBlendWithAlphaMask.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

// The mask is the alpha component of the mask image, as macOS 26.7.3 takes it.
static float alphaMaskValue(CIPixel pixel)
{
    return pixel.a;
}

static void alphaMask(CIPixel *top, const CIPixel *bottom, const CIPixel *mask, long count)
{
    CIFilterMix(top, bottom, mask, count, alphaMaskValue);
}

@implementation CIBlendWithAlphaMask

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Blend With Alpha Mask", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryHighDynamicRange, kCICategoryStillImage, kCICategoryStylize, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.9", kCIAttributeFilterAvailable_Mac,
        @"7", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Background Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputBackgroundImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Mask Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputMaskImage",
        nil];
}

- (CIImage *) outputImage {
    return CIFilterMasked(inputImage, inputBackgroundImage, inputMaskImage, alphaMask, alphaMaskValue);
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

- (CIImage *) maskImage {
    return (CIImage *) inputMaskImage;
}

- (void) setMaskImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputMaskImage release];
    inputMaskImage = new;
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
