/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <CoreUI/CUINamedLookup.h>
#import <CoreGraphics/CoreGraphics.h>

// A color of a color set.
@interface CUINamedColor : CUINamedLookup {
    CGColorRef _cgColor;
    NSString *_systemColorName;
}

// The color, in the color space it was stored in (sRGB, gray gamma 2.2, Display P3, extended sRGB, extended
// linear sRGB or extended gray).
- (CGColorRef)cgColor;
// The name of the system color the value refers to (a class method of the UI framework's color class, such as
// labelColor), nil if none. The cgColor is then the value that name had when the catalog was compiled.
- (NSString *)systemColorName;

@end
