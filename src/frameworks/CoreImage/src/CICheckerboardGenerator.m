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

#import <CoreImage/CICheckerboardGenerator.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIImage.h>
#import <CoreImage/CIVector.h>
#import <darling-stub-forwarding.h>
#import "CIImageNode.h"
#import "CIFilterSupport.h"

@implementation CICheckerboardGenerator

- (void) setDefaults {
    [self setValue: [CIVector vectorWithX: 150 Y: 150] forKey: @"inputCenter"];
    [self setValue: [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1] forKey: @"inputColor0"];
    [self setValue: [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1] forKey: @"inputColor1"];
    [self setValue: [NSNumber numberWithDouble: 80] forKey: @"inputWidth"];
    [self setValue: [NSNumber numberWithDouble: 1] forKey: @"inputSharpness"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Checkerboard", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryGenerator, kCICategoryHighDynamicRange, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIVector", kCIAttributeClass, [CIVector vectorWithX: 150 Y: 150], kCIAttributeDefault, @"Center", kCIAttributeDisplayName, kCIAttributeTypePosition, kCIAttributeType, nil], @"inputCenter",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, [CIColor colorWithRed: 1 green: 1 blue: 1 alpha: 1], kCIAttributeDefault, @"Color 0", kCIAttributeDisplayName, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor0",
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, [CIColor colorWithRed: 0 green: 0 blue: 0 alpha: 1], kCIAttributeDefault, @"Color 1", kCIAttributeDisplayName, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor1",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 1], kCIAttributeDefault, @"Sharpness", kCIAttributeDisplayName, [NSNumber numberWithDouble: 1], kCIAttributeMax, [NSNumber numberWithDouble: 0], kCIAttributeMin, [NSNumber numberWithDouble: 1], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, kCIAttributeTypeScalar, kCIAttributeType, nil], @"inputSharpness",
        [NSDictionary dictionaryWithObjectsAndKeys: @"NSNumber", kCIAttributeClass, [NSNumber numberWithDouble: 80], kCIAttributeDefault, @"Width", kCIAttributeDisplayName, [NSNumber numberWithDouble: 800], kCIAttributeSliderMax, [NSNumber numberWithDouble: 0], kCIAttributeSliderMin, kCIAttributeTypeDistance, kCIAttributeType, nil], @"inputWidth",
        nil];
}

- (CIImage *) outputImage {
    if (inputCenter == nil || inputColor0 == nil || inputColor1 == nil || inputWidth == nil || inputSharpness == nil) {
        return nil;
    }
    return [[[CIImage alloc] _initWithNode: [CIImageNode patternAt: CGPointMake([inputCenter X], [inputCenter Y])
        width: [inputWidth doubleValue] sharpness: [inputSharpness doubleValue] color0: inputColor0 color1: inputColor1
        checkerboard: YES]] autorelease];
}

- (CGPoint) center {
    return CGPointMake([inputCenter X], [inputCenter Y]);
}

- (void) setCenter: (CGPoint) value {
    id new = [[CIVector vectorWithX: value.x Y: value.y] retain];
    [inputCenter release];
    inputCenter = new;
}

- (CIColor *) color0 {
    return (CIColor *) inputColor0;
}

- (void) setColor0: (CIColor *) value {
    id new = [(id) value retain];
    [(id) inputColor0 release];
    inputColor0 = new;
}

- (CIColor *) color1 {
    return (CIColor *) inputColor1;
}

- (void) setColor1: (CIColor *) value {
    id new = [(id) value retain];
    [(id) inputColor1 release];
    inputColor1 = new;
}

- (float) width {
    return [inputWidth floatValue];
}

- (void) setWidth: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputWidth release];
    inputWidth = new;
}

- (float) sharpness {
    return [inputSharpness floatValue];
}

- (void) setSharpness: (float) value {
    id new = [[NSNumber numberWithFloat: value] retain];
    [inputSharpness release];
    inputSharpness = new;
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
