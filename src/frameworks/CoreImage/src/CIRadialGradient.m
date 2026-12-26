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

#import <CoreImage/CIRadialGradient.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIImage.h>
#import <CoreImage/CIVector.h>
#import <darling-stub-forwarding.h>
#import "CIImageNode.h"

@implementation CIRadialGradient

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 150 Y: 150] forKey: @"inputCenter"];
    [self setValue: [NSNumber numberWithDouble: 5] forKey: @"inputRadius0"];
    [self setValue: [NSNumber numberWithDouble: 100] forKey: @"inputRadius1"];
    [self setValue: [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1] forKey: @"inputColor0"];
    [self setValue: [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1] forKey: @"inputColor1"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Radial Gradient", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryGradient, kCICategoryVideo, kCICategoryStillImage, kCICategoryBuiltIn, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, @"Center", kCIAttributeDisplayName, [CIVector vectorWithX: 150 Y: 150], kCIAttributeDefault, kCIAttributeTypePosition, kCIAttributeType, nil], @"inputCenter",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, @"Radius 1", kCIAttributeDisplayName, [NSNumber numberWithDouble: 5], kCIAttributeDefault, kCIAttributeTypeDistance, kCIAttributeType, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, [NSNumber numberWithDouble: 800], kCIAttributeSliderMax, nil], @"inputRadius0",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, @"Radius 2", kCIAttributeDisplayName, [NSNumber numberWithDouble: 100], kCIAttributeDefault, kCIAttributeTypeDistance, kCIAttributeType, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, [NSNumber numberWithDouble: 800], kCIAttributeSliderMax, nil], @"inputRadius1",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, @"Color 1", kCIAttributeDisplayName, [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1], kCIAttributeDefault, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor0",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, @"Color 2", kCIAttributeDisplayName, [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1], kCIAttributeDefault, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor1",
        nil];
}

- (CIImage *) outputImage {
    if (inputCenter == nil || inputRadius0 == nil || inputRadius1 == nil || inputColor0 == nil || inputColor1 == nil) {
        return nil;
    }
    return [[[CIImage alloc] _initWithNode: [CIImageNode radialGradientAt: CGPointMake([inputCenter X], [inputCenter Y])
        radius0: [inputRadius0 doubleValue] radius1: [inputRadius1 doubleValue] color0: inputColor0 color1: inputColor1]] autorelease];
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
