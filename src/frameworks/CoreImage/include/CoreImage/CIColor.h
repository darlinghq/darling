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

#include <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>

@interface CIColor : NSObject <NSCopying, NSSecureCoding> {
    /* Named as <QuartzCore/CIColor.h> names it, so a subclass built against either
       header finds the ivar. See the commit body. */
    CGColorRef _cgColor;
}

+ (CIColor *) colorWithCGColor: (CGColorRef) cgColor;

+ (CIColor *) colorWithRed: (CGFloat) red
                     green: (CGFloat) green
                      blue: (CGFloat) blue;

+ (CIColor *) colorWithRed: (CGFloat) red
                     green: (CGFloat) green
                      blue: (CGFloat) blue
                     alpha: (CGFloat) alpha;

- initWithCGColor: (CGColorRef) cgColor;

- (size_t) numberOfComponents;
- (CGColorSpaceRef) colorSpace;
- (const CGFloat *) components;

- (CGFloat) red;
- (CGFloat) green;
- (CGFloat) blue;
- (CGFloat) alpha;

+ (CIColor *) blackColor API_AVAILABLE(macos(10.12));
+ (CIColor *) blueColor API_AVAILABLE(macos(10.12));
+ (CIColor *) clearColor API_AVAILABLE(macos(10.12));
+ (CIColor *) cyanColor API_AVAILABLE(macos(10.12));
+ (CIColor *) grayColor API_AVAILABLE(macos(10.12));
+ (CIColor *) greenColor API_AVAILABLE(macos(10.12));
+ (CIColor *) magentaColor API_AVAILABLE(macos(10.12));
+ (CIColor *) redColor API_AVAILABLE(macos(10.12));
+ (CIColor *) whiteColor API_AVAILABLE(macos(10.12));
+ (CIColor *) yellowColor API_AVAILABLE(macos(10.12));
+ (CIColor *) colorWithString: (NSString *) representation;
+ (nullable CIColor *) colorWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                          colorSpace: (CGColorSpaceRef) colorSpace API_AVAILABLE(macos(10.10));
+ (nullable CIColor *) colorWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                              alpha: (CGFloat) alpha colorSpace: (CGColorSpaceRef) colorSpace API_AVAILABLE(macos(10.10));
- (instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue;
- (instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue alpha: (CGFloat) alpha;
- (nullable instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                           colorSpace: (CGColorSpaceRef) colorSpace API_AVAILABLE(macos(10.10));
- (nullable instancetype) initWithRed: (CGFloat) red green: (CGFloat) green blue: (CGFloat) blue
                               alpha: (CGFloat) alpha colorSpace: (CGColorSpaceRef) colorSpace API_AVAILABLE(macos(10.10));
- (NSString *) stringRepresentation;

@end
