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

#import <CoreImage/CIAreaMaximum.h>
#import <darling-stub-forwarding.h>
#import "CIFilterSupport.h"

@implementation CIAreaMaximum

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0] forKey: @"inputExtent"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Area Maximum", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryHighDynamicRange, kCICategoryReduction, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.5", kCIAttributeFilterAvailable_Mac,
        @"9", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 0 Y: 0 Z: 0 W: 0], kCIAttributeDefault, @"Extent", kCIAttributeDisplayName, kCIAttributeTypeRectangle, kCIAttributeType, nil], @"inputExtent",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIImage", kCIAttributeClass, @"Image", kCIAttributeDisplayName, kCIAttributeTypeImage, kCIAttributeType, nil], @"inputImage",
        nil];
}

- (CIImage *) outputImage {
    return CIFilterArea(inputImage, inputExtent, kCIAreaMaximum);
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
