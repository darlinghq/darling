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

#import <CoreImage/CISmoothLinearGradient.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIImage.h>
#import <CoreImage/CIVector.h>
#import <darling-stub-forwarding.h>
#import "CIImageNode.h"

@implementation CISmoothLinearGradient

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 0 Y: 0] forKey: @"inputPoint0"];
    [self setValue: [CIVector vectorWithX: 200 Y: 200] forKey: @"inputPoint1"];
    [self setValue: [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1] forKey: @"inputColor0"];
    [self setValue: [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1] forKey: @"inputColor1"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Smooth Linear Gradient", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryGradient, kCICategoryVideo, kCICategoryStillImage, kCICategoryBuiltIn, nil], kCIAttributeFilterCategories,
        @"10.10", kCIAttributeFilterAvailable_Mac,
        @"6", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, @"Point 0", kCIAttributeDisplayName, [CIVector vectorWithX: 0 Y: 0], kCIAttributeDefault, kCIAttributeTypePosition, kCIAttributeType, nil], @"inputPoint0",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, @"Point 1", kCIAttributeDisplayName, [CIVector vectorWithX: 200 Y: 200], kCIAttributeDefault, kCIAttributeTypePosition, kCIAttributeType, nil], @"inputPoint1",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, @"Color 1", kCIAttributeDisplayName, [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1], kCIAttributeDefault, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor0",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, @"Color 2", kCIAttributeDisplayName, [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1], kCIAttributeDefault, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor1",
        nil];
}

- (CIImage *) outputImage {
    if (inputPoint0 == nil || inputPoint1 == nil || inputColor0 == nil || inputColor1 == nil) {
        return nil;
    }
    return [[[CIImage alloc] _initWithNode: [CIImageNode linearGradientFrom: CGPointMake([inputPoint0 X], [inputPoint0 Y])
        to: CGPointMake([inputPoint1 X], [inputPoint1 Y]) color0: inputColor0 color1: inputColor1 smooth: YES]] autorelease];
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
