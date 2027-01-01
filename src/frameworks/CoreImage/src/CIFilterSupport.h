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

typedef void (*CICombineFunction)(CIPixel *first, const CIPixel *second, const CIPixel *third, long count);

/* The rules for the extent of a compositing operation. */
typedef enum {
    kCIExtentUnion,
    kCIExtentIntersection,
    kCIExtentImage,
    kCIExtentBackground,
} CIExtentRule;

/* The image composited with the background; nil if one of them is missing. */
CIImage *CIFilterComposite(CIImage *image, CIImage *background, CICombineFunction function, CIExtentRule rule);
/* The same for a blend mode: with one of them missing the other is the result. */
CIImage *CIFilterBlend(CIImage *image, CIImage *background, CICombineFunction function);
/* The image over the background where the mask says so; the function gets image, background and mask. */
CIImage *CIFilterMasked(CIImage *image, CIImage *background, CIImage *mask, CICombineFunction function,
    float (*value)(CIPixel pixel));

typedef enum {
    kCIAreaAverage,
    kCIAreaMaximum,
    kCIAreaMinimum,
} CIAreaStatistic;

/* A 1 x 1 image at the origin with the statistic of the image's pixels in the rectangle; the empty image if they
   have none in common, nil without an image. */
CIImage *CIFilterArea(CIImage *image, CIVector *area, CIAreaStatistic statistic);

#pragma mark Blend modes

/* The result of the W3C Compositing and Blending specification for a mode that works on the straight colours, here
   the linear ones, as on macOS 26.7.3. */
static inline CIPixel CIFilterBlended(CIPixel s, CIPixel b, CIPixel mixed)
{
    float both = s.a * b.a;
    CIPixel result = {
        (1 - b.a) * s.r + (1 - s.a) * b.r + both * mixed.r,
        (1 - b.a) * s.g + (1 - s.a) * b.g + both * mixed.g,
        (1 - b.a) * s.b + (1 - s.a) * b.b + both * mixed.b,
        s.a + b.a * (1 - s.a),
    };
    return result;
}

static inline void CIFilterBlendSeparable(CIPixel *top, const CIPixel *bottom, long count, float (*mode)(float cb, float cs))
{
    for (long i = 0; i < count; i++) {
        CIPixel s = CIStraight(top[i]), b = CIStraight(bottom[i]);
        CIPixel mixed = {mode(b.r, s.r), mode(b.g, s.g), mode(b.b, s.b), 1};
        top[i] = CIFilterBlended(top[i], bottom[i], mixed);
    }
}

static inline void CIFilterBlendWhole(CIPixel *top, const CIPixel *bottom, long count, CIPixel (*mode)(CIPixel cb, CIPixel cs))
{
    for (long i = 0; i < count; i++) {
        CIPixel mixed = mode(CIStraight(bottom[i]), CIStraight(top[i]));
        top[i] = CIFilterBlended(top[i], bottom[i], mixed);
    }
}

// Lum, ClipColor, SetLum, Sat and SetSat of the specification.
static inline float CIFilterLuminosity(CIPixel c)
{
    return 0.3f * c.r + 0.59f * c.g + 0.11f * c.b;
}

static inline CIPixel CIFilterSetLuminosity(CIPixel c, float luminosity)
{
    float change = luminosity - CIFilterLuminosity(c);
    c.r += change;
    c.g += change;
    c.b += change;
    float l = CIFilterLuminosity(c), low = fminf(c.r, fminf(c.g, c.b)), high = fmaxf(c.r, fmaxf(c.g, c.b));
    float *component[3] = {&c.r, &c.g, &c.b};
    for (int k = 0; k < 3; k++) {
        if (low < 0 && l - low != 0) {
            *component[k] = l + (*component[k] - l) * l / (l - low);
        }
        if (high > 1 && high - l != 0) {
            *component[k] = l + (*component[k] - l) * (1 - l) / (high - l);
        }
    }
    return c;
}

static inline float CIFilterSaturation(CIPixel c)
{
    return fmaxf(c.r, fmaxf(c.g, c.b)) - fminf(c.r, fminf(c.g, c.b));
}

static inline CIPixel CIFilterSetSaturation(CIPixel c, float saturation)
{
    float low = fminf(c.r, fminf(c.g, c.b)), range = CIFilterSaturation(c);
    float scale = range > 0 ? saturation / range : 0;
    c.r = (c.r - low) * scale;
    c.g = (c.g - low) * scale;
    c.b = (c.b - low) * scale;
    return c;
}

static inline void CIFilterMix(CIPixel *top, const CIPixel *bottom, const CIPixel *mask, long count, float (*value)(CIPixel pixel))
{
    for (long i = 0; i < count; i++) {
        float t = value(mask[i]);
        top[i].r = bottom[i].r + (top[i].r - bottom[i].r) * t;
        top[i].g = bottom[i].g + (top[i].g - bottom[i].g) * t;
        top[i].b = bottom[i].b + (top[i].b - bottom[i].b) * t;
        top[i].a = bottom[i].a + (top[i].a - bottom[i].a) * t;
    }
}
