/*
 This file is part of Darling.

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

/* What the built-in filters share. */

#import <CoreImage/CoreImage.h>
#import <CoreImage/CIVector.h>
#import <CoreImage/CIColor.h>
#import "CIImageNode.h"

/* The luminance of linear sRGB as the colour filters weigh it (black-box observation on macOS 26.7.3). */
static inline float CILuminance(float r, float g, float b)
{
    return 0.2125f * r + 0.7154f * g + 0.0721f * b;
}

/* The colour not multiplied by the alpha; black for a clear pixel. */
static inline CIPixel CIStraight(CIPixel p)
{
    if (p.a != 0) {
        p.r /= p.a;
        p.g /= p.a;
        p.b /= p.a;
    } else {
        p.r = p.g = p.b = 0;
    }
    return p;
}

static inline CIPixel CIPremultiplied(CIPixel p)
{
    p.r *= p.a;
    p.g *= p.a;
    p.b *= p.a;
    return p;
}

typedef void (*CIPixelFunction)(CIPixel *pixels, long count, const void *context);

/* The image with every pixel changed by the function, which gets the parameters. Nil for no image and the empty
   image for the empty one. If the function makes a clear pixel visible the result has an infinite extent. */
CIImage *CIFilterMap(CIImage *image, CIPixelFunction function, const void *parameters, size_t length);
/* The same, but in the second case nothing is drawn outside the extent of the input, although the result reports an
   infinite one. */
CIImage *CIFilterMapInside(CIImage *image, CIPixelFunction function, const void *parameters, size_t length);
/* The cube of dimension 2 that changes no colour. */
NSData *CIFilterIdentityCube(void);
NSAffineTransform *CIFilterTransform(double a, double b, double c, double d, double tx, double ty);
/* The identity for nil. */
CGAffineTransform CIFilterAffine(NSAffineTransform *transform);
/* The image with its straight colours looked up in the cube, in the given colour space (nil and linear spaces
   leave them linear). Nil if the data does not have dimension^3 RGBA float entries. */
CIImage *CIFilterColorCube(CIImage *image, NSNumber *dimension, NSData *data, CGColorSpaceRef space);
