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

#import <CoreImage/CIColor.h>
#import <darling-stub-forwarding.h>
#include <math.h>

@implementation CIColor

+ (CIColor *) blackColor {
    return [self colorWithRed: 0 green: 0 blue: 0 alpha: 1];
}

+ (CIColor *) blueColor {
    return [self colorWithRed: 0 green: 0 blue: 1 alpha: 1];
}

+ (CIColor *) clearColor {
    return [self colorWithRed: 0 green: 0 blue: 0 alpha: 0];
}

+ (CIColor *) cyanColor {
    return [self colorWithRed: 0 green: 1 blue: 1 alpha: 1];
}

+ (CIColor *) grayColor {
    return [self colorWithRed: 0.5 green: 0.5 blue: 0.5 alpha: 1];
}

+ (CIColor *) greenColor {
    return [self colorWithRed: 0 green: 1 blue: 0 alpha: 1];
}

+ (CIColor *) magentaColor {
    return [self colorWithRed: 1 green: 0 blue: 1 alpha: 1];
}

+ (CIColor *) redColor {
    return [self colorWithRed: 1 green: 0 blue: 0 alpha: 1];
}

+ (CIColor *) whiteColor {
    return [self colorWithRed: 1 green: 1 blue: 1 alpha: 1];
}

+ (CIColor *) yellowColor {
    return [self colorWithRed: 1 green: 1 blue: 0 alpha: 1];
}

+ (CIColor *) colorWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                 colorSpace: (CGColorSpaceRef) colorSpace {
    return [self colorWithRed: red green: green blue: blue alpha: 1 colorSpace: colorSpace];
}

+ (CIColor *) colorWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                     alpha: (CGFloat) alpha colorSpace: (CGColorSpaceRef) colorSpace {
    return [[[self alloc] initWithRed: red green: green blue: blue alpha: alpha colorSpace: colorSpace] autorelease];
}

- (instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue {
    return [self initWithRed: red green: green blue: blue alpha: 1];
}

- (instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue alpha: (CGFloat) alpha {
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    self = [self initWithRed: red green: green blue: blue alpha: alpha colorSpace: space];
    CGColorSpaceRelease(space);
    return self;
}

- (instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                   colorSpace: (CGColorSpaceRef) colorSpace {
    return [self initWithRed: red green: green blue: blue alpha: 1 colorSpace: colorSpace];
}

- (instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                       alpha: (CGFloat) alpha colorSpace: (CGColorSpaceRef) colorSpace {
    // RGB constructors take straight components in an RGB color space.
    const CGFloat components[] = {red, green, blue, alpha};
    CGColorRef color = colorSpace && CGColorSpaceGetModel(colorSpace) == kCGColorSpaceModelRGB
        ? CGColorCreate(colorSpace, components) : NULL;
    if (color == NULL) {
        [self release];
        return nil;
    }
    self = [self initWithCGColor: color];
    CGColorRelease(color);
    return self;
}

/* Words separated by white space, with or without brackets around them all: red, green and blue with or without the
   alpha. Not documented, but observed on macOS 10.14.4, 26.7.3 and 27.3: one or two numbers are gray, more than
   four are cut off, and the first word that is no number ends them.
   Test: coreimage_image_color_apis ("string"). */
+ (CIColor *) colorWithString: (NSString *) representation {
    if (representation == nil)
        return [self clearColor];
    NSMutableCharacterSet *ignored = [[[NSCharacterSet whitespaceAndNewlineCharacterSet] mutableCopy] autorelease];
    [ignored addCharactersInString: @"()[]"];
    NSScanner *scanner = [NSScanner scannerWithString: [representation stringByTrimmingCharactersInSet: ignored]];
    double c[4] = {0, 0, 0, 1};
    int count = 0;
    while (count < 4 && [scanner scanDouble: &c[count]])
        count++;
    if (count < 3)
        return [self colorWithRed: c[0] green: c[0] blue: c[0] alpha: count == 2 ? c[1] : 1];
    return [self colorWithRed: c[0] green: c[1] blue: c[2] alpha: count == 4 ? c[3] : 1];
}

- (NSString *) stringRepresentation {
    return [NSString stringWithFormat: @"%g %g %g %g", (double) [self red], (double) [self green],
        (double) [self blue], (double) [self alpha]];
}

- (BOOL) isEqual: (id) other {
    return other == self || ([other isKindOfClass: [CIColor class]] && CGColorEqualToColor(_cgColor, ((CIColor *) other)->_cgColor));
}

- (NSUInteger) hash {
    return (NSUInteger) ([self red] * 255) << 24 ^ (NSUInteger) ([self green] * 255) << 16 ^
        (NSUInteger) ([self blue] * 255) << 8 ^ (NSUInteger) ([self alpha] * 255);
}

- (id) copyWithZone: (NSZone *) zone {
    return [self retain];
}

+ (BOOL) supportsSecureCoding {
    return YES;
}

// The components have the names macOS uses. It restores them as RGB, and since some version after 10.14 in the same colour
// space; ours is under keys of our own, and only for a space that is not the usual one.
- (void) encodeWithCoder: (NSCoder *) coder {
    [coder encodeDouble: [self red] forKey: @"red"];
    [coder encodeDouble: [self green] forKey: @"green"];
    [coder encodeDouble: [self blue] forKey: @"blue"];
    [coder encodeDouble: [self alpha] forKey: @"alpha"];
    CGColorSpaceRef space = [self colorSpace], device = CGColorSpaceCreateDeviceRGB();
    if (space != NULL && CGColorSpaceGetModel(space) == kCGColorSpaceModelRGB && !CFEqual(space, device)) {
        NSString *name = [(NSString *) CGColorSpaceCopyName(space) autorelease];
        NSData *profile = name ? nil : [(NSData *) CGColorSpaceCopyICCData(space) autorelease];
        if (name != nil)
            [coder encodeObject: name forKey: @"DarlingColorSpaceName"];
        if (profile != nil)
            [coder encodeObject: profile forKey: @"DarlingColorSpaceProfile"];
    }
    CGColorSpaceRelease(device);
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    NSString *name = [coder decodeObjectOfClass: [NSString class] forKey: @"DarlingColorSpaceName"];
    NSData *profile = [coder decodeObjectOfClass: [NSData class] forKey: @"DarlingColorSpaceProfile"];
    CGColorSpaceRef space = name ? CGColorSpaceCreateWithName((CFStringRef) name) : NULL;
    if (space == NULL && profile != nil)
        space = CGColorSpaceCreateWithICCData((CFDataRef) profile);
    if (space == NULL || CGColorSpaceGetModel(space) != kCGColorSpaceModelRGB) {
        CGColorSpaceRelease(space);
        space = CGColorSpaceCreateDeviceRGB();
    }
    self = [self initWithRed: [coder decodeDoubleForKey: @"red"] green: [coder decodeDoubleForKey: @"green"]
                        blue: [coder decodeDoubleForKey: @"blue"] alpha: [coder decodeDoubleForKey: @"alpha"] colorSpace: space];
    CGColorSpaceRelease(space);
    return self;
}

+ (CIColor *) colorWithCGColor: (CGColorRef) cgColor {
    return [[[self alloc] initWithCGColor: cgColor] autorelease];
}

+ (CIColor *) colorWithRed: (CGFloat) red
                     green: (CGFloat) green
                      blue: (CGFloat) blue
{
    return [self colorWithRed: red green: green blue: blue alpha: 1.0];
}

+ (CIColor *) colorWithRed: (CGFloat) red
                     green: (CGFloat) green
                      blue: (CGFloat) blue
                     alpha: (CGFloat) alpha
{
    // The components are in the device RGB space on macOS 10.14.4 (macOS 27 reports sRGB, with the same values).
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    const CGFloat components[] = {red, green, blue, alpha};
    CGColorRef cgColor = CGColorCreate(space, components);
    CGColorSpaceRelease(space);
    CIColor *result = [self colorWithCGColor: cgColor];

    CGColorRelease(cgColor);

    return result;
}

- (instancetype) initWithCGColor: (CGColorRef) cgColor {
    if ((self = [super init])) {
        if (!cgColor) {
            _cgColor = NULL;
            return self;
        }

        CGColorSpaceRef srcSpace = CGColorGetColorSpace(cgColor);
        CGColorSpaceModel model = srcSpace ? CGColorSpaceGetModel(srcSpace) : kCGColorSpaceModelUnknown;
        size_t sourceCount = CGColorGetNumberOfComponents(cgColor);
        /* RGB and gray colors keep their own components (macOS reports a gray CIColor
           with two components); other models are converted to RGB. */
        if ((model == kCGColorSpaceModelRGB && sourceCount == 4) || (model == kCGColorSpaceModelMonochrome && sourceCount == 2)) {
            _cgColor = CGColorRetain(cgColor);
        } else {
            CGColorSpaceRef rgbSpace = CGColorSpaceCreateDeviceRGB();
            CGColorRef converted = CGColorCreateCopyByMatchingToColorSpace(rgbSpace, kCGRenderingIntentDefault, cgColor, NULL);
            CGColorSpaceRelease(rgbSpace);
            if (converted) {
                _cgColor = converted;
            } else {
                size_t count = CGColorGetNumberOfComponents(cgColor);
                const CGFloat *c = CGColorGetComponents(cgColor);
                CGFloat r = 0.0, g = 0.0, b = 0.0, a = 1.0;
                if (c && count > 0) {
                    if (count >= 5) {
                        // CMYK (+ Alpha)
                        r = (1.0 - c[0]) * (1.0 - c[3]);
                        g = (1.0 - c[1]) * (1.0 - c[3]);
                        b = (1.0 - c[2]) * (1.0 - c[3]);
                        a = c[count - 1];
                    } else if (count == 2) {
                        // Grayscale + Alpha
                        r = g = b = c[0];
                        a = c[1];
                    } else if (count == 1) {
                        // Grayscale
                        r = g = b = c[0];
                        a = 1.0;
                    } else {
                        r = c[0];
                        g = (count >= 2) ? c[1] : c[0];
                        b = (count >= 3) ? c[2] : c[0];
                        a = (count >= 4) ? c[count - 1] : 1.0;
                    }
                }
                _cgColor = CGColorCreateGenericRGB(r, g, b, a);
            }
        }
    }
    return self;
}

- (void) dealloc {
    CGColorRelease(_cgColor);
    [super dealloc];
}

- (size_t) numberOfComponents {
    return _cgColor ? CGColorGetNumberOfComponents(_cgColor) : 0;
}

- (CGColorSpaceRef) colorSpace {
    return _cgColor ? CGColorGetColorSpace(_cgColor) : NULL;
}

- (const CGFloat *) components {
    return _cgColor ? CGColorGetComponents(_cgColor) : NULL;
}

- (CGFloat) red {
    if (!_cgColor) return 0.0;
    const CGFloat *c = CGColorGetComponents(_cgColor);
    if (!c) return 0.0;
    return CGColorGetNumberOfComponents(_cgColor) == 2 ? c[0] : c[0];
}

- (CGFloat) green {
    if (!_cgColor) return 0.0;
    const CGFloat *c = CGColorGetComponents(_cgColor);
    if (!c) return 0.0;
    return CGColorGetNumberOfComponents(_cgColor) == 2 ? c[0] : c[1];
}

- (CGFloat) blue {
    if (!_cgColor) return 0.0;
    const CGFloat *c = CGColorGetComponents(_cgColor);
    if (!c) return 0.0;
    return CGColorGetNumberOfComponents(_cgColor) == 2 ? c[0] : c[2];
}

- (CGFloat) alpha {
    if (!_cgColor) return 0.0;
    const CGFloat *c = CGColorGetComponents(_cgColor);
    if (!c) return 0.0;
    return CGColorGetNumberOfComponents(_cgColor) == 2 ? c[1] : c[3];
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
