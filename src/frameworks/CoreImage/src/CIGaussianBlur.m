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

#import <CoreImage/CIGaussianBlur.h>
#import <CoreImage/CIImage.h>
#import <darling-stub-forwarding.h>
#import "CIImageNode.h"
#import "CIFilterSupport.h"

@implementation CIGaussianBlur

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 10] forKey: kCIInputRadiusKey];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Gaussian Blur", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBlur, kCICategoryBuiltIn, kCICategoryHighDynamicRange, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"6", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 10], kCIAttributeDefault, @"Radius", kCIAttributeDisplayName, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 100], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputRadius",
        nil];
}

- (CIImage *) outputImage {
    CIImageNode *input = [inputImage _node];
    CIImageNode *blurred = [input nodeByBlurringWithRadius: [inputRadius doubleValue]];
    return blurred == input ? inputImage : [[[CIImage alloc] _initWithNode: blurred] autorelease];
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
