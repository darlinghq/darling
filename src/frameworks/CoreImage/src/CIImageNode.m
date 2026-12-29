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

/* The CPU renderer behind computed images. Values are blended in linear sRGB and written with the sRGB
   transfer curve, as macOS does by default; the pixel values were compared with macOS 10.14.4 and 27
   (black-box renders, sRGB output). Tests: tests/src/coreimage_generators.m */

#import "CIImageNode.h"
#import <CoreImage/CIColor.h>
#import <CoreImage/CIContext.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const CIPixel kClear = {0, 0, 0, 0};

static double clamp01(double v)
{
    return v > 0 ? (v < 1 ? v : 1) : 0;
}

static double smoothstep(double t)
{
    return t * t * (3 - 2 * t);
}

static double toLinear(double v)
{
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

static double fromLinear(double v)
{
    return v <= 0.0031308 ? v * 12.92 : 1.055 * pow(v, 1 / 2.4) - 0.055;
}

static CIPixel pixelFromSRGB(double r, double g, double b, double a)
{
    CIPixel p;
    a = clamp01(a);
    p.r = toLinear(clamp01(r)) * a;
    p.g = toLinear(clamp01(g)) * a;
    p.b = toLinear(clamp01(b)) * a;
    p.a = a;
    return p;
}

/* Device and sRGB components are taken as they are; other colours are matched to sRGB first. */
static CIPixel pixelFromColor(CIColor *color)
{
    size_t count = [color numberOfComponents];
    const CGFloat *components = [color components];
    if (components == NULL || (count != 2 && count != 4)) {
        return kClear;
    }
    CGColorSpaceRef space = [color colorSpace];
    CGColorSpaceRef device = CGColorSpaceCreateDeviceRGB();
    BOOL direct = count == 4 && space != NULL && CFEqual(space, device);
    CGColorSpaceRelease(device);
    if (!direct) {
        CGColorRef original = CGColorCreate(space, components);
        CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        CGColorRef matched = original && srgb ?
            CGColorCreateCopyByMatchingToColorSpace(srgb, kCGRenderingIntentDefault, original, NULL) : NULL;
        CIPixel p;
        if (matched != NULL && CGColorGetNumberOfComponents(matched) == 4) {
            const CGFloat *c = CGColorGetComponents(matched);
            p = pixelFromSRGB(c[0], c[1], c[2], c[3]);
        } else if (count == 2) {
            p = pixelFromSRGB(components[0], components[0], components[0], components[1]);
        } else {
            p = pixelFromSRGB(components[0], components[1], components[2], components[3]);
        }
        CGColorRelease(matched);
        CGColorSpaceRelease(srgb);
        CGColorRelease(original);
        return p;
    }
    return pixelFromSRGB(components[0], components[1], components[2], components[3]);
}

static CIPixel mixPixels(CIPixel from, CIPixel to, double t)
{
    CIPixel p;
    p.r = from.r + (to.r - from.r) * t;
    p.g = from.g + (to.g - from.g) * t;
    p.b = from.b + (to.b - from.b) * t;
    p.a = from.a + (to.a - from.a) * t;
    return p;
}

/* Sides that are whole but for the rounding of a transform stay whole. */
static CGRect integralRect(double minX, double minY, double maxX, double maxY)
{
    minX = floor(minX + 1e-6);
    minY = floor(minY + 1e-6);
    maxX = ceil(maxX - 1e-6);
    maxY = ceil(maxY - 1e-6);
    return CGRectMake(minX, minY, maxX - minX, maxY - minY);
}

#pragma mark Sources

@interface CIColorNode : CIImageNode {
@public
    CIPixel _pixel;
}
@end

@implementation CIColorNode
- (CIPixel) pixelAtX: (double) x y: (double) y {
    return _pixel;
}
@end

@interface CIBitmapNode : CIImageNode {
@public
    uint8_t *_data;     // premultiplied RGBA, the top row first
    size_t _width, _height;
    double _originX, _originY;
    BOOL _nearest;
    float _linear[256];
}
@end

@implementation CIBitmapNode

- (CIPixel) texelAtX: (long) x y: (long) y {
    if (x < 0 || y < 0 || x >= (long) _width || y >= (long) _height) {
        return kClear;
    }
    const uint8_t *p = _data + ((_height - 1 - y) * _width + x) * 4;
    if (p[3] == 255) {
        CIPixel opaque = {_linear[p[0]], _linear[p[1]], _linear[p[2]], 1};
        return opaque;
    }
    if (p[3] == 0) {
        return kClear;
    }
    double a = p[3] / 255.0;
    return pixelFromSRGB(p[0] / 255.0 / a, p[1] / 255.0 / a, p[2] / 255.0 / a, a);
}

- (CIPixel) pixelAtX: (double) x y: (double) y {
    x -= _originX;
    y -= _originY;
    if (x < 0 || y < 0 || x >= _width || y >= _height) {
        return kClear;
    }
    if (_nearest) {
        return [self texelAtX: (long) x y: (long) y];
    }
    // Bilinear between the pixel centres, the edge pixels repeated outwards.
    x = fmin(fmax(x - 0.5, 0), _width - 1);
    y = fmin(fmax(y - 0.5, 0), _height - 1);
    long ix = (long) x, iy = (long) y;
    double fx = x - ix, fy = y - iy;
    CIPixel p = [self texelAtX: ix y: iy];
    if (fx > 1e-6) {
        p = mixPixels(p, [self texelAtX: ix + 1 y: iy], fx);
    }
    if (fy > 1e-6) {
        CIPixel q = [self texelAtX: ix y: iy + 1];
        if (fx > 1e-6) {
            q = mixPixels(q, [self texelAtX: ix + 1 y: iy + 1], fx);
        }
        p = mixPixels(p, q, fy);
    }
    return p;
}

- (void) dealloc {
    free(_data);
    [super dealloc];
}
@end

/* The computed pixels of an area whose sides are whole numbers, clear outside it. */
@interface CIRasterNode : CIImageNode {
@public
    CIPixel *_pixels;   // the bottom row first
    long _width, _height;
    double _originX, _originY;
}
@end

@implementation CIRasterNode

- (CIPixel) texelAtX: (long) x y: (long) y {
    return x < 0 || y < 0 || x >= _width || y >= _height ? kClear : _pixels[y * _width + x];
}

// Bilinear between the pixel centres.
- (CIPixel) pixelAtX: (double) x y: (double) y {
    x -= _originX + 0.5;
    y -= _originY + 0.5;
    if (!(x > -1 && y > -1 && x < _width && y < _height)) {
        return kClear;
    }
    double left = floor(x), bottom = floor(y);
    long ix = (long) left, iy = (long) bottom;
    if (x == left && y == bottom) {
        return [self texelAtX: ix y: iy];
    }
    return mixPixels(mixPixels([self texelAtX: ix y: iy], [self texelAtX: ix + 1 y: iy], x - left),
        mixPixels([self texelAtX: ix y: iy + 1], [self texelAtX: ix + 1 y: iy + 1], x - left), y - bottom);
}

- (void) dealloc {
    free(_pixels);
    [super dealloc];
}
@end

enum { kGradientLinear, kGradientRadial, kGradientGaussian };

@interface CIGradientNode : CIImageNode {
@public
    int _kind;
    BOOL _smooth;
    double _x0, _y0, _dx, _dy, _radius0, _radius1;
    CIPixel _color0, _color1;
}
@end

@implementation CIGradientNode
- (CIPixel) pixelAtX: (double) x y: (double) y {
    double t;
    x -= _x0;
    y -= _y0;
    if (_kind == kGradientLinear) {
        double length = _dx * _dx + _dy * _dy;
        // QUIRK: with both points in one place the whole image has the second colour. Not documented. Evidence:
        // black-box observation on macOS 10.14.4 (tier 2; macOS 27 gives the first colour, and the older
        // behaviour is followed). Test: coreimage_generators ("equal points").
        t = length > 0 ? clamp01((x * _dx + y * _dy) / length) : 1;
    } else if (_kind == kGradientRadial) {
        double distance = hypot(x, y);
        if (_radius1 == _radius0) {
            t = distance < _radius0 ? 0 : 1;
        } else {
            t = clamp01((distance - _radius0) / (_radius1 - _radius0));
        }
    } else {
        t = _radius1 > 0 ? clamp01(hypot(x, y) / _radius1) : 1;
    }
    if (_smooth) {
        t = smoothstep(t);
    }
    return mixPixels(_color0, _color1, t);
}
@end

/* Stripes and checkerboard. Along an axis the pattern is +1 and -1 in alternating cells of the given width, and
   over (1 - sharpness) of the width around each edge it goes from one to the other along a smooth step. */
@interface CIPatternNode : CIImageNode {
@public
    BOOL _checkerboard;
    double _centerX, _centerY, _width, _sharpness;
    CIPixel _color0, _color1;
}
@end

@implementation CIPatternNode
- (double) waveAt: (double) offset {
    if (_width == 0) {
        return -1;
    }
    double cell = offset / _width;
    double index = floor(cell);
    double width = fabs(_width);
    double distance = fmin(cell - index, index + 1 - cell) * width;
    double half = (1 - clamp01(_sharpness)) * width / 2;
    double step = half > 0 ? smoothstep(clamp01((distance + half) / (2 * half))) : 1;
    return fmod(fabs(index), 2) == 0 ? 2 * step - 1 : 1 - 2 * step;
}

- (CIPixel) pixelAtX: (double) x y: (double) y {
    double wave = [self waveAt: x - _centerX];
    if (!_checkerboard) {
        return mixPixels(_color1, _color0, (1 - wave) / 2);
    }
    return mixPixels(_color0, _color1, (1 - wave * [self waveAt: y - _centerY]) / 2);
}
@end

#pragma mark Operations

@interface CITransformNode : CIImageNode {
@public
    CIImageNode *_input;
    CGAffineTransform _inverse;
}
@end

@implementation CITransformNode
- (CIPixel) pixelAtX: (double) x y: (double) y {
    return [_input pixelAtX: _inverse.a * x + _inverse.c * y + _inverse.tx
                          y: _inverse.b * x + _inverse.d * y + _inverse.ty];
}
- (CIImageNode *) nodeForArea: (CGRect) area {
    // One more pixel on each side to blend with.
    CIImageNode *input = [_input nodeForArea: CGRectInset(CGRectApplyAffineTransform(area, _inverse), -1, -1)];
    if (input == _input) {
        return self;
    }
    CITransformNode *node = [[[CITransformNode alloc] init] autorelease];
    node->_input = [input retain];
    node->_inverse = _inverse;
    return node;
}
- (void) dealloc {
    [_input release];
    [super dealloc];
}
@end

/* A pixel that the crop rectangle covers in part keeps that part of its value, as on macOS. */
@interface CICropNode : CIImageNode {
@public
    CIImageNode *_input;
    double _minX, _minY, _maxX, _maxY;
}
@end

@implementation CICropNode
- (CIPixel) pixelAtX: (double) x y: (double) y {
    double coverage = clamp01(fmin(x + 0.5, _maxX) - fmax(x - 0.5, _minX))
                    * clamp01(fmin(y + 0.5, _maxY) - fmax(y - 0.5, _minY));
    if (coverage <= 0) {
        return kClear;
    }
    CIPixel p = [_input pixelAtX: x y: y];
    p.r *= coverage;
    p.g *= coverage;
    p.b *= coverage;
    p.a *= coverage;
    return p;
}
- (CIImageNode *) nodeForArea: (CGRect) area {
    CIImageNode *input = [_input nodeForArea: CGRectIntersection(area, _extent)];
    return input == _input ? self : [input nodeByCroppingToRect: CGRectMake(_minX, _minY, _maxX - _minX, _maxY - _minY)];
}
- (void) dealloc {
    [_input release];
    [super dealloc];
}
@end

@interface CIOverNode : CIImageNode {
@public
    CIImageNode *_top, *_bottom;
}
@end

@implementation CIOverNode
- (CIPixel) pixelAtX: (double) x y: (double) y {
    CIPixel top = [_top pixelAtX: x y: y];
    if (top.a >= 1) {
        return top;
    }
    CIPixel bottom = [_bottom pixelAtX: x y: y];
    top.r += bottom.r * (1 - top.a);
    top.g += bottom.g * (1 - top.a);
    top.b += bottom.b * (1 - top.a);
    top.a += bottom.a * (1 - top.a);
    return top;
}
- (CIImageNode *) nodeForArea: (CGRect) area {
    CIImageNode *top = [_top nodeForArea: area], *bottom = [_bottom nodeForArea: area];
    return top == _top && bottom == _bottom ? self : [top nodeByCompositingOverNode: bottom];
}
- (void) dealloc {
    [_top release];
    [_bottom release];
    [super dealloc];
}
@end

@interface CIBlurNode : CIImageNode {
@public
    CIImageNode *_input;
    double _radius;
    long _reach;        // how far the blur goes beyond a pixel
}
@end

@implementation CIBlurNode

/* The sums of `count` pixels from in[0] on, `step` apart, times the weights, for each of `length` pixels. */
static void convolve(const CIPixel *in, CIPixel *out, long length, long step, const float *weights, long count)
{
    for (long i = 0; i < length; i++) {
        float r = 0, g = 0, b = 0, a = 0;
        const CIPixel *p = in + i;
        for (long k = 0; k < count; k++, p += step) {
            r += p->r * weights[k];
            g += p->g * weights[k];
            b += p->b * weights[k];
            a += p->a * weights[k];
        }
        out[i].r = r;
        out[i].g = g;
        out[i].b = b;
        out[i].a = a;
    }
}

- (CIImageNode *) nodeForArea: (CGRect) area {
    CIRasterNode *result = [[[CIRasterNode alloc] init] autorelease];
    area = CGRectIntersection(area, _extent);
    if (CGRectIsNull(area) || CGRectIsEmpty(area)) {
        return result;
    }
    area = CGRectIntegral(area);
    CGRect source = CGRectInset(area, -_reach, -_reach);
    long width = area.size.width, height = area.size.height, count = 2 * _reach + 1;
    long sourceWidth = source.size.width, sourceHeight = source.size.height;
    CIImageNode *input = [_input nodeForArea: source];
    CIPixel *line = malloc(sourceWidth * sizeof(CIPixel));
    CIPixel *rows = calloc(sourceHeight, width * sizeof(CIPixel));
    CIPixel *pixels = malloc(height * width * sizeof(CIPixel));
    float *weights = malloc(count * sizeof(float));
    if (line != NULL && rows != NULL && pixels != NULL && weights != NULL) {
        // The part of the normal distribution over each pixel; what lies beyond the reach goes to all of them.
        double scale = 1 / (_radius * M_SQRT2), total = erf((_reach + 0.5) * scale);
        for (long k = 0; k < count; k++) {
            weights[k] = (erf((k - _reach + 0.5) * scale) - erf((k - _reach - 0.5) * scale)) / 2 / total;
        }
        // Along the rows, which stay clear where the input has none, then along the columns.
        for (long y = 0; y < sourceHeight; y++) {
            double centerY = source.origin.y + y + 0.5;
            if (centerY < CGRectGetMinY(_input->_extent) || centerY > CGRectGetMaxY(_input->_extent)) {
                continue;
            }
            for (long x = 0; x < sourceWidth; x++) {
                line[x] = [input pixelAtX: source.origin.x + x + 0.5 y: centerY];
            }
            convolve(line, rows + y * width, width, 1, weights, count);
        }
        for (long y = 0; y < height; y++) {
            convolve(rows + y * width, pixels + y * width, width, width, weights, count);
        }
        result->_pixels = pixels;
        result->_width = width;
        result->_height = height;
        result->_originX = area.origin.x;
        result->_originY = area.origin.y;
        result->_extent = area;
        pixels = NULL;
    }
    free(weights);
    free(pixels);
    free(rows);
    free(line);
    return result;
}

- (void) dealloc {
    [_input release];
    [super dealloc];
}
@end

@implementation CIImageNode

- (instancetype) init {
    if ((self = [super init])) {
        _extent = CGRectInfinite;
    }
    return self;
}

- (CIPixel) pixelAtX: (double) x y: (double) y {
    return kClear;
}

- (CIImageNode *) nodeForArea: (CGRect) area {
    return self;
}

+ (CIImageNode *) nodeWithColor: (CIColor *) color {
    CIColorNode *node = [[[CIColorNode alloc] init] autorelease];
    node->_pixel = pixelFromColor(color);
    return node;
}

+ (CIImageNode *) nodeWithCGImage: (CGImageRef) image origin: (CGPoint) origin nearest: (BOOL) nearest {
    size_t width = CGImageGetWidth(image), height = CGImageGetHeight(image);
    if (width == 0 || height == 0) {
        return nil;
    }
    uint8_t *data = calloc(height, width * 4);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = data ? CGBitmapContextCreate(data, width, height, 8, width * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big) : NULL;
    CGColorSpaceRelease(space);
    if (context == NULL) {
        free(data);
        return nil;
    }
    CGContextSetInterpolationQuality(context, kCGInterpolationNone);
    CGContextDrawImage(context, CGRectMake(0, 0, width, height), image);
    CGContextRelease(context);

    CIBitmapNode *node = (CIBitmapNode *) [self nodeWithRGBA: data width: width height: height];
    node->_originX = origin.x;
    node->_originY = origin.y;
    node->_nearest = nearest;
    node->_extent.origin = origin;
    return node;
}

+ (CIImageNode *) nodeWithRGBA: (uint8_t *) data width: (size_t) width height: (size_t) height {
    CIBitmapNode *node = [[[CIBitmapNode alloc] init] autorelease];
    node->_data = data;
    node->_width = width;
    node->_height = height;
    for (int i = 0; i < 256; i++) {
        node->_linear[i] = toLinear(i / 255.0);
    }
    node->_extent = CGRectMake(0, 0, width, height);
    return node;
}

static CIGradientNode *gradientNode(int kind, CGPoint point, CIColor *color0, CIColor *color1)
{
    CIGradientNode *node = [[[CIGradientNode alloc] init] autorelease];
    node->_kind = kind;
    node->_x0 = point.x;
    node->_y0 = point.y;
    node->_color0 = pixelFromColor(color0);
    node->_color1 = pixelFromColor(color1);
    return node;
}

/* A gradient between two clear colours gives no image. */
static BOOL isBlank(CIGradientNode *node)
{
    return node->_color0.a == 0 && node->_color1.a == 0;
}

/* The square around a circle whose outside is clear. Not documented; as macOS 10.14.4 and 27 report the extent. */
static CGRect circleExtent(CGPoint center, double radius)
{
    radius = fabs(radius);
    return integralRect(center.x - radius, center.y - radius, center.x + radius, center.y + radius);
}

+ (CIImageNode *) linearGradientFrom: (CGPoint) point0 to: (CGPoint) point1
                              color0: (CIColor *) color0 color1: (CIColor *) color1 smooth: (BOOL) smooth {
    CIGradientNode *node = gradientNode(kGradientLinear, point0, color0, color1);
    node->_dx = point1.x - point0.x;
    node->_dy = point1.y - point0.y;
    node->_smooth = smooth;
    return isBlank(node) ? nil : node;
}

+ (CIImageNode *) radialGradientAt: (CGPoint) center radius0: (double) radius0 radius1: (double) radius1
                            color0: (CIColor *) color0 color1: (CIColor *) color1 {
    CIGradientNode *node = gradientNode(kGradientRadial, center, color0, color1);
    node->_radius0 = radius0;
    node->_radius1 = radius1;
    if (isBlank(node)) {
        return nil;
    }
    if ((radius1 >= radius0 ? node->_color1.a : node->_color0.a) == 0) {
        node->_extent = circleExtent(center, fmax(radius0, radius1));
    }
    return node;
}

+ (CIImageNode *) gaussianGradientAt: (CGPoint) center radius: (double) radius
                              color0: (CIColor *) color0 color1: (CIColor *) color1 {
    CIGradientNode *node = gradientNode(kGradientGaussian, center, color0, color1);
    node->_radius1 = radius;
    // Despite the name, macOS blends along a smooth step from the centre to the radius.
    node->_smooth = YES;
    if (isBlank(node)) {
        return nil;
    }
    if (color1.red == 0 && color1.green == 0 && color1.blue == 0 && color1.alpha == 0 && radius > 0) {
        /* Unlike the radial gradient's, this extent is finite only for transparent black. */
        node->_extent = circleExtent(center, radius);
    }
    return node;
}

+ (CIImageNode *) patternAt: (CGPoint) center width: (double) width sharpness: (double) sharpness
                     color0: (CIColor *) color0 color1: (CIColor *) color1 checkerboard: (BOOL) checkerboard {
    CIPatternNode *node = [[[CIPatternNode alloc] init] autorelease];
    node->_checkerboard = checkerboard;
    node->_centerX = center.x;
    node->_centerY = center.y;
    node->_width = width;
    node->_sharpness = sharpness;
    node->_color0 = pixelFromColor(color0);
    node->_color1 = pixelFromColor(color1);
    return node;
}

- (CIImageNode *) nodeByApplyingTransform: (CGAffineTransform) t {
    if (t.a * t.d - t.b * t.c == 0) {
        return nil;
    }
    CITransformNode *node = [[[CITransformNode alloc] init] autorelease];
    node->_input = [self retain];
    node->_inverse = CGAffineTransformInvert(t);
    if (!CGRectIsInfinite(_extent)) {
        CGRect box = CGRectApplyAffineTransform(_extent, t);
        node->_extent = integralRect(CGRectGetMinX(box), CGRectGetMinY(box), CGRectGetMaxX(box), CGRectGetMaxY(box));
    }
    return node;
}

- (CIImageNode *) nodeByCroppingToRect: (CGRect) rect {
    CICropNode *node = [[[CICropNode alloc] init] autorelease];
    node->_input = [self retain];
    node->_minX = CGRectGetMinX(rect);
    node->_minY = CGRectGetMinY(rect);
    node->_maxX = CGRectGetMaxX(rect);
    node->_maxY = CGRectGetMaxY(rect);
    node->_extent = integralRect(node->_minX, node->_minY, node->_maxX, node->_maxY);
    return node;
}

- (CIImageNode *) nodeByCompositingOverNode: (CIImageNode *) background {
    CIOverNode *node = [[[CIOverNode alloc] init] autorelease];
    node->_top = [self retain];
    node->_bottom = [background retain];
    if (!CGRectIsInfinite(_extent) && !CGRectIsInfinite(background->_extent)) {
        node->_extent = CGRectUnion(_extent, background->_extent);
    }
    return node;
}

/* The radius is the standard deviation. The documentation does not say how far the blur goes: macOS 26.7.3 has
   nothing beyond three times the radius rounded up (up to one pixel less for some radii below 2.7), and leaves
   the image alone for a radius below 0.16. Test: tests/src/coreimage_gaussian_blur.m */
- (CIImageNode *) nodeByBlurringWithRadius: (double) radius {
    if (!(radius >= 0.16)) {
        return self;
    }
    // macOS 26.7.3 blurs with 10000 for any larger radius (the extent of the output grows no further). Without the
    // limit the sizes of the buffers overflow.
    if (radius > 10000) {
        radius = 10000;
    }
    CIBlurNode *node = [[[CIBlurNode alloc] init] autorelease];
    node->_input = [self retain];
    node->_radius = radius;
    node->_reach = ceil(3 * radius);
    if (!CGRectIsInfinite(_extent)) {
        node->_extent = CGRectInset(_extent, -node->_reach, -node->_reach);
    }
    return node;
}

@end

static uint8_t byte(double v)
{
    return (uint8_t) (clamp01(v) * 255 + 0.5);
}

BOOL CIImageNodeRender(CIImageNode *node, CGRect area, void *data, size_t rowBytes, CIFormat format, BOOL linear)
{
    static const uint8_t order[4][4] = {{0, 1, 2, 3}, {2, 1, 0, 3}, {1, 2, 3, 0}, {3, 2, 1, 0}};
    int layout;
    if (format == kCIFormatRGBA8) {
        layout = 0;
    } else if (format == kCIFormatBGRA8) {
        layout = 1;
    } else if (format == kCIFormatARGB8) {
        layout = 2;
    } else if (format == kCIFormatABGR8) {
        layout = 3;
    } else if (format == kCIFormatRGBAf) {
        layout = -1;
    } else {
        return NO;
    }
    size_t width = area.size.width, height = area.size.height;
    double minX = area.origin.x, maxY = area.origin.y + area.size.height;
    node = [node nodeForArea: area];
    for (size_t row = 0; row < height; row++) {
        uint8_t *out = (uint8_t *) data + row * rowBytes;
        float *floats = (float *) out;
        double y = maxY - row - 0.5;
        for (size_t column = 0; column < width; column++) {
            CIPixel p = [node pixelAtX: minX + column + 0.5 y: y];
            double c[4] = {p.r, p.g, p.b, clamp01(p.a)};
            if (!linear) {
                for (int i = 0; i < 3; i++) {
                    // The curve applies to the colour, not to the colour times alpha.
                    c[i] = c[3] > 0 ? fromLinear(clamp01(c[i] / c[3])) * c[3] : 0;
                }
            }
            if (layout < 0) {
                for (int i = 0; i < 4; i++) {
                    floats[column * 4 + i] = c[i];
                }
            } else {
                for (int i = 0; i < 4; i++) {
                    out[column * 4 + i] = byte(c[order[layout][i]]);
                }
            }
        }
    }
    return YES;
}

CGImageRef CIImageNodeCreateCGImage(CIImageNode *node, CGRect area)
{
    // Sides beyond this are a mistake of the caller (an infinite rectangle, say), not an image.
    if (!(area.size.width >= 1 && area.size.height >= 1 && area.size.width <= 32768 && area.size.height <= 32768)) {
        return NULL;
    }
    size_t width = area.size.width, height = area.size.height;
    NSMutableData *data = [[NSMutableData alloc] initWithLength: width * height * 4];
    if (data == nil || [data mutableBytes] == NULL) {
        [data release];
        return NULL;
    }
    CIImageNodeRender(node, area, [data mutableBytes], width * 4, kCIFormatRGBA8, NO);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGDataProviderRef provider = CGDataProviderCreateWithCFData((CFDataRef) data);
    CGImageRef image = CGImageCreate(width, height, 8, 32, width * 4, space,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big, provider, NULL, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    CGColorSpaceRelease(space);
    [data release];
    return image;
}
