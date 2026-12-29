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

@implementation CIGaussianBlur

- (void) setDefaults {
    [self setValue: [NSNumber numberWithDouble: 10] forKey: kCIInputRadiusKey];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Gaussian Blur", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBlur, kCICategoryStillImage, kCICategoryVideo, kCICategoryBuiltIn, kCICategoryHighDynamicRange, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"6", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], kCIInputImageKey,
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, @"Radius", kCIAttributeDisplayName, [NSNumber numberWithDouble: 10], kCIAttributeDefault, kCIAttributeTypeScalar, kCIAttributeType, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, [NSNumber numberWithDouble: 100], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeIdentity, nil], kCIInputRadiusKey,
        nil];
}

- (CIImage *) outputImage {
    CIImageNode *input = [inputImage _node];
    CIImageNode *blurred = [input nodeByBlurringWithRadius: [inputRadius doubleValue]];
    return blurred == input ? inputImage : [[[CIImage alloc] _initWithNode: blurred] autorelease];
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
