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

#import <CoreImage/CIBoxBlur.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

@implementation CIBoxBlur

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 10] forKey: @"inputRadius"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Box Blur", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBlur, kCICategoryBuiltIn, kCICategoryHighDynamicRange, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.5", kCIAttributeFilterAvailable_Mac,
        @"9", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 10], kCIAttributeDefault, @"Radius", kCIAttributeDisplayName, [NSNumber numberWithDouble: 1], kCIAttributeMin, [NSNumber numberWithDouble: 100], kCIAttributeSliderMax, [NSNumber numberWithDouble: 1], kCIAttributeSliderMin, kCIAttributeTypeDistance, kCIAttributeType, nil], @"inputRadius",
        nil];
}

- (CIImage *) outputImage {
    CIImageNode *input = [inputImage _node];
    if (input == nil) {
        // QUIRK: without an image the result is the empty image. Evidence: black-box observation on macOS 26.7.3
        // (tier 2). Test: coreimage_area_filters
        return [CIImage emptyImage];
    }
    // QUIRK: the square is as wide as the odd number next to the radius: 2 ceil(radius / 2) - 1. Not documented.
    // Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_area_filters
    double radius = fmin([inputRadius doubleValue], 2000);
    CIImageNode *node = [input nodeByBoxBlurringWithReach: radius > 0 ? (long) ceil(radius / 2) - 1 : 0];
    return node == input ? inputImage : [[[CIImage alloc] _initWithNode: node] autorelease];
}

- (CIImage *) inputImage {
    return (CIImage *) inputImage;
}

- (void) setInputImage: (CIImage *) value {
    id new = [(id) value retain];
    [(id) inputImage release];
    inputImage = new;
}

- (float) radius {
    return [inputRadius floatValue];
}

- (void) setRadius: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputRadius release];
    inputRadius = new;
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
