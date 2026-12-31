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

#import "CIFilterSupport.h"

static CIImage *map(CIImage *image, CIPixelFunction function, const void *parameters, size_t length, BOOL inside)
{
    CIImageNode *input = [image _node];
    if (input == nil) {
        return image;
    }
    NSData *context = [NSData dataWithBytes: parameters length: length];
    CIImageNode *mapped = [input nodeByMappingPixels: function context: context];
    CIPixel clear = {0, 0, 0, 0};
    function(&clear, 1, [context bytes]);
    if ((clear.r != 0 || clear.g != 0 || clear.b != 0 || clear.a != 0) && !CGRectIsInfinite(input->_extent)) {
        if (inside) {
            mapped = [mapped nodeByCroppingToRect: input->_extent];
        }
        mapped->_extent = CGRectInfinite;
    }
    return [[[CIImage alloc] _initWithNode: mapped] autorelease];
}

// QUIRK: a filter that makes a clear pixel visible (with a bias, say) reports an infinite extent; without an input it
// gives nil and with the empty image the empty image. Not documented. Evidence: black-box observation on macOS 26.7.3
// (tier 2). Test: coreimage_color_filters
CIImage *CIFilterMap(CIImage *image, CIPixelFunction function, const void *parameters, size_t length)
{
    return map(image, function, parameters, length, NO);
}

CIImage *CIFilterMapInside(CIImage *image, CIPixelFunction function, const void *parameters, size_t length)
{
    return map(image, function, parameters, length, YES);
}

NSData *CIFilterIdentityCube(void)
{
    float cube[8][4];
    for (int i = 0; i < 8; i++) {
        cube[i][0] = i & 1;
        cube[i][1] = (i >> 1) & 1;
        cube[i][2] = i >> 2;
        cube[i][3] = 1;
    }
    return [NSData dataWithBytes: cube length: sizeof(cube)];
}

NSAffineTransform *CIFilterTransform(double a, double b, double c, double d, double tx, double ty)
{
    NSAffineTransform *transform = [NSAffineTransform transform];
    NSAffineTransformStruct values = {a, b, c, d, tx, ty};
    [transform setTransformStruct: values];
    return transform;
}

CGAffineTransform CIFilterAffine(NSAffineTransform *transform)
{
    if (transform == nil) {
        return CGAffineTransformIdentity;
    }
    NSAffineTransformStruct s = [transform transformStruct];
    return CGAffineTransformMake(s.m11, s.m12, s.m21, s.m22, s.tX, s.tY);
}

typedef struct {
    int size;
    int encode;
} Cube; // followed by size^3 entries of 4 floats, red changing fastest

static void lookUp(CIPixel *pixels, long count, const void *context)
{
    const Cube *cube = context;
    const float *entries = (const float *) (cube + 1);
    int size = cube->size;
    for (long i = 0; i < count; i++) {
        CIPixel p = CIStraight(pixels[i]);
        float in[3] = {p.r, p.g, p.b}, out[4] = {0, 0, 0, 0};
        int low[3];
        float part[3];
        for (int k = 0; k < 3; k++) {
            float v = in[k] > 0 ? (in[k] < 1 ? in[k] : 1) : 0;
            if (cube->encode) {
                v = CIFromLinear(v);
            }
            v *= size - 1;
            low[k] = v < size - 2 ? (int) v : size - 2;
            part[k] = v - low[k];
        }
        // Trilinear between the eight entries around the colour.
        for (int corner = 0; corner < 8; corner++) {
            int x = corner & 1, y = (corner >> 1) & 1, z = corner >> 2;
            float weight = (x ? part[0] : 1 - part[0]) * (y ? part[1] : 1 - part[1]) * (z ? part[2] : 1 - part[2]);
            const float *entry = entries + 4 * (((low[2] + z) * size + low[1] + y) * size + low[0] + x);
            for (int k = 0; k < 4; k++) {
                out[k] += weight * entry[k];
            }
        }
        if (cube->encode) {
            for (int k = 0; k < 3; k++) {
                out[k] = CIToLinear(out[k]);
            }
        }
        float alpha = out[3] * p.a;
        CIPixel result = {out[0] * alpha, out[1] * alpha, out[2] * alpha, alpha};
        pixels[i] = result;
    }
}

// The colours of the cube are taken as not multiplied by their alpha, and both it and the input's alpha apply to the
// result (black-box observation on macOS 26.7.3).
// QUIRK: data that does not have the size the dimension asks for gives no output. Not documented. Evidence: black-box
// observation on macOS 26.7.3 (tier 2). Test: coreimage_color_filters
CIImage *CIFilterColorCube(CIImage *image, NSNumber *dimension, NSData *data, CGColorSpaceRef space)
{
    double n = [dimension doubleValue];
    if (!(n >= 2 && n <= 128) || [data length] != (size_t) n * (size_t) n * (size_t) n * 4 * sizeof(float)) {
        return nil;
    }
    Cube cube = {(int) n, 0};
    if (space != NULL) {
        // GUESS: every space that is not linear is treated as sRGB.
        CFStringRef name = CGColorSpaceCopyName(space);
        cube.encode = name == NULL || CFStringFind(name, CFSTR("Linear"), 0).location == kCFNotFound;
        if (name != NULL) {
            CFRelease(name);
        }
    }
    NSMutableData *parameters = [NSMutableData dataWithBytes: &cube length: sizeof(cube)];
    [parameters appendData: data];
    return CIFilterMap(image, lookUp, [parameters bytes], [parameters length]);
}

static CGRect extentOf(CIImageNode *node)
{
    return node != nil ? node->_extent : CGRectNull;
}

static CIImage *combined(CIImageNode *first, CIImageNode *second, CIImageNode *third, CICombineFunction function, CGRect extent)
{
    if (CGRectIsNull(extent) || CGRectIsEmpty(extent)) {
        return [CIImage emptyImage];
    }
    return [[[CIImage alloc] _initWithNode: [CIImageNode nodeByCombining: first with: second and: third
        function: function extent: extent]] autorelease];
}

// QUIRK: without one of the two images a compositing operation has no output, while a blend mode gives the other one.
// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: coreimage_compositing_filters
CIImage *CIFilterComposite(CIImage *image, CIImage *background, CICombineFunction function, CIExtentRule rule)
{
    if (image == nil || background == nil) {
        return nil;
    }
    CIImageNode *top = [image _node], *bottom = [background _node];
    CGRect extent;
    switch (rule) {
        case kCIExtentUnion:
            extent = CGRectUnion(extentOf(top), extentOf(bottom));
            break;
        case kCIExtentIntersection:
            extent = CGRectIntersection(extentOf(top), extentOf(bottom));
            break;
        case kCIExtentImage:
            extent = extentOf(top);
            break;
        default:
            extent = extentOf(bottom);
            break;
    }
    return combined(top, bottom, nil, function, extent);
}

CIImage *CIFilterBlend(CIImage *image, CIImage *background, CICombineFunction function)
{
    if (image == nil || background == nil) {
        return image != nil ? image : background;
    }
    CIImageNode *top = [image _node], *bottom = [background _node];
    return combined(top, bottom, nil, function, CGRectUnion(extentOf(top), extentOf(bottom)));
}

// QUIRK: a mask of one colour that selects only one of the two images gives that image's extent, and nil if that image
// is missing. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: coreimage_compositing_filters
CIImage *CIFilterMasked(CIImage *image, CIImage *background, CIImage *mask, CICombineFunction function,
    float (*value)(CIPixel pixel))
{
    CIImageNode *top = [image _node], *bottom = [background _node], *selector = [mask _node];
    CIPixel color = {0, 0, 0, 0};
    CGRect extent;
    CIImage *chosen = nil;
    if (selector == nil || [selector isColor: &color]) {
        float one = value(color);
        chosen = one >= 1 ? image : one <= 0 ? background : nil;
        extent = one >= 1 ? extentOf(top) : one <= 0 ? extentOf(bottom) : CGRectUnion(extentOf(top), extentOf(bottom));
    } else {
        CGRect shown = CGRectIntersection(extentOf(top), extentOf(selector));
        extent = CGRectUnion(CGRectIsEmpty(shown) ? CGRectNull : shown, extentOf(bottom));
    }
    if (CGRectIsNull(extent)) {
        // An empty image where the side the mask selects was given, and nothing where it was not.
        return chosen != nil ? [CIImage emptyImage] : nil;
    }
    return top == nil && bottom == nil ? nil : combined(top, bottom, selector, function, extent);
}
