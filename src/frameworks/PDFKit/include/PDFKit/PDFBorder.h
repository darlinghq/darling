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

#include <Foundation/Foundation.h>
#include <CoreGraphics/CoreGraphics.h>
#import <PDFKit/PDFKitExport.h>

typedef NSString * const PDFBorderKey;

PDFKIT_EXPORT PDFBorderKey PDFBorderKeyDashPattern API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFBorderKey PDFBorderKeyLineWidth API_AVAILABLE(macos(10.13));
PDFKIT_EXPORT PDFBorderKey PDFBorderKeyStyle API_AVAILABLE(macos(10.13));

// The documentation names the styles in this order and gives no values: GUESS.
typedef NS_ENUM(NSInteger, PDFBorderStyle) {
    kPDFBorderStyleSolid = 0,
    kPDFBorderStyleDashed = 1,
    kPDFBorderStyleBeveled = 2,
    kPDFBorderStyleInset = 3,
    kPDFBorderStyleUnderline = 4,
};

// The border of an annotation.
// https://developer.apple.com/documentation/pdfkit/pdfborder
@interface PDFBorder : NSObject
{
@private
    struct DarlingPDFBorderState *_darlingState;
}
@property (nonatomic, readonly) CGFloat lineWidth;
@property (nonatomic, readonly) PDFBorderStyle style;
@property (nonatomic, readonly) NSArray *dashPattern;

@end
