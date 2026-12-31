/*
 This file is part of Darling.

 Copyright (C) 2017 Lubos Dolezel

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

#import <CoreImage/CIColorInvert.h>
#import <CoreImage/CIImage.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"
#import "CIImageNode.h"

// Linear components, as observed on macOS 26.7.3; the coverage stays. Test: coreimage_color_invert
static void invert(CIPixel *pixels, long count, const void *context)
{
    for (long i = 0; i < count; i++) {
        pixels[i].r = pixels[i].a - pixels[i].r;
        pixels[i].g = pixels[i].a - pixels[i].g;
        pixels[i].b = pixels[i].a - pixels[i].b;
    }
}

@implementation CIColorInvert

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Color Invert", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryColorEffect, kCICategoryVideo, kCICategoryInterlaced, kCICategoryNonSquarePixels, kCICategoryStillImage, kCICategoryHighDynamicRange, kCICategoryBuiltIn, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], kCIInputImageKey,
        nil];
}

- (CIImage *) outputImage {
    CIImageNode *input = [inputImage _node];
    if (input == nil) { // nothing, or the empty image
        return inputImage;
    }
    return [[[CIImage alloc] _initWithNode: [input nodeByMappingPixels: invert context: nil]] autorelease];
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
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
