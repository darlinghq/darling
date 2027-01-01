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

#import <CoreImage/CIConstantColorGenerator.h>
#import <CoreImage/CIColor.h>
#import <CoreImage/CIImage.h>
#import <CoreImage/CIVector.h>
#import <darling-stub-forwarding.h>
#import "CIImageNode.h"
#import "CIFilterSupport.h"

@implementation CIConstantColorGenerator

- (void) setDefaults {
    [self setValue: [CIColor colorWithRed: 1 green: 0 blue: 0 alpha: 1] forKey: @"inputColor"];
}

- (NSDictionary *) _classAttributes {
    return [NSDictionary dictionaryWithObjectsAndKeys:
        @"Constant Color", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObjects: kCICategoryBuiltIn, kCICategoryGenerator, kCICategoryHighDynamicRange, kCICategoryStillImage, kCICategoryVideo, nil], kCIAttributeFilterCategories,
        @"10.4", kCIAttributeFilterAvailable_Mac,
        @"5", kCIAttributeFilterAvailable_iOS,
        [NSDictionary dictionaryWithObjectsAndKeys: @"CIColor", kCIAttributeClass, [CIColor colorWithRed: 1 green: 0 blue: 0 alpha: 1], kCIAttributeDefault, @"Color", kCIAttributeDisplayName, kCIAttributeTypeColor, kCIAttributeType, nil], @"inputColor",
        nil];
}

- (CIImage *) outputImage {
    if (inputColor == nil) {
        return nil;
    }
    return [CIImage imageWithColor: inputColor];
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
